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
