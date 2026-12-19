#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Decide how much of the game ABI scan a change needs. Usage: abi-select.sh <base revision>
# The first output line is the mode. The lines after it are the game units to scan when the mode is units.
#   scripts  an ABI script changed: every game unit, and the ABI self-test
#   full     a game header or a header on the scan include path changed: every game unit
#   units    only game .c units changed: those units that still exist
#   none     nothing the scan reads changed
set -eu
base=$1
mode=none
list=$(mktemp)
trap 'rm -f -- "$list"' EXIT
for path in $(git diff --name-only --no-renames "$base" --); do
    case $path in
        tools/ci/abi.sh|tools/ci/abi.c|tools/ci/abi.awk|tools/ci/test-abi.sh|tools/ci/abi-select.sh|tools/ci/test_abi_select.sh) mode=scripts; break ;;
        code/*.h|shim/*.h) mode=full ;;
        code/game/src/*.c)
            if [ -f "$path" ]; then printf '%s\n' "$path" >> "$list"; fi
            if [ "$mode" = none ]; then mode=units; fi ;;
    esac
done
printf '%s\n' "$mode"
if [ "$mode" = units ]; then cat "$list"; fi
