# Changelog

All notable changes to exBASIC are documented here.

## Unreleased

- Fixes loops that never ended when the counter started from a constant
  (`I=0 : WHILE I<3`), and wrong branches on negative constants.
- Fixes strings in a `FUNC` that were cut short, or that overwrote other
  variables, when the string grew in a loop, was passed `BYREF` or had its
  address taken with `&` or `ADR`. Such strings now reserve 255 characters.
- Fixes `X <= 32767`, array and `POKE` stores with `AND`/`OR` in the value, and
  output left on the wrong channel after a `FUNC` call in `PRINT #`.
- Reports the right size for word, `LONG` and floating point arrays whose size
  comes from a variable with a known value.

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
