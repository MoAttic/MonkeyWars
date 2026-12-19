#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Verify a user folder prepared by the pack install path never reports missing game data.
# Usage: test_packs_no_first_run.sh BINARY ROM_DIR WORK_DIR
set -eu

[ "$#" -ge 3 ] || { echo "usage: test_packs_no_first_run.sh BINARY ROM_DIR WORK_DIR" >&2; exit 2; }
[ -n "$2" ] || exit 77

BINARY=$(CDPATH= cd -- "$(dirname -- "$1")" && pwd -P)/$(basename -- "$1")
ROM_DIR=$(CDPATH= cd -- "$2" && pwd -P)
WORK=$3
mkdir -p "$WORK"
WORK=$(CDPATH= cd -- "$WORK" && pwd -P)
ROM="$ROM_DIR/baserom.us-rev1.z64"
[ -f "$ROM" ] || { echo "FAIL: missing ROM fixture: $ROM" >&2; exit 1; }

assert_no_first_run() {
    text=$1
    for m in "needs your game cartridge data" "does not include any game data"; do
        if printf '%s\n' "$text" | grep -Fq "$m"; then
            printf 'FAIL: unexpected missing game data marker "%s":\n%s\n' "$m" "$text" >&2
            exit 1
        fi
    done
}

# 1. Prepared packs verify and capture without invoking first-run dialog.
c1="$WORK/verify_capture"
rm -rf -- "$c1"
mkdir -p "$c1"
HOME="$c1" XDG_DATA_HOME="$c1/data" SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy \
    "$BINARY" --user-dir "$c1/user" --rom "$ROM" --extract-only --no-dialog
[ -f "$c1/user/packs/ROMS" ]
[ -f "$c1/user/packs/us-rev1/pack.json" ]
[ ! -e "$c1/user/base" ]

out=$(HOME="$c1" XDG_DATA_HOME="$c1/data" SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy \
    "$BINARY" --user-dir "$c1/user" --verify-assets 2>&1)
assert_no_first_run "$out"

out=$(HOME="$c1" XDG_DATA_HOME="$c1/data" SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy \
    "$BINARY" --user-dir "$c1/user" \
    --capture "$c1/frame.ppm" --retrace 60 --window 640x480 2>&1)
assert_no_first_run "$out"
printf '%s\n' "$out" | grep -Fq "boot-base: us-rev1 of us-rev1"
printf '%s\n' "$out" | grep -Fq "boot-entry: original C"
[ -s "$c1/frame.ppm" ]

# 2. Damaged packs/ROMS stays in pack installer.
printf 'not-a-valid-cart\n' > "$c1/user/packs/ROMS"
rc=0
out=$(HOME="$c1" XDG_DATA_HOME="$c1/data" SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy \
    "$BINARY" --user-dir "$c1/user" --no-dialog 2>&1) || rc=$?
[ "$rc" -eq 3 ]
printf '%s\n' "$out" | grep -Fq "is damaged"
assert_no_first_run "$out"

# 3. Absent packs/ROMS falls back to first-run dialog.
c2="$WORK/negative"
rm -rf -- "$c2"
mkdir -p "$c2"
rc=0
out=$(HOME="$c2" XDG_DATA_HOME="$c2/data" SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy \
    "$BINARY" --user-dir "$c2/user" --no-dialog 2>&1) || rc=$?
[ "$rc" -eq 3 ]
printf '%s\n' "$out" | grep -Fq "needs your game cartridge data"

echo "test_packs_no_first_run: ok"
