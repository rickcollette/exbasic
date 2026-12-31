#!/usr/bin/env python3
"""Run exBASIC tests, samples, and runnable manual examples in Altirra.

This complements mini65: deterministic console programs are checked against
their expected screen output, while interactive or environment-dependent
programs must at least reach a compiled source-line breakpoint in Altirra.
"""

from __future__ import annotations

import argparse
import concurrent.futures
import ctypes
import json
import os
import re
import shlex
import shutil
import signal
import subprocess
import sys
import time
from dataclasses import dataclass
from pathlib import Path

if os.name == "nt":
    from ctypes import wintypes


ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "build" / "altirra-test"
DEFAULT_COMPILER = ROOT / "build" / "bin" / ("exbasic.exe" if os.name == "nt" else "exbasic")
DEFAULT_HOME = ROOT / "build" / "compiler"
RESTRICTED = re.compile(
    r"\b(?:BGET|BPUT|CLOSE|CLS|DLI|DRAWTO|FILLTO|GET|GRAPHICS|INPUT|KEY|"
    r"LOCATE|NGET|NOPEN|NPUT|NSTATUS|NOTE|OPEN|PADDLE|PAUSE|PEEK|"
    r"PLOT|PMGRAPHICS|PMHPOS|POINT|POKE|PTRIG|RAND|RUN|SIO|SOUND|"
    r"STATUS|STICK|STRIG|TIME|TIMER|USR|XIO)\b",
    re.IGNORECASE,
)


@dataclass
class Case:
    group: str
    name: str
    source: Path
    expected: list[str] | None = None
    smoke: bool = False
    extra: list[Path] | None = None
    options: list[str] | None = None


if os.name == "nt":
    class _STARTUPINFOW(ctypes.Structure):
        _fields_ = [
            ("cb", wintypes.DWORD),
            ("lpReserved", wintypes.LPWSTR),
            ("lpDesktop", wintypes.LPWSTR),
            ("lpTitle", wintypes.LPWSTR),
            ("dwX", wintypes.DWORD),
            ("dwY", wintypes.DWORD),
            ("dwXSize", wintypes.DWORD),
            ("dwYSize", wintypes.DWORD),
            ("dwXCountChars", wintypes.DWORD),
            ("dwYCountChars", wintypes.DWORD),
            ("dwFillAttribute", wintypes.DWORD),
            ("dwFlags", wintypes.DWORD),
            ("wShowWindow", wintypes.WORD),
            ("cbReserved2", wintypes.WORD),
            ("lpReserved2", ctypes.POINTER(wintypes.BYTE)),
            ("hStdInput", wintypes.HANDLE),
            ("hStdOutput", wintypes.HANDLE),
            ("hStdError", wintypes.HANDLE),
        ]


    class _PROCESS_INFORMATION(ctypes.Structure):
        _fields_ = [
            ("hProcess", wintypes.HANDLE),
            ("hThread", wintypes.HANDLE),
            ("dwProcessId", wintypes.DWORD),
            ("dwThreadId", wintypes.DWORD),
        ]


class BackgroundProcess:
    """Process wrapper for an Altirra instance on a private Windows desktop."""

    def __init__(self, process: int, thread: int, desktop: int, pid: int):
        self._process = process
        self._thread = thread
        self._desktop = desktop
        self.pid = pid
        self.returncode: int | None = None

    def poll(self) -> int | None:
        if self.returncode is not None:
            return self.returncode
        if ctypes.windll.kernel32.WaitForSingleObject(self._process, 0) == 0x102:
            return None
        code = wintypes.DWORD()
        ctypes.windll.kernel32.GetExitCodeProcess(self._process, ctypes.byref(code))
        self.returncode = int(code.value)
        return self.returncode

    def terminate(self) -> None:
        if self.poll() is None:
            ctypes.windll.kernel32.TerminateProcess(self._process, 1)

    def kill(self) -> None:
        self.terminate()

    def wait(self, timeout: float | None = None) -> int:
        milliseconds = 0xFFFFFFFF if timeout is None else max(0, int(timeout * 1000))
        result = ctypes.windll.kernel32.WaitForSingleObject(self._process, milliseconds)
        if result == 0x102:
            raise subprocess.TimeoutExpired(str(self.pid), timeout)
        code = self.poll()
        self.close()
        return int(code or 0)

    def close(self) -> None:
        if self._thread:
            ctypes.windll.kernel32.CloseHandle(self._thread)
            self._thread = 0
        if self._process:
            ctypes.windll.kernel32.CloseHandle(self._process)
            self._process = 0
        if self._desktop:
            ctypes.windll.user32.CloseDesktop(self._desktop)
            self._desktop = 0


def launch_background(command: list[str], cwd: Path) -> BackgroundProcess:
    """Launch Altirra hidden on a private desktop so it cannot take focus."""
    if os.name != "nt":
        raise RuntimeError("private-desktop Altirra launch requires Windows")
    desktop_name = f"exBasic-Altirra-{os.getpid()}-{time.time_ns()}"
    user32 = ctypes.windll.user32
    kernel32 = ctypes.windll.kernel32
    user32.CreateDesktopW.argtypes = [
        wintypes.LPCWSTR, wintypes.LPCWSTR, ctypes.c_void_p,
        wintypes.DWORD, wintypes.DWORD, ctypes.c_void_p,
    ]
    user32.CreateDesktopW.restype = wintypes.HANDLE
    user32.CloseDesktop.argtypes = [wintypes.HANDLE]
    user32.CloseDesktop.restype = wintypes.BOOL
    kernel32.CreateProcessW.argtypes = [
        wintypes.LPCWSTR, wintypes.LPWSTR, ctypes.c_void_p, ctypes.c_void_p,
        wintypes.BOOL, wintypes.DWORD, ctypes.c_void_p, wintypes.LPCWSTR,
        ctypes.POINTER(_STARTUPINFOW), ctypes.POINTER(_PROCESS_INFORMATION),
    ]
    kernel32.CreateProcessW.restype = wintypes.BOOL
    desktop = user32.CreateDesktopW(desktop_name, None, None, 0, 0x01FF, None)
    if not desktop:
        raise ctypes.WinError()
    startup = _STARTUPINFOW()
    startup.cb = ctypes.sizeof(startup)
    startup.lpDesktop = desktop_name
    startup.dwFlags = 1  # STARTF_USESHOWWINDOW
    startup.wShowWindow = 0  # SW_HIDE
    info = _PROCESS_INFORMATION()
    command_line = ctypes.create_unicode_buffer(subprocess.list2cmdline(command))
    created = kernel32.CreateProcessW(
        str(Path(command[0]).resolve()), command_line, None, None, False,
        0x00000200, None, str(cwd.resolve()), ctypes.byref(startup), ctypes.byref(info),
    )
    if not created:
        user32.CloseDesktop(desktop)
        raise ctypes.WinError()
    return BackgroundProcess(
        int(info.hProcess), int(info.hThread), int(desktop), int(info.dwProcessId)
    )


def find_altirra() -> Path:
    configured = os.environ.get("ALTIRRA_EXE")
    candidates = [Path(configured)] if configured else []
    candidates += [
        Path(r"D:\ALTIRRA\Altirra64.exe"),
        Path(r"D:\ALTIRRA\Altirra.exe"),
        ROOT / "build/tools/altirra-4.40/Altirra64.exe",
        ROOT / "build/tools/altirra-4.40/Altirra.exe",
    ]
    for candidate in candidates:
        if candidate and candidate.is_file():
            return candidate.resolve()
    raise SystemExit(
        "Altirra not found; set ALTIRRA_EXE to Altirra64.exe or unpack it "
        "under build/tools/altirra-4.40"
    )


def read_source_text(path: Path) -> str:
    data = path.read_bytes()
    try:
        return data.decode("utf-8")
    except UnicodeDecodeError:
        return data.decode("latin-1")


def read_chk(path: Path) -> dict[str, object]:
    lines = read_source_text(path).splitlines()
    result: dict[str, object] = {}
    output: list[str] | None = None
    for index, line in enumerate(lines):
        if line == "Output:":
            output = lines[index + 1 :]
            break
        if ":" in line and not line.startswith("#"):
            key, value = line.split(":", 1)
            if key in ("Test", "Options", "Objects", "Program", "Input"):
                result.setdefault(key, [])
                assert isinstance(result[key], list)
                result[key].append(value.strip())
    result["Output"] = output
    return result


def test_cases() -> list[Case]:
    cases: list[Case] = []
    for chk in sorted((ROOT / "testsuite/tests").glob("*.chk")):
        source = chk.with_suffix(".bas")
        if not source.exists():
            continue
        spec = read_chk(chk)
        modifiers = " ".join(spec.get("Test", []))
        if "run" not in modifiers:
            continue
        output = spec.get("Output")
        expected = output if isinstance(output, list) else None
        source_text = read_source_text(source)
        input_present = bool(spec.get("Input"))
        chained = bool(spec.get("Program"))
        screen_safe = bool(expected is not None and len(expected) <= 23 and
                           all(len(line) <= 40 and not any(ord(c) < 32 for c in line)
                               for line in expected))
        simulated_screen = bool(expected and any(
            line.lstrip("}").startswith("SCREEN:") for line in expected
        ))
        smoke = (input_present or chained or simulated_screen or
                 bool(RESTRICTED.search(source_text)) or not screen_safe)
        options = shlex.split(" ".join(spec.get("Options", [])), posix=os.name != "nt")
        options = [option for option in options if not option.lower().startswith("-t:")]
        extra: list[Path] = []
        asm = source.with_suffix(".asm")
        if asm.exists():
            extra.append(asm)
        for objects in spec.get("Objects", []):
            extra.extend((ROOT / item).resolve() for item in shlex.split(objects))
        cases.append(Case("tests", source.stem, source, expected, smoke, extra, options))
    return cases


def sample_cases() -> list[Case]:
    cases: list[Case] = []
    completing = {"ahlbench", "pi", "sieve"}
    for source in sorted((ROOT / "samples").glob("*.bas")):
        cases.append(Case("samples", source.stem, source, smoke=source.stem not in completing))
    completing_features = {
        "bounded-strings", "byref-const", "debug-memory", "large-text",
        "memory-ceiling", "recursive-calls", "wide-integers", "native-calls",
    }
    for source in sorted((ROOT / "samples/features").glob("*.bas")):
        extra = [source.with_suffix(".asm")] if source.stem == "native-calls" else []
        cases.append(Case("features", source.stem, source,
                          smoke=source.stem not in completing_features, extra=extra))
    module_import = ROOT / "samples/features/modules/module-import.bas"
    if module_import.exists():
        cases.append(Case("features", "module-import", module_import))
    return cases


def manual_examples() -> tuple[list[Case], list[dict[str, object]]]:
    cases: list[Case] = []
    audit: list[dict[str, object]] = []
    basic_block = re.compile(
        r"^```basic[^\n]*\n(.*?)^```[ \t]*\r?$", re.DOTALL | re.MULTILINE
    )
    output_block = re.compile(
        r"\s*\n```[^\n]*\n(.*?)\n```", re.DOTALL
    )
    generated = OUT / "docs-src"
    generated.mkdir(parents=True, exist_ok=True)
    for chapter in sorted((ROOT / "doc/manual").glob("*.md")):
        text = chapter.read_text(encoding="utf-8")
        number = 0
        for match in basic_block.finditer(text):
            tail = text[match.end():]
            marker = re.search(r"(?m)^Output:\s*$", tail)
            if marker is None or marker.start() > 500:
                continue
            prefix = tail[:marker.start()]
            if "```" in prefix or re.search(r"(?m)^#{1,6}\s", prefix):
                continue
            output_match = output_block.match(tail[marker.end():])
            if output_match is None:
                continue
            number += 1
            code = match.group(1)
            output = output_match.group(1)
            name = f"{chapter.stem}-{number:02d}"
            source = generated / f"{name}.bas"
            source.write_text(code.rstrip() + "\n", encoding="utf-8")
            expected = output.splitlines()
            smoke = bool(RESTRICTED.search(code) or len(expected) > 23 or
                         any(len(line) > 40 for line in expected))
            cases.append(Case("docs", name, source, expected, smoke))
            audit.append({"name": name, "chapter": str(chapter.relative_to(ROOT)),
                          "line": text.count("\n", 0, match.start()) + 1,
                          "mode": "smoke" if smoke else "output"})
    return cases, audit


def compile_module_sample(compiler: Path, env: dict[str, str]) -> None:
    module_dir = OUT / "features" / "modules"
    module_dir.mkdir(parents=True, exist_ok=True)
    subprocess.run([
        str(compiler), "-module", "-t:atari", "-o", str(module_dir / "Math"),
        str(ROOT / "samples/features/modules/Math.bas"),
    ], check=True, env=env, capture_output=True, text=True)


def compile_case(case: Case, compiler: Path, env: dict[str, str]) -> tuple[Path, Path]:
    work = OUT / case.group / case.name
    work.mkdir(parents=True, exist_ok=True)
    xex = work / f"{case.name}.xex"
    command = [str(compiler), "-t:atari", "-no-native", "-g"]
    command += case.options or []
    if case.group == "features" and case.name == "module-import":
        command += [f"-module-path:{OUT / 'features/modules'}"]
    command += ["-o", str(xex), str(case.source)]
    for index, extra in enumerate(case.extra or []):
        if extra.suffix.lower() in (".asm", ".s"):
            assembly = extra
            if case.name == "interp-page-cross":
                assembly = work / f"extra-{index}.asm"
                assembly.write_text(
                    ".import eb_var_A\n" + read_source_text(extra),
                    encoding="utf-8",
                )
            command += ["-o", str(work / f"extra-{index}.o"), str(assembly)]
        else:
            command.append(str(extra))
    completed = subprocess.run(command, env=env, capture_output=True, text=True)
    if completed.returncode:
        raise RuntimeError((completed.stdout + completed.stderr).strip())
    label = xex.with_suffix(".lbl")
    if not xex.exists() or not label.exists():
        raise RuntimeError("compiler did not create XEX and label files")
    return xex, label


def label_address(path: Path, smoke: bool) -> int:
    labels: list[tuple[str, int]] = []
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        match = re.match(r"al\s+([0-9A-Fa-f]+)\s+\.(\S+)", line)
        if match:
            labels.append((match.group(2), int(match.group(1), 16)))
    if not smoke:
        for name, address in labels:
            if name == "EXE_END":
                return address
    for name, address in labels:
        if name == "interpreter_run":
            return address
    source_lines = sorted(
        (int(match.group(1)), address)
        for name, address in labels
        if (match := re.fullmatch(r"@exBASIC_LINE_(\d+)", name))
    )
    if source_lines:
        return source_lines[0][1]
    raise RuntimeError("no completion/source-line breakpoint in label file")


def write_ini(path: Path) -> None:
    root = "User\\Software\\virtualdub.org\\Altirra"
    path.write_text("\n".join([
        f"[{root}\\Settings]", '"Pause when inactive" = 0',
        f"[{root}\\Profiles\\00000000]", '"Pause when inactive" = 0',
        '"Kernel: Fast boot enabled" = 1', '"Turbo mode" = 1', "",
    ]), encoding="utf-8")


def alt_path(path: Path) -> str:
    if os.name == "nt":
        return str(path.resolve())
    return "Z:" + str(path.resolve()).replace("/", "\\")


def screen_lines(memory: bytes, inverse: bool) -> list[str]:
    """Text of the screen, inverse characters have the bit 7 as in ATASCII"""
    base = memory[0x58] | memory[0x59] << 8
    lines: list[str] = []
    for row in range(24):
        text = ""
        for value in memory[base + 40 * row : base + 40 * row + 40]:
            high = value & 0x80 if inverse else 0
            value &= 0x7F
            value = value + 0x20 if value < 0x40 else value - 0x40 if value < 0x60 else value
            text += chr(value | high) if 32 <= value < 127 else "."
        lines.append(text.strip())
    return [line for line in lines if line]


def run_altirra(case: Case, xex: Path, label: Path, altirra: Path, worker: int) -> tuple[bool, str]:
    work = xex.parent
    ini = work / "altirra.ini"
    dump = work / "memory.bin"
    if dump.exists():
        dump.unlink()
    write_ini(ini)
    address = label_address(label, case.smoke)
    args = [
        "/portablealt:" + alt_path(ini), "/hardware:800xl", "/memsize:64K",
        "/nobasic", "/ntsc", "/fastboot", "/run", alt_path(xex), "/debug",
        "/debugcmd", f'bp ${address:04X} ".writemem {alt_path(dump)} 0 L10000; g"',
    ]
    env = os.environ.copy()
    if os.name == "nt":
        command = [str(altirra), *args]
        process = launch_background(command, work)
    else:
        prefix = OUT / f"wine-{worker}"
        env.update(WINEPREFIX=str(prefix), WINEDEBUG="-all")
        command = ["xvfb-run", "-a", "-s", "-screen 0 1024x768x24",
                   "wine", str(altirra), *args]
        process = subprocess.Popen(command, env=env, stdout=subprocess.DEVNULL,
                                   stderr=subprocess.DEVNULL, start_new_session=True)
    timeout = float(os.environ.get("ALTIRRA_TIMEOUT", "30"))
    deadline = time.monotonic() + timeout
    try:
        while time.monotonic() < deadline:
            if dump.exists() and dump.stat().st_size == 0x10000:
                memory = dump.read_bytes()
                if case.smoke or case.expected is None:
                    return True, "reached execution breakpoint" if case.smoke else "completed"
                got = screen_lines(memory, case.group == "tests")
                wanted = [line.strip() for line in case.expected if line.strip()]
                compared_got = got
                compared_wanted = wanted
                if case.group == "tests":
                    compared_got = [re.sub(r"[ \t]+", " ", line) for line in got]
                    compared_wanted = [re.sub(r"[ \t]+", " ", line) for line in wanted]
                if compared_got == compared_wanted:
                    return True, "output matched"
                (work / "screen.json").write_text(
                    json.dumps({"got": got, "expected": wanted}, indent=2) + "\n",
                    encoding="utf-8",
                )
                return False, f"screen output mismatch (see {work / 'screen.json'})"
            if process.poll() is not None:
                return False, f"Altirra exited with status {process.returncode}"
            time.sleep(0.1)
        return False, f"timeout waiting for breakpoint (see {work})"
    finally:
        if os.name != "nt" and process.poll() is None:
            os.killpg(process.pid, signal.SIGTERM)
        elif process.poll() is None:
            process.terminate()
        try:
            process.wait(timeout=5)
        except subprocess.TimeoutExpired:
            process.kill()


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("groups", nargs="*", choices=("tests", "samples", "features", "docs"))
    parser.add_argument("-j", "--jobs", type=int, default=2)
    parser.add_argument("--filter", default="", help="regular expression applied to group/name")
    args = parser.parse_args()
    groups = set(args.groups or ("tests", "samples", "features", "docs"))
    altirra = find_altirra()
    compiler = Path(os.environ.get("EXBASIC", DEFAULT_COMPILER)).resolve()
    if not compiler.is_file():
        raise SystemExit(f"compiler not found: {compiler}")
    env = os.environ.copy()
    env["EXBASIC_HOME"] = str(Path(os.environ.get("EXBASIC_HOME", DEFAULT_HOME)).resolve())
    OUT.mkdir(parents=True, exist_ok=True)

    cases: list[Case] = []
    audit: list[dict[str, object]] = []
    if "tests" in groups:
        cases += test_cases()
    if groups & {"samples", "features"}:
        samples = sample_cases()
        cases += [case for case in samples if case.group in groups]
    if "docs" in groups:
        doc_cases, audit = manual_examples()
        cases += doc_cases
    if args.filter:
        selected = re.compile(args.filter)
        cases = [case for case in cases if selected.search(f"{case.group}/{case.name}")]

    if any(case.group == "features" and case.name == "module-import" for case in cases):
        compile_module_sample(compiler, env)

    workers = list(range(max(args.jobs, 1)))
    failures = 0
    results: list[dict[str, object]] = []

    def task(case: Case) -> tuple[Case, bool, str]:
        worker = workers.pop()
        try:
            xex, label = compile_case(case, compiler, env)
            for attempt in range(2):
                try:
                    ok, message = run_altirra(case, xex, label, altirra, worker)
                except OSError as error:
                    if attempt == 0 and getattr(error, "winerror", None) in (5, 8, 1450):
                        time.sleep(0.25)
                        continue
                    raise
                if ok or attempt or not message.startswith("Altirra exited with status"):
                    return case, ok, message
                time.sleep(0.25)
            raise AssertionError("unreachable")
        except Exception as error:  # keep the rest of the matrix running
            return case, False, str(error)
        finally:
            workers.append(worker)

    with concurrent.futures.ThreadPoolExecutor(max_workers=max(args.jobs, 1)) as executor:
        for case, ok, message in executor.map(task, cases):
            status = "PASS" if ok else "FAIL"
            mode = "smoke" if case.smoke else "output" if case.expected is not None else "complete"
            print(f"{case.group}/{case.name:<38} {mode:<8} {status} {message}", flush=True)
            failures += not ok
            results.append({"group": case.group, "name": case.name, "mode": mode,
                            "status": status.lower(), "message": message})

    report = {"altirra": str(altirra),
              "launch_mode": "private-desktop" if os.name == "nt" else "xvfb",
              "cases": results, "doc_examples": audit,
              "run": len(results), "failed": failures}
    (OUT / "report.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(f"{len(results)} Altirra cases run, {failures} failed; report: {OUT / 'report.json'}")
    return 1 if failures else 0


if __name__ == "__main__":
    raise SystemExit(main())
