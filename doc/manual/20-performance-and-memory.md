# 20. Performance and Memory

exBASIC normally mixes compact bytecode with faster 6502 machine code.  Which
one wins depends on what the program does, how often it does it, and how much
memory the native version costs.  The compiler makes a size-based choice by
default, but you can measure the result and override it when speed matters
more.

## How a program runs

The compiler translates a program to *bytecode*: a compact list of simple
instructions, such as "load variable", "add", "print string" or "jump if
false".  At run time, a small interpreter reads the instructions one by one
and calls the 6502 routine of each.  The interpreter loop lives in zero
page and each instruction is dispatched through a jump table, so the
overhead per instruction is small, but it is still there: an empty
`FOR` loop iteration costs about 140 cycles as bytecode.

The compiler also translates the integer parts of the program to 6502
machine code ("native code").  Machine code does the same work without the
interpreter in between, and also keeps values in the CPU registers between
operations.  The same empty loop iteration costs about 40 cycles.

A program can mix both freely.  When the machine code reaches a statement
that has no machine code version, such as `PRINT`, it switches to the
interpreter, which runs the bytecode of that statement and switches back.
Each switch costs about as much as two bytecode instructions, so the
compiler does not switch for very short runs of machine code.

The integer code that can be machine code is:

- loading and storing integer variables and constants,
- `+`, `-`, `*`, `/`, `MOD`, unary `-`, `ABS`,
- the bitwise operators `&`, `!` and `EXOR`,
- comparisons and the logical operators `AND`, `OR` and `NOT`,
- `PEEK`, `POKE`, `DPEEK`, `DPOKE`,
- reading and writing elements of `WORD` and `BYTE` arrays,
- `INC` and `DEC`,
- the control of `IF`, `FOR`/`NEXT`, `WHILE`, `REPEAT`, `DO`/`LOOP` and
  `EXIT`,
- calls of a `FUNC` and `RETURN`.

Everything else stays bytecode: printing and input, strings, floating
point, file I/O, graphics, sound, `USR`, `MOVE`, `MSET` and the other
statements that call the operating system or bigger runtime routines.
These are slow because of the work they do, not because of the
interpreter, so machine code would gain little for them.

## What is fast and what is slow

The following table shows the approximate cost in 6502 cycles of some
statements, measured inside a `FOR` loop with `exbprof` (the cost of the
loop itself is subtracted).  The operands are `X = 123`, `Y = 45`,
`P% = 1.5`, `Q% = 2.5` and `S$ = "HELLO"`.  The "machine code" column is
the default build; the "bytecode" column is `-no-native`.

| Statement             | Machine code | Bytecode |
|-----------------------|-------------:|---------:|
| (empty loop: `FOR`/`NEXT`) |      40 |      141 |
| `INC Z` or `Z = Z + 1`|            9 |       79 |
| `POKE 1536, X`        |           14 |      148 |
| `Z = PEEK(1536)`      |           27 |      186 |
| `Z = X + Y`           |           32 |      212 |
| `Z = LEN(S$)`         |           31 |      208 |
| `BB(5) = X` (byte array) |        44 |      282 |
| `IF X > Y THEN Z = 1` |           46 |      396 |
| `W(5) = X` (word array) |         54 |      297 |
| `Z = X / 4`           |           86 |      290 |
| `Z = X / Y`           |          130 |      612 |
| `Z = X MOD Y`         |          134 |      608 |
| `T$ = S$`             |          221 |      305 |
| `Z = X * Y`           |          279 |      525 |
| `Z = F(X)` (a `FUNC` returning `N + 1`) | 411 | 1,163 |
| `T$ = STR$(X)`        |          527 |      609 |
| `T$ = S$ + S$`        |          961 |    1,045 |
| `INC L` (a `LONG`)    |           99 |      120 |
| `M = L + 1` (`LONG`)  |          227 |      495 |
| `M = L * 7` (`LONG`)  |          615 |      896 |
| `M = L / 7` (`LONG`)  |        1,317 |    1,600 |
| `T$ = STR$(L)` (`LONG`) |      3,394 |    3,504 |
| `R% = P% + Q%`        |        1,092 |    1,162 |
| `R% = X` (integer to floating point) | 1,309 | 1,393 |
| `R% = P% * Q%`        |        2,789 |    2,859 |
| `R% = P% / Q%`        |        6,044 |    6,114 |

The Atari CPU runs at about 1.79 MHz, so one screen frame (1/60 s on NTSC
machines) has about 30,000 cycles, fewer when the display is on.  Some
conclusions:

- Integer code in machine code is 3 to 10 times faster than as bytecode.
- Multiplication and division are much slower than addition on the 6502,
  which has no instructions for them.  Division by a constant power of two
  (`X / 4`) is faster than a general division.
- Floating point is 30 to 200 times slower than integer arithmetic, and
  machine code does not help it.  Even converting an integer to floating
  point costs more than a floating point addition.
- String operations copy whole strings and take hundreds of cycles.
  Joining strings with `+` builds the result in a hidden string first.
- A `FUNC` call costs about as much as a division.

## Integer versus floating point

Integer variables are the default because they are fast and small: 2
bytes each, and arithmetic in tens of cycles.  Floating point variables
(names ending in `%`) use the 6-byte BCD format of the Atari floating
point package, and each operation takes thousands of cycles.  Use floating
point only where you need fractions or numbers outside -32768 to 32767,
and keep the conversions between the two types out of inner loops.

The floating point code is only included in the program when the program
uses floating point, so an integer program saves the memory of the
floating point runtime as well.  See [Floating Point](09-floating-point.md).

## Native code

### How the compiler selects the hot code

With `-native:hot`, the compiler estimates how many times each
instruction of the program runs, without running it:

1. Each loop multiplies the count of the instructions inside it by its
   estimated number of iterations:
   - a `FOR` loop with constant start, limit and step runs
     (limit - start) / step + 1 times (a negative constant step, such as
     `STEP -1`, counts as constant);
   - a `FOR` loop up to the variable of a `FOR` loop around it, as
     `FOR J = 0 TO I` inside `FOR I = 198 TO 0 STEP -1`, runs half as
     many times as that loop, on average;
   - any other `FOR` loop, and any `WHILE`, `REPEAT` or `DO` loop that
     has a way out (a condition or an `EXIT`), is estimated at 16
     iterations;
   - a loop without any way out, such as the `DO`/`LOOP` main loop of a
     game, is estimated at 1000 iterations.
2. The code of a `FUNC` is multiplied by the number of times it is
   called: the highest count among the statements that call it.  A
   recursive `FUNC` is counted as called 1000 times for each call from
   outside.
3. The highest count in the program is the "hottest" code.  The compiler
   compiles to machine code the instructions whose count is at least 64
   and at least 1/64 of the hottest count.

Then it removes runs of fewer than 3 machine code instructions without a
jump, as the switch to and from the interpreter would cost more than they
gain, and it keeps a `FUNC` call as bytecode when the `FUNC` itself is not
hot.

You can see the estimates with the `EXBASIC_HOT_DEBUG` environment
variable.  For `samples/sieve.bas`, shown here as distributed with the
compiler (the line numbers below refer to this file):

```basic
? "Starting!"
NumIter = 10
sTime = TIME
' Arrays are initialized to 0
DIM A(8190) Byte
FOR Iter= 1 TO NumIter
  MSET Adr(A), 8190, 0
  Count = 0
  FOR I = 0 TO 8190
    IF NOT A(I)
      Prime = I + I + 3
      FOR K = I + Prime TO 8190 STEP Prime
        A(K) = 1
      NEXT K
      INC Count
    ENDIF
  NEXT I
NEXT Iter

eTime = TIME
? "End."
? "Elapsed time: "; eTime-sTime; " in "; NumIter; " iterations."
? "Found "; Count; " primes."
```

```sh
EXBASIC_HOT_DEBUG=1 exbasic -native:hot sieve.bas
```

Output (first lines):

```
func  called 1 times
loop at line 12: 16 trips, weight 2.0969e+06
loop at line 9: 8191 trips, weight 131056
loop at line 6: 16 trips, weight 16
max weight 2.0969e+06, compiling from 32764
```

The outer loop (line 6) has a variable limit, so it is estimated at 16
iterations.  The loop at line 9 has constant limits: 8191 iterations,
16 x 8191 = 131056 executions.  The inner loop (line 12) has a variable
start and step: 16 more iterations, about two million executions.  The
limit is 1/64 of that, 32764, so the two inner loops are compiled and the
setup code is not. (The real program runs the inner loop fewer times; the
estimate only needs to find which code is hot relative to the rest.)

### Loops that gain little

Machine code only speeds up the integer instructions.  In a loop where
most of the time goes to floating point, strings, `PRINT` or graphics,
which stay bytecode, the machine code saves little time and adds its
size, and each switch between machine code and bytecode costs time too.

So the compiler also makes a third, "lean" selection: from the hot code,
it leaves in bytecode each loop where the machine code would save less
than 10% of the loop's time.  It estimates the time of each instruction:
about 40 cycles for most bytecode instructions, and from hundreds to
tens of thousands of cycles for floating point operations, string
operations and input and output.  It saves about 28 cycles for each
instruction compiled to machine code, less the cost of each switch to
bytecode.  When what is left would save less than 10% of the time of the
whole program, the lean selection has no machine code at all, so the
program doesn't include the support routines of the machine code either.

With `EXBASIC_HOT_DEBUG`, the compiler shows this decision for each
loop, for example for Ahl's benchmark (`samples/ahlbench.bas`):

```
loop at line 6: saves 50000 of 33080000 cycles: bytecode
```

### The default mode

The best choice depends on the program, so by default the compiler builds
the program six times: with `-native:all`, with `-native:hot` and with
the lean selection (the hot code without the loops that gain little),
each with and without the extended instructions (see
[-no-ext](19-compiler-reference.md#-no-ext)). It scores linked-region use,
not output file length, and on an exact tie keeps the earlier, faster
candidate (see [Native code modes](19-compiler-reference.md#native-code-modes)).
XEX builds score `MAIN`; the standard cartridge scores `ROM`, then `RAM`, so
padding every cartridge image to 8 KB cannot hide a real difference. Memory is the first
concern: the build kept can be slower than another one that is only a
little bigger.  The `-native:all` build is usually the fastest, and it
wins when it is also the smallest or ties.  This happens more often than you may expect:
machine code does not need the interpreter routines of the instructions
it replaces, so in a small program where most of the code is in loops,
all machine code can be the smallest form.

Use `-optimize:size` to include the builds without machine code, that are
smaller and slower, in the same ranking, `-optimize:speed` for speed-ranked automatic candidates, or
`-optimize:headroom` when preserving runtime memory is the priority.
Successful builds print a candidate table with linked size and available
headroom; rejected candidates do not print their raw linker overflow errors.

| Program        | Default          | `-native:hot` | `-native:all` | `-no-native` |
|----------------|------------------|--------------:|--------------:|-------------:|
| `sieve.bas`    | all, 1435 bytes  |          1611 |          1435 |         1524 |
| `pi.bas`       | hot without extended instructions, 3649 bytes |          3772 |          4629 |         2979 |
| `carrera3d.bas`| lean without extended instructions, 3373 bytes |          4383 |          4840 |         3534 |
| `joyas.bas`    | lean without extended instructions, 3771 bytes |          4041 |          4566 |         3428 |

(Sizes of the `.xex` files of the samples.  The `-native:hot` and
`-native:all` columns are with the extended instructions.)

### Choosing a mode

- Use the default for most programs. It keeps the best linked-region score
  among the six builds; integer loops that run often are still machine code.
- Use `-native:hot` or `-native:all` when speed matters more than memory.
  Compare both with `exbprof`: for `pi.bas`, `-native:all` is only 2% faster
  than the default for 980 bytes more, and `-native:hot` is not faster.
- Use `-no-native -no-ext` for the smallest program of all, when speed
  does not matter: `pi.bas` is then 793 bytes smaller and 2.5 times
  slower, and `joyas.bas` 458 bytes smaller.  For programs that spend little
  time in integer loops, such as the game `carrera3d.bas`, the default is
  already this build.

If candidates fail to link, their diagnostics stay isolated. If all fail,
the compiler reports the smallest relevant overflow once (see [Candidate
failures](19-compiler-reference.md#automatic-retries)).

### Helping the selection

The estimate is simple, so the way you write loops affects which code
becomes machine code:

- Give `FOR` loops constant limits when you can.  `FOR I = 0 TO 199` is
  known to run 200 times; `FOR I = 0 TO N` is assumed to run 16 times
  (unless `N` is the variable of a `FOR` loop around it).  A loop with a
  constant start, limit and step that does not change its variable or
  call a `FUNC` also gets shorter and faster machine code: its `NEXT`
  compares with the limit directly and needs no overflow check.
- Put the work in loops, not in long sequences of straight-line code.
  Code outside loops runs once and stays bytecode, which is what you want
  for setup code.
- A `FUNC` called from a hot loop becomes hot too.  Small helper functions
  called in inner loops are compiled to machine code with the loop, and
  the call itself is then machine code.
- Statements that stay bytecode (`PRINT`, strings, floating point) in the
  middle of a hot loop force switches between machine code and the
  interpreter.  Move them out of the inner loop when possible.  A loop where
  they take most of the time stays bytecode in the default mode (see
  [Loops that gain little](#loops-that-gain-little)).

The environment variables `EXBASIC_HOT_RATIO` and `EXBASIC_HOT_MIN`
change the 1/64 ratio and the minimum of 64 for experiments.  For example,
`EXBASIC_HOT_RATIO=16` compiles less code.  They are not needed for normal
use.

## Benchmarks

The following figures compare exBASIC with its bytecode-only predecessor on
the same programs. The first three programs are in the samples and were
measured with the current compiler; the others are archived figures of
version 1.2.5 or older. All were run in the 6502 simulator of the test
suite. "Cycles" are 6502 cycles to run the program (in millions); "RAM" is
the memory used by the program in bytes, from the start address to `EXB_FREE` (code, runtime and variables, before arrays and strings).

| Program                          | Predecessor cycles | Predecessor RAM | `-no-native` cycles | `-no-native` RAM | Default cycles | Default RAM | Speed vs predecessor |
|----------------------------------|-----------------:|------:|------:|------:|------:|------:|-----:|
| Sieve of Eratosthenes            | 132.7 | 1298 | 111.0 | 1428 | 24.7 | 1321 | 5.4x |
| Pi to 254 digits                 | 138.8 | 2340 | 111.5 | 2895 | 46.5 | 3551 | 3.0x |
| Ahl's benchmark (floating point) |  50.9 | 1820 |  50.9 | 2025 | 50.3 | 1840 | 1.0x |
| Bubble sort, 200 numbers         |  32.5 | 1290 |  31.6 | 1293 |  6.5 | 1449 | 5.0x |
| Integer Mandelbrot               |  41.5 | 1298 |  30.6 | 1446 | 16.3 | 1245 | 2.5x |
| Number to text (`STR$`)          |   6.4 | 1030 |   5.7 | 1224 |  4.2 |  978 | 1.5x |
| `PEEK` / `POKE`                  |   5.9 | 1032 |   4.6 | 1180 |  1.0 | 1003 | 6.1x |
| `FUNC` calls and recursion       |     - |    -  |  17.5 | 1993 |  8.0 | 1990 |  -   |

The `FUNC` benchmark has no predecessor figure because that compiler has no
functions with parameters and results.  The floating point benchmark
shows no gain: its time goes into the floating point routines.

Even without machine code, exBASIC is faster than its predecessor for integer
code, thanks to the extended instructions.  With the default machine code
selection, integer programs run 1.5 to 6.1 times faster than with
the predecessor. Most use about as much memory as the predecessor or
less: the error checks (division by zero, stack overflow, the BREAK key)
take some memory, but the machine code needs no interpreter routines for
the instructions it replaces.  The pi program is the exception: its
machine code takes 1210 bytes more than the predecessor.

Machine code makes bigger programs bigger.  The RAM used by the sample
games and applications:

| Program                  | Predecessor | `-no-native` | Default |
|--------------------------|----------:|-------------:|--------:|
| Carrera 3D (game)        |      2858 |         3464 |    3303 |
| Joyas (game)             |      2854 |         3354 |    3677 |
| Fedora (game)            |      2630 |         3060 |    2981 |
| Mastodon client          |      2062 |         2586 |    2586 |
| Network client           |      2322 |         2811 |    3035 |
| Display list demo        |      1798 |         2182 |    2076 |

The predecessor does not check the I/O channels, the memory limits and the
stacks at run time; these checks take part of the difference.

### Against Atari BASIC, Altirra BASIC and the predecessor

These archived figures, of version 1.2.5 or older, compare four BASICs on an emulated Atari 800XL (Altirra
4.40).  The test machine has 64 KB of RAM, NTSC video, the Atari XL OS
rev. 2 with its floating point routines, and no DOS.  The interpreters are
Atari BASIC rev.  C and Altirra BASIC (the one built into the emulator).
The predecessor uses its integer target except for Ahl's
benchmark, and exBASIC with its default options.  Each program is written
the usual way for each BASIC with the same algorithm, and computes a check
value.  All four BASICs give the same check value (except the accuracy
figure of Ahl's benchmark, which depends on the floating point code).
Each program times itself with the frame counter.  The screen is on, as
in normal use.

Time in seconds:

| Program                                  | Atari BASIC | Altirra BASIC | Predecessor | exBASIC | exBASIC vs Atari BASIC |
|------------------------------------------|------:|------:|------:|------:|-----:|
| Sieve of Eratosthenes, 8191 flags | 210.9 | 129.8 | 11.92 | 2.39 | 88x |
| Bubble sort, 200 numbers | 449.1 | 215.7 | 28.37 | 5.96 | 75x |
| GCD of 1600 pairs (`MOD`, loops) | 137.0 | 91.6 | 7.71 | 2.29 | 60x |
| 3000 subroutine calls | 24.5 | 14.1 | 1.02 | 0.60 | 41x |
| `POKE` and `PEEK` 4096 bytes | 69.4 | 43.6 | 4.21 | 0.65 | 107x |
| Build and scan 100-char strings, 20 times | 72.2 | 52.2 | 3.89 | 2.42 | 30x |
| Ahl's benchmark (floating point) | 404.6 | 296.8 | 79.25 | 79.30 | 5.1x |
| `PRINT` 300 lines to the screen | 16.6 | 15.6 | 15.17 | 15.17 | 1.1x |
| 160 `DRAWTO` lines in `GRAPHICS 8` | 20.8 | 20.4 | 19.64 | 19.64 | 1.1x |

Overall speed against Atari BASIC (geometric mean of the ratios):

| Programs                        | Atari BASIC | Altirra BASIC | Predecessor | exBASIC |
|---------------------------------|-----:|-----:|------:|------:|
| All nine                        | 1.0x | 1.5x |  8.4x | 18.9x |
| The seven without screen output | 1.0x | 1.6x | 15.2x | 42.8x |

How to read these figures:

- **Integer code:** exBASIC is 30 to 107 times faster than Atari BASIC,
  22 to 67 times faster than Altirra BASIC, and 1.6 to 6.5 times faster
  than the predecessor.
- **Floating point (Ahl's benchmark):** the time goes into the floating
  point routines of the OS.  The two compilers are 5 times faster than
  Atari BASIC because they don't interpret the program text, but exBASIC
  is not faster than the predecessor. Altirra BASIC is faster than Atari BASIC
  here because it has its own faster floating point code.
- **Screen output (`PRINT`, graphics):** the OS draws the screen in all
  four BASICs, so they take nearly the same time.

Memory used by the running program, in bytes.  For the interpreters this
is the program, variables, arrays and strings (`LOMEM` to the top of
BASIC's memory).  For the compilers it is the program, its runtime,
variables, arrays and strings, from the start address (`$2000`) to the
first free byte:

| Program                                  | Atari BASIC | Altirra BASIC | Predecessor | exBASIC |
|------------------------------------------|-----:|-----:|-----:|-----:|
| Sieve of Eratosthenes, 8191 flags | 9072 | 9072 | 9487 | 9583 |
| Bubble sort, 200 numbers | 2193 | 2192 | 1954 | 2319 |
| GCD of 1600 pairs | 785 | 785 | 1298 | 1475 |
| 3000 subroutine calls | 679 | 679 | 1290 | 1211 |
| `POKE` and `PEEK` 4096 bytes | 4830 | 4830 | 5390 | 5378 |
| Build and scan strings | 911 | 911 | 2062 | 2191 |
| Ahl's benchmark | 854 | 854 | 1822 | 1893 |
| `PRINT` 300 lines | 674 | 674 | 1290 | 1147 |
| 160 `DRAWTO` lines | 763 | 763 | 1292 | 1442 |

Free memory while the program runs (`FRE`), in bytes:

| Program                                  | Atari BASIC | Altirra BASIC | Predecessor | exBASIC |
|------------------------------------------|------:|------:|------:|------:|
| Sieve of Eratosthenes, 8191 flags | 29103 | 29103 | 30480 | 30384 |
| Bubble sort, 200 numbers | 35982 | 35983 | 38013 | 37648 |
| GCD of 1600 pairs | 37390 | 37390 | 38669 | 38492 |
| 3000 subroutine calls | 37496 | 37496 | 38677 | 38756 |
| `POKE` and `PEEK` 4096 bytes | 33345 | 33345 | 34577 | 34589 |
| Build and scan strings | 37264 | 37264 | 37905 | 37776 |
| Ahl's benchmark | 37321 | 37321 | 38145 | 38074 |
| `PRINT` 300 lines | 37501 | 37501 | 38677 | 38820 |
| 160 `DRAWTO` lines | 37412 | 37412 | 38675 | 38525 |

How these memory figures compare:

- **Program size:** a compiled program carries its own runtime, so a
  small program uses about 130 to 1280 bytes more in exBASIC than in
  Atari BASIC. Against the predecessor, exBASIC uses from 143 bytes less to 365
  bytes more: the machine code of the integer loops and the error checks
  cost memory, while the smaller runtime saves it.
- **Free memory:** even so, every program has more free memory compiled
  than in Atari BASIC: 510 to 1670 bytes more with exBASIC, and 600 to
  2000 bytes more with the predecessor. With no BASIC cartridge, the 8 KB from
  `$A000` to `$BFFF` is RAM, which makes up for the runtime.
- **With a DOS:** the figures above are without a DOS.  A DOS takes its
  memory from the interpreters' free memory, but not from a compiled
  program's while `MEMLO` stays below `$2000`, which adds 5 to 6 KB more
  to the compilers' advantage.
- **File size:** a saved Atari BASIC program (`SAVE`) is 440 to 760
  bytes. A predecessor executable is 1100 to 1700 bytes, and an exBASIC
  executable 1260 to 2040 bytes.

To run these benchmarks again, use `make bench` in the source tree.  It
needs wine, Xvfb, Altirra, and the Atari XL OS and Atari BASIC ROM images
(see `bench/bench.py`).  The programs are in `bench/atari` (Atari BASIC
and Altirra BASIC), `bench/upstream` and `bench/exbasic`.

## Memory

### Where the memory goes

An executable is loaded at the start address, `$2000` by default (see
[-S](19-compiler-reference.md#-s)).  From there up, memory holds:

1. the interpreter jump table (2 bytes for each bytecode instruction the
   program uses);
2. the runtime: the routines of the instructions and statements the
   program uses, and nothing else;
3. the bytecode and machine code of the program, including the `DATA`
   arrays;
4. runtime data and frame bookkeeping;
5. the variables and the declared `STRING(n)`, `TEXT(n)` and `BLOB(n)`
   buffers, that are not stored in the file;
6. then free memory between the upward-growing heap at `EXB_FREE` and
   downward-growing active function frames below the effective ceiling.

Dynamic arrays and legacy strings are allocated at run time from `EXB_FREE`
up. Declared bounded buffers are fixed global storage or part of a function
frame. `MEMTOP` is set by the operating system below the screen memory, so it
depends on the graphics mode: a `GRAPHICS 8` screen takes about 8 KB more
than the text screen.  Player/missile graphics also take memory below
`MEMTOP`.  See [Memory and Machine Code](16-memory-and-machine-code.md)
for the full memory map.

### Measuring memory

The most complete measurement is `-memory-report[:file]`; it includes linked
regions, globals, fixed buffers, constant-bound global arrays, per-call
frames, temporary pools, configured ceilings, reservations, the `RUN`
workspace, the minimum provable startup heap, and post-startup free bytes.
Fixed buffers are already part of linked storage; the minimum startup heap
has only the arrays and frames used in every run (see
[chapter 19](19-compiler-reference.md)). Global
arrays with nonconstant bounds are listed as unquantified and excluded from
the estimate. Reachable routines are identified separately from discarded
routines. The same structured facts are stored in `.exdbg.json` with `-g`,
including frame `reachable`, `emitted`, and `callers` fields.

For a quick legacy measurement, compile with `-g` and look at the label file.
The label `EXB_FREE` is the first heap byte, and `__STARTADDRESS__` is the start address:

```sh
exbasic -g sieve.bas
grep -E 'EXB_FREE|__STARTADDRESS__' sieve.lbl
```

Output:

```
al 002507 .EXB_FREE
al 002000 .__STARTADDRESS__
al 002507 .EXB_FREE
```

The program uses `$2507 - $2000 = $507` = 1287 bytes. (Some labels appear
twice in the file.)  The size of the `.xex` file is close to this number,
plus a few bytes of headers and the zero page interpreter.

To measure the memory left at run time, use `FRE()`. It returns the bytes
between the upward heap and the downward active-frame boundary, using
`min(actual OS MEMTOP, configured MEMTOP)` and `reserve-top`. It is never shown negative:
`PRINT FRE()` prints the real value, also above 32767 (see
[FRE()](05-expressions.md#fre)):

```basic
' Show the free memory
PRINT "Free memory: "; FRE(); " bytes"
```

Example output (the exact value depends on the linked program and target):

```
Free memory: 40214 bytes
```

You can also measure how much memory a part of the program allocates, by
comparing `FRE()` before and after it, as in the next example.

### What each kind of data uses

| Item                          | Memory                                                        |
|-------------------------------|---------------------------------------------------------------|
| integer variable              | 2 bytes in the variable area                                  |
| `UWORD` variable              | 2 bytes in global storage or a frame                          |
| `LONG` variable               | 4 bytes in global storage or a frame                          |
| floating point variable       | 6 bytes in the variable area                                  |
| string variable               | 2 bytes, plus 257 bytes allocated at its first assignment     |
| `DIM A(N)` (word array)       | 2 bytes, plus 2 x (N + 1) bytes allocated by `DIM`            |
| `DIM A(N) BYTE`               | 2 bytes, plus N + 1 bytes                                     |
| `DIM A%(N)` (floating point)  | 2 bytes, plus 6 x (N + 1) bytes                               |
| `DIM A$(N)` (string array)    | 2 bytes, plus 2 x (N + 1) bytes, plus 257 bytes for each element at its first assignment |
| `DATA` array                  | its data, inside the program                                  |
| `FUNC` parameters and `LOCAL` variables | like other variables of the same type               |
| hidden string for `+`         | reusable routine temporary; shown in frame/debug metadata     |
| function frames               | grow downward from the effective memory ceiling; one per active call |
| `STRING(n)` fixed buffer      | descriptor plus `n + 2` bytes for capacity, length, and data  |
| `TEXT(n)` / `BLOB(n)` buffer | descriptor plus 16-bit length/capacity and `n` data bytes      |

These figures were measured with `FRE()`:

```basic
' Measure the memory taken by arrays and strings
Before = FRE()
DIM Scores(99)
PRINT "DIM Scores(99):         "; Before - FRE()

Before = FRE()
DIM Flags(99) BYTE
PRINT "DIM Flags(99) BYTE:     "; Before - FRE()

Before = FRE()
DIM Speeds%(99)
PRINT "DIM Speeds%(99):        "; Before - FRE()

Before = FRE()
DIM Names$(9)
PRINT "DIM Names$(9):          "; Before - FRE()

Before = FRE()
Names$(1) = "ANA"
PRINT "Names$(1) = ""ANA"":     "; Before - FRE()

Before = FRE()
Title$ = "HELLO"
PRINT "Title$ = ""HELLO"":      "; Before - FRE()

Before = FRE()
Title$ = "WORLD"
PRINT "Title$ = ""WORLD"":      "; Before - FRE()
```

Output:

```
DIM Scores(99):         200
DIM Flags(99) BYTE:     100
DIM Speeds%(99):        600
DIM Names$(9):          20
Names$(1) = "ANA":     257
Title$ = "HELLO":      257
Title$ = "WORLD":      0
```

Notes:

- A legacy string always takes 257 bytes once assigned, whatever its length. A
  program with many string variables can run out of memory quickly; a
  `BYTE` array or a `DATA` array is much smaller for fixed text or tables.
- Simultaneously live `+` chains use separate hidden temporaries; subsequent
  statements reuse the routine's pool. Function temporaries are frame-owned,
  so nested and recursive calls cannot overwrite one another. A legacy
  unknown-capacity temporary reserves 255 characters.
- Globals have relocatable addresses and no fixed slot-count limit. Their
  linked bytes appear in the memory report and are constrained by the target
  regions.
- Every active `FUNC` call has a downward-growing frame. The frame stores
  2 bytes for each integer/reference, 6 for each floating-point value, and
  up to length plus 1 for each by-value string. A heap/frame collision stops
  with error 2; the 6502 and expression stacks may impose a shallower call
  limit. See [Functions](07-functions.md).
- When an allocation does not fit below `MEMTOP`, the program stops with
  error 2, `ERROR- 2` (see [Runtime errors](B-error-messages.md#runtime-errors)).

### Getting more memory

- Compile with `-no-native` (and `-no-ext`) if the program is big and does
  not spend its time in integer loops.
- Use `BYTE` arrays for values from 0 to 255, and `DATA` arrays for
  constant tables: they are part of the program and are not copied.
- Reuse string variables, and avoid string arrays with many elements.
- Avoid floating point in programs that don't need it: the floating point
  runtime and 6-byte variables are only included when used.
- If the program runs without DOS, a lower start address (`-S`) gives
  more free memory.  A cartridge (`-t:atari-cart`) keeps the code in ROM,
  leaving the RAM for data.

## Profiling with exbprof

The test suite includes `exbprof`, a profiler that runs a compiled
program in a 6502 simulator with an emulation of the Atari operating
system, and reports where the time goes.  It is built with `make profile`
in the source distribution, as `build/bin/exbprof`.  The simulator has no
keyboard, graphics display or sound: it is suited to programs that compute
and print.

```sh
exbasic -g prog.bas
exbprof [-q] [-a] [-c max_cycles] [-d folder] prog.xex prog.lbl
```

| Option | Meaning                                                            |
|--------|--------------------------------------------------------------------|
| `-q`   | don't show the output of the program                               |
| `-a`   | use the original Atari floating point package (slower, as on a real Atari) |
| `-c`   | stop after the given number of cycles, for programs that never end |
| `-d`   | folder used as the `D:` disk                                       |

The profiler prints the output of the program, the total number of
cycles, and then the cycles spent in each runtime routine and the most
executed bytecode instructions and pairs of instructions.  For
`sieve.bas`:

```
Starting!
End.
Elapsed time: 899 in 10 iterations.
Found 1899 primes.

sieve.xex: 24749962 cycles (13.83 s at 1.79MHz, without DMA)
49 instructions dispatched, 505101.3 cycles per instruction

Cycles per runtime routine:
   89.47%  (machine code of loops)
    5.76%  pushAX
    4.02%  alloc_array
    0.69%  nat_stk
```

Here 89% of the time is in machine code: the program is already as fast
as exBASIC can make it, and only a better algorithm would help.  When a
program spends most of its time in bytecode routines such as `EXE_PRINT_STR`
or floating point routines, the profile shows which ones.  The time in
seconds does not count the cycles taken by the display ("DMA"), so a real
Atari is slower with the screen on: the video chip takes memory cycles
from the CPU to read the screen.

To compare versions of a program, compile each with `-g` and compare the
cycle counts.  This is how the tables in this chapter were measured.

## Tips

For speed:

1. Use integers.  Use floating point only when you need it, and convert
   between the types outside loops.
2. Give `FOR` loops constant limits, and keep the work of inner loops in
   integer statements, so the compiler compiles them to machine code.
3. Use `INC X` and `DEC X`, or `X = X + 1`: both are a single
   instruction.
4. Prefer `FOR` loops to `WHILE` loops that count: `NEXT` is one
   combined instruction.
5. Divide by constant powers of two (`X / 2`, `X / 256`) instead of
   variables when you can.  To get both the quotient and the remainder of
   the same division in a `FOR` loop, write `Q = X / D` and `R = X MOD D`
   with the same operands: the division is done once.
6. Use `BYTE` arrays for small values: they are smaller and faster than
   word arrays.
7. Move `PRINT`, string operations and floating point out of inner loops.
8. Use `MOVE`, `-MOVE` and `MSET` to copy or fill memory instead of
   loops of `POKE`.
9. When running under DOS, use a compatible screen accelerator if the
   program prints a lot of text.
10. Measure.  Use `exbprof` on the parts of the program that compute, and
    `TIME` on the real machine.

For memory:

1. Compile with `-memory-report` (and `-g` for structured debug data) and
   watch linked regions, fixed buffers, and frame sizes as the program grows.
2. Try `-no-native` on big programs, and compare the size and speed.
3. Avoid many string variables and big string arrays; each assigned string uses
   257 bytes.
4. Keep constant data in `DATA` arrays.
5. Store `FRE()` in a `LONG` or floating-point variable to keep values above
   the signed `WORD` range exact.
