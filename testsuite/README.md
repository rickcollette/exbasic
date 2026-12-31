exBASIC test suite
==================

The test suite compiles small programs with the `exbasic` compiler and runs
them in the mini65 6502 simulator, comparing the output with the expected one.
Type `make test` from the parent directory to run all the tests.  To run a
single test:

    build/bin/exbtest testsuite/tests/<name>.chk

`make altirra-test` complements the fast simulator suite by compiling and
launching every runnable test, application sample, focused feature sample,
and complete `basic`/`Output` example from `doc/manual` in Altirra. Short,
deterministic console examples are compared with the documented screen
output. Interactive, hardware-dependent, file-dependent, input-driven, and
non-returning programs must reach a source breakpoint and are reported as
smoke tests. The JSON report in `build/altirra-test/report.json` states the
mode for every case; nothing is silently counted as an output-checked pass.

The Windows default is `D:\ALTIRRA\Altirra64.exe`; set `ALTIRRA_EXE` to use
another executable. Each Windows instance runs hidden on a private desktop, so
the emulator and debugger cannot take foreground focus. On other hosts the
harness uses Wine and Xvfb. Individual groups and cases can be selected while
developing:

    python testsuite/altirra-tests.py tests docs --filter wide-integers

`make eostest` runs the programs in `eos/` on a real DOS instead: EOS, the
SpartaDOS X compatible DOS vendored in `third_party/exoperatingsystem/`.
The target builds its `EOS.car` with MADS and runs it in the Altirra emulator
under wine and Xvfb.  When running `testsuite/eos/run.py` directly, `EOS_CAR`
can select another cartridge image.  The tests cover file
I/O, `NOTE`/`POINT`, `XIO`, directories, `RUN`/`COMMON`, the load-time
memory check and graphics; the expected output (in `eos/run.py`) is the
output of the same programs on SpartaDOS X 4.50.  `testsuite/eos/run.py
<test>` runs some of them.


File format
-----------

Each test is a pair of files: `tests/<name>.chk` (the test definition) and
`tests/<name>.bas` (the source program).  A test may also have a companion
`tests/<name>.asm`; `exbtest` appends it to the generated assembly before
calling `ca65`.  This lets a test define a `USR` routine or page-aligned
bytecode using the runtime `TOK_*` symbols.  See `interp-page-cross` for an
example.  Files included with `INCLUDE` go in `tests/include/`, and programs
loaded with `RUN` go in `tests/run/`.

The `.chk` file is a sequence of `Key: value` lines, followed by multi-line
sections terminated by a line containing only `.`.  Lines starting with `#` in
the header are comments.  Recognised keys:

| Key             | Value                                                          |
|:----------------|:---------------------------------------------------------------|
| `Name:`         | Human-readable test name (shown in pass/fail output).          |
| `Test:`         | comma/space/hyphen separated list of test modifiers (below).   |
| `Max-cycles:`   | Cycle limit for the simulator (default 20 000 000).            |
| `Error:`        | Expected compiler error message (for `error` tests), a substring of the compiler output. |
| `Error-pos:`    | Expected error location as `line:column`.                      |
| `Exit:`         | `error` if the program ends with a runtime error. Such a program keeps values in the integer stack; the others must leave it empty. |
| `Input:`        | Keystrokes fed to the running program (section, terminated by `.`). |
| `Output:`       | Expected captured output stream (rest of file, exact match).   |
| `Exists:`       | Filename that must exist after the run.                        |
| `Check <file>:` | Section with expected content of a file written during the run.|
| `Options:`      | Extra compiler options, for example `-native:all`.             |
| `Objects:`      | Extra target object files passed to the linker, used by separately compiled module tests. The full build does not use it: the compiler links imported modules itself. |
| `Program:`      | Extra BASIC source (relative to `tests/`) compiled to the `D:` disk before the run, as `<NAME>.XEX`, so the test can load it with `RUN`. May be repeated. |

### Test modifiers (`Test:`)

| Modifier  | Meaning                                                       |
|:----------|:--------------------------------------------------------------|
| `run`     | Compile and run under mini65.                                 |
| `compile` | Compile only, do not run.                                     |
| `error`   | Expect a compile error; `Error:` gives the message.           |

Each test is compiled and run four times: as an executable (XEX), as a
cartridge image (ROM), as an executable with all the code possible compiled to
machine code (`-native:all`), unless the test gives its own `Options:`, and
with one call to the compiler, that builds, ranks and links the optimizer
candidates as users do.  Only this last build applies the linker options
(`-memtop:`, `-reserve-top:`, `-run-workspace:`).  Tests with a companion
`.asm` file skip it.

Compile-error tests must be rejected by the compiler itself: an error from
`ca65` or `ld65` is a failed test.

`exbtest -x "<options>"` adds compiler options to all the tests, and
`-o <folder>` selects a relative folder for the generated files, so several
runs can work at the same time:

    mkdir -p build/gate/bytecode
    build/bin/exbtest -o build/gate/bytecode -x -no-native testsuite/tests/*.chk


Input notation
--------------

The `Input:` section supports readable notation for control and special
characters.  All other bytes pass through literally (newlines in the file are
converted to ATASCII EOL `$9B`).

| Notation     | Maps to                                               |
|:-------------|:------------------------------------------------------|
| `^A` .. `^Z` | Ctrl-A (`$01`) .. Ctrl-Z (`$1A`). Case-insensitive.   |
| `<ESC>`      | Escape (`$1B`).                                       |
| `<UP>`       | Cursor up (`$1C`).                                    |
| `<DOWN>`     | Cursor down (`$1D`).                                  |
| `<LEFT>`     | Cursor left (`$1E`).                                  |
| `<RIGHT>`    | Cursor right (`$1F`).                                 |
| `<RETURN>`   | Return / ATASCII EOL (`$9B`).                         |
| `<CLS>`      | Clear screen (`$7D`).                                 |
| `<BACKSP>`   | Backspace (`$7E`).                                    |
| `<TAB>`      | Tab (`$7F`).                                          |
| `<DELLN>`    | Delete line (`$9C`).                                  |
| `<INSLN>`    | Insert line (`$9D`).                                  |
| `<DELTAB>`   | Clear tab stop (`$9E`).                               |
| `<SETTAB>`   | Set tab stop (`$9F`).                                 |
| `<BELL>`     | Bell (`$FD`).                                         |
| `<DEL>`      | Delete character at cursor (`$FE`).                   |
| `<INS>`      | Insert character at cursor (`$FF`).                   |
| `\xHH`       | Explicit hex byte (e.g. `\x9B` for ATASCII EOL).      |
| UTF-8 chars  | Multi-byte UTF-8 sequences from the ATASCII character set (e.g. `⇱` for CLS, `▄` for block graphic, `𝗔` for inverse A). |


Debugging
---------

Set `EXBTEST_DEBUG=1` before running `make test` or `build/bin/exbtest` to log
the CIO and device activity of the simulated programs.


Random programs
---------------

`testsuite/fuzz-tests.py` generates programs with integer, `LONG`, `UWORD`,
mixed and string expressions, loops, and private strings in a `FUNC`.  It compiles each
one in several modes and compares the output with a model of the program in
Python, or with the unoptimized bytecode.  `make test` runs a few programs with
fixed seeds; use more after changing the optimizer, the parser or the runtime:

    python testsuite/fuzz-tests.py --first 1000 --count 200 \
        build/compiler build/bin/exbprof

A failure shows the seed, the compiler mode and the program.


Command line
------------

`testsuite/cli-tests.py` runs the compiler in temporary folders and checks the
files it writes, its error messages and its reports.  It is part of
`make test`.


Peephole optimizer coverage
---------------------------

The compiler can report every peephole rule and every successful match when
`EXBASIC_PEEPHOLE_DEBUG` is set.  The coverage check compiles all test sources
for both targets, then fails if any rule was not reached:

    make peephole-coverage

The report lists matched and rewritten rule counts.  It treats a rule as
covered when its pattern plus guard matched, not only when it produced a
rewrite, because some rules deliberately only update optimizer state.  The
full compiler output is kept in `build/peephole-coverage/debug.log`.

When adding or changing an optimizer rule, add a test that exercises it.

The machine code generated for loops can be inspected with
`EXBASIC_NATIVE_STATS=1`: the compiler then lists, for each instruction (or
combination of instructions), how many times it was compiled to machine code
and the bytes it used.  The `exb-native` test checks that the machine code
gives the same results as the bytecode.  `EXBASIC_HOT_DEBUG=1` shows the estimated
iterations of each loop and calls of each `FUNC`, used to select the code;
`EXBASIC_HOT_RATIO` and `EXBASIC_HOT_MIN` change the selection limits (64
and 64) for experiments.


Profiling
---------

`build/bin/exbprof` runs a compiled program in the same simulator and shows
where the CPU time goes: the cycles spent in each runtime routine, and the
most executed bytecode instructions and instruction pairs.  The pairs are
the best candidates for new combined instructions in the optimizer.

    make profile

builds the profiler and profiles the samples listed in `PROFILE_SAMPLES`
(`sieve`, `pi` and `ahlbench` by default).  To profile any program, compile
it with `-g` to get the label file, then run the profiler:

    build/compiler/exbasic -g prog.bas
    build/bin/exbprof [-q] [-c max_cycles] [-d path] prog.xex prog.lbl

`-q` hides the program output, `-a` uses the original Atari math package
(slower than the default replacement, as on a real Atari), `-d` sets the
folder used as the `D:` disk
(for programs that load files or `RUN` other programs), and `-c` stops
programs that never end (like
games) after the given number of cycles.  Programs that wait for input never
end, as the profiler does not provide any input.


Architecture
------------

- `testsuite/src/exbtest.c` — the test harness (compilation, execution,
  output comparison).
- `testsuite/src/exbprof.c` — the profiler.
- `testsuite/mini65/` — the mini65 6502 simulator with Atari BIOS
  emulation.
- `testsuite/tests/*.chk` — test definitions.
- `testsuite/tests/*.bas` — source programs.
- `testsuite/tests/include/` — files used by the `INCLUDE` tests.
