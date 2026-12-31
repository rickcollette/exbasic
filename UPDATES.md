# exBASIC code review: required updates

Reviewed at commit `43591f8` (version 1.2.5). This is a list of proposed changes; no source file was modified.

**Target constraints used for ranking:** 6502 at 1.79 MHz, about 29,800 cycles per NTSC frame before ANTIC DMA, 64 KB address space with roughly 39 KB free at `$2000`-`$BC1F`, 8 KB cartridges.

<!-- progress -->
## Progress

Work on branch `updates-implementation`. 134 DONE, 1 REJECTED.

| ID | State | Commit | Evidence |
|---|---|---|---|
| BUG-01 | DONE | 4baa153 | fix-loop-const.bas; fuzz-tests.py flow programs fail on the old compiler and pass now |
| BUG-02 | DONE | 4baa153 | Fixpoint inference, not the stopgap. fix-frame-strings.bas; frame-tests.py keeps the inferred capacities |
| BUG-03 | DONE | a8c301c | cli-tests.py: test_user_files_are_kept, test_name_clash. Also removes the .link.log files left on Windows |
| BUG-04 | DONE | 25f8030 | fix-text-values.bas, err-text-self.bas. TOSTRING uses a hidden string except in a plain assignment |
| BUG-05 | DONE | 4baa153 | fix-less-equal-max.bas |
| BUG-06 | DONE | 4baa153 | fix-saddr-bool.bas |
| BUG-07 | DONE | 4baa153 | fix-print-channel.bas; samples keep their size |
| BUG-08 | DONE | bd91315 | mem-clr-buffers.bas |
| BUG-09 | DONE | bd91315 | mem-run-common.bas; RUN checks the buffer against array_ptr |
| BUG-10 | DONE | 25f8030 | fix-func-results.bas. A second slot is only used while the first result can still be read |
| BUG-11 | DONE | 25f8030 | fix-func-results.bas. A second slot is only used while the first result can still be read |
| BUG-12 | DONE | 25f8030 | fix-text-values.bas, err-text-self.bas. TOSTRING uses a hidden string except in a plain assignment |
| BUG-13 | DONE | 25f8030 | fix-number-values.bas |
| BUG-14 | DONE | 31dd26f | cli-tests.py memory report: equal to FRE() + 1 in 4 modes |
| BUG-15 | DONE | 31dd26f | cli-tests.py startup need: 4 programs with a DIM that is skipped |
| BUG-16 | DONE | 3e5e676 | cli-tests.py (modules, module errors, options, target files); module-tests and frame-tests pass; .chk suite in all modes |
| BUG-17 | DONE | 3e5e676 | cli-tests.py (modules, module errors, options, target files); module-tests and frame-tests pass; .chk suite in all modes |
| BUG-18 | DONE | 3e5e676 | cli-tests.py (modules, module errors, options, target files); module-tests and frame-tests pass; .chk suite in all modes |
| BUG-19 | DONE | 3e5e676 | cli-tests.py (modules, module errors, options, target files); module-tests and frame-tests pass; .chk suite in all modes |
| BUG-20 | DONE | 3e5e676 | cli-tests.py (modules, module errors, options, target files); module-tests and frame-tests pass; .chk suite in all modes |
| BUG-21 | DONE | 3e5e676 | cli-tests.py (modules, module errors, options, target files); module-tests and frame-tests pass; .chk suite in all modes |
| BUG-22 | DONE | 31dd26f | cli-tests.py memory report compares with the label file of the program written |
| BUG-23 | DONE | a8c301c | In the BUG-03 commit a8c301c; cli-tests.py checks the files left |
| BUG-24 | DONE | 31dd26f | cli-tests.py address options |
| BUG-25 | DONE | a8c301c | In the BUG-03 commit a8c301c; cli-tests.py: test_link_error |
| BUG-26 | DONE | bd91315 | cli-tests.py memory limits; Altirra shows MEMTOP $BC1F at the end |
| BUG-27 | DONE | bd91315 | cli-tests.py memory limits |
| BUG-28 | DONE | bd91315 | cli-tests.py memory limits |
| BUG-29 | DONE | 25f8030 | err-const-result.bas |
| BUG-30 | DONE | 25f8030 | fix-number-values.bas |
| BUG-31 | DONE | 0d1505f | typed-values.bas (U > -1); rule documented in ch. 5; fuzz-tests.py kinds mixed and localmixed against a model in Python |
| BUG-32 | DONE | dbc2126 | test fix-nopen-full |
| BUG-33 | DONE | 25f8030 | err-div-const.bas |
| BUG-34 | DONE | 25f8030 | err-common-blob.bas |
| BUG-35 | DONE | 25f8030 | err-two-dots.bas |
| BUG-36 | DONE | dbc2126 | cli-tests listings; all 183 programs give the same code from -l and -ls |
| BUG-37 | DONE | dbc2126 | cli-tests unused strings |
| BUG-38 | DONE | 3e5e676 | cli-tests.py (modules, module errors, options, target files); module-tests and frame-tests pass; .chk suite in all modes |
| BUG-39 | DONE | bd91315 | cli-tests.py module variables, fails before |
| BUG-40 | DONE | 3e5e676 | cli-tests.py (modules, module errors, options, target files); module-tests and frame-tests pass; .chk suite in all modes |
| BUG-41 | DONE | 3e5e676 | cli-tests.py (modules, module errors, options, target files); module-tests and frame-tests pass; .chk suite in all modes |
| BUG-42 | DONE | 3e5e676 | cli-tests.py (modules, module errors, options, target files); module-tests and frame-tests pass; .chk suite in all modes |
| BUG-43 | DONE | 31dd26f | cli-tests.py address options |
| BUG-44 | DONE | 3e5e676 | cli-tests.py (modules, module errors, options, target files); module-tests and frame-tests pass; .chk suite in all modes |
| BUG-45 | DONE | 3e5e676 | cli-tests.py (modules, module errors, options, target files); module-tests and frame-tests pass; .chk suite in all modes |
| BUG-46 | DONE | 3e5e676 | cli-tests.py (modules, module errors, options, target files); module-tests and frame-tests pass; .chk suite in all modes |
| BUG-47 | DONE | 3e5e676 | cli-tests.py (modules, module errors, options, target files); module-tests and frame-tests pass; .chk suite in all modes |
| BUG-48 | DONE | 3e5e676 | cli-tests.py (modules, module errors, options, target files); module-tests and frame-tests pass; .chk suite in all modes |
| BUG-49 | DONE | 3e5e676 | cli-tests.py (modules, module errors, options, target files); module-tests and frame-tests pass; .chk suite in all modes |
| BUG-50 | DONE | dbc2126 | Altirra: repeated bit in 319 of 400 values before, 188 now |
| BUG-51 | DONE | dbc2126 | FP_CMP compares the bytes, no subtraction. The ROM of Altirra gave the right result before, so the failure was not reproduced; test fix-fp-compare |
| BUG-52 | DONE | bd91315 | mem-frame-screen.bas and mem-clr-buffers.bas fail before; checked in Altirra |
| BUG-53 | DONE | bd91315 | mem-frame-screen.bas and mem-clr-buffers.bas fail before; checked in Altirra |
| BUG-54 | DONE | 9bfde47 | io-bad-channel, err-channel: constants over 7 are a compile error, others give the status 134 |
| BUG-55 | DONE | bd91315 | SP saved first; loader and allocator use the same limit; memerror |
| BUG-56 | DONE | bd91315 | mem-run-common.bas, fails before |
| BUG-57 | DONE | bd91315 | mem-run-common.bas, fails before |
| BUG-58 | DONE | bd91315 | mem-usr-stack.bas, fails before |
| BUG-59 | DONE | bd91315 | DATA copied only if EXB_FREE is below MEMTOP, APPMHI from EXB_FREE. Run in Altirra as an 800 with 16K: a small cartridge works, one with BLOB(8000) stops with ERROR- 2 |
| BUG-60 | DONE | bd91315 | EXE_END writes $40 to NMIEN, used by BREAK and errors. In Altirra, a DLI counter after ERROR- 11: 7 to 17 in 10 frames before, stays in 6 now |
| BUG-61 | DONE | 25f8030 | fix-text-values.bas, err-text-self.bas. TOSTRING uses a hidden string except in a plain assignment |
| BUG-62 | DONE | 4baa153 | Constants are wrapped to 16 bits when loaded; fix-loop-const.bas has negative constants |
| BUG-63 | DONE | dbc2126 | test fix-byref-empty |
| BUG-64 | DONE | 25f8030 | fix-number-values.bas |
| BUG-65 | DONE | dbc2126 | test fix-for-address |
| BUG-66 | DONE | 31dd26f | cli-tests.py recursion estimate |
| INC-01 | DONE | 38d59f1 | frames, locals and results compile to machine code |
| INC-02 | DONE | 0d1505f | typed-values, typed-input, typed-funcs, for-uword, err-long-word, err-word-uword, err-for-long; 120 random mixed programs in 6 modes. FOR with a LONG counter stays an error with a clear message |
| INC-03 | DONE | 0d1505f | text-string.bas: comparisons in both orders, INPUT, INSTR over 255, mixed PRINT |
| INC-04 | DONE | 0d1505f | typed-float.bas: DIM, parameters, LOCAL and results AS FLOAT without % |
| INC-05 | DONE | 25f8030 | fix-func-results.bas. A second slot is only used while the first result can still be read |
| INC-06 | DONE | 4baa153 | frame-tests.py checks WORD, float, UWORD and LONG arrays |
| INC-07 | DONE | bd91315 | HEAP removed, HEAPA not aligned; samples use up to 228 bytes less |
| INC-08 | DONE | 3e5e676 | cli-tests.py (modules, module errors, options, target files); module-tests and frame-tests pass; .chk suite in all modes |
| INC-09 | DONE | ade0596 | long.asm replaced by 15 objects; less_ab gone |
| INC-10 | DONE | ade0596 | land.asm, lor.asm and their native branches removed; coverage 120/120 |
| INC-11 | DONE | ade0596 | EXE_DUP and the disabled block of MUL6 removed |
| INC-12 | DONE | ade0596 | src/stack.inc defines the stacks, with asserts of their limits |
| INC-13 | DONE | 9bfde47 | err-integer-size: the message suggests 100000L and 100000.0 |
| INC-14 | DONE | 9bfde47 | target atari-cart16 (16 KB), cli-tests test_big_cartridge; image runs in Altirra as 800 and 800XL. Pages are added if $9FFC would be 0. Banked cartridges are out of scope |
| INC-15 | DONE | bd91315 | xframe.asm removed |
| INC-16 | DONE | bd91315 | no_common removed from the ROM, H_BUF is $FFFF. By inspection |
| INC-17 | DONE | ade0596 | exbtest reads sptr and STACK_ENTRIES from the labels; Exit: error key |
| INC-18 | DONE | 31dd26f | cli-tests.py recursion estimate |
| DOC-01 | DONE | 9bfde47 | chapter 16 has the final map: stack $480-$4FF, $500-$57D FP stack or LONG, zero page up to __ZP_LAST__ |
| DOC-02 | DONE | 38d59f1 | table of chapter 20 measured again: 411 and 1163 |
| DOC-03 | DONE | 9bfde47 | USAGE.md describes -optimize, -memory-report, -memtop, -reserve-top and -run-workspace |
| DOC-04 | DONE | bd91315 | comment of ldchk.asm |
| TEST-01 | DONE | 9bfde47 | all the bugs of the list have a test, see their rows |
| TEST-02 | DONE | e32da48 0637697 | make test passes from make clean and make distclean, also with 8 jobs. The module tests could start before the linker was built |
| TEST-03 | DONE | e32da48 | exbtest builds every program with the full driver too, and compile errors must come from the compiler |
| TEST-04 | DONE | e32da48 | exbtest builds every program with the full driver too, and compile errors must come from the compiler |
| TEST-05 | DONE | bd91315 | MEMTOP and error 147 per mode, lines, fill, directory; emu-*.bas, pixels compared with Altirra |
| TEST-06 | DONE | 4baa153 | testsuite/fuzz-tests.py, in make test: int, long, string, flow and frame programs in 5 modes |
| MEM-01 | DONE | ade0596 | string program 2092 to 1291 bytes; hello 734 to 659 |
| MEM-02 | DONE | bd91315 | HEAP removed, HEAPA not aligned; samples use up to 228 bytes less |
| MEM-03 | DONE | ade0596 | small LONG program 2507 to 1346 bytes |
| MEM-04 | DONE | ade0596 | nine objects and tokens instead of STRF |
| MEM-05 | DONE | d4664e5 | pi 3783 to 2848, joyas 3842 to 3285, nc 2852 to 2628 with -optimize:size; not in the default as it is slower |
| MEM-06 | DONE | bd91315 | blob-io sample 6121 to 2033 bytes |
| MEM-07 | DONE | d4664e5 | nat_exit in cold code: 3 bytes instead of 11 |
| MEM-08 | DONE | d4664e5 | nat_call from 4 cold calls: 6 bytes instead of 17 |
| MEM-09 | DONE | d4664e5 | forward branches of 2 bytes when the estimated distance fits |
| MEM-10 | DONE | 38d59f1 | FRAME_STRING: 4 bytes per string, was 24 |
| MEM-11 | DONE | ade0596 | in longload.asm |
| MEM-12 | DONE | ade0596 | high words at $0500-$057D without floating point, not in the cassette buffer (C: uses it) |
| MEM-13 | DONE | ade0596 | work variables in page zero or BSS |
| MEM-14 | DONE | bd91315 | io_reset shared |
| MEM-15 | REJECTED | 511ab62 | measured: 95 bytes run only once (start 42, set_memtop 40 and needed again by GRAPHICS, start_memory 13), less 4 for a file segment: 0.25% of the 37,000 bytes free. The file does not get smaller, and a program could not be started again from DOS without loading it, that works now |
| MEM-16 | DONE | 511ab62 | cli-tests test_module_parts: the .o is a library with a part for each function, only the used ones are linked; module names not declared are private |
| MEM-17 | DONE | bd91315 | no frame for empty FUNCs |
| CPU-01 | DONE | 38d59f1 | Z=F(X) 1291 to 411 cycles in machine code; frame_ptr in page zero |
| CPU-02 | DONE | 38d59f1 | Z=F(X) 1921 to 1163 cycles as bytecode; FRAME_LOAD, STORE, POP and DPOKE |
| CPU-03 | DONE | 38d59f1 | 200 appends in a FUNC: 904000 to 127446 cycles |
| CPU-04 | DONE | ade0596 | TEXT benchmark 1575335 to 703369 cycles |
| CPU-05 | DONE | ade0596 | PRINT of 1234567L about 26000 to 3650 cycles (BCD) |
| CPU-06 | DONE | ade0596 | 1234567L*7L 2385 to 540 cycles; divide 4180 to 1240 |
| CPU-07 | DONE | ade0596 | RIGHT$ of 60 characters, with assignment: 4960 to 3550 cycles |
| CPU-08 | DONE | ade0596 | with CPU-09 and 10: loop with byte comparisons 684862 to 621808 cycles without native code |
| CPU-09 | DONE | ade0596 | see CPU-08 |
| CPU-10 | DONE | ade0596 | see CPU-08 |
| CPU-11 | DONE | d4664e5 | Z=PEEK(1536) 66 to 53 cycles, DPOKE 75 to 55, with the loop |
| CPU-12 | DONE | d4664e5 | PEEK(a)+256*PEEK(a+1): 287 to 87 cycles, 1377 to 1189 bytes |
| CPU-13 | DONE | d4664e5 | X MOD 16: 454 to 83 cycles, 1506 to 1202 bytes; new MOD_POW2 |
| CPU-14 | DONE | d4664e5 | X/256: 215 to 97 cycles; X/2 110 to 90 with 2 bytes less per use, a subroutine instead of inline |
| CPU-15 | DONE | d4664e5 | X*10: 233 to 108 cycles; X*40 to 122 |
| CPU-16 | DONE | d4664e5 | IF X>2 AND Y<7: 103 to 82 cycles, also in bytecode |
| CPU-17 | DONE | d4664e5 | IF X=-1: 86 to 57 cycles |
| CPU-18 | DONE | d4664e5 | Z=Z+5: 69 to 54 cycles, 14 bytes |
| CPU-19 | DONE | d4664e5 | IF X<0: 61 to 54 cycles |
| CPU-20 | DONE | d4664e5 | test program of nested loops 1666325 to 587780 cycles with the group; no pushes, 13 bytes per NEXT |
| CPU-21 | DONE | ade0596 | 10 bytes, highest use $C1; $CB-$D1 still free |
| CPU-22 | DONE | 67e555d | sieve 27.1M to 24.7M cycles and 1486 to 1435 bytes, pi 3783 to 3649 bytes, nested loops 575k to 538k cycles; cli-tests test_zero_page_variables |
| CPU-23 | DONE | dbc2126 | 1103 to 770 cycles per comparison, 37 bytes more |
| CPU-24 | DONE | 38d59f1 | test func-local-reset |

<!-- /progress -->
## How to read this file

- **Status**
  - `CONFIRMED`: reproduced by compiling and running a program.
  - `READ`: proven from the source, not run.
  - `REPORTED`: reproduced by one reviewer, not independently re-run.
  - `PLAUSIBLE`: likely, needs a check on hardware or a prototype.
- **Gain** is `measured` when a prototype or profiler gave the number, otherwise `est.`
- Cycle counts come from `exbprof` (mini65). It does not count OS ROM time or DMA.
- `PE` = `src/compiler/parser-exbasic.cc`, `PA` = `src/compiler/parser-actions.cc`.

## Review log

| Pass | Scope |
|---|---|
| 1 | Full read of `src/interp`, `src/compiler`, `src/syntax`, targets and linker configs; build and test scripts read more lightly. Baseline test suite: 186 of 186 pass. |
| 2 | Test suite in five other compiler modes; 320 random integer programs compared across four modes; 240 random `LONG`, `UWORD` and string programs checked against a Python model; feature interactions; re-check of pass 1 findings. Added BUG-52 and BUG-53, confirmed 11 reported items, measured CPU-05 and CPU-06. |
| 3 | 330 control-flow programs checked against a Python model; remaining reported items re-checked; every key file and line reference checked; critical fixes built and tested in a scratch copy; memory prototypes measured on all 12 samples. Added INC-15, corrected BUG-08 and BUG-42. |

**What the random tests say:** integer, `LONG`, `UWORD`, string-function and loop code matched the models in every mode tried, when loop counters did not start from a constant. The serious compiler faults are concentrated in a few optimizer passes (BUG-01, 02, 05, 06, 07), not spread through the code generator.

**Prototyped fixes:** simple versions of the fixes for BUG-01, 02 (stopgap), 05, 06 and 07 were built together. The failing programs re-run with them gave correct results, and the suite passed 186/186. BUG-04 was tested the same way in the runtime.

---

## 1. Correctness bugs

### Critical: ordinary programs break

#### BUG-01 Loops never end when the counter starts from a constant
- **Where:** PE:1888-1955, `propagate_startup_constants`
- **Status:** CONFIRMED
- **Evidence:** `I=0 : WHILE I<3 : PRINT "x"; : I=I+1 : WEND` prints forever. `REPEAT ... UNTIL I>3` prints `1111...`. `-n` does not avoid it.
- **Cause:** the pass walks through a loop head as straight-line code, so loads of `I` become the constant 0.
- **Change:** clear `values` at every label (tested, three lines). A more precise version clears them only at targets of backward jumps.
- **Risk:** low

#### BUG-02 Private strings in functions are cut short
- **Where:** PE:2164-2400, string capacity inference
- **Status:** CONFIRMED
- **Evidence:** in a `FUNC`, `LOCAL A$` with `A$ = A$ + "ab"` six times gives `ab`. `MOVE &"hello", &X$, 6` overwrites the neighbouring locals (77 and 88 became 25960 and 27756).
- **Cause:** one linear walk with no fixpoint. Growth in loops, `BYREF` passing, address-taking and later larger temporaries are missed.
- **Change:** iterate to a fixpoint and widen to 255 on growth; use the maximum for temporaries; treat `BYREF`, `&` and `ADR` as unknown. Until then, make `string_expr_capacity` return -1 (tested), which uses 255 always and costs 259 bytes of frame per string.
- **Risk:** medium; the stopgap is low

### High: silent wrong results or lost data

#### BUG-03 The compiler deletes the user's `.asm` files
- **Where:** `src/compiler/main.cc:901-914`, `1147-1163`
- **Status:** CONFIRMED
- **Evidence:** compiling `solo.bas` deletes an unrelated `solo.asm` in the same folder. `exbasic game.bas game.asm` overwrites and then deletes `game.asm`.
- **Change:** use unique intermediate names unless `-keep` or `-c` is given; reject inputs whose outputs collide.
- **Risk:** low

#### BUG-04 `TEXT` comparison treats a longer left value as equal
- **Where:** `src/interp/cmpstr.asm`, `EXE_TEXT_CMP`, label `lengths`
- **Status:** CONFIRMED
- **Evidence:** `TEXT` values `"HELLO"` and `"HEL"`: `A = B` gives 1, `A > B` gives 0. `B = A` is correct.
- **Cause:** after the 16-bit subtraction, `beq` tests only the high byte.
- **Change:** compare the high bytes, `bne different`, then compare the low bytes, `beq equal`. The prototype gives correct results and passes 186/186.
- **Risk:** low

#### BUG-05 `X <= 32767` is false and `X <= 32637` is always true
- **Where:** `src/compiler/peephole.cc:311`, `if(x == 32637)`
- **Status:** CONFIRMED
- **Cause:** typo for `32767`.
- **Change:** use `32767`.
- **Risk:** low

#### BUG-06 Array or `POKE` store goes to the wrong address
- **Where:** `src/compiler/peephole.cc:655-680`, `remove_saddr_saves`
- **Status:** CONFIRMED
- **Evidence:** `W(3) = (A AND B) + F(2)` leaves `W(3)` at 0; with `-n` it is 8.
- **Cause:** the `AND`/`OR` label clears `live`, so the save of the store address around the call is removed.
- **Change:** do not clear `live` at labels (tested).
- **Risk:** low

#### BUG-07 `PRINT #` leaves output going to the file
- **Where:** `src/compiler/peephole.cc:521-548`; `on_label` in `peephole-patterns.h:49`
- **Status:** CONFIRMED
- **Evidence:** after `PRINT #1, A AND B`, the next plain `PRINT "SCREEN TEXT"` is written to the file. `PRINT #1, F(1)` does the same (REPORTED).
- **Change:** set the tracked channel and colour to -1 (unknown) at labels, and the channel to -1 after `TOK_CALL` (tested). It costs a few 2-byte `IOCHN` sequences.
- **Related:** `PRINT COLOR(128) A AND B` leaves later text inverse, for the same reason (REPORTED).
- **Risk:** low

#### BUG-08 Function frames overwrite the screen and P/M graphics
- **Where:** `src/interp/clearmem.asm` (`frame_ptr` set once in `clear_data`), `frameaddr.asm`, `a800/graphics.asm`, `atari/pmgraphics.asm`
- **Status:** CONFIRMED for P/M; the screen case was simulated by lowering `MEMTOP`
- **Evidence:** 60 recursive calls after `PMGRAPHICS 2` changed 885 bytes around the P/M area, with no error. Frames keep growing down from the start-up `MEMTOP` after a graphics mode lowers it.
- **Change:** when no frame is active, reset `frame_ptr` to the lower of `MEMTOP` and `heap_top` after `GRAPHICS` and `PMGRAPHICS`. When a frame is active, stop with error 2 or defer the move. Document the rule.
- **Risk:** medium

#### BUG-09 `RUN` can corrupt `COMMON` strings
- **Where:** `src/interp/a800/xrun.asm`, `DO_RUN` (`size` and `copy` loops)
- **Status:** CONFIRMED
- **Evidence:** with little free memory, a 70-character string arrived with `SECOND STRING VALUE` in its middle.
- **Cause:** the save buffer below `MEMTOP` is never compared with `array_ptr`, so it can overlap the strings being copied.
- **Change:** after computing `bufp`, compare it with `array_ptr` and call `err_nomem` if lower (about 12 bytes).
- **Risk:** low

#### BUG-10 Two calls to the same string function share one result
- **Where:** PE:1422
- **Status:** CONFIRMED
- **Evidence:** `G$(1) = G$(2)` is true when the functions return `one` and `two`.
- **Change:** add a per-statement ordinal to the result-slot key, restored on backtracking.
- **Risk:** medium; costs one more string slot per extra live call

#### BUG-11 A typed global hides an untyped parameter or `LOCAL`
- **Where:** PA:838 `var_key`; PE:92
- **Status:** CONFIRMED
- **Evidence:** with `DIM X AS LONG : X=70000L`, `FUNC P(X)` called as `P(5)` prints 70000.
- **Change:** look for a private untyped name before the typed global.
- **Risk:** low

#### BUG-12 `T = "X" + T` on `TEXT` destroys the value
- **Where:** `src/syntax/exbasic.syn:215-232`
- **Status:** CONFIRMED (`XX` instead of `Xabc`)
- **Change:** reject the form when a later term is the destination, or build it in a temporary.
- **Risk:** medium

#### BUG-13 Negative values become positive in `LONG` context
- **Where:** `src/syntax/exbasic.syn:251-252`, `271-280`
- **Status:** CONFIRMED for `CLONG(-5)`, which prints 65531; `L = -32768` gives 32768 (REPORTED)
- **Change:** use `UWORD_PRINT_EXPR` in the first `CLONG` rule; try a signed literal before `"-" LONG_TERM`.
- **Risk:** low

#### BUG-14 Memory report overstates free memory by about 8 KB
- **Where:** `src/compiler/main.cc:285-302`, used at 1236-1239 and 1433-1446; the test `testsuite/frame-tests.py:129-132` asserts the wrong formula
- **Status:** CONFIRMED
- **Evidence:** the report says 47,399 bytes free; `FRE()` in the same program returns 39,200. A program reported with 5,386 bytes free stops with `ERROR- 2`.
- **Cause:** the start address is never subtracted. For cartridges, ROM and RAM use are added together (REPORTED).
- **Change:** free = ceiling - `EXB_FREE` - start-up heap. Correct the test to compare with `FRE()`.
- **Risk:** low; fix together with BUG-15

#### BUG-15 Valid programs are rejected as too big
- **Where:** `src/compiler/main.cc:289-293`, `1261-1271`, `1435-1446`; PA:481-501
- **Status:** CONFIRMED
- **Evidence:** a large `DIM` inside an `IF` that is never taken counts as "provable" start-up memory and stops the build.
- **Change:** only unconditional `DIM`s and unconditionally called frames may be a hard error; warn for the rest.
- **Risk:** low

#### BUG-16 A private array in a module writes to page zero
- **Where:** `src/compiler/compile.cc:851-863`, `1519-1520`
- **Status:** CONFIRMED: `A(1)=2` wrote to addresses 2-3 and `&A` is 0
- **Change:** report an error now; later allocate constant-size arrays statically.
- **Risk:** low

#### BUG-52 `CLR` breaks declared `STRING(n)`, `TEXT` and `BLOB` variables (pass 2)
- **Where:** `src/interp/clearmem.asm`, `clear_data`; descriptors initialised by the code from `compile.cc:1925-1941`
- **Status:** CONFIRMED
- **Evidence:** after `DIM B AS BLOB(8) : CLR`, `ADR(B)` is 2 and `B(1)=65` writes to address 3. A `TEXT` assigned after `CLR` stays empty. The manual only warns about arrays.
- **Cause:** `CLR` zeroes the whole variable area, including the pointers to the fixed buffers, and nothing sets them again.
- **Change:** run the descriptor set-up again after `CLR`, and set the buffer lengths to 0. Or keep the descriptors outside the cleared area.
- **Risk:** low

#### BUG-53 `CLR` inside a function moves later frames above `MEMTOP` (pass 2)
- **Where:** `clearmem.asm`, `clear_data` (resets `frame_ptr`); `frameaddr.asm`, `EXE_FRAME_LEAVE`
- **Status:** CONFIRMED: the next function's frame starts at `MEMTOP` instead of below it, which is the display list on real hardware
- **Cause:** `frame_ptr` returns to the top while a frame is active; the function exit then adds the frame size again.
- **Change:** do not reset `frame_ptr` in `CLR`; clear only the active frames' data. Or reject `CLR` inside a `FUNC`.
- **Risk:** low

### Medium

| ID | Problem | Where | Status | Change |
|---|---|---|---|---|
| BUG-17 | A module using floating point stops with `ERROR- 10` if the main program has none | `compile.cc:1532-1545` | CONFIRMED | Record `uses_fp` in the `.exi`; importer emits `FP_INIT` |
| BUG-18 | Module functions named `Name$` or `Name%` cannot be imported | `compile.cc:1214`, `1641-1642` | CONFIRMED | Strip the suffix in the `.import` |
| BUG-19 | A module cannot import a module with a `PUBLIC DIM` | `compile.cc:1257`, `1283-1289` | CONFIRMED | Insert imported declarations after the `MODULE` header |
| BUG-20 | A module `FUNC` with an undeclared result type cannot be used by the importer | `compile.cc:1043-1054` | CONFIRMED | Store result information in the `.exi` |
| BUG-21 | Modules built without `-t` do not match `-t:atari` | `main.cc:945` | CONFIRMED | Store the resolved target name |
| BUG-22 | Memory report and debug JSON describe the last candidate built, not the selected one | `main.cc:1213-1255`, `1316-1329`, `1433-1471` | REPORTED | Keep metrics per candidate |
| BUG-23 | Six `*.link.log` files are left after each Windows build | `main.cc:1117-1124` | CONFIRMED | Close the `ifstream` before `os::remove_file` |
| BUG-24 | `RUN` workspace checks accept OS pages (`$0300`) and cartridge ROM, and refuse some valid ranges | `main.cc:978-984` | CONFIRMED | Check against the real start address and target RAM limits |
| BUG-25 | Every link failure is reported as "failed to fit" | `main.cc:1410-1415` | CONFIRMED | Show the memory advice only for overflow messages |
| BUG-26 | A lowered `MEMTOP` is never restored, so the next program can fail with `ERROR- 19` | `clearmem.asm`, `clear_data` | CONFIRMED | Save it at start; restore in `EXE_END` and before `RUN` |
| BUG-27 | `GRAPHICS` can discard `-memtop` and `-reserve-top`, as the OS recalculates `MEMTOP` | `a800/graphics.asm` | PLAUSIBLE | Clamp again after the open |
| BUG-28 | `-reserve-top` is ignored when the machine's own `MEMTOP` is lower than the configured one; the manual says it applies | `clearmem.asm`, `configured_top` | READ | Take the lower ceiling first, then subtract the reservation |
| BUG-29 | `CONST C$` can be written by `C$, N = G$()` when `G$` uses named results; it overwrites the literal | PE:1700-1730 | CONFIRMED | Check `read_only_vars` for each target |
| BUG-30 | `0.99999999999` is stored as invalid BCD and prints `0.:` | `src/compiler/atarifp.h:63` | CONFIRMED | On rounding overflow, set the mantissa to 1 and raise the exponent |
| BUG-31 | Mixed `UWORD` and `WORD` does not give `LONG` as documented: `U > -1` with U=40000 is 0 | `exbasic.syn:327` | CONFIRMED | Decide the rule for untyped constants; at least widen negative ones |
| BUG-32 | `NOPEN` writes one byte past a full bounded string | `a800/fujinet.asm`, `FUJI_NOPEN` | READ | Reserve one more byte, or copy through `LBUFF` |
| BUG-33 | `10 / 0` with constants prints -1 instead of stopping with error 11 | `peephole.cc:165` and the `MOD` rule | CONFIRMED | Do not fold when the divisor is 0 |

### Low

| ID | Problem | Where | Status |
|---|---|---|---|
| BUG-34 | `COMMON B AS BLOB` and `AS TEXT` are accepted and pass a pointer | PE:1775 | CONFIRMED |
| BUG-35 | `1.2.3` is accepted as 12.3 | PA:973 | CONFIRMED |
| BUG-36 | `-l` and `-ls` listings of typed code do not recompile | PE, `fcall_start` | CONFIRMED |
| BUG-37 | Unused 2-byte temporaries remain in main code, a sibling of the 1.2.2 fix | PE:2481 | CONFIRMED |
| BUG-38 | `-prof` loses most instruction pairs | `codestat.cc:60` | REPORTED |
| BUG-39 | `CLR` does not clear module globals | `compile.cc:1902` | CONFIRMED |
| BUG-40 | Mistyped options starting with `-o` become output file names | `main.cc:794` | CONFIRMED |
| BUG-41 | `-o v1.0/game` writes `v1.lbl` in the parent folder | `os.cc:106-124` | CONFIRMED |
| BUG-42 | The last line of a `.tgt` without a final newline is lost: the loop tests `getline(...).good()`, which is false at end of file | `target.cc:117` | READ |
| BUG-43 | `-memtop` below the start address is accepted | `main.cc:968-992` | CONFIRMED |
| BUG-44 | Windows quoting fails for arguments with a space and a final `\` | `os.cc:187-193` | REPORTED |
| BUG-45 | `dhex` does not add 10 for letters, so `\xAF` decodes wrongly; no shipped file uses it | `synt-sm.cc:41-49` | READ |
| BUG-46 | A leading 0 makes addresses octal (`memtop 0600`) | `main.cc:111`, `target.cc:65` | READ |
| BUG-47 | Write errors on `.asm`, JSON, report and `.exi` files are not checked | `main.cc`, `compile.cc` | READ |
| BUG-48 | Changes in a file included by a module are not detected | `compile.cc:1203-1205` | REPORTED |
| BUG-49 | A one-line `FUNC` in a module fails to parse | `compile.cc:828-849` | CONFIRMED |
| BUG-50 | `RAND` reads `RANDOM` twice, 7 cycles apart, so the two bytes share a bit and about half the 16-bit values cannot occur | `atari/rand.asm` | PLAUSIBLE; add a delay of 1 cycle or more |
| BUG-51 | `FP_CMP` ignores overflow in `FSUB` (marked `TODO`), so comparing huge values of opposite sign may fail | `atarifp/fp_cmp.asm:41` | PLAUSIBLE |

---

## 2. Incomplete code, stubs and dead code

| ID | Item | Where | Status | Change |
|---|---|---|---|---|
| INC-01 | Locals, parameters and function entry and exit are never compiled to machine code, even with `-native:all` | `native.cc:119` | CONFIRMED | See CPU-01 |
| INC-02 | `LONG` and `UWORD` work only as the leftmost operand of a few statements. Rejected: `PRINT "L="; L`, `PRINT 1 + U`, `? L`, `STR$(L)`, `ABS(L)`, `A% = L`, `INC L`, `FOR U`, `INPUT L`, `PEEK(U)`, `IF L` | `exbasic.syn:140`, `198-201`, `245`, `302` | CONFIRMED for most | Start with `PRINT` items, `STR$` and float conversion; a typed expression layer is the full fix |
| INC-03 | `TEXT` cannot be compared with a string constant, read with `INPUT`, searched with `INSTR`, or mixed with other `PRINT` items | `exbasic.syn` | CONFIRMED except mixed `PRINT` (REPORTED) | Widen `STRING` operands; add `TEXT` to `PRINT_ONE` |
| INC-04 | `AS FLOAT` names still need the `%` suffix, and `DIM X AS FLOAT` is rejected | PE:1379 | CONFIRMED | Resolve typed float names |
| INC-05 | `X, L = F()` fails when `L` is a declared `LONG` | PE:382, `1717` | CONFIRMED | Resolve targets with `exb_typed_var_key` |
| INC-06 | "Known DIM bounds" does not work for word arrays, because `TOK_USHL` is treated as binary | PE:1876 | CONFIRMED | Handle it as unary |
| INC-07 | The `HEAP` segment (variables in the jump table's page) is documented and in the linker config but never used | `compile.cc:1902`, manual ch. 16 and 19 | CONFIRMED | Remove it, together with MEM-02 |
| INC-08 | `-module` ignores `-g` and `-memory-report` and leaves its `.asm` | `main.cc` | REPORTED | Implement or reject the options |
| INC-09 | `less_ab` is never called (55 bytes in every `LONG` program) | `long.asm:585` | CONFIRMED | Delete, or use it for `LT` and `GT` |
| INC-10 | `TOK_L_AND` and `TOK_L_OR` are never emitted | `land.asm`, `lor.asm`, `native.cc` | READ | Remove |
| INC-11 | Disabled code: `EXE_DUP`, the `.if 0` block in `MUL6` | `interpreter.asm`, `atarifp/mul6.asm` | CONFIRMED | Remove |
| INC-12 | Stack address and size are fixed in the source, marked `TODO` | `interpreter.asm:80` | CONFIRMED | Move to `target.inc` |
| INC-13 | A constant above 65535 without `L` gets the advice to write a float; the `L` suffix is not mentioned | `compile.cc:275` | CONFIRMED | Mention `100000L` |
| INC-15 | `FRAME_SAVE` and `FRAME_LOAD` are never emitted, so `xframe.asm` (202 lines) is dead code, replaced by `frameaddr.asm` | `xframe.asm` | CONFIRMED | Delete the file |
| INC-14 | Only 8 KB cartridges are supported | `exbasic-cart.cfg` | READ | Possible feature: 16 KB, then banked |

### Documentation that no longer matches the code

| ID | Problem | Where |
|---|---|---|
| DOC-01 | **Unsafe:** the table says `$04D0`-`$057D` is unused. The integer stack uses `$0480`-`$04FF` (64 entries) and the float stack `$0500`-`$055F`. User data there is corrupted. | Manual ch. 16, lines 820-821 |
| DOC-02 | `Z = F(X)` is listed at 156 cycles; it measures about 1,320 | Manual ch. 20, line 71 |
| DOC-03 | `USAGE.md` lacks `-memory-report`, `-optimize`, `-memtop`, `-reserve-top` and `-run-workspace` | `compiler/USAGE.md` |
| DOC-04 | The comment says `RUN`'s loader keeps its variables in page 6; they are at `$CC`-`$D1` | `a800/ldchk.asm` |

### Test gaps

| ID | Gap |
|---|---|
| TEST-01 | No test covers BUG-01, 02, 04 to 13, 16, 29 or 30. Add one for each fix. |
| TEST-02 | The `.chk` suite never uses the default multi-candidate build that users run. |
| TEST-03 | Compile-error tests can pass when `ca65` or `ld65` fails instead of the compiler (`exbtest.c:601-609`). |
| TEST-04 | `Options: -memtop:` has no effect in the harness, which links by itself (`exbtest.c:520`, `587`). |
| TEST-05 | mini65 does not recalculate `MEMTOP` on `GRAPHICS`, so BUG-08 and BUG-27 cannot be seen. Its `TODO`s also leave line draw, fill, directory reads and PIA banking unemulated. |
| TEST-06 | A differential fuzzer (optimized against `-n -no-native`) and a value model found no fault in integer, `LONG`, `UWORD` or string-function code. Adding a small fixed-seed version to `make test` would protect the optimizer cheaply; include `WHILE`, `REPEAT` and string-building functions, which would have caught BUG-01 and BUG-02. |

---

## 3. Memory optimizations

**Measured on the samples** with MEM-01, MEM-02, CPU-04 to CPU-09 and the BUG-04 fix together, default compiler options, 186/186 tests passing:

| Sample | File size before | after | RAM freed (lower `EXB_FREE`) |
|---|---|---|---|
| nc | 4,185 | 3,347 | 865 |
| mastodon | 3,233 | 2,604 | 840 |
| iospeed | 3,243 | 2,622 | 822 |
| pi | 4,159 | 3,970 | 244 |
| joyas | 4,172 | 3,997 | 215 |
| fedora | 3,127 | 2,982 | 206 |
| carrera3d | 3,318 | 3,252 | 192 |
| sieve | 1,559 | 1,493 | 161 |
| ahlbench | 2,110 | 2,016 | 150 |
| dli | 2,158 | 2,092 | 72 |
| pmtest | 2,164 | 2,108 | 56 |
| draw | 1,868 | 1,868 | 40 |

The samples were compiled, not run. Part of a gain can come from the optimizer selecting a different candidate.

| ID | Change | Where | Gain | Risk |
|---|---|---|---|---|
| MEM-01 | **Split the `TEXT` routines out of the string objects.** `ld65` links whole objects, so any string assignment pulls in all `TEXT` code. | `copystr.asm`, `cmpstr.asm`, `print_str.asm` | **measured:** a small string program went from 2,317 to 1,688 bytes (-27%); "hello" from 734 to 668. 186/186 pass. | low |
| MEM-02 | **Remove `align = $100` from `HEAPA`.** Operands are 16-bit now, so the variables need no page. | `compiler/exbasic.cfg:83` | **measured:** 98-235 bytes of RAM in 4 programs. 186/186 pass. It also removes 256-byte steps that hide differences between optimizer candidates. | low |
| MEM-03 | **Split `long.asm`** into load/store, add/sub, logic, multiply, divide, compare and print. | `long.asm` | The block is 1,445 bytes of code, 27 of data and 128 of BSS, linked for any use of `LONG`. est. 600-1,000 bytes saved in typical programs | low |
| MEM-04 | Split `STRF` into separate routines, or share only the helpers. | `strfunc.asm` | The block is about 510 bytes; est. 250-400 when one or two functions are used | low |
| MEM-05 | Add bytecode-only candidates for `-optimize:size` and `headroom`. | `main.cc`, candidate list | REPORTED: 512-1,024 bytes in `pi`, `joyas` and `nc`; slower code | low |
| MEM-06 | Do not store zero-filled `BLOB` and `TEXT` buffers in the file or in cartridge ROM. | `compile.cc:1925-1941` | The full buffer size in file and ROM; `BLOB(8000)` cannot link in a cartridge today | medium |
| MEM-07 | Share the exit to the interpreter: `jsr nat_exit` (3 bytes) instead of 11 inline. | `native.cc` | est. 210 bytes in `pi`, 120 in `joyas`; about 20 cycles more per switch, so not in hot loops | medium |
| MEM-08 | Share the function call sequence (25 bytes inline). | `native.cc:2349` | est. 12-15 bytes per call site | medium |
| MEM-09 | Emit short forward branches. | `native.cc:826` | REPORTED: 9-36 bytes per sample, 1-2 cycles per branch | low |
| MEM-10 | One token to initialise a string in a frame. | PE:2546 | est. 14 bytes per string per function | low |
| MEM-11 | Load `LONG` array elements by falling through from `EXE_LONG_LOAD` to `EXE_LONG_DPEEK`. | `long.asm` | about 26 bytes | low |
| MEM-12 | Move the `LONG` stacks (128 bytes) to the cassette buffer at `$0400`-`$047F`. | `long.asm` | 128 bytes of RAM; conflicts with `C:` | medium |
| MEM-13 | Move the `LONG` and `TEXT` work variables from `DATA` to `BSS`. | `long.asm`, `copystr.asm`, `cmpstr.asm` | up to 41 bytes of file and ROM | low |
| MEM-14 | Share the "close all channels" loop between start and end. | `interpreter.asm`, `jump.asm` | est. 11 bytes in every program | low |
| MEM-15 | Load start-up code above `EXB_FREE` so it is reused as heap. | `interpreter.asm`, `clearmem.asm` | est. 100-150 bytes | medium |
| MEM-16 | Link module functions separately. | `compile.cc`, module output | size of the unused functions | medium |

## 4. CPU and timing optimizations

| ID | Change | Where | Now | After | Risk |
|---|---|---|---|---|---|
| CPU-01 | **Compile frame access to machine code.** Put `frame_ptr` in page zero, then use `ldy #n / lda (fp),y`. Biggest gain for programs with functions. | `native.cc:119`, `clearmem.asm`, `frameaddr.asm` | `Z = F(I)`: about 1,320 cycles (measured); `K = N` between locals: 363 | est. 300-400; est. 35 | medium |
| CPU-02 | **Add `FRAME_LOAD`, `FRAME_STORE` and `FRAME_POP` tokens** for bytecode. | PE:744-758, `2596-2606` | 6 dispatches and 8 bytes per parameter | est. 1 dispatch, 2-3 bytes | medium |
| CPU-03 | **Append in place for private strings.** | PE:2621, `exb_finalize` | 200 appends: 904,000 cycles in a `FUNC`, 67,000 in main (measured) | close to main | low-medium |
| CPU-04 | **Copy `TEXT` by pages** instead of a 16-bit counter per byte. | `copystr.asm`, `copy_text_bytes` | 49 cycles per byte | **measured:** benchmark from 511,707 to 221,723 cycles | low |
| CPU-05 | **Print `LONG` without 32-bit divisions**: subtract powers of ten, or divide by 10 with an 8-bit remainder. | `long.asm`, `EXE_PRINT_LONG` | 33,000 cycles, more than one frame (measured) | **measured:** about 10,800 with an 8-bit remainder; est. 3,000-5,000 with powers of ten | low |
| CPU-06 | Stop `LONG` multiplication when the multiplier becomes 0, and swap so the smaller operand is the multiplier. | `long.asm`, `nat_long_mul` | about 2,190 cycles for `3 * 7` (measured) | **measured:** about 430 with the early exit alone | low |
| CPU-07 | Move characters with a second pointer in `RIGHT$`, `MID$` and `LTRIM$`. | `strfunc.asm`, `move_down` | 42 cycles per character | **measured:** 1,270 cycles less per 60-character `RIGHT$` | low |
| CPU-08 | Compare with the constant directly in `EQ_BYTE`. | `eqbyte.asm` | about 78 cycles | **measured:** about 42 less per comparison | low |
| CPU-09 | Advance `cptr` as `const.asm` does, in `get_op_var`. | `varaddr.asm` | 42 cycles | **measured:** 6 less for every variable access, same size | low |
| CPU-10 | Inline the operand fetch in `VAR_LOAD`. | `dpeek.asm` | about 69 cycles plus dispatch | est. 49, about 20 bytes more | low |
| CPU-11 | `PEEK`, `DPEEK`, `POKE` and `DPOKE` at constant addresses: use absolute or zero-page instructions. | `native.cc` | 14-16 bytes, 19-28 cycles | est. 2-6 bytes, 3-8 cycles | low |
| CPU-12 | Fold `256 * expr` like `expr * 256`. Common in `PEEK(a) + 256*PEEK(a+1)`. | `peephole.cc` | 159 cycles, 109 bytes | REPORTED: 31 cycles, 23 bytes | low |
| CPU-13 | Mask for `MOD 2^n`, with sign correction. | `peephole.cc`, `native.cc` | 417-498 cycles | est. 20-60 | low-medium |
| CPU-14 | Special-case `/ 256` and larger powers; inline `/ 2`. | `natdivp2.asm`, `native.cc` | 176 cycles | est. 20-30 | low |
| CPU-15 | Raise the shift-and-add limit so `* 10` and `* 40` avoid the general multiply. | `native.cc`, `mul_const` | 220 cycles | est. 60, about 20 bytes more per site | low |
| CPU-16 | Branch directly from `AND` and `OR` conditions. | `native.cc`, `peephole.cc` | 66 cycles, 67 bytes | est. 40 cycles, 45 bytes | medium |
| CPU-17 | Keep -1 as a constant instead of `1` + `NEG`. | `peephole.cc:403` | 47 cycles for `IF X = -1` | est. 18 | low |
| CPU-18 | Use `inc V+1` on carry for `V = V + k`. | `native.cc` | 21 bytes, 30 cycles | est. 14 bytes, 15-20 cycles | low |
| CPU-19 | Test only the high byte for `X < 0` and `X >= 0`. | `native.cc` | 22 cycles | est. 8 | low |
| CPU-20 | Byte-range `FOR` loops: `inc / lda / cmp # / bne`, and drop unused pushes. | `native.cc` | about 24 cycles, 20 bytes, plus 27 bytes of setup | est. 15 cycles, 10 bytes | low-medium |
| CPU-21 | Put `long_a`, `long_b` and `long_r` in page zero. | `long.asm` | absolute addressing | est. 10-15% faster `LONG` math, about 100 bytes smaller; about 27 page-zero bytes looked free | medium |
| CPU-22 | Put the most-used globals in free page zero. | `compile.cc` | absolute addressing | est. 1 byte and 1 cycle per access | medium |
| CPU-23 | Compare signs and exponents before subtracting in `FP_CMP`. | `atarifp/fp_cmp.asm` | a full `FSUB` per comparison | est. most comparisons avoid it | low |

## 5. Suggested order

1. **BUG-01, BUG-02, BUG-03.** The first two break basic programs and the third deletes user files. Short, tested fixes exist for BUG-01 and BUG-02.
2. **BUG-04 to BUG-07, BUG-11, BUG-13, BUG-33.** Small, local fixes.
3. **BUG-08 with 53, 52, 09, 10, 12, 16, and 14 with 15.**
4. **DOC-01**, because it tells users to put data in the stacks.
5. **MEM-01, MEM-02, CPU-04, CPU-07, CPU-08, CPU-09.** Already prototyped and passing the test suite.
6. **MEM-03, CPU-05, CPU-06, CPU-11, CPU-12, CPU-17.**
7. **CPU-01, CPU-02, CPU-03**, then INC-02.

---

## 6. Independent review of `43591f8` on 2026-12-31

These three additional passes continue the IDs above. The earlier test and prototype results belong to the original review. This follow-up uses source tracing and arithmetic checks only. No build, emulator, hardware run or source edit was performed. Examples below are proposed regression cases. Assembly paths are relative to `src/interp/` unless otherwise specified.

### Pass 1 of 3 — Memory boundaries, I/O and startup

#### BUG-54 · Critical · Invalid channels can send the CPU to an unrelated address · READ

- **Where** — `src/syntax/fileio.syn:55-60`, `a800/iochn.asm:35-47`, `a800/putchar.asm:37-47`, `a800/xio.asm:40-69`, `a800/bgetput.asm:68-89`, `a800/close.asm:37-39`.
- **Trace** — The grammar accepts a word. Four shifts of its low byte select the IOCB. For `PRINT #8,"X"`, X becomes $80. Direct output pushes the contents of $03C7 and $03C6 onto the CPU stack and executes RTS. These bytes are outside the eight IOCBs ($0340–$03BF). Other operations can write outside them before CIO sees the request. Channel 16 aliases channel 0.
- **Change** — Reject invalid constants and check both bytes of dynamic channels before shifting or dropping the high byte. Route invalid operations to status 134 without calling the handler, writing IOCB fields or leaving arguments on either stack. Test #7, #8, #16, #-1 and a variable holding 256, including a subsequent screen print.

#### BUG-55 · High · Startup can return through an uninitialized CPU stack pointer · READ

- **Where** — `src/interpreter.asm:161-168,194-195`, `clearmem.asm:92-98,125-138`, `errors.asm:55-84`, `jump.asm:93-95`, `a800/ldchk.asm:54-58`.
- **Trace** — Zero-page clearing sets `saved_cpu_stack` to zero. If clearing the variables raises error 2, `EXE_END` executes TXS with that zero before RTS. The real entry SP is saved only after the failing call. The XEX check accepts `MEMTOP = EXB_FREE - 1` even though `clear_data` treats MEMTOP as exclusive. It also accepts equality, which the allocator rejects when the variables end there.
- **Change** — Move TSX/STX immediately after the ZP clear, before the first fallible JSR. Use one exclusive-end rule for loader, allocator and frame checks. Test `EXB_FREE` one byte below, equal to and one byte above the actual ceiling. Verify a clean DOS return on failure. Moving the existing pair costs no extra code.

#### BUG-56 · High · A receiving program can erase unread COMMON data · READ

- **Where** — `a800/xrun.asm:150-210,389-401`, `copystr.asm:74-93`, `clearmem.asm:92-103,111-178`, `compiler/exbasic.cfg` (HEAPA and ENDMARK).
- **Trace** — BUG-09 covers the sender. The loader checks incoming file segments only. The receiver can clear uninitialized variables over the buffer, or erase a saved string while allocating its destination, even with `COMMON` first. For one string, let H_BUF = MEMTOP − 256 and the receiver's initial array pointer = H_BUF − 128. Clearing 257 bytes ends at H_BUF + 129, below MEMTOP, but zeroes the source length before line 194 reads it.
- **Change** — Protect a valid pending handoff before clearing receiver variables. Check the receiver's static end and each allocation against the first unread byte. Release that protection on consumption or mismatch. Exercise the boundary with a larger second XEX, multiple strings and a trailing scalar.

#### BUG-57 · High · A bounded COMMON destination can overflow · READ

- **Where** — PE:1775-1800,2650-2668, `a800/xrun.asm:181-202`, `copystr.asm:62-72,416-430`.
- **Trace** — A previously declared `DIM S AS STRING(4)` uses the same string key as `S$`. The COMMON table encodes only the type. The receiver calls `get_pointers` but ignores `string_capacity` and copies the saved length plus payload. An eight-character value overruns a four-character destination by four bytes even with ample free RAM.
- **Change** — Reject bounded destinations in COMMON or clamp both length and copy count as in `EXE_COPY_STR`. Still advance the source by the full 256-byte slot. Check the following buffer and the next received variable.

#### BUG-58 · High · USR arguments bypass the page-one stack check · READ

- **Where** — `src/syntax/basic.syn:157`, PE:1495,1542-1546, `usr.asm:35-63`, `jump.asm:36-47`.
- **Trace** — BASIC calls check SP against $40. USR saves a return address with JSR and pushes two bytes per stacked argument without an equivalent guard. Nested USR or an argument-heavy call deep in recursion can consume the interrupt reserve and wrap SP within $0100–$01FF.
- **Change** — Check room for the return and stacked argument bytes before pushing, preserving AX and the interrupt reserve. Cover raw USR and declared native calls, including nested argument evaluation. Prefer one count-based check per call when the count is known.

#### BUG-59 · Medium · Cartridge startup publishes the wrong end of RAM · READ

- **Where** — `compiler/exbasic-cart.cfg:68-81`, `clearmem.asm:92-104,148-154`, `src/cartridge.asm:49-76`.
- **Trace** — Cartridge DATA and BSS follow HEAPA. Clearing variables publishes EXB_VARS_END in APPMHI, then only `array_ptr` advances to EXB_FREE. Until the first allocation, the OS application limit excludes writable DATA and BSS. Cartridge startup also copies DATA before checking the full RAM extent against the actual ceiling.
- **Change** — Check the entire RAM range before relocation, then set APPMHI and `array_ptr` from EXB_FREE together. Test a cartridge with a large fixed buffer and no dynamic allocation through a graphics mode change. Verify both pointers immediately after startup and CLR.

#### INC-16 · Cartridge RUN still writes to ROM · READ

`a800/xrun.asm:223-229,319-326,389-401` stores and increments `no_common` in RUNTIME, mapped to ROM by `compiler/exbasic-cart.cfg`. Without COMMON the flag stays zero, so the loader uses a stale H_BUF. Derive the flag from the saved count in writable memory, or reject RUN for this target until supported. Test with ROM writes disabled and a nonzero old header.

#### BUG-60 · High · Abnormal exit can leave a live display interrupt · READ

`src/syntax/dli.syn:32-36` enables DLIs. `errors.asm:50-84` and `jump.asm:78-96` return to DOS without disabling them. Manual chapter 14 asks the program to disable DLIs, but BREAK and runtime errors bypass that cleanup. Follow `a800/xrun.asm:309-311` before relinquishing handler memory. Emit the cleanup only for programs that install a DLI, preserving unrelated interrupt state. Test BREAK and division by a variable zero while a DLI is active.


### Pass 2 of 3 — Compiler transformations and value lifetimes

#### BUG-61 · Critical · TOSTRING writes through an unrelated destination · READ

- **Where** — `src/syntax/exbasic.syn:164-167,221`, `src/syntax/basic.syn:308-316,364-373`, `copystr.asm:47-93,387-412`.
- **Trace** — The grammar permits a general string expression. The handler assumes SADDR already points at a writable STRING descriptor. After `DIM T AS TEXT(20)`, `T="ABC"`, try `PRINT TOSTRING(T)`. The last assignment left T's descriptor in SADDR. The high capacity byte of TEXT (zero here) is interpreted as STRING capacity and the conversion writes zero into T's length. A stale numeric or array destination can instead direct a write into unrelated memory. The existing `testsuite/tests/text-basic.bas:32` supplies a valid destination.
- **Change** — Give the expression a compiler-owned temporary with a lifetime extending through its consumer. Keep a direct conversion only for a proven standalone assignment. Check PRINT, LEN, argument passing, two conversions and `S$ = "x" + TOSTRING(T)`. Verify T and neighboring bytes remain unchanged.

#### BUG-62 · High · Startup treats signed WORD literals as positive host integers · READ

- **Where** — PA:75-135,187-196, `src/compiler/codew.h:133-139`, PE:1863-1875,1929-1935,2049-2072,2413, `src/compiler/compile.cc:1524,1570`.
- **Trace** — As the first statement, `IF $FFFF < 0 THEN PRINT 1` compares 65535 with zero during startup analysis. A WORD comparison on the Atari sees −1. A false result can delete the body before the optional optimizer runs. The same representation affects signed DIV and MOD. Two raw 65535 operands can even overflow a signed 32-bit host multiply.
- **Change** — Normalize numeric WORD operands to signed 16 bits when entering this analysis, keep BYTE unsigned and leave address operands symbolic. Check $7FFF, $8000, $FFFF, decimal negative literals and a variable equivalent under default and `-n`. This is independent of the loop-label fix in BUG-01.

#### BUG-63 · High · BYREF loses the first assignment to an empty string slot · READ

- **Where** — `src/syntax/exbasic.syn:74,95-100`, PE:404-408,740-752, `copystr.asm:52-55,74-93`.
- **Trace** — A newly dimensioned string-array element holds a null pointer. REF_STR_ARG loads the pointer value, which the callee stores in a private frame slot. On the first assignment, `get_pointers` allocates 257 bytes and writes the new pointer into that private slot. The caller still sees null after return. Repetition consumes another 257 bytes each time.
- **Change** — Pass the address of the caller's descriptor through mutable references, including forwarded references, or materialize an unassigned destination in the caller first. Test a routine assigning `"A"` to `BYREF S AS STRING` with `DIM A$(0)` and two calls on `A$(0)`. Check the value and the change in FRE() on the second call.

#### BUG-64 · Medium · Optimized PRINT CHR$ bypasses COLOR · READ

`src/compiler/peephole.cc:346-347` turns CHR followed by PRINT_STR into PUT unconditionally. `print_str.asm:45-48` XORs PRINT_COLOR and `put.asm:35-36` omits it. Compare `PRINT COLOR(128) CHR$(65);` with the literal equivalent. Expect byte $C1, not $41. Restrict fusion to a known zero mask or emit the XOR. Check a variable mask too. No label or call is needed to trigger this case.

#### BUG-65 · High · The native FOR shortcut misses indirect counter writes · READ

`src/compiler/native.cc:952-975,1723-1773` rules out named writes and calls, but ignores stores through an address captured before the loop. With `I=0`, `P=&I`, then `FOR I=1 TO 2`, execute `DPOKE P,$8000` on the first iteration only. NEXT makes I = −32767. The fast comparison computes 2 − (−32767) = $8001 and tests N alone, exiting early. The general path at lines 1711-1713 corrects for V. Bound this test with an EXIT on the second visit. Compare `-native:all` with `-no-native`. Retain the checked path for escaped counters or possible aliases, including block moves and input buffers.

#### BUG-66 · Low · User variables inflate the reported temporary pool · READ

`src/compiler/compile.cc:1807-1835` recognizes a result temporary by any C followed by R, so a local `SCORE` adds its size to the pool. A name like `NUMBER` is classified as a return destination. Later storage overrides do not undo the addition. Use symbol roles recorded when PE:71-74,1429-1444 creates the slots. Verify the report with both names alongside an actual nested call.

#### INC-17 · The stack test depends on a fixed instruction address · READ

`testsuite/src/exbtest.c:206-232` assumes $8E and $40 and suppresses the check whenever output ends in `ERROR- ` plus digits, including ordinary program output. Its diagnostic prints a Boolean instead of the observed pointer. Resolve `sptr` and `STACK_ENTRIES` from the linked labels exported at `src/interpreter.asm:31-35,119`. Identify expected error exits explicitly. Make this change before INC-12 or any dispatch rewrite.

#### INC-18 · Recursion estimate ignores the CPU stack · READ

`src/compiler/main.cc:430-431,604-615` divides the entire exclusive ceiling by the frame size. A two-byte frame yields 24,080 calls at $BC20. Even with SP starting at $FF, the $40 check and two-byte return address in `jump.asm:38-54` allow at most 96 consecutive BASIC calls. Report a separate RAM bound from the available gap after static storage and known allocations, and a page-one upper bound. Identify live expression-stack values, mixed frames and OS stack use as additional limits. Keep any estimate out of hard build rejection.

#### MEM-17 · Skip frames for procedures with no members · READ

PE:2519-2545, `frameaddr.asm:30-63`. A procedure with zero parameters, results, locals and hidden slots gets a two-byte frame plus ENTER and LEAVE. Elide both markers when the final layout is empty and retain the return-stack check. Saves two RAM bytes per active empty invocation, six bytecode bytes per procedure before other optimizations and two dispatches per call. Verify recursive procedures, reports and mixed native/bytecode returns.

#### CPU-24 · Avoid clearing named string results twice · READ

PE:581-588,762-765,2546-2581. Frame setup initializes each owned string length to zero, then named-result initialization copies an empty literal to the same string before user code runs. Skip this second initialization for owned named strings only. The unoptimized sequence is seven bytes (FRAME_ADDR with offset, SADDR, empty CSTRING and COPY_STR) and four dispatches. Keep `LOCAL` resets inside loops. Test reuse of a frame containing an earlier nonempty result.

