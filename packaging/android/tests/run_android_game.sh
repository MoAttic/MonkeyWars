#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Run the actual Android game launcher with SDL and a stand-in for the game entry and ROM picker.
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
${CC:-cc} -std=c2x -Wall -Wextra -Wpedantic -Werror -DRAGE_NATIVE_SETTINGS=1 -DN64C_PROFILE \
    -DSDL_GetBasePath=AndroidTest_GetBasePath \
    -I"$root" -I"$root/code" -I"$shimmy/include" "$root/packaging/android/tests/android_game_test.c" \
    "$root/code/sys/android/android_game.c" "$root/packaging/native/inst_paths.c" "$root/packaging/native/inst_manifest.c" \
    $(pkg-config --cflags --libs sdl3) -o android_game_test
mkdir -p shaders
printf 'shader fixture\n' > shaders/fast3d-shaders.o2r
mkdir -p normal profile/profile profile-expansion-off/profile
./android_game_test "$work/normal" normal
for mode in profile profile-expansion-off; do
    value=on
    [ "$mode" != profile-expansion-off ] || value=off
    printf 'RAGE_PROFILE_PAK=%s\n' "$value" > "$mode/profile/env"
    if ./android_game_test "$work/$mode" "$mode"; then
        cat "$mode/profile/run.log"
    else
        cat "$mode/profile/run.log" >&2
        exit 1
    fi
done
# First-run setup pack link path: <storage>/game/packs linked into user/packs while preserving saves.
mkdir -p bundled/game/packs/us-rev1 bundled/user/saves
printf 'us-rev1\n' > bundled/game/packs/ROMS
printf 'boot-bytes!' > bundled/game/packs/us-rev1/boot
printf 'monkeywars-assets 1\ngame monkeywars\ndump us-rev1 %064d\nfile boot 11 %064d\n' 0 0 > bundled/game/packs/us-rev1/MANIFEST
printf 'keep' > bundled/user/saves/slot.sav
./android_game_test "$work/bundled" bundled
