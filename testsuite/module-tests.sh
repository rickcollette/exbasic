#!/bin/sh
set -eu

compiler="$1"
export EXBASIC_HOME="$2"
mkdir -p build/modules

expect_failure() {
    expected="$1"
    shift
    if "$@" >build/modules/error.log 2>&1; then
        echo "expected module compilation to fail: $*" >&2
        exit 1
    fi
    if ! grep -F "$expected" build/modules/error.log >/dev/null; then
        cat build/modules/error.log >&2
        echo "missing expected module diagnostic: $expected" >&2
        exit 1
    fi
}

expect_failure "has no public member 'PrivateValue'" \
    "$compiler" -t:atari -module-path:build/modules \
    -o build/modules/private.xex testsuite/modules/private_access.bas

expect_failure "targets 'atari'" \
    "$compiler" -t:atari-cart -module-path:build/modules \
    -o build/modules/mismatch.rom testsuite/modules/use_math.bas

# Damage a copy: other tests can be linking build/modules/Math.o right now.
mkdir -p build/modules/stale
cp build/modules/Math.exi build/modules/Math.o build/modules/stale/
printf x >>build/modules/stale/Math.o
expect_failure "does not match its interface" \
    "$compiler" -t:atari -module-path:build/modules/stale \
    -o build/modules/stale/use_math.xex testsuite/modules/use_math.bas

# A compiled interface/object pair is sufficient: the importing build must not
# depend on the module source remaining available.
mkdir -p build/modules/source-free
cp testsuite/modules/Math.bas build/modules/source-free/Math.bas
"$compiler" -module -t:atari -o build/modules/source-free/Math \
    build/modules/source-free/Math.bas
rm build/modules/source-free/Math.bas
"$compiler" -t:atari -module-path:build/modules/source-free \
    -o build/modules/source-free/use_math.xex testsuite/modules/use_math.bas

expect_failure "circular module import" \
    "$compiler" -module -t:atari -module-path:build/modules \
    -o build/modules/CircleA testsuite/modules/CircleA.bas

rm -f build/modules/error.log
