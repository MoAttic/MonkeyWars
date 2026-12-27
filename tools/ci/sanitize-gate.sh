#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The strict Clang and sanitizer gate. Usage: sh tools/ci/sanitize-gate.sh <build dir> <jobs> [cmake arguments]
# It configures a second tree with Clang only, every warning an error (CMAKE_COMPILE_WARNING_AS_ERROR) and AddressSanitizer
# plus UndefinedBehaviorSanitizer (RAGE_SANITIZERS, which the test targets that build with the shim and the game glue take),
# builds it, and runs the unit layer there, with the slice tests labelled sanitize (cmake/test_layers.cmake). A sanitizer report stops the test (halt_on_error). The compiler is never gcc:
# a tree whose compiler is not Clang fails here, and so does a configure that turns the sanitizers or the warning errors off.
# tools/ci/require-llvm.sh has already pinned the LLVM major.
# tools/ci/sanitize-known.txt names the tests that report undefined behavior inside the original game code today. They are
# left out of the pass run, and the gate FAILS when one of them passes: a fixed test leaves the list, so the list only shrinks.
set -eu
[ "$#" -ge 2 ] || { echo "usage: sanitize-gate.sh <build dir> <jobs> [cmake arguments]" >&2; exit 2; }
build=$1
jobs=$2
shift 2
cd "$(dirname "$0")/../.."
known=tools/ci/sanitize-known.txt
cmake --preset linux-x86_64-release -B "$build" -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
    -DCMAKE_COMPILE_WARNING_AS_ERROR:BOOL=ON -DRAGE_SANITIZERS:BOOL=ON -DRAGE_THIN_LTO=OFF -DRAGE_REQUIRE_LLD=ON \
    -DRAGE_INSTALL_TEST=ON -DRAGE_DEBUG_SWITCHES=OFF -DRAGE_SMALL_DEBUG_INFO=ON -DCMAKE_EXPORT_COMPILE_COMMANDS=ON "$@"
cmake --build "$build" --parallel "$jobs" --target layer_audit
"$build/layer_audit" . compiler "$build" sanitizers
cmake --build "$build" --parallel "$jobs"
names=$(sed -e 's/#.*//' -e 's/[[:space:]]*$//' "$known" | sed '/^$/d' | paste -sd'|' -)
export ASAN_OPTIONS=detect_leaks=0:abort_on_error=0:strict_string_checks=1:allocator_may_return_null=1
export UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1
echo "sanitize: unit tests under AddressSanitizer and UndefinedBehaviorSanitizer"
ctest --test-dir "$build" -L '^(unit|sanitize)$' -E "^($names)\$" --no-tests=error --output-on-failure -j "$jobs"
echo "sanitize: known findings must still fail"
fixed=""
gone=""
for name in $(sed -e 's/#.*//' "$known"); do
    # A renamed or removed test selects nothing, which must not count as a finding that still fails.
    listed=$(ctest --test-dir "$build" -N -R "^$name\$")
    case $listed in
        *"Total Tests: 0"*) gone="$gone $name"; continue ;;
    esac
    if ctest --test-dir "$build" -R "^$name\$" --no-tests=error > /dev/null 2>&1; then fixed="$fixed $name"; fi
done
if [ -n "$gone" ]; then
    echo "sanitize: no test has these names, delete them from $known:$gone" >&2
    exit 1
fi
if [ -n "$fixed" ]; then
    echo "sanitize: these tests are clean now, delete them from $known:$fixed" >&2
    exit 1
fi
echo "sanitize: clean"
