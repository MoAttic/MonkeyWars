#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Run the actual Android game launcher with SDL and a stand-in for the game entry.
set -eu
root=$(cd "$(dirname "$0")/../../.." && pwd)
work=$(mktemp -d "${TMPDIR:?set TMPDIR to the caller's scratch directory}/android-game.XXXXXX")
trap 'rm -rf "$work"' EXIT
cd "$work"
# Shimmy's headers come from the pin cmake/install.cmake declares: <RAGE_DEPS_DIR>/shimmy-<pin>, else a fresh clone.
set -- $(sed -n 's/^rage_dep(shimmy \([^ ]*\) \([0-9a-f]\{40\}\).*/\1 \2/p' "$root/cmake/install.cmake")
[ "$#" -eq 2 ] || { echo "run_android_game: no rage_dep(shimmy <url> <sha>) pin in cmake/install.cmake" >&2; exit 1; }
shimmy="${RAGE_DEPS_DIR:-}/shimmy-$2"
if [ -z "${RAGE_DEPS_DIR:-}" ] || [ ! -d "$shimmy/include" ]; then
    shimmy="$work/shimmy"
    git clone --quiet "$1" "$shimmy"
    git -C "$shimmy" -c advice.detachedHead=false checkout --quiet "$2"
fi
# Give the app's base-path override a private name when linking against static host SDL.
${CC:-cc} -std=c2x -Wall -Wextra -Wpedantic -Werror \
    -DSDL_GetBasePath=AndroidTest_GetBasePath \
    -I"$root" -I"$root/code" -I"$shimmy/include" "$root/packaging/android/tests/android_game_test.c" \
    "$root/code/sys/android/android_game.c" "$root/packaging/native/inst_paths.c" "$root/packaging/native/inst_manifest.c" \
    $(pkg-config --cflags --libs sdl3) -o android_game_test
# A fresh install holds no packs: the launcher boots the engine, which asks for the ROM.
mkdir -p fresh
./android_game_test "$work/fresh"
