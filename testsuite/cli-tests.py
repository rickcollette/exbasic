#!/usr/bin/env python3
"""Tests of the compiler command line: files written, errors and reports."""

import json
import os
import pathlib
import shutil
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


def memory(root, *args):
    """Compiles with -g, returns the memory data of the debug file"""
    out = build(root, "-g", *args, "prog.bas")
    return json.loads((root / "prog.exdbg.json").read_text()), out


def test_memory_report(root):
    """The free memory is the value of FRE(), the MEMTOP of the OS is one less
    than the exclusive limit"""
    (root / "prog.bas").write_text(
        "DIM A(999) BYTE\nPRINT FRE()\nIF PEEK(20) = 300\n  DIM B(50) BYTE\nENDIF\n")
    for mode in ("-no-native", "-native:all", "-optimize:size", "-optimize:headroom"):
        data, _ = memory(root, mode)
        mem = data["memory"]
        assert mem["minimum_provable_startup_heap_bytes"] == 1000, mem
        assert mem["possible_heap_bytes"] == 1051, mem
        free = int(output(root, "prog.xex")[0]) & 0xFFFF
        assert free == mem["post_startup_free_bytes"] - 1, (free, mem)
        # The report is about the program written
        labels = (root / "prog.lbl").read_text()
        assert f"al {mem['program_end']:06X} .EXB_FREE" in labels, mem


def test_startup_need(root):
    """Only memory used in every run is an error"""
    big = "DIM Big(32000) BYTE\n"
    error = "provable startup memory exceeds"
    first = "PRINT 1\nFOR I=1 TO 3 : X = X + I : NEXT\nIF X = 1 THEN PRINT 2\n"
    maybe = ("IF PEEK(20) = 300\n" + big + "ENDIF\nPRINT 5\n",
             "PRINT 5\nIF PEEK(20) < 300 THEN END\n" + big,
             "WHILE PEEK(20) = 300\n" + big + "WEND\nPRINT 5\n",
             "PRINT 5\nStop1()\n" + big + "FUNC Stop1()\n  END\nENDFUNC\n")
    for text in maybe:
        (root / "prog.bas").write_text(text)
        out = build(root, "-g", "-memtop:$8FFF", "prog.bas")
        assert "warning: the arrays and the largest frame use 32001 bytes" in out, out
        assert output(root, "prog.xex") == ["5"]
    (root / "prog.bas").write_text(first + big)
    build(root, "-memtop:$8FFF", "prog.bas", fails=error)
    build(root, "-memtop:$8FFF", "-no-native", "prog.bas", fails=error)


def test_recursion_estimate(root):
    (root / "prog.bas").write_text(
        "PRINT Down(3)\nPRINT Text$(3)\nFUNC Down(N)\n  IF N = 0 THEN RETURN 0\n"
        "  RETURN Down(N - 1)\nENDFUNC\nFUNC Text$(N)\n  DIM Large AS STRING(250)\n"
        "  DIM CR AS WORD\n  DIM SCORE AS WORD\n  Large = STR$(N)\n"
        "  IF N = 0 THEN RETURN Large\n  RETURN Text$(N - 1)\nENDFUNC\n")
    data, _ = memory(root, "-no-native", "-memtop:$4FFF")
    frames = {f["routine"]: f for f in data["frames"]}
    free = data["memory"]["post_startup_free_bytes"]
    assert frames["DOWN"]["recursion_capacity_estimate"] == 96, frames["DOWN"]
    size = frames["TEXT"]["size"]
    assert frames["TEXT"]["recursion_capacity_estimate"] == free // size < 96, frames["TEXT"]
    # Variables of the user are not temporaries
    for member in frames["TEXT"]["members"]:
        if member["name"].rstrip("!#^&%$") in ("CR", "SCORE"):
            assert member["storage"] == "local", member


def test_address_options(root):
    (root / "prog.bas").write_text("PRINT 1\n")
    below = "below the start address"
    build(root, "-memtop:$1FFF", "prog.bas", fails=below)
    build(root, "-S:$3000", "-memtop:$2FFF", "prog.bas", fails=below)
    build(root, "-S:$1000", "-memtop:$1FFF", "prog.bas")
    work = "-run-workspace:"
    for area in ("$0000", "$0100", "$0300", "$0400"):
        build(root, work + area, "prog.bas", fails="memory of the OS")
    for area in ("$1F00,512", "$2000", "$8000"):
        build(root, work + area, "prog.bas", fails="overlaps the program")
    build(root, work + "$BC00", "-memtop:$8FFF", "prog.bas", fails="above the free memory")
    build(root, work + "$A000", "-t:atari-cart", "prog.bas", fails="above the free memory")
    for args in (("$0500",), ("$0600",), ("$1F00",), ("$2800", "-S:$3000"),
                 ("$9000", "-memtop:$8FFF")):
        build(root, work + args[0], *args[1:], "prog.bas")


def test_modules(root):
    """Types, arrays, floating point and imports of modules"""
    (root / "Base.bas").write_text(
        "MODULE Base\nPUBLIC DIM Total AS WORD\nPUBLIC DIM Rate AS LONG\nENDMODULE\n")
    (root / "part.bas").write_text(
        "PUBLIC FUNC Half%(V%)\n  RETURN V% / 2\nENDFUNC\n")
    (root / "Tool.bas").write_text(
        "' A comment\nMODULE Tool ' the name\nIMPORT Base AS B\nDIM List(5), Mask(9) BYTE\n"
        "PUBLIC FUNC Put(N, V) ' store\n  List(N) = V : Mask(N) = V + 1\n"
        "  B.Total = B.Total + V\n  B.Rate = 100000L\nENDFUNC\n"
        "PUBLIC FUNC Get(N)\n  IF N < 0 THEN RETURN -1\n  RETURN List(N) + Mask(N)\nENDFUNC\n"
        "PUBLIC FUNC Hex$(N) : RETURN \"$\" + STR$(N) : ENDFUNC\n"
        "PUBLIC FUNC One() : RETURN 1 : ENDFUNC\n"
        "INCLUDE \"part.bas\"\nENDMODULE\n")
    main = ("IMPORT Tool AS T\nIMPORT Base AS B\nT.Put(5, 300)\nT.Put(2, 7)\n"
            "PRINT T.Get(5); \" \"; T.Get(2); \" \"; T.Get(-1)\n"
            "PRINT B.Total\nPRINT B.Rate\nPRINT T.Hex$(12); T.One()\n")
    (root / "ints.bas").write_text(main + "CLR\nPRINT T.Get(5)\n")
    (root / "main.bas").write_text(main + "X% = T.Half%(5)\nPRINT X%\n")
    (root / "call.bas").write_text(
        "IMPORT Tool AS T\nPRINT \"A\"\nT.Half%(5)\nPRINT \"B\"\n")
    # The default target is "atari"
    build(root, "-module", "Base.bas")
    build(root, "-module", "-t:atari", "Tool.bas")
    for mode in ("-no-native", "-native:all"):
        build(root, "-g", "-t:atari", mode, "ints.bas")
        assert output(root, "ints.xex") == ["345 15 -1", "307", "100000", "$121", "0"]
        build(root, "-g", mode, "main.bas")
        assert output(root, "main.xex") == ["345 15 -1", "307", "100000", "$121", "2.5"]
    # Only the module uses floating point
    build(root, "-g", "call.bas")
    assert output(root, "call.xex") == ["A", "B"]
    with (root / "part.bas").open("a") as f:
        f.write("' changed\n")
    build(root, "main.bas", fails="part.bas' of module 'Tool' changed")


def test_module_errors(root):
    """Errors have the file and the line of the source"""
    def module(text, **args):
        (root / "Bad.bas").write_text("MODULE Bad\n" + text + "ENDMODULE\n")
        build(root, "-module", "Bad.bas", **args)
    module("DIM N\nDIM A(N)\n", fails="needs a constant size")
    module("PUBLIC FUNC F()\n  X = = 1\nENDFUNC\n", fails="Bad.bas:3:")
    module("DIM N : PRINT N\n", fails="Bad.bas:2: modules cannot contain")
    module("DIM N : PUBLIC DIM M\n", fails="PUBLIC must be at the start")


def test_options(root):
    (root / "prog.bas").write_text("PRINT 1\nX = 2 : Y = X\n")
    for wrong in ("-optimise:speed", "-optimize", "-output:x", "-o=x"):
        build(root, wrong, "prog.bas", fails="invalid option")
    # Only the dots of the file name start an extension
    (root / "v1.0").mkdir()
    build(root, "-g", "-o", "v1.0/game", "prog.bas")
    assert "game.lbl" in names(root / "v1.0"), names(root / "v1.0")
    assert not (root / "v1.lbl").exists() and not (root / "v1.asm").exists()
    # Leading zeros are not octal
    build(root, "-S:010240", "-g", "prog.bas")
    assert "al 002800 .__STARTADDRESS__" in (root / "prog.lbl").read_text()
    build(root, "-S:zero", "prog.bas", fails="invalid start address")
    # Arguments of the assembler with spaces, quotes and backslashes
    (root / "a b").mkdir()
    (root / "a b" / "val.inc").write_text("VAL = 7\n")
    (root / "use.asm").write_text(
        " .include \"val.inc\"\n .export GETVAL\n .code\nGETVAL: ldx #0\n lda #VAL\n rts\n")
    (root / "use.bas").write_text("PRINT USR(@GETVAL)\n")
    build(root, "-g", "-o", "use2.xex", "-X:-I", "-X:a b" + os.sep, "use.bas", "use.asm")
    assert output(root, "use2.xex") == ["7"]
    # Pairs of instructions, also after an operand
    stats = build(root, "-no-native", "-n", "-prof", "prog.bas")
    assert "\tTOK_BYTE\tTOK_VAR_STORE\n" in stats or "\tTOK_NUM\tTOK_" in stats, stats
    assert "\tTOK_VAR_LOAD\tTOK_" in stats, stats


def test_module_options(root):
    (root / "Tool.bas").write_text(
        "MODULE Tool\nPUBLIC FUNC One()\n  RETURN 1\nENDFUNC\nENDMODULE\n")
    build(root, "-module", "-memory-report", "Tool.bas", fails="needs a linked program")
    build(root, "-module", "-g", "Tool.bas")
    assert names(root) == ["Tool.bas", "Tool.exi", "Tool.lst", "Tool.o"], names(root)


def test_target_files(root):
    """A target file without a last end of line, and "\\x" in a syntax file"""
    (root / "extra.syn").write_text(
        "STATEMENT:\n    \"\\x4Aump\\x5a\" emit { TOK_BYTE_PUT, 42 }\n")
    (root / "extra.tgt").write_text(
        "include atari\nsyntax extra.syn\nrun-workspace 01536\nmemtop $8FFF")
    paths = [f"-target-path:{root};{ENV['EXBASIC_HOME']}",
             f"-syntax-path:{root};{ENV['EXBASIC_HOME']}/syntax"]
    (root / "prog.bas").write_text("JUMPZ\nPRINT DPEEK(741)\n")
    build(root, *paths, "-t:extra", "-g", "prog.bas")
    assert output(root, "prog.xex") == ["*-28672"], output(root, "prog.xex")


def test_listings(root):
    """The listings give the same program"""
    tests = pathlib.Path(__file__).parent / "tests"
    for name in ("abbrev", "data-rom", "exb-func", "exb-names", "exb-shortcirc", "fix-text-values",
                 "for-uword", "fp-fun", "frame-buffers", "native-declare", "print-question",
                 "stmt-nopen", "text-string", "typed-float", "typed-funcs", "typed-input",
                 "typed-values", "wide-function", "wide-integers"):
        shutil.copy(tests / f"{name}.bas", root)
        extra = [str(tests / f"{name}.asm")] if (tests / f"{name}.asm").exists() else []
        for option in (["-l:lst"], ["-l:lst", "-ls:100"]):
            build(root, "-n", *option, "-o", "source.xex", f"{name}.bas", *extra)
            (root / "list.bas").write_bytes((root / f"{name}.lst").read_bytes())
            build(root, "-n", "-o", "list.xex", "list.bas", *extra)
            assert (root / "source.xex").read_bytes() == (root / "list.xex").read_bytes(), name


def test_big_cartridge(root):
    """16 KB cartridges, without a 0 at $9FFC"""
    (root / "prog.bas").write_text("PRINT 1\n")
    warning = "can't start on them"
    for ones, zeros, pages in ((10, 10, 0), (7000, 3000, 4), (10, 9000, 0), (10000, 3500, 0)):
        (root / "data.asm").write_text('\t.segment "RUNTIME"\n'
                                       f'\t.res {ones}, 1\n\t.res {zeros}, 0\n')
        for mode in ((), ("-native:hot",)):
            out = build(root, "-t:atari-cart16", *mode, "prog.bas", "data.asm")
            image = (root / "prog.rom").read_bytes()
            assert len(image) == 0x4000, len(image)
            assert (image[0x1FFC] == 0) == (warning in out) == (zeros == 9000), (ones, zeros, out)
            assert 0x8000 <= image[0x3FFA] + 256 * image[0x3FFB] < 0xBFFA
            empty = len(image) - len(image.lstrip(b"\xFF"))
            assert abs(empty // 256 - pages) <= bool(pages), (ones, zeros, empty)
    build(root, "-t:atari-cart", "-native:hot", "prog.bas", "data.asm", fails="'ROM'")


def test_module_parts(root):
    """Only the functions used are linked, and the names that are not declared
    in the module are not the ones of the program"""
    big = "".join(f'  PRINT "UNUSED {i} LINE OF TEXT"\n' for i in range(40))
    (root / "Low.bas").write_text(
        "MODULE Low\nDIM Total AS WORD\n"
        "PUBLIC FUNC Add(N AS WORD) AS WORD\n  Total = Total + N\n  RETURN Total\nENDFUNC\n"
        "PUBLIC FUNC Big()\n" + big + "ENDFUNC\nENDMODULE\n")
    (root / "High.bas").write_text(
        "MODULE High\nIMPORT Low\n"
        "FUNC Helper(B AS WORD) AS WORD\n  DATA T() BYTE = 1, 2, 3\n"
        "  FOR I = 0 TO 2 : B = B + T(I) : NEXT\n  RETURN Low.Add(B)\nENDFUNC\n"
        "PUBLIC FUNC Sum(N AS WORD) AS WORD\n  S$ = \"eb_var_I\" : PRINT S$\n"
        "  RETURN Helper(N)\nENDFUNC\n"
        "PUBLIC FUNC Other()\n" + big + "ENDFUNC\nENDMODULE\n")
    (root / "main.bas").write_text(
        'IMPORT High\nI = 7\nT = 8\nS$ = "MAIN"\nPRINT High.Sum(4)\nPRINT High.Sum(5)\n'
        "PRINT I; T; S$\n")
    build(root, "-module", "Low.bas")
    build(root, "-module", "High.bas")
    assert names(root) == sorted(f"{n}.{e}" for n in ("High", "Low") for e in
                                 ("bas", "exi", "o")) + ["main.bas"], names(root)
    for mode in ((), ("-no-native",), ("-n",)):
        build(root, "-g", *mode, "main.bas")
        assert b"UNUSED" not in (root / "main.xex").read_bytes()
        assert output(root, "main.xex") == ["eb_var_I", "10", "eb_var_I", "21", "78MAIN"], mode
    text = (root / "High.exi").read_text()
    (root / "High.exi").write_text(text.replace('"compiler_abi": 2', '"compiler_abi": 1'))
    build(root, "main.bas", fails="compile the module again")
    # The assembly kept is the complete module
    build(root, "-module", "-keep", "Low.bas")
    assert "UNUSED 39" in (root / "Low.asm").read_text("latin1")


def test_zero_page_variables(root):
    """The most used variables are in page zero, below $CB, unless the program
    has machine code, CLR or COMMON, and give the same results"""
    names = [f"V{i}" for i in range(20)]
    body = ("FOR I = 1 TO 200\n" + "".join(f"  {n} = {n} + I + {k}\n" for k, n in enumerate(names))
            + "NEXT\nTotal = 0\n" + "".join(f"Total = Total + {n}\n" for n in names)
            + "PRINT Total\nDIM L AS LONG\nL = Total\nPRINT L\n")

    def in_page_zero(program, *mode):
        (root / "prog.bas").write_text(program)
        build(root, "-g", *mode, "prog.bas")
        symbols = {}
        for line in (root / "prog.lbl").read_text().splitlines():
            _, address, name = line.split()
            symbols[name[1:]] = int(address, 16)
        assert symbols["__ZP_LAST__"] <= 0xCB, symbols["__ZP_LAST__"]
        return sum(name.startswith("eb_var_") and address < 256
                   for name, address in symbols.items()), output(root, "prog.xex")

    count, expected = in_page_zero(body, "-no-native")
    assert count == 0
    for mode in ((), ("-native:hot",), ("-native:all",), ("-optimize:size",)):
        count, text = in_page_zero(body, *mode)
        assert text == expected, (mode, text, expected)
        assert count >= 4 or mode == ("-optimize:size",), (mode, count)
    for extra in ("CLR\n", "DATA M() BYTE = $60, 0\nX = USR(ADR(M))\n", "COMMON V1\n"):
        count, text = in_page_zero(extra + body, "-native:all")
        assert count == 0 and text == expected, (extra, count, text)


def test_unused_strings(root):
    """No hidden strings for a "+" that is not of strings"""
    (root / "prog.bas").write_text('A$ = "AB"\nPRINT LEN(A$) + 1\n')
    build(root, "-c", "-n", "prog.bas")
    code = (root / "prog.asm").read_text("latin1")
    assert "eb_str_A" in code and "0T" not in code, code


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
