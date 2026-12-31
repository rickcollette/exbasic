#!/usr/bin/env python3
"""Tests of the compiler command line: files written, errors and reports."""

import os
import pathlib
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

COMPILER = pathlib.Path(sys.argv[1]).resolve()
ENV = dict(os.environ, EXBASIC_HOME=str(pathlib.Path(sys.argv[2]).resolve()))
SIMULATOR = pathlib.Path(sys.argv[3]).resolve()
MARK = "; written by the user\n"


def build(root, *args, fails=None):
    """Runs the compiler in the folder, returns its messages"""
    r = subprocess.run([str(COMPILER), *args], cwd=root, env=ENV, text=True,
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if fails is None:
        assert r.returncode == 0, r.stdout
    else:
        assert r.returncode != 0, "expected an error: " + " ".join(args)
        assert fails in r.stdout, r.stdout
    return r.stdout


def names(root):
    return sorted(p.name for p in root.iterdir())


def test_user_files_are_kept(root):
    """Files with the names of the intermediate files are not touched"""
    (root / "solo.bas").write_text("PRINT 1\n")
    for ext in ("asm", "o", "s"):
        (root / f"solo.{ext}").write_text(MARK)
    files = names(root) + ["solo.xex"]
    for mode in ((), ("-no-native",), ("-native:all",), ("-n",)):
        build(root, *mode, "solo.bas")
        assert names(root) == sorted(files), names(root)
        for ext in ("asm", "o", "s"):
            assert (root / f"solo.{ext}").read_text() == MARK, (mode, ext)


def test_module_files(root):
    """A module leaves its object and interface only"""
    (root / "Tool.bas").write_text(
        "MODULE Tool\nPUBLIC FUNC One() AS WORD\n  RETURN 1\nENDFUNC\nENDMODULE\n")
    (root / "Tool.asm").write_text(MARK)
    build(root, "-module", "Tool.bas")
    assert names(root) == ["Tool.asm", "Tool.bas", "Tool.exi", "Tool.o"], names(root)
    assert (root / "Tool.asm").read_text() == MARK


def test_keep(root):
    (root / "solo.bas").write_text("PRINT 1\n")
    for mode in ((), ("-no-native",)):
        build(root, "-keep", *mode, "solo.bas")
        assert "bytecode_start" in (root / "solo.asm").read_text("latin1")
        assert (root / "solo.o").exists()


def test_name_clash(root):
    """An output never replaces an input"""
    (root / "game.bas").write_text("PRINT 1\n")
    (root / "game.asm").write_text(MARK)
    (root / "game.s").write_text(MARK)
    (root / "game.o").write_text(MARK)
    build(root, "game.bas", "game.asm", fails="'game.asm'")
    build(root, "game.bas", "game.s", fails="both write 'game.o'")
    build(root, "game.bas", "game.o", fails="'game.o'")
    build(root, "game.bas", "-o", "game.bas", fails="'game.bas' is an input file")
    assert (root / "game.bas").read_text() == "PRINT 1\n"
    for ext in ("asm", "o", "s"):
        assert (root / f"game.{ext}").read_text() == MARK
    build(root, "-o", "out.xex", "game.bas", "game.asm")
    assert (root / "out.xex").exists() and not (root / "out.asm").exists()
    assert (root / "game.o").read_text() == MARK


def test_link_error(root):
    """A link error that is not about size does not talk about size"""
    (root / "solo.bas").write_text("X = USR(@NOWHERE)\n")
    out = build(root, "solo.bas", fails="NOWHERE")
    assert "Remedies" not in out, out
    build(root, "-no-native", "solo.bas", fails="NOWHERE")


def output(root, program):
    """Runs a program in the simulator, returns the text it prints"""
    program = root / program
    r = subprocess.run([str(SIMULATOR), "-d", str(root), str(program),
                        str(program.with_suffix(".lbl"))], text=True,
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=60)
    assert "cycles (" in r.stdout, r.stdout
    text = r.stdout.split("cycles (")[0].rstrip().split("\n")[:-1]
    return [line for line in text if line and not line.startswith("SCREEN:")]


def test_memory_limits(root):
    """The options limit the memory after opening the screen, the next
    program gets the limit of the OS again"""
    (root / "first.bas").write_text(
        "PRINT DPEEK(741)\nGRAPHICS 8\nPRINT DPEEK(741)\nGRAPHICS 0\n"
        "PRINT DPEEK(741)\nRUN \"D:SECOND.XEX\"\n")
    (root / "second.bas").write_text("PRINT DPEEK(741)\n")
    build(root, "-o", "SECOND.XEX", "second.bas")
    os_top, os_gr8 = 0xBC1F - 65536, 0xC000 - 8113 - 65536
    # The reserved memory is below the limit of the OS
    build(root, "-g", "-reserve-top:256", "first.bas")
    assert output(root, "first.xex") == [
        str(os_top - 256), str(os_gr8 - 256), str(os_top - 256), str(os_top)]
    # MEMTOP is exclusive in the program and the option gives the last address
    build(root, "-g", "-memtop:0x8FFF", "first.bas")
    assert output(root, "first.xex") == [str(0x9000 - 65536)] * 3 + [str(os_top)]


def test_module_variables(root):
    """CLR and the start clear the variables of the modules, also the strings"""
    (root / "Box.bas").write_text(
        "MODULE Box\nPUBLIC DIM Count AS WORD\nPUBLIC DIM Label AS STRING(8)\n"
        "PUBLIC FUNC Fill()\n  Count = 5\n  Label = \"READY\"\nENDFUNC\n"
        "PUBLIC FUNC Wipe()\n  CLR\nENDFUNC\n"
        "PUBLIC FUNC Screen(N AS WORD) AS WORD\n  GRAPHICS 8+16\n"
        "  RETURN N + 1\nENDFUNC\nENDMODULE\n")
    (root / "main.bas").write_text(
        "IMPORT Box AS B\nN = 1\nB.Fill()\nPRINT B.Count; B.Label; N\nCLR\n"
        "PRINT B.Count; \"[\"; B.Label; \"]\"; N\n"
        "B.Fill()\nN = 2\nPRINT B.Count; B.Label; N\nB.Wipe()\n"
        "PRINT B.Count; \"[\"; B.Label; \"]\"; N\n"
        "B.Fill()\nPRINT B.Label\nPRINT B.Screen(41)\n")
    build(root, "-module", "Box.bas")
    for mode in ("-no-native", "-native:all"):
        build(root, "-g", mode, "main.bas")
        lines = output(root, "main.xex")
        assert lines == ["5READY1", "0[]0", "5READY2", "0[]0", "READY", "42"], lines


def run(test):
    with tempfile.TemporaryDirectory(prefix="exb-cli-") as tmp:
        try:
            test(pathlib.Path(tmp))
        except AssertionError as e:
            return f"{test.__name__}: {e}"
    return None


tests = [f for n, f in sorted(globals().items()) if n.startswith("test_")]
with ThreadPoolExecutor(4) as pool:
    errors = [e for e in pool.map(run, tests) if e]
for e in errors:
    print("FAILED " + e, file=sys.stderr)
print(f"Command line tests: {len(tests)} checked, {len(errors)} failed.")
sys.exit(1 if errors else 0)
