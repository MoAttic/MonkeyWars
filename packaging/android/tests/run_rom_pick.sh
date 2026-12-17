#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# First-start ROM logic with real SDL IO and mocked installer/dialog seams.
set -eu
root=$(cd "$(dirname "$0")/../../.." && pwd)
work=$(mktemp -d "${TMPDIR:?set TMPDIR to the caller's scratch directory}/rom-pick.XXXXXX")
trap 'rm -rf "$work"' EXIT
${CC:-cc} -std=c2x -Wall -Wextra -Wpedantic -Werror -I"$root" -I"$root/code" \
    -DSDL_ShowSimpleMessageBox=RomPickTest_MessageBox -DSDL_ShowOpenFileDialog=RomPickTest_OpenFile \
    "$root/packaging/android/tests/rom_pick_test.c" "$root/code/sys/android/rom_pick.c" \
    $(pkg-config --cflags --libs sdl3) -o "$work/rom_pick_test"
mkdir "$work/data"
"$work/rom_pick_test" "$work/data"
