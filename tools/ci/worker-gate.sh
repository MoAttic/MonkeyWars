#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The one verify gate of a worker: format_check, the MoTech guard, layer_audit, and the build and run of only the tests that
# the change reaches. tools/ci/ci.sh stays the whole gate of a push.
# Usage: JOBS=8 sh tools/ci/worker-gate.sh [base ref, default gitea/main]
# The change is every file that differs from the merge base of the base ref and HEAD, uncommitted and untracked files
# too. tools/ci/affected_tests.c picks the tests from build.ninja and the includes of each compiled file.
# The guard reads the whole tree, as it has no mode for single files, and is skipped when nothing changed.
# It runs under mo-build Admission Invoke, which sets JOBS. Exit 69 means this machine lacks a tool.
# From the environment: FETCHCONTENT_BASE_DIR (pinned dependency sources, default a user cache folder) and CCACHE_DIR.
# CMAKE_C_COMPILER_LAUNCHER and CMAKE_CXX_COMPILER_LAUNCHER are not read: the gate compiles through ccache.
# The build tree is build/worker-gate and stays, so the next run is warm.
set -eu
if [ "$#" -gt 1 ]; then
    echo "usage: JOBS=<n> sh tools/ci/worker-gate.sh [base ref]" >&2
    exit 2
fi
base=${1:-gitea/main}
: "${JOBS:?JOBS is unset: set JOBS to the build width every build here takes}"
for tool in cmake ninja ctest git ccache; do
    command -v "$tool" > /dev/null 2>&1 || {
        echo "worker-gate: $tool is not on PATH of $(uname -n): run on a machine that has it" \
            "(mo-build Admission Invoke --Tools cmake,ninja,ccache)" >&2
        exit 69
    }
done
cd "$(dirname "$0")/../.."
root=$(pwd -P)
cd "$root"
. tools/ci/require-llvm.sh
fork=$(git merge-base "$base" HEAD) || {
    echo "worker-gate: no merge base of $base and HEAD: fetch the base ref or name another one" >&2
    exit 2
}
# Every compile goes through ccache, whose log gives the hits below. A launcher of the machine keeps no such log.
unset CMAKE_C_COMPILER_LAUNCHER CMAKE_CXX_COMPILER_LAUNCHER
build=$root/build/worker-gate
work=$build/worker-gate
mkdir -p "$work"
export CCACHE_STATSLOG="$work/ccache.log"
if [ -z "${FETCHCONTENT_BASE_DIR:-}" ]; then
    export FETCHCONTENT_BASE_DIR="${XDG_CACHE_HOME:-$HOME/.cache}/rage-deps"
fi

# The wall seconds of the running step and the ccache hits of what it compiled.
step=
report() {
    [ -n "$step" ] || return 0
    seconds=$(($(date +%s) - started))
    hits='no compiles'
    if [ -s "$CCACHE_STATSLOG" ]; then
        hits=$(ccache --print-log-stats | awk '
            $1 == "direct_cache_hit" || $1 == "preprocessed_cache_hit" { hit += $2 }
            $1 == "cache_miss" { miss += $2 }
            END {
                if (hit + miss == 0) print "no compiles"
                else printf "ccache %d of %d hits (%.1f%%)", hit, hit + miss, 100 * hit / (hit + miss)
            }')
    fi
    echo "worker-gate: $step $1 in ${seconds}s, $hits"
    step=
}
begin() {
    report passed
    step=$1
    started=$(date +%s)
    rm -f -- "$CCACHE_STATSLOG"
    echo "worker-gate: $step"
}
total=$(date +%s)
finish() {
    status=$?
    if [ "$status" -ne 0 ]; then
        report failed
    fi
    echo "worker-gate: total $(($(date +%s) - total))s, exit $status"
}
trap finish EXIT

begin changes
# Each list goes to a file of its own, so a git that fails stops the gate.
git -c core.quotePath=false diff --name-only --no-renames "$fork" > "$work/tracked"
git -c core.quotePath=false ls-files --others --exclude-standard > "$work/untracked"
sort -u "$work/tracked" "$work/untracked" > "$work/changed"
echo "worker-gate: $(wc -l < "$work/changed") files differ from $base ($fork)"
cat "$work/changed"

begin configure
cmake --preset linux-x86_64-release -B "$build" -DRAGE_THIN_LTO=OFF -DRAGE_REQUIRE_LLD=ON -DRAGE_INSTALL_TEST=ON \
    -DRAGE_DEBUG_SWITCHES=OFF -DRAGE_SMALL_DEBUG_INFO=ON -DCMAKE_EXPORT_COMPILE_COMMANDS=ON > "$work/configure.log" || {
    cat "$work/configure.log"
    exit 1
}

begin tools
cmake --build "$build" --parallel "$JOBS" --target format_check layer_audit affected_tests

begin format_check
"$build/format_check" . --strict

begin motech_guard
if [ -s "$work/changed" ]; then
    cmake --build "$build" --parallel "$JOBS" --target motech_guard
    ctest --test-dir "$build" -R '^motech_guard$' --no-tests=error --output-on-failure
else
    echo "worker-gate: nothing changed, the guard has nothing to judge"
fi

begin layer_audit
"$build/layer_audit" . compiler "$build"
"$build/layer_audit" . mocking "$build"

begin select
ctest --test-dir "$build" -N -V > "$work/listing"
"$build/affected_tests" select "$root" "$build" "$work/changed" "$work/listing" "$work/selection"
if [ ! -s "$work/selection" ]; then
    report passed
    echo "worker-gate: passed, the change reaches no test"
    exit 0
fi
# ctest adds the fixtures a selected test needs, so the targets are read from its own list of the selection.
ctest --test-dir "$build" -N -V -I "$work/selection" > "$work/selected"
"$build/affected_tests" targets "$build" "$work/selected" "$work/targets"

begin build
echo "worker-gate: $(wc -l < "$work/targets") targets, the first of them:"
sed -n '1,10p' "$work/targets"
if [ -s "$work/targets" ]; then
    # One target a line and no target name holds a space.
    # shellcheck disable=SC2046
    cmake --build "$build" --parallel "$JOBS" --target $(cat "$work/targets")
fi

begin test
ctest --test-dir "$build" -I "$work/selection" --no-tests=error --output-on-failure -j "$JOBS"
report passed
echo "worker-gate: passed"
