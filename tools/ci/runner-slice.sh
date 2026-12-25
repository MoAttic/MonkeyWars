#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The runner scenarios of the slice layer (graphics, fps, audio, menus) on a built tree.
# Usage: sh tools/ci/runner-slice.sh <build dir> <base commit | FULL> <full: 0 or 1> <jobs>
# They run when full is 1, when the base is FULL, or when a file under code, cmake, tests or the top CMake file changed
# since the base. CMake configures them only with RAGE_DECOMP_ROM (a USA v1.1 ROM), so without it none can run and this
# says so. A run that passed on the same runner program, ROM, frame floors and scenario list is not run again.
# CTEST names the ctest program.
set -eu
[ "$#" -eq 4 ] || { echo "usage: runner-slice.sh <build dir> <base commit | FULL> <full: 0 or 1> <jobs>" >&2; exit 2; }
build=$1
base=$2
full=$3
jobs=$4
case $full in
    0 | 1) ;;
    *) echo "runner-slice: full is 0 or 1, not '$full'" >&2; exit 2 ;;
esac
cd "$(dirname "$0")/../.."
ctest=${CTEST:-ctest}

if [ "$full" != 1 ] && [ "$base" != FULL ]; then
    changed=$(git diff --name-only --no-renames "$base" -- code cmake tests CMakeLists.txt)
    added=$(git ls-files --others --exclude-standard -- code cmake tests CMakeLists.txt)
    if [ -z "$changed$added" ]; then
        echo "runner-slice: skipped, no render, audio or layout file changed"
        exit 0
    fi
fi
if [ -z "${RAGE_DECOMP_ROM:-}" ]; then
    echo "runner-slice: NOT RUN, RAGE_DECOMP_ROM is unset so no runner scenario is configured"
    exit 0
fi

stamp="$build/runner-slice-passed.cksum"
set -- "$build/monkeywars_runner" "$RAGE_DECOMP_ROM" tests/e2e/runner/fps-floors.txt \
    "$build/tests/e2e/runner/CTestTestfile.cmake"
for input in "$@"; do
    [ -f "$input" ] || { echo "runner-slice: $input is missing" >&2; exit 1; }
done
key=$(cat "$@" | cksum)
if [ -f "$stamp" ] && [ "$(cat "$stamp")" = "$key" ]; then
    echo "runner-slice: up to date, the runner program, ROM and scenario list match the last pass"
    exit 0
fi
rm -f -- "$stamp"
"$ctest" --test-dir "$build" -L '^slice$' -R '^runner_' --no-tests=error --output-on-failure -j "$jobs"
printf '%s\n' "$key" > "$stamp"
