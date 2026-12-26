#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The CI test job in one script: layout, commit messages, build, unit and install tests, Clang diagnostics.
# .github/workflows/ci.yml runs this script and nothing else, so a pass here is a pass there.
# Run it before every push: JOBS=8 sh tools/ci/ci.sh
# It needs the packages ci.yml installs from tools/ci/requirements.txt and tools/ci/install-llvm.sh (Clang, lld). A missing
# tool stops the run.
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
echo "ci: repository layout"
sh tools/ci/format-check.sh --strict
sh tools/ci/n64_gate.sh
sh tools/ci/test_runtime_overlay_lint.sh
sh tools/ci/runtime-overlay-lint.sh
sh tools/ci/test_wiki.sh
sh tools/ci/test_release_workflow.sh
sh tools/ci/test_requirements.sh
sh tools/ci/test_runner_slice.sh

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

# CI_BASE overrides the base of the incremental clang-tidy and runner slice decisions when set; otherwise the oldest
# commit under test names the base.
if [ -n "${CI_BASE:-}" ]; then
    abi_base=$CI_BASE
else
    oldest=""
    for sha in ${CI_COMMITS:-$(git rev-parse HEAD)}; do oldest=$sha; done
    abi_base=$(git rev-parse --verify -q "$oldest^" || echo FULL)
fi

echo "ci: build, unit and install tests"
# The preset builds the game with the pinned Clang 23 and links it with lld. --full adds Release ThinLTO to the shipped
# programs only (test programs link native code), other runs stay without it so relinks are fast. clang, ld.lld and llvm-ar
# must be on PATH.
# From the environment: RAGE_DEPS_DIR (pinned dependency sources, read in place) and RAGE_DEPS_OFFLINE, RAGE_DECOMP_ROM
# (a USA v1.1 ROM) with RAGE_RUN_ROOT (the runner's shared packs and run folders) and RAGE_INSTALL_ROM_DIR
# (baserom.<id>.z64 files) for the real ROM tests, which skip without them. RAGE_TEST_SCRATCH, a folder in memory, takes the
# files the installer and packaging tests write and sync.
. tools/ci/require-llvm.sh
set -- -DRAGE_DECOMP_ROM="${RAGE_DECOMP_ROM:-}" -DRAGE_RUN_ROOT="${RAGE_RUN_ROOT:-}" -DRAGE_INSTALL_ROM_DIR="${RAGE_INSTALL_ROM_DIR:-}" \
    -DRAGE_TEST_SCRATCH="${RAGE_TEST_SCRATCH:-}" "$@"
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
    -DRAGE_SMALL_DEBUG_INFO=ON -DCMAKE_EXPORT_COMPILE_COMMANDS=ON "$@"
sh tools/ci/layer-audit.sh compiler "$build"
# The cheap checks come before the full build, so a change they refuse ends early: the MoTech guard, then clang-tidy.
echo "ci: guard"
cmake --build "$build" --parallel "$JOBS" --target motech_guard
ctest --test-dir "$build" -R '^motech_guard$' --no-tests=error --output-on-failure
# clang-tidy (.clang-tidy: bugprone, clang-analyzer, cert, portability, all errors) over the changed units of code and tests.
# The change runs from the fork with main. On main itself, and under CI_BASE, it runs from the base above. A unit may
# include a generated shader header, so those are built first.
echo "ci: clang-tidy"
if [ "$full" = 1 ]; then
    tidy_base=FULL
else
    tidy_base=$abi_base
    trunk=$(git for-each-ref --count=1 --format='%(refname)' refs/heads/main 'refs/remotes/*/main')
    if [ -z "${CI_BASE:-}" ] && [ -n "$trunk" ]; then
        fork=$(git merge-base HEAD "$trunk" || true)
        if [ -n "$fork" ] && [ "$fork" != "$(git rev-parse HEAD)" ]; then tidy_base=$fork; fi
    fi
fi
cmake --build "$build" --parallel "$JOBS" --target rage_shaders
sh tools/ci/tidy-gate.sh "$build" "$tidy_base" "$JOBS"
echo "ci: full build"
cmake --build "$build" --parallel "$JOBS"
# The fast layers report a test over 100 ms and fail on a hang or a regression (tools/ci/unit-duration-gate.sh), and every
# test of them mocks its ROM, hardware and disk seams (tools/ci/layer-audit.sh).
echo "ci: unit and install tests, duration gate, layer and mocking audit"
sh tools/ci/layer-audit.sh mocking "$build"
sh tools/ci/unit-duration-gate.sh "$build" "$JOBS"
# The unit layer again under Clang with every warning an error, AddressSanitizer and UndefinedBehaviorSanitizer, in its own tree.
echo "ci: Clang strict warnings and sanitizers"
sh tools/ci/sanitize-gate.sh "${CI_SANITIZE_BUILD_DIR:-build/ci-x86_64-san}" "$JOBS" "$@"
# The layers of cmake/test_layers.cmake: whole repository scanners and script self tests (audit), then real runtime
# work (slice). Both ran in the fast gate before it got its 100 ms bar, so both still run on every pass. One ctest run
# holds both, so the long slice tests overlap the scanners.
echo "ci: audit and slice tests"
ctest --test-dir "$build" -L '^(audit|slice)$' -E '^(runner_|motech_guard$)' --no-tests=error --output-on-failure -j "$JOBS"
echo "ci: runner slice"
sh tools/ci/runner-slice.sh "$build" "$abi_base" "$full" "$JOBS"
# Layer 3 permutation sweeps run only under --full.
if [ "$full" = 1 ]; then
    echo "ci: permutation tests"
    ctest --test-dir "$build" -L '^permutation$' --no-tests=ignore --output-on-failure -j "$JOBS"
fi
echo "ci: passed"
