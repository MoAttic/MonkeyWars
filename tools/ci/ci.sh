#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The CI test job in one script: layout, commit messages, game ABI and Clang diagnostics, build, unit and install tests.
# .github/workflows/ci.yml runs this script and nothing else, so a pass here is a pass there.
# Run it before every push: JOBS=8 sh tools/ci/ci.sh
# It needs the packages ci.yml installs and tools/ci/install-llvm.sh (Clang, libclang, lld). A missing tool stops the run.
# CLANG picks the compiler whose libclang the ABI scan uses. The game ABI scan is incremental: see below.
# A first argument --full (or CI_FULL=1) runs the full ABI scan and its self-test, as a release or nightly run does.
# CI_COMMITS lists the commits whose messages are checked (default: HEAD). Arguments go to the CMake configure.
set -eu
: "${JOBS:?JOBS is unset: set JOBS to the build width every build here takes}"
cd "$(dirname "$0")/../.."
full=${CI_FULL:-0}
if [ "${1:-}" = --full ]; then
    full=1
    shift
fi
build=${CI_BUILD_DIR:-build/ci-x86_64}

echo "ci: repository layout"
sh tools/ci/format-check.sh --strict
sh tools/ci/test_wiki.sh

echo "ci: commit messages"
tmp=$(mktemp)
trap 'rm -f -- "$tmp"' EXIT
for sha in ${CI_COMMITS:-$(git rev-parse HEAD)}; do
    git log -1 --format=%B "$sha" > "$tmp"
    sh .githooks/commit-msg "$tmp"
done

# The ABI scan is incremental. --full (or CI_FULL=1) scans every game unit and runs the ABI self-test.
# Otherwise the files changed since the oldest CI_COMMITS parent decide:
#   a game header, a header on the scan include path or an ABI script: every game unit, and the self-test when a script changed
#   only game .c units: those units
#   nothing under the game or the scan include path: no game scan
echo "ci: game ABI and Clang diagnostics"
oldest=""
for sha in ${CI_COMMITS:-$(git rev-parse HEAD)}; do oldest=$sha; done
abi_base=$(git rev-parse --verify -q "$oldest^" || echo FULL)
units=$(mktemp)
trap 'rm -f -- "$tmp" "$units"' EXIT
abi_mode=full
if [ "$full" != 1 ] && [ "$abi_base" != FULL ]; then
    selected=$(sh tools/ci/abi-select.sh "$abi_base")
    abi_mode=$(printf '%s\n' "$selected" | sed -n 1p)
    printf '%s\n' "$selected" | tail -n +2 > "$units"
elif [ "$full" = 1 ]; then
    abi_mode=scripts
fi
case $abi_mode in
    full|scripts)
        if [ "$abi_mode" = scripts ]; then
            sh tools/ci/test-abi.sh
            sh tools/ci/test_abi_select.sh
        fi
        N64C_PORT_DIR=shim/boot sh tools/ci/abi.sh code/game build/abi "$JOBS" ;;
    units)
        if [ -s "$units" ]; then
            echo "ci: ABI incremental scan of $(wc -l < "$units") changed game units"
            N64C_PORT_DIR=shim/boot sh tools/ci/abi.sh code/game build/abi "$JOBS" "$units"
        else
            echo "ci: ABI scan skipped, no game unit remains to scan"
        fi ;;
    none) echo "ci: ABI scan skipped, no game file changed" ;;
esac

echo "ci: build, unit and install tests"
ver_arg=""
if ! git describe --tags --long --abbrev=7 --match "v[0-9]*" HEAD >/dev/null 2>&1; then
    base=$(sed -n 's/^project([A-Za-z0-9_]* VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
    cnt=$(git rev-list --count HEAD)
    sha=$(git rev-parse --short=7 HEAD)
    ver_arg="-DRAGE_PACKAGE_VERSION=${base}+${cnt}.g${sha}"
fi
# The preset builds the game with the newest Clang and links it with lld. CI adds Release ThinLTO here, local preset
# builds stay without it so relinks are fast. Guest FPU trap units keep vectorization and LTO off (RAGE_GUEST_TRAP_FLAGS). clang, ld.lld and llvm-ar must be on PATH.
for tool in clang clang++ ld.lld llvm-ar llvm-ranlib; do
    command -v "$tool" > /dev/null 2>&1 || { echo "ci: $tool is not on PATH, run tools/ci/install-llvm.sh" >&2; exit 1; }
done
cmake --preset linux-x86_64-release -B "$build" -DRAGE_THIN_LTO=ON -DRAGE_REQUIRE_LLD=ON -DRAGE_INSTALL_TEST=ON -DRAGE_DEBUG_SWITCHES=OFF ${ver_arg} "$@"
cmake --build "$build" --parallel "$JOBS"
ctest --test-dir "$build" -L '^(unit|install)$' --no-tests=error --output-on-failure -j "$JOBS"
# Layer 2 slice tests (graphics, fps, audio, menus) leave the unit label. They run under --full, and when the
# change touches render, audio, ABI or layout code: anything under code, shim, cmake, tests or the top CMake file.
slice=$full
if [ "$slice" != 1 ]; then
    if [ "$abi_base" = FULL ]; then
        slice=1
    elif [ -n "$(git diff --name-only --no-renames "$abi_base" -- code shim cmake tests CMakeLists.txt)" ]; then
        slice=1
    fi
fi
if [ "$slice" = 1 ]; then
    echo "ci: slice tests"
    ctest --test-dir "$build" -L '^slice$' --no-tests=ignore --output-on-failure -j "$JOBS"
else
    echo "ci: slice tests skipped, no render, audio, ABI or layout file changed"
fi
# Layer 3 permutation sweeps run only under --full.
if [ "$full" = 1 ]; then
    echo "ci: permutation tests"
    ctest --test-dir "$build" -L '^permutation$' --no-tests=ignore --output-on-failure -j "$JOBS"
fi
echo "ci: passed"
