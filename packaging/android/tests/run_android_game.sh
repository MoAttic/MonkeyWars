#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Run the actual Android game launcher with SDL and a stand-in for the game entry.
set -eu
root=$(cd "$(dirname "$0")/../../.." && pwd)
work=$(mktemp -d "${TMPDIR:?set TMPDIR to the caller's scratch directory}/android-game.XXXXXX")
trap 'rm -rf "$work"' EXIT
cd "$work"
# Dependency headers come from the pinned sources: <RAGE_DEPS_DIR>/<name>-<pin>, else a fresh clone.
# dep_source NAME URL PIN prints that source folder.
dep_source() {
    dir="${RAGE_DEPS_DIR:-}/$1-$3"
    if [ -z "${RAGE_DEPS_DIR:-}" ] || [ ! -d "$dir/include" ]; then
        dir="$work/$1"
        git clone --quiet "$2" "$dir"
        git -C "$dir" -c advice.detachedHead=false checkout --quiet "$3"
    fi
    printf '%s\n' "$dir"
}
set -- $(sed -n 's/^rage_dep(shimmy \([^ ]*\) \([0-9a-f]\{40\}\).*/\1 \2/p' "$root/cmake/install.cmake")
[ "$#" -eq 2 ] || { echo "run_android_game: no rage_dep(shimmy <url> <sha>) pin in cmake/install.cmake" >&2; exit 1; }
shimmy=$(dep_source shimmy "$1" "$2")
set -- $(sed -n -e 's/^set(MOTECH_GIT_URL "\([^"]*\)".*/\1/p' -e 's/^set(MOTECH_GIT_TAG "\([0-9a-f]\{40\}\)".*/\1/p' \
    "$root/cmake/motech.cmake")
[ "$#" -eq 2 ] || { echo "run_android_game: no MoTech url and pin in cmake/motech.cmake" >&2; exit 1; }
motech=$(dep_source MoTech "$1" "$2")
# Give the app's base-path override a private name when linking against static host SDL.
${CC:-cc} -std=c2x -Wall -Wextra -Wpedantic -Werror \
    -D_DEFAULT_SOURCE -pthread -DSDL_GetBasePath=AndroidTest_GetBasePath \
    -I"$root/packaging/android/tests/host" \
    -I"$root" -I"$root/code" -I"$shimmy/include" -I"$motech/include" "$root/packaging/android/tests/android_game_test.c" \
    "$root/code/sys/android/android_game.c" "$root/packaging/native/inst_paths.c" "$root/packaging/native/inst_manifest.c" \
    $(pkg-config --cflags --libs sdl3) -o android_game_test
# A fresh install holds no packs: the launcher boots the engine, which asks for the ROM.
mkdir -p fresh
./android_game_test "$work/fresh"
