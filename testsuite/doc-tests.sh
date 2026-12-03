#!/bin/sh
set -eu

compiler="$1"
export EXBASIC_HOME="$2"
out=build/doc-tests
mkdir -p "$out/apps" "$out/features" "$out/modules"

python testsuite/doc-links.py

fail() {
    echo "documentation test failed: $*" >&2
    exit 1
}

"$compiler" -h >"$out/help.txt" 2>&1
for option in -module -module-path -memory-report -optimize -memtop -reserve-top -run-workspace; do
    grep -F -- "$option" "$out/help.txt" >/dev/null || fail "help omits $option"
done

# Every application sample is a buildable program. Bytecode-only builds keep
# this broad compatibility check quick; native candidates are covered by the
# normal compiler suite and the focused native-call sample below.
for source in samples/*.bas; do
    name=$(basename "$source" .bas)
    "$compiler" -no-native -o "$out/apps/$name.xex" "$source"
done

for source in samples/features/*.bas; do
    name=$(basename "$source" .bas)
    case "$name" in
        native-calls) ;;
        *) "$compiler" -no-native -o "$out/features/$name.xex" "$source" ;;
    esac
done

"$compiler" -no-native -g -o "$out/features/native-calls.xex" \
    samples/features/native-calls.bas \
    -o "$out/features/native-calls-module.o" samples/features/native-calls.asm

"$compiler" -module -t:atari -o "$out/modules/Math" \
    samples/features/modules/Math.bas
"$compiler" -no-native -g -t:atari -module-path:"$out/modules" \
    -o "$out/modules/module-import.xex" \
    samples/features/modules/module-import.bas

# Exercise the documented debug and memory interfaces together. JSON syntax
# and required schema-v1 fields are checked without a third-party dependency.
"$compiler" -no-native -g \
    -memory-report:"$out/debug-memory.txt" \
    '-memtop:$AFFF' -reserve-top:256 '-run-workspace:$0500,256' \
    -o "$out/debug-memory.xex" samples/features/debug-memory.bas

test -s "$out/debug-memory.lbl" || fail "-g did not emit a label file"
test -s "$out/debug-memory.lst" || fail "-g did not emit an assembler listing"
test -s "$out/debug-memory.exdbg.json" || fail "-g did not emit debug JSON"
grep -F 'MEMTOP: $AFFF (inclusive)' "$out/debug-memory.txt" >/dev/null || \
    fail "memory report has the wrong MEMTOP"
grep -F 'Reserved below MEMTOP: 256 bytes' "$out/debug-memory.txt" >/dev/null || \
    fail "memory report has the wrong reservation"
grep -F 'RUN workspace: $500-$5FF' "$out/debug-memory.txt" >/dev/null || \
    fail "memory report has the wrong RUN workspace"
grep -F 'Minimum provable startup heap:' "$out/debug-memory.txt" >/dev/null || \
    fail "memory report omits startup heap headroom"

"$compiler" -g -optimize:headroom \
    -o "$out/debug-headroom.xex" samples/features/debug-memory.bas \
    >"$out/optimize-headroom.log" 2>&1
grep -F 'Optimizer candidates:' "$out/optimize-headroom.log" >/dev/null || \
    fail "headroom optimization did not print a candidate table"
grep -F 'headroom ' "$out/optimize-headroom.log" >/dev/null || \
    fail "headroom optimization did not report candidate headroom"

python - "$out/debug-memory.exdbg.json" <<'PY'
import json
import sys

with open(sys.argv[1], encoding="utf-8") as stream:
    data = json.load(stream)
assert data["schema_version"] == 1
assert data["memory"]["memtop_inclusive"] == 0xAFFF
assert data["memory"]["reserve_top"] == 256
assert data["memory"]["effective_exclusive"] == 0xAF00
assert data["memory"]["run_workspace"] == {"start": 0x0500, "size": 256}
assert data["memory"]["fixed_startup_buffer_bytes"] == 674
assert data["memory"]["known_startup_array_bytes"] == 0
assert data["memory"]["minimum_provable_startup_heap_bytes"] == 522
assert data["memory"]["unquantified_startup_array_count"] == 0
for key in ("optimizer", "source_files", "source_lines", "linker_segments",
            "symbols", "address_spans", "frames", "temporary_pools",
            "fixed_buffers", "native_declarations", "modules",
            "known_heap_allocations"):
    assert key in data, key
assert data["frames"]
assert any(frame["reachable"] is True and frame["emitted"] is True
           for frame in data["frames"])
assert any(frame["reachable"] is False and frame["emitted"] is False
           for frame in data["frames"])
assert data["temporary_pools"]
assert data["fixed_buffers"]
assert all("column_start" in line and "column_end" in line
           for line in data["source_lines"])
PY

python - "$out/features/native-calls.exdbg.json" \
           "$out/modules/module-import.exdbg.json" <<'PY'
import json
import sys

with open(sys.argv[1], encoding="utf-8") as stream:
    native = json.load(stream)
with open(sys.argv[2], encoding="utf-8") as stream:
    module = json.load(stream)
assert len(native["native_declarations"]) == 2
assert module["modules"]
PY

# Workspace diagnostics are part of the public CLI contract.
if "$compiler" -no-native '-run-workspace:$0501,256' \
        -o "$out/bad-workspace.xex" samples/features/memory-ceiling.bas \
        >"$out/bad-workspace.log" 2>&1; then
    fail "an unaligned RUN workspace was accepted"
fi
grep -F 'page aligned' "$out/bad-workspace.log" >/dev/null || \
    fail "the RUN workspace diagnostic is not actionable"

echo "documentation and sample interface checks passed"
