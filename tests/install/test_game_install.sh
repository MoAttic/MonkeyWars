#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# End-to-end tests of the game's first-run install flow on ragewars_install_test.
# Usage: test_game_install.sh BINARY FIXTURES WORK
set -eu

[ "$#" -eq 3 ] || { echo "usage: test_game_install.sh BINARY FIXTURES WORK" >&2; exit 2; }
BINARY=$(CDPATH= cd -- "$(dirname -- "$1")" && pwd -P)/$(basename -- "$1")
FIXTURES=$(CDPATH= cd -- "$2" && pwd -P)
WORK=$3
mkdir -p "$WORK"
WORK=$(CDPATH= cd -- "$WORK" && pwd -P)

run_game() {
    user=$1
    shift
    env -u RAGE_INSTALL_FAIL_AFTER \
        SDL_VIDEODRIVER=offscreen \
        "$BINARY" ${user:+--user-dir "$user"} "$@"
}

# 1. Unknown +set cvar exits 2 with one error line and preserves monkeywars.cfg.
u="$WORK/runline/user"
rm -rf -- "$WORK/runline"
mkdir -p "$u"
printf 'seta r_fpsUnlock "0"\n' > "$u/monkeywars.cfg"
printf 'echo "startup marker"\n' > "$u/autoexec.cfg"
printf 'echo "session marker"\n' > "$u/session.cfg"
rc=0
run_game "$u" --no-dialog +exec session.cfg +set r_runline_nonexistent 1 >"$WORK/runline/out" 2>"$WORK/runline/err" || rc=$?
[ "$rc" -eq 2 ]
[ ! -s "$WORK/runline/out" ]
[ "$(cat "$WORK/runline/err")" = "runline: unknown cvar: r_runline_nonexistent" ]
[ "$(cat "$u/monkeywars.cfg")" = 'seta r_fpsUnlock "0"' ]

# 2. Extract and fast path (v64 of same dump does not rewrite).
u="$WORK/extract/user"
rm -rf -- "$WORK/extract"
mkdir -p "$WORK/extract"
run_game "$u" --rom "$FIXTURES/good.z64" --no-dialog --extract-only
grep -Fq '"size": 8388608' "$u/base/pack.json"
cmp -s "$u/base/rom.z64" "$FIXTURES/good.z64"
[ -f "$u/logs/monkeywars.log" ]
before=$(stat -c '%Y.%y' "$u/base/rom.z64")
run_game "$u" --verify-assets
after=$(stat -c '%Y.%y' "$u/base/rom.z64")
[ "$before" = "$after" ]
run_game "$u" --rom "$FIXTURES/v64.z64" --no-dialog --extract-only
grep -Fq '"source_order": "z64"' "$u/base/pack.json"

# 3. Zipped ROMs (deflated and stored).
for kind in zip zipstored; do
    u="$WORK/zip_$kind/user"
    rm -rf -- "$WORK/zip_$kind"
    mkdir -p "$WORK/zip_$kind"
    run_game "$u" --rom "$FIXTURES/$kind.z64" --no-dialog --extract-only
    cmp -s "$u/base/rom.z64" "$FIXTURES/good.z64"
    grep -Fq '"source_order": "z64"' "$u/base/pack.json"
done

# 4. An older manifest format asks for the ROM again, and extracting it fresh keeps saves.
u="$WORK/older/user"
rm -rf -- "$WORK/older"
mkdir -p "$WORK/older"
run_game "$u" --rom "$FIXTURES/good.z64" --no-dialog --extract-only
mkdir -p "$u/saves"
printf 'kept save' > "$u/saves/slot1.sav"
printf '{"format": 1}\n' > "$u/base/pack.json"
rc=0
err=$(run_game "$u" --verify-assets 2>&1) || rc=$?
[ "$rc" -eq 3 ]
printf '%s\n' "$err" | grep -Fq "older"
[ "$(cat "$u/base/pack.json")" = '{"format": 1}' ]
# A text MANIFEST in place of pack.json is the earlier layout and asks for the ROM again the same way.
rm -f -- "$u/base/pack.json"
printf 'monkeywars-assets 1\n' > "$u/base/MANIFEST"
rc=0
err=$(run_game "$u" --verify-assets 2>&1) || rc=$?
[ "$rc" -eq 3 ]
printf '%s\n' "$err" | grep -Fq "older"
run_game "$u" --rom "$FIXTURES/good.z64" --no-dialog --extract-only
run_game "$u" --verify-assets
cmp -s "$u/base/rom.z64" "$FIXTURES/good.z64"
grep -Fq '"path": "rom.z64"' "$u/base/pack.json"
[ "$(cat "$u/saves/slot1.sav")" = 'kept save' ]
# An assets/ tree of an earlier build is no longer renamed.
mkdir -p "$u/assets"
run_game "$u" --verify-assets
[ -d "$u/assets" ]

# 5. v64 and n64 byte orders extract identical cart bytes.
for kind in v64 n64; do
    u="$WORK/order_$kind/user"
    rm -rf -- "$WORK/order_$kind"
    mkdir -p "$WORK/order_$kind"
    run_game "$u" --rom "$FIXTURES/$kind.z64" --no-dialog --extract-only
    grep -Fq "\"source_order\": \"$kind\"" "$u/base/pack.json"
    cmp -s "$u/base/rom.z64" "$FIXTURES/good.z64"
done

# 6. Damage detection and repair.
u="$WORK/damage/user"
rm -rf -- "$WORK/damage"
mkdir -p "$WORK/damage"
run_game "$u" --rom "$FIXTURES/good.z64" --no-dialog --extract-only
rm -f -- "$u/base/pack.json"
run_game "$u" --verify-assets
[ -f "$u/base/pack.json" ]
# Flip a byte inside rom.z64
printf '\377' | dd of="$u/base/rom.z64" bs=1 seek=12345 count=1 conv=notrunc 2>/dev/null
rc=0
err=$(run_game "$u" --verify-assets 2>&1) || rc=$?
[ "$rc" -eq 3 ]
printf '%s\n' "$err" | grep -Fq "damaged"
rc=0
err=$(run_game "$u" --no-dialog 2>&1) || rc=$?
[ "$rc" -eq 3 ]
printf '%s\n' "$err" | grep -Fq "Your extracted game data is damaged"
run_game "$u" --rom "$FIXTURES/good.z64" --no-dialog --extract-only
run_game "$u" --verify-assets

# 7. Interrupted installs leave nothing broken and keep prior tree intact.
for point in 0 1048576 manifest rename; do
    u="$WORK/int_$point/user"
    rm -rf -- "$WORK/int_$point"
    mkdir -p "$WORK/int_$point"
    rc=0
    RAGE_INSTALL_FAIL_AFTER="$point" SDL_VIDEODRIVER=offscreen \
        "$BINARY" --user-dir "$u" --rom "$FIXTURES/good.z64" --no-dialog --extract-only >/dev/null 2>&1 || rc=$?
    [ "$rc" -eq 9 ]
    rc=0
    err=$(run_game "$u" --verify-assets 2>&1) || rc=$?
    [ "$rc" -eq 3 ]
    printf '%s\n' "$err" | grep -Fq "missing"

    run_game "$u" --rom "$FIXTURES/alt.z64" --no-dialog --extract-only
    old_man=$(cat "$u/base/pack.json")
    rc=0
    RAGE_INSTALL_FAIL_AFTER="$point" SDL_VIDEODRIVER=offscreen \
        "$BINARY" --user-dir "$u" --rom "$FIXTURES/good.z64" --no-dialog --extract-only >/dev/null 2>&1 || rc=$?
    [ "$rc" -eq 9 ]
    run_game "$u" --verify-assets
    [ "$(cat "$u/base/pack.json")" = "$old_man" ]
done

# 8. Newer manifest format refuses.
u="$WORK/newer/user"
rm -rf -- "$WORK/newer"
mkdir -p "$WORK/newer"
run_game "$u" --rom "$FIXTURES/good.z64" --no-dialog --extract-only
printf '{"format": 99}\n' > "$u/base/pack.json"
rc=0
err=$(run_game "$u" --no-dialog 2>&1) || rc=$?
[ "$rc" -eq 3 ]
printf '%s\n' "$err" | grep -Fq "newer"

# 9. Refused ROMs write nothing.
for pair in \
    "pal:does not match any known good dump" \
    "truncated:does not match any known good dump" \
    "other-game:it is not" \
    "badzip:damaged zip archive" \
    "zipmulti:holds 2 files" \
    "zipempty:holds no files" \
    "zipnested:holds another archive" \
    "zipcrc:Could not unpack" \
    "noise:not a Nintendo 64 ROM" \
    "oversize:too large" \
    "missing:Could not read"; do
    kind=${pair%%:*}
    needle=${pair#*:}
    u="$WORK/refuse_$kind/user"
    rm -rf -- "$WORK/refuse_$kind"
    mkdir -p "$WORK/refuse_$kind"
    rc=0
    err=$(run_game "$u" --rom "$FIXTURES/$kind.z64" --no-dialog 2>&1) || rc=$?
    [ "$rc" -eq 3 ] || { echo "FAIL: refused $kind returned $rc" >&2; exit 1; }
    printf '%s\n' "$err" | grep -Fq "$needle" || { echo "FAIL: $kind missing '$needle' in: $err" >&2; exit 1; }
    [ ! -e "$u/base" ]
done

# 10. A first run without game data points at MonkeyWars Setup and --rom.
u="$WORK/nodlg/user"
rm -rf -- "$WORK/nodlg"
mkdir -p "$WORK/nodlg"
rc=0
err=$(run_game "$u" --no-dialog 2>&1) || rc=$?
[ "$rc" -eq 3 ]
printf '%s\n' "$err" | grep -Fq "does not include any game data"
printf '%s\n' "$err" | grep -Fq "Setup"
printf '%s\n' "$err" | grep -Fq -- "--rom /path/to/rom.z64"

# 11. XDG_DATA_HOME, portable.txt, RECOMPLAUNCHER_DATA, and --rom= / --user-dir= resolution.
rm -rf -- "$WORK/tree"
mkdir -p "$WORK/tree/xdg" "$WORK/tree/prog" "$WORK/tree/rldata" "$WORK/tree/clioverride"
rc=0
XDG_DATA_HOME="$WORK/tree/xdg" SDL_VIDEODRIVER=offscreen "$BINARY" --verify-assets >/dev/null 2>&1 || rc=$?
[ "$rc" -eq 3 ]
[ -d "$WORK/tree/xdg/monkeywars/logs" ]
[ -d "$WORK/tree/xdg/monkeywars/cache" ]
ln "$BINARY" "$WORK/tree/prog/$(basename "$BINARY")" 2>/dev/null || cp -- "$BINARY" "$WORK/tree/prog/$(basename "$BINARY")"
: > "$WORK/tree/prog/portable.txt"
XDG_DATA_HOME="$WORK/tree/xdg" SDL_VIDEODRIVER=offscreen \
    "$WORK/tree/prog/$(basename "$BINARY")" --rom "$FIXTURES/good.z64" --no-dialog --extract-only
[ -f "$WORK/tree/prog/user/base/pack.json" ]

# RECOMPLAUNCHER_DATA overrides portable.txt and XDG, accepts --rom=PATH, and prepares cache/logs/saves/config.
rm -rf -- "$WORK/tree/prog/user" "$WORK/tree/prog/base"
RECOMPLAUNCHER=1 RECOMPLAUNCHER_DATA="$WORK/tree/rldata" XDG_DATA_HOME="$WORK/tree/xdg" SDL_VIDEODRIVER=offscreen \
    "$WORK/tree/prog/$(basename "$BINARY")" "--rom=$FIXTURES/good.z64" --no-dialog --extract-only
[ -f "$WORK/tree/rldata/base/pack.json" ]
[ -d "$WORK/tree/rldata/cache" ]
[ -d "$WORK/tree/rldata/logs" ]
[ -d "$WORK/tree/rldata/saves" ]
[ -d "$WORK/tree/rldata/config" ]
[ ! -e "$WORK/tree/prog/user" ]
[ ! -e "$WORK/tree/prog/base" ]

# Explicit --user-dir=PATH overrides RECOMPLAUNCHER_DATA.
RECOMPLAUNCHER=1 RECOMPLAUNCHER_DATA="$WORK/tree/rldata" SDL_VIDEODRIVER=offscreen \
    "$WORK/tree/prog/$(basename "$BINARY")" "--user-dir=$WORK/tree/clioverride" "--rom=$FIXTURES/good.z64" \
    --no-dialog --extract-only
[ -f "$WORK/tree/clioverride/base/pack.json" ]
[ -d "$WORK/tree/clioverride/cache" ]

# 12. Command line parsing and --version.
u="$WORK/cli/user"
rm -rf -- "$WORK/cli"
mkdir -p "$WORK/cli"
rc=0
err=$(run_game "$u" "$FIXTURES/good.z64" 2>&1) || rc=$?
[ "$rc" -eq 2 ]
printf '%s\n' "$err" | grep -Fq "the ROM is now passed with --rom PATH"
for bad_args in "--capture x.ppm" "--window 640" "--retrace 0 --capture x" "--bogus"; do
    rc=0
    # shellcheck disable=SC2086
    run_game "$u" $bad_args >/dev/null 2>&1 || rc=$?
    [ "$rc" -eq 2 ]
done
ver=$(run_game "" --version)
printf '%s\n' "$ver" | grep -Fq "supports us-rev1"
printf '%s\n' "$ver" | grep -Fq "supports fake-good"
help=$(run_game "" --help)
printf '%s\n' "$help" | grep -Fq -- "--capture F --retrace N"
printf '%s\n' "$help" | grep -Fq "composed window picture"

echo "test_game_install: ok"
