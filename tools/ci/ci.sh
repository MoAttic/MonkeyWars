#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The CI test job in one script: layout, commit messages, build, unit and install tests, Clang diagnostics.
# .github/workflows/ci.yml runs this script and nothing else, so a pass here is a pass there.
# Run it before every push: JOBS=8 sh tools/ci/ci.sh
# It needs the packages ci.yml installs and tools/ci/install-llvm.sh (Clang, libclang, lld). A missing tool stops the run.
# A first argument --full (or CI_FULL=1) runs the full gates, as a release or nightly run does.
# CI_COMMITS lists the commits whose messages are checked (default: HEAD). Arguments go to the CMake configure.
set -eu
: "${JOBS:?JOBS is unset: set JOBS to the build width every build here takes}"
cd "$(dirname "$0")/../.."
full=${CI_FULL:-0}
if [ "${1:-}" = --full ]; then
    full=1
    shift
fi
# Release ThinLTO runs only under --full, in its own build tree, so a switch between the two never recompiles either one.
if [ "$full" = 1 ]; then
    lto=ON
    build=${CI_BUILD_DIR:-build/ci-x86_64-lto}
else
    lto=OFF
    build=${CI_BUILD_DIR:-build/ci-x86_64}
fi
# One compiler cache for every worktree: CCACHE_DIR stays the caller's, paths are relative to this repository root.
if command -v ccache >/dev/null 2>&1; then
    CCACHE_BASEDIR=$(pwd -P)
    CCACHE_NOHASHDIR=1
    CCACHE_SLOPPINESS=${CCACHE_SLOPPINESS:+$CCACHE_SLOPPINESS,}time_macros,file_macro
    export CCACHE_BASEDIR CCACHE_NOHASHDIR CCACHE_SLOPPINESS
fi

echo "ci: repository layout"
sh tools/ci/format-check.sh --strict
sh tools/ci/n64_gate.sh
sh tools/ci/test_runtime_overlay_lint.sh
sh tools/ci/runtime-overlay-lint.sh
sh tools/ci/test_wiki.sh
sh tools/ci/test_release_workflow.sh

echo "ci: commit messages"
tmp=$(mktemp)
trap 'rm -f -- "$tmp"' EXIT
msg_commits=${CI_COMMITS:-}
if [ -z "$msg_commits" ]; then
    msg_trunk=$(git for-each-ref --format='%(refname)' 'refs/remotes/*/main' 'refs/heads/main' | head -n 1)
    msg_base=$([ -n "$msg_trunk" ] && git merge-base HEAD "$msg_trunk" 2>/dev/null || true)
    if [ -n "$msg_base" ]; then
        msg_commits=$(git rev-list --no-merges "$msg_base..HEAD")
    fi
fi
for sha in ${msg_commits:-$(git rev-parse HEAD)}; do
    git log -1 --format=%B "$sha" > "$tmp"
    sh .githooks/commit-msg "$tmp"
done

# The oldest commit under test names the base of the incremental clang-tidy and runner slice decisions below.
oldest=""
for sha in ${CI_COMMITS:-$(git rev-parse HEAD)}; do oldest=$sha; done
abi_base=$(git rev-parse --verify -q "$oldest^" || echo FULL)

echo "ci: build, unit and install tests"
ver_arg=""
if ! git describe --tags --long --abbrev=7 --match "v[0-9]*" HEAD >/dev/null 2>&1; then
    base=$(sed -n 's/^project([A-Za-z0-9_]* VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
    cnt=$(git rev-list --count HEAD)
    sha=$(git rev-parse --short=7 HEAD)
    ver_arg="-DRAGE_PACKAGE_VERSION=${base}+${cnt}.g${sha}"
fi
# The preset builds the game with the pinned Clang 23 and links it with lld. --full adds Release ThinLTO to the shipped
# programs only (test programs link native code), other runs stay without it so relinks are fast. clang, ld.lld and llvm-ar
# must be on PATH.
# From the environment: RAGE_DEPS_DIR (pinned dependency sources, read in place) and RAGE_DEPS_OFFLINE, RAGE_DECOMP_ROM
# (a USA v1.1 ROM) and RAGE_INSTALL_ROM_DIR (baserom.<id>.z64 files) for the real ROM tests, which skip without them.
. tools/ci/require-llvm.sh
set -- -DRAGE_DECOMP_ROM="${RAGE_DECOMP_ROM:-}" -DRAGE_INSTALL_ROM_DIR="${RAGE_INSTALL_ROM_DIR:-}" "$@"
if [ -n "${RAGE_DEPS_DIR:-}" ]; then
    set -- -DRAGE_DEPS_DIR="$RAGE_DEPS_DIR" "$@"
fi
if [ -n "${CI_FETCHCONTENT_DIR:-}" ]; then
    set -- -DFETCHCONTENT_BASE_DIR="$CI_FETCHCONTENT_DIR" "$@"
fi
case ${RAGE_DEPS_OFFLINE:-} in
    '') ;;
    0|OFF|off|false|FALSE) set -- -DRAGE_DEPS_OFFLINE=OFF -DFETCHCONTENT_FULLY_DISCONNECTED=OFF "$@" ;;
    *) set -- -DRAGE_DEPS_OFFLINE=ON -DFETCHCONTENT_FULLY_DISCONNECTED=ON "$@" ;;
esac
cmake --preset linux-x86_64-release -B "$build" -DRAGE_THIN_LTO=$lto -DRAGE_REQUIRE_LLD=ON -DRAGE_INSTALL_TEST=ON -DRAGE_DEBUG_SWITCHES=OFF \
    -DCMAKE_EXPORT_COMPILE_COMMANDS=ON ${ver_arg} "$@"
sh tools/ci/layer-audit.sh compiler "$build"
cmake --build "$build" --parallel "$JOBS"
# The fast layers hold a HARD 100 ms bar per test (tools/ci/unit-duration-gate.sh reads the ctest JUnit XML), and every
# test of them mocks its ROM, hardware and disk seams (tools/ci/layer-audit.sh).
echo "ci: unit and install tests within 100 ms, layer and mocking audit"
sh tools/ci/layer-audit.sh mocking "$build"
sh tools/ci/unit-duration-gate.sh "$build" "$JOBS"
# clang-tidy (.clang-tidy: bugprone, clang-analyzer, cert, portability, all errors) over the changed units of code and tests.
echo "ci: clang-tidy"
if [ "$full" = 1 ]; then tidy_base=FULL; else tidy_base=$abi_base; fi
sh tools/ci/tidy-gate.sh "$build" "$tidy_base" "$JOBS"
# The unit layer again under Clang with every warning an error, AddressSanitizer and UndefinedBehaviorSanitizer, in its own tree.
echo "ci: Clang strict warnings and sanitizers"
sh tools/ci/sanitize-gate.sh "${CI_SANITIZE_BUILD_DIR:-build/ci-x86_64-san}" "$JOBS" ${ver_arg} "$@"
# The layers of cmake/test_layers.cmake: whole repository scanners and script self tests (audit), then real runtime
# work (slice). Both ran in the fast gate before it got its 100 ms bar, so both still run on every pass. One ctest run
# holds both, so the long slice tests overlap the scanners.
echo "ci: audit and slice tests"
ctest --test-dir "$build" -L '^(audit|slice)$' -E '^runner_' --no-tests=error --output-on-failure -j "$JOBS"
# The runner scenarios of the slice layer (graphics, fps, audio, menus) need RAGE_DECOMP_ROM. They run under --full,
# and when the change touches render, audio or layout code: anything under code, cmake, tests or the top
# CMake file. A run that passed on the same runner program, ROM, frame floors and scenario list is not run again.
slice=$full
if [ "$slice" != 1 ]; then
    if [ "$abi_base" = FULL ]; then
        slice=1
    elif [ -n "$(git diff --name-only --no-renames "$abi_base" -- code cmake tests CMakeLists.txt)" ]; then
        slice=1
    fi
fi
if [ "$slice" = 1 ]; then
    stamp="$build/runner-slice-passed.cksum"
    key=$(cat "$build/monkeywars_runner" "${RAGE_DECOMP_ROM:-/dev/null}" tests/e2e/runner/fps-floors.txt \
        "$build/tests/e2e/runner/CTestTestfile.cmake" 2>/dev/null | cksum)
    if [ -f "$build/monkeywars_runner" ] && [ -f "$stamp" ] && [ "$(cat "$stamp")" = "$key" ]; then
        echo "ci: runner slice up to date, the runner program, ROM and scenario list match the last pass"
    else
        echo "ci: runner slice"
        rm -f -- "$stamp"
        ctest --test-dir "$build" -L '^slice$' -R '^runner_' --no-tests=ignore --output-on-failure -j "$JOBS"
        printf '%s\n' "$key" > "$stamp"
    fi
else
    echo "ci: runner slice skipped, no render, audio or layout file changed"
fi
# Layer 3 permutation sweeps run only under --full.
if [ "$full" = 1 ]; then
    echo "ci: permutation tests"
    ctest --test-dir "$build" -L '^permutation$' --no-tests=ignore --output-on-failure -j "$JOBS"
fi
echo "ci: passed"
