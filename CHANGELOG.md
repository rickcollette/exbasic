# Changelog

All notable changes to exBASIC are documented here.

## [1.3.0] - 2026-12-31

- Fixes loops that never ended when the counter started from a constant
  (`I=0 : WHILE I<3`), and wrong branches on negative constants.
- Fixes strings in a `FUNC` that were cut short, or that overwrote other
  variables, when the string grew in a loop, was passed `BYREF` or had its
  address taken with `&` or `ADR`. Such strings now reserve 255 characters.
- Fixes `X <= 32767`, array and `POKE` stores with `AND`/`OR` in the value, and
  output left on the wrong channel after a `FUNC` call in `PRINT #`.
- Fixes `TEXT` comparisons where one value is the start of the other.
- Fixes two calls to the same string `FUNC` in a statement, as in
  `G$(1) = G$(2)`, that shared one result.
- Fixes an untyped parameter or `LOCAL` hidden by a global declared with
  `DIM ... AS` with the same name.
- `TOSTRING` can be used anywhere, as in `PRINT TOSTRING(T)`; it used to write
  over the last assigned variable. `T = "X" + T` with a `TEXT` variable is now
  an error, it used to lose the value.
- `CLONG(-5)`, `L = -32768` and `L = 40000` give those values.
- `10 / 0` with constants stops with error 11, as with variables.
- Constants such as `0.99999999999` are rounded correctly, `1.2.3` is an error.
- `PRINT COLOR(128) CHR$(65)` applies the color.
- `X, L = F()` works with variables declared with `AS`. `CONST` parameters can't
  be the target, and `COMMON` rejects `BLOB` and `TEXT`, that never worked.
- Reports the right size for word, `LONG` and floating point arrays whose size
  comes from a variable with a known value.

- Modules: private arrays with a constant size work, they used to write to page
  zero. Functions can return a string or a floating point value with the suffix
  in the name, or a `WORD` without declaring it, use floating point when the
  program does not, and fit in one line. A module can import a module with
  public variables. Errors show the line of the source. Modules built without
  `-t` match `-t:atari`. Changes in included files are detected. `-module -g`
  writes the listing.
- Options that are not known and start with `-o`, as `-optimise:speed`, are an
  error instead of a file name. Folders with a dot in the name, quotes in
  arguments, and drive letters in `-target-path` work. Numbers with leading
  zeros in the options are decimal.
- The listings of `-l` and `-ls` can be compiled again: they lost the names of
  functions, types, and the statements after `THEN`.
- `?` prints `LONG`, `UWORD` and `TEXT` values, as `PRINT`. `RETURN X ELSE ...`
  and the abbreviation `EL.` work in the line of an `IF ... THEN`, and `M.`,
  `E.`, `A.` and `O.` in expressions with floating point.
- A string that was never assigned can be a `BYREF` argument, the first value
  was lost.
- Fixes `FOR` loops in machine code when the counter is changed with its
  address.
- `NOPEN` does not change the memory after a full `STRING(n)`.
- The two bytes of `RAND` are independent, one bit was repeated.
- Floating point comparisons are about 30% faster and can't overflow.
- Programs only include the routines they use of strings, `TEXT` and `LONG`: a
  program with strings is about 800 bytes smaller, one with `LONG` about 1,100.
- Calls to a `FUNC` are about 4 times faster and the functions take less memory:
  parameters and `LOCAL` variables have their own instructions, and are
  compiled to machine code as the other variables. `S$ = S$ + ...` with a local
  string adds to the string in place, 7 times faster with long strings.
- Faster and shorter machine code for: `PEEK` and `POKE` of constant addresses,
  `V = V + k`, comparisons with 0 and -1, `AND` and `OR` in conditions, `MOD` and
  `/` with powers of two, products by constants, and `FOR` loops with constants.
- `-optimize:size` and `-optimize:headroom` also try the program without machine
  code. The default does not, as such programs are slower.
- `LONG` and `UWORD` values work in any place of an expression, in any order:
  `PRINT "L="; L`, `1 + U`, `STR$(L)`, `ABS(L)`, `IF L`, `INC L`, `A% = L`,
  `INPUT L`, `PEEK(U)` and `Table(U)`. `FOR` accepts `UWORD` counters.
- Mixing `UWORD` with a `WORD` or a negative constant is always `LONG`, as
  documented: `U > -1` was false with `U = 40000`. In an expression with a
  `LONG`, all the operations are `LONG`, also between parentheses.
- `TEXT` can be compared with strings, read with `INPUT`, searched with `INSTR`
  and printed with other values.
- `DIM X AS FLOAT`, and the parameters, private variables and results declared
  `AS FLOAT` are used without the `%`.
- The compiler explains the missing conversions between integer types.
- `LONG` values print 7 times faster, multiply 4 times faster and divide 3 times
  faster. Copying `TEXT`, `RIGHT$`, `MID$` and `LTRIM$` are also faster.
- `LONG` uses 10 bytes of page zero, below $CB, and, without floating point,
  $0500 to $057D.
- The most used variables are in the free page zero, below `$CB`: programs with
  machine code are from 1% to 6% smaller and up to 8% faster.
- Only the functions used of a module are linked. The variables that a module uses
  without a declaration no longer clash with the ones of the program. Modules
  compiled with the previous version must be compiled again.
- New target `atari-cart16`, for 16 KB cartridges.
- A channel that is not 0 to 7 is an error in the compiler, or gives the status
  134. `PRINT #8` could crash the computer and `#16` was the screen.
- The memory report gives the real free memory, it was about 8 KB too high, and
  describes the program written. The recursion estimate includes the limit of
  the 6502 stack.
- A big `DIM` that may not be executed is a warning, not an error.
- `-memtop` below the start address is an error. `-run-workspace` rejects the
  memory of the OS and of cartridges, and accepts memory below another start
  address or above a lower ceiling.
- Fixes functions that open the screen or P/M graphics: the screen was placed
  over their variables. The frames of these programs start below the screen.
- `CLR` keeps the declared `STRING(n)`, `TEXT(n)` and `BLOB(n)` variables
  usable, clears the variables of the modules, and keeps the parameters and
  private variables of the active functions.
- The declared buffers and the variables of the modules are not stored in the
  program file. `BLOB(8000)` now links in a cartridge.
- `-memtop` and `-reserve-top` are applied after each `GRAPHICS`, and the OS gets
  its `MEMTOP` value back at the end of the program and in `RUN`.
- `RUN` stops with error 2 if the `COMMON` values don't fit in the free memory,
  and the next program can't overwrite them. Strings are cut to the size of the
  receiving variable. `RUN` without `COMMON` works in cartridges.
- `USR` stops with error 10 instead of overwriting the end of the CPU stack.
- Display list interrupts are turned off when a program ends with an error.
- Removes the empty space before the variables, up to 255 bytes, and the frame
  of functions without variables.
- A cartridge checks the memory of the computer before starting.

- The compiler no longer overwrites or deletes `.asm` and `.o` files with the
  name of the program, unless `-keep` or `-c` asks for them. It reports an
  error if an output file is also an input file.

## [1.2.5] - 2026-12-03

- Fixed in source patch | High | Target fitting should include provable startup heap allocations |
- Fixed in source patch | Medium | Constant propagation should specialize module configuration and `DIM` bounds |
- Fixed in source patch | Medium | Memory reports need emitted/reachable status and per-routine size attribution |
- Fixed in source patch | Medium | Optimizer scoring should expose and maximize usable runtime headroom |
- Fixed in source patch | High | Legacy string parameters/temporaries can create 259-1,299 byte frames |
- Fixed in source patch | Medium | Infer bounded string capacities through slices, assignments, and `CONST` calls |

## [1.2.4] - 2026-12-03

- Implemented the startup-memory accounting fixes

## [1.2.3] - 2026-12-03

- Prunes unreachable BASIC FUNC blocks and reports reachable/emitted routine
  status, callers, fixed startup buffers, and startup heap headroom in memory
  debug output.
- Adds `-optimize:<size|speed|headroom>` candidate ranking and a compact
  successful-candidate table.

## [1.2.2] - 2026-12-02

- Fixes discarded string-concatenation parses leaving an unreachable 259-byte
  temporary in a function frame, notably in integer arithmetic around `LEN`.

## [1.2.1] - 2026-12-02

- Adds target-aware optimizer candidates, inclusive `MEMTOP`, configurable top
  reservations and RUN workspaces, linked-region scoring, and consolidated
  overflow diagnostics.
- Adds bounded `STRING`, `TEXT`, `BLOB`, reusable string temporaries, true
  per-call frames, caller-owned results, and `BYREF`/`CONST` data parameters.
- Adds declared `LEGACY`/`FASTCALL` native functions, direct CIO result/count
  values, `UWORD` and `LONG` scalars/arrays/functions/COMMON values, and native
  lowering for wide arithmetic.
- Adds versioned linked debug data, memory reports, and separately built BASIC
  module interfaces with qualified imports and compatibility checks.
- Updates complete applications and adds focused samples for each new feature.

## [1.0.0] - 2026-11-20

- Initial exBASIC release, with native compiler packages for Windows, Linux,
  Intel macOS, and Apple Silicon macOS.
- Includes the Atari runtime libraries, assembler and linker tools, ATR image
  utility, target definitions, syntax files, manuals, and license notices.
- Adds functions, recursion, local variables, multiple return values, native
  integer-code generation, string concatenation, and cartridge output to the
  inherited compiler codebase.
