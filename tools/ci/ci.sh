#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The CI test job in one script: layout, commit messages, game ABI and Clang diagnostics, build, unit and install tests.
# .github/workflows/ci.yml runs this script and nothing else, so a pass here is a pass there.
# Run it before every push: JOBS=8 sh tools/ci/ci.sh
# It needs the packages ci.yml installs. A missing tool stops the run. The game ABI scan is incremental: see below.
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
changed=$(mktemp)
units=$(mktemp)
trap 'rm -f -- "$tmp" "$changed" "$units"' EXIT
abi_mode=scripts
if [ "$full" = 1 ] || [ "$abi_base" = FULL ]; then
    abi_mode=full
else
    git diff --name-only --no-renames "$abi_base" -- > "$changed"
    abi_mode=none
    while IFS= read -r path; do
        case $path in
            tools/ci/abi.sh|tools/ci/abi.c|tools/ci/abi.awk|tools/ci/test-abi.sh) abi_mode=scripts; break ;;
            code/game/*.h|code/*.h|shim/*.h|shim/boot/*.h) [ "$abi_mode" = scripts ] || abi_mode=full ;;
            code/game/src/*.c) [ "$abi_mode" = none ] && abi_mode=units
                printf '%s\n' "$path" >> "$units" ;;
        esac
    done < "$changed"
fi
case $abi_mode in
    full|scripts)
        if [ "$abi_mode" = full ] && [ "$full" != 1 ] && [ "$abi_base" != FULL ]; then
            echo "ci: ABI full scan, a header changed"
        fi
        if [ "$abi_mode" = scripts ] || [ "$full" = 1 ]; then sh tools/ci/test-abi.sh; fi
        N64C_PORT_DIR=shim/boot sh tools/ci/abi.sh code/game build/abi "$JOBS" ;;
    units)
        # Units deleted by the change have no file to scan.
        : > "$units.live"
        while IFS= read -r path; do
            if [ -f "$path" ]; then printf '%s\n' "$path" >> "$units.live"; fi
        done < "$units"
        if [ -s "$units.live" ]; then
            echo "ci: ABI incremental scan of $(wc -l < "$units.live") changed game units"
            N64C_PORT_DIR=shim/boot sh tools/ci/abi.sh code/game build/abi "$JOBS" "$units.live"
        else
            echo "ci: ABI scan skipped, no game unit remains to scan"
        fi
        rm -f -- "$units.live" ;;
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
cmake --preset linux-x86_64-release -B "$build" -DRAGE_INSTALL_TEST=ON -DRAGE_DEBUG_SWITCHES=OFF ${ver_arg} "$@"
cmake --build "$build" --parallel "$JOBS"
ctest --test-dir "$build" -L '^(unit|install)$' --no-tests=error --output-on-failure -j "$JOBS"
echo "ci: passed"
