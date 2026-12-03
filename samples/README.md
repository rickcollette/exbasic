# exBASIC samples

The programs in this directory are complete applications or hardware demos. The
smaller programs under `features/` each demonstrate one compiler or runtime
capability in isolation.

Compile a program to an Atari executable with:

```text
exbasic samples/draw.bas
```

Useful development builds include:

```text
exbasic -g -memory-report samples/features/bounded-strings.bas
exbasic -g -optimize:headroom -memory-report samples/features/debug-memory.bas
exbasic -memtop:$AFFF -reserve-top:1024 samples/features/memory-ceiling.bas
exbasic -run-workspace:$0500 samples/features/run-chain-first.bas
```

`iospeed.bas` demonstrates direct CIO status and byte-count results instead of
reading CIO workspace addresses. Its `INPUT` section still uses `ERR()` because
`INPUT` does not have a `RESULT` clause.

To build the RUN pair, compile the second program under the filename expected by
the first, then copy both executables to an Atari disk image:

```text
exbasic -o RUNNEXT.XEX samples/features/run-chain-second.bas
exbasic -run-workspace:$0500 -o RUNFIRST.XEX samples/features/run-chain-first.bas
```

The FujiNet programs require FujiNet hardware or an emulator that implements
its network devices. The graphics, DLI, and player/missile examples require the
corresponding Atari hardware support.

## Focused feature samples

- `bounded-strings.bas` — fixed-capacity strings and runtime truncation.
- `blob-io.bas` — capacity-aware binary input, byte indexing, and direct CIO
  count/status results.
- `byref-const.bas` — mutable string references, read-only string parameters,
  and explicitly typed function declarations.
- `debug-memory.bas` — source spans, typed globals, fixed buffers, frame
  members, caller-owned return temporaries, reachable/discarded routines,
  startup heap headroom, and optimizer selection in debug/memory output.
- `io-results.bas` — `OPEN`, `BPUT`, and `CLOSE` status/count results.
- `large-text.bas` — a 16-bit-length textual buffer beyond the 255-byte
  `STRING` ceiling.
- `recursive-calls.bas` — nested calls and recursive local preservation.
- `memory-ceiling.bas` — inspecting free memory under target overrides.
- `native-calls.bas` and `native-calls.asm` — checked `LEGACY` and `FASTCALL`
  assembly interfaces.
- `run-chain-first.bas` and `run-chain-second.bas` — `COMMON`, `RUN`, and a
  relocatable RUN workspace.
- `wide-integers.bas` — `UWORD` and `LONG` literals, promotion, unsigned
  division, 32-bit wraparound, typed parameters, locals, and results.
- `modules/Math.bas` and `modules/module-import.bas` — private-by-default
  separately built modules, public functions/globals, aliases, and qualified
  names.

Every `.bas` file in this tree is kept compileable with the current compiler.
Features that are not implemented are deliberately not advertised here.

`make altirra-test` compiles and runs the applications and focused feature
samples with `D:\ALTIRRA\Altirra64.exe` on hidden private desktops. Finite,
deterministic console programs are screen-output checked; interactive,
hardware, disk, and network programs run to an initialized execution
breakpoint and are explicitly reported as smoke tests.

The native-call example is linked with its companion module:

```text
exbasic samples/features/native-calls.bas samples/features/native-calls.asm
```

Build and consume the module example with:

```text
exbasic -module -t:atari -o samples/features/modules/Math samples/features/modules/Math.bas
exbasic -t:atari -module-path:samples/features/modules samples/features/modules/module-import.bas
```

The consuming build reads `Math.exi` and links `Math.o`; it does not compile
`Math.bas` again. The source can therefore be distributed separately from the
versioned interface and target object.
