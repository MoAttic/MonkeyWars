#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# End-to-end tests of the game's first-run install flow on ragewars_install_test.
# Every run uses SDL_VIDEODRIVER=offscreen, so no message box or file picker ever opens.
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

# 1. Unknown +set cvar exits 2 with one error line and preserves config.cfg.
u="$WORK/runline/user"
rm -rf -- "$WORK/runline"
mkdir -p "$u/config"
printf 'seta r_fpsUnlock "0"\n' > "$u/config/config.cfg"
printf 'echo "startup marker"\n' > "$u/config/autoexec.cfg"
printf 'echo "session marker"\n' > "$u/config/session.cfg"
rc=0
run_game "$u" +exec session.cfg +set r_runline_nonexistent 1 >"$WORK/runline/out" 2>"$WORK/runline/err" || rc=$?
[ "$rc" -eq 2 ]
[ ! -s "$WORK/runline/out" ]
[ "$(grep -v '^\[info\] ' "$WORK/runline/err")" = "runline: unknown cvar: r_runline_nonexistent" ]
[ "$(cat "$u/config/config.cfg")" = 'seta r_fpsUnlock "0"' ]

# 2. Extract to STORE .pk3 and verify fast path (the staged ROM is retained).
u="$WORK/extract/user"
rm -rf -- "$WORK/extract"
mkdir -p "$WORK/extract"
run_game "$u" --rom "$FIXTURES/good.z64" +quit
pk3="$u/games/ragewars/fake-good.pk3"
[ -f "$pk3" ]
[ ! -e "$u/base/rom.z64" ]
grep -aFq '"size":8388608' "$pk3" || grep -aFq '"size": 8388608' "$pk3"
grep -aFq '"source_order": "z64"' "$pk3"
[ -f "$u/logs/monkeywars.log" ]
cmp -s "$u/roms/good.z64" "$FIXTURES/good.z64"
before=$(stat -c '%Y.%y' "$pk3")
run_game "$u" +quit
after=$(stat -c '%Y.%y' "$pk3")
[ "$before" = "$after" ]
# A pack that is gone or out of date comes back from the retained ROM with no option and no prompt.
rm -f -- "$pk3"
run_game "$u" +quit
[ -f "$pk3" ]
cmp -s "$u/roms/good.z64" "$FIXTURES/good.z64"

# 2b. The read-only extra ROM folder installs a pack and stays as it was.
u="$WORK/extra/user"
rm -rf -- "$WORK/extra"
mkdir -p "$WORK/extra/library"
cp -- "$FIXTURES/good.z64" "$WORK/extra/library/good.z64"
chmod a-w "$WORK/extra/library/good.z64" "$WORK/extra/library"
RAGE_EXTRA_ROM_DIR="$WORK/extra/library" run_game "$u" +quit
[ -f "$u/games/ragewars/fake-good.pk3" ]
[ ! -e "$u/roms/good.z64" ]
cmp -s "$WORK/extra/library/good.z64" "$FIXTURES/good.z64"
chmod u+w "$WORK/extra/library" "$WORK/extra/library/good.z64"

# 3. Zipped ROMs (deflated and stored) extract cleanly to fake-good.pk3.
for kind in zip zipstored; do
    u="$WORK/zip_$kind/user"
    rm -rf -- "$WORK/zip_$kind"
    mkdir -p "$WORK/zip_$kind"
    run_game "$u" --rom "$FIXTURES/$kind.z64" +quit
    [ -f "$u/games/ragewars/fake-good.pk3" ]
    grep -aFq '"source_order": "z64"' "$u/games/ragewars/fake-good.pk3"
    run_game "$u" +quit
done

# 4. Retired legacy base/ layouts report older version, and extracting fresh keeps saves.
u="$WORK/older/user"
rm -rf -- "$WORK/older"
mkdir -p "$u/base" "$u/saves"
printf 'kept save' > "$u/saves/slot1.sav"
printf '{"format": 1}\n' > "$u/base/pack.json"
rc=0
err=$(run_game "$u" +quit 2>&1) || rc=$?
[ "$rc" -eq 3 ]
printf '%s\n' "$err" | grep -Fq "older"
# A text MANIFEST in place of pack.json is also detected as the earlier layout.
rm -f -- "$u/base/pack.json"
printf 'monkeywars-assets 1\n' > "$u/base/MANIFEST"
rc=0
err=$(run_game "$u" +quit 2>&1) || rc=$?
[ "$rc" -eq 3 ]
printf '%s\n' "$err" | grep -Fq "older"
run_game "$u" --rom "$FIXTURES/good.z64" +quit
run_game "$u" +quit
[ -f "$u/games/ragewars/fake-good.pk3" ]
[ "$(cat "$u/saves/slot1.sav")" = 'kept save' ]
# An assets/ tree of an earlier build is untouched.
mkdir -p "$u/assets"
run_game "$u" +quit
[ -d "$u/assets" ]

# 5. v64 and n64 byte orders extract cleanly and record source_order.
for kind in v64 n64; do
    u="$WORK/order_$kind/user"
    rm -rf -- "$WORK/order_$kind"
    mkdir -p "$WORK/order_$kind"
    run_game "$u" --rom "$FIXTURES/$kind.z64" +quit
    grep -aFq "\"source_order\": \"$kind\"" "$u/games/ragewars/fake-good.pk3"
    run_game "$u" +quit
done

# 6. Damage detection and repair on .pk3.
u="$WORK/damage/user"
rm -rf -- "$WORK/damage"
mkdir -p "$WORK/damage"
run_game "$u" --rom "$FIXTURES/good.z64" +quit
pk3="$u/games/ragewars/fake-good.pk3"
[ -f "$pk3" ]
# A launch reads no payload, so a flipped byte past the first local header starts, and --rom extracts the pack again.
printf '\377' | dd of="$pk3" bs=1 seek=60 count=1 conv=notrunc 2>/dev/null
run_game "$u" +quit
run_game "$u" --rom "$FIXTURES/good.z64" +quit
[ "$(od -An -tx1 -j60 -N1 "$pk3" | tr -d ' ')" != ff ]
# A pack cut short has lost its directory, which a launch does see: the retained ROM replaces it.
dd if=/dev/null of="$pk3" bs=1 seek=60 2>/dev/null
run_game "$u" +quit
# With no ROM left the launch says the data is damaged.
rm -rf -- "$u/roms"
dd if=/dev/null of="$pk3" bs=1 seek=60 2>/dev/null
rc=0
err=$(run_game "$u" +quit 2>&1) || rc=$?
[ "$rc" -eq 3 ]
printf '%s\n' "$err" | grep -Fq "Your extracted game data is damaged"
run_game "$u" --rom "$FIXTURES/good.z64" +quit
run_game "$u" +quit

# 7. Interrupted installs leave nothing broken and keep prior .pk3 intact.
for point in 0 1048576 manifest rename; do
    u="$WORK/int_$point/user"
    rm -rf -- "$WORK/int_$point"
    mkdir -p "$WORK/int_$point"
    rc=0
    RAGE_INSTALL_FAIL_AFTER="$point" SDL_VIDEODRIVER=offscreen \
        "$BINARY" --user-dir "$u" --rom "$FIXTURES/good.z64" +quit >/dev/null 2>&1 || rc=$?
    [ "$rc" -eq 9 ]
    rm -rf -- "$u/roms" # the staged ROM would install on the next start
    rc=0
    err=$(run_game "$u" +quit 2>&1) || rc=$?
    [ "$rc" -eq 3 ]
    printf '%s\n' "$err" | grep -Fq "does not include any game data"

    rm -rf -- "$u/roms"
    run_game "$u" --rom "$FIXTURES/alt.z64" +quit
    alt_pk3="$u/games/ragewars/fake-alt.pk3"
    [ -f "$alt_pk3" ]
    old_sum=$(sha256sum "$alt_pk3" | awk '{print $1}')
    rc=0
    RAGE_INSTALL_FAIL_AFTER="$point" SDL_VIDEODRIVER=offscreen \
        "$BINARY" --user-dir "$u" --rom "$FIXTURES/good.z64" +quit >/dev/null 2>&1 || rc=$?
    [ "$rc" -eq 9 ]
    rm -rf -- "$u/roms"
    run_game "$u" +quit
    [ "$(sha256sum "$alt_pk3" | awk '{print $1}')" = "$old_sum" ]
done

# 8. Refused ROMs write no .pk3.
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
    err=$(run_game "$u" --rom "$FIXTURES/$kind.z64" 2>&1) || rc=$?
    [ "$rc" -eq 3 ] || { echo "FAIL: refused $kind returned $rc" >&2; exit 1; }
    printf '%s\n' "$err" | grep -Fq "$needle" || { echo "FAIL: $kind missing '$needle' in: $err" >&2; exit 1; }
    [ ! -f "$u/games/ragewars/fake-good.pk3" ]
done

# 9. A first run without game data points at --rom and never at Setup, which takes no ROM.
u="$WORK/nodlg/user"
rm -rf -- "$WORK/nodlg"
mkdir -p "$WORK/nodlg"
rc=0
err=$(run_game "$u" 2>&1) || rc=$?
[ "$rc" -eq 3 ]
printf '%s\n' "$err" | grep -Fq "does not include any game data"
if printf '%s\n' "$err" | grep -Fq "Setup"; then
    echo "FAIL: the missing data message still sends the player to Setup: $err" >&2
    exit 1
fi
printf '%s\n' "$err" | grep -Fq -- "--rom /path/to/rom.z64"

# 10. XDG_DATA_HOME, portable.txt, RECOMPLAUNCHER_DATA, and --rom= / --user-dir= resolution.
rm -rf -- "$WORK/tree"
mkdir -p "$WORK/tree/xdg" "$WORK/tree/prog" "$WORK/tree/rldata" "$WORK/tree/clioverride"
rc=0
XDG_DATA_HOME="$WORK/tree/xdg" SDL_VIDEODRIVER=offscreen "$BINARY" +quit >/dev/null 2>&1 || rc=$?
[ "$rc" -eq 3 ]
[ -d "$WORK/tree/xdg/monkeywars/logs" ]
[ -d "$WORK/tree/xdg/monkeywars/cache" ]
ln "$BINARY" "$WORK/tree/prog/$(basename "$BINARY")" 2>/dev/null || cp -- "$BINARY" "$WORK/tree/prog/$(basename "$BINARY")"
: > "$WORK/tree/prog/portable.txt"
XDG_DATA_HOME="$WORK/tree/xdg" SDL_VIDEODRIVER=offscreen \
    "$WORK/tree/prog/$(basename "$BINARY")" --rom "$FIXTURES/good.z64" +quit
[ -f "$WORK/tree/prog/user/games/ragewars/fake-good.pk3" ]

# RECOMPLAUNCHER_DATA overrides portable.txt and XDG, accepts --rom=PATH, and prepares standard layout.
rm -rf -- "$WORK/tree/prog/user"
RECOMPLAUNCHER=1 RECOMPLAUNCHER_DATA="$WORK/tree/rldata" XDG_DATA_HOME="$WORK/tree/xdg" SDL_VIDEODRIVER=offscreen \
    "$WORK/tree/prog/$(basename "$BINARY")" "--rom=$FIXTURES/good.z64" +quit
[ -f "$WORK/tree/rldata/games/ragewars/fake-good.pk3" ]
[ -d "$WORK/tree/rldata/cache" ]
[ -d "$WORK/tree/rldata/logs" ]
[ -d "$WORK/tree/rldata/saves" ]
[ -d "$WORK/tree/rldata/config" ]
[ -d "$WORK/tree/rldata/roms" ]
[ -d "$WORK/tree/rldata/mods" ]
[ -d "$WORK/tree/rldata/overrides" ]
[ ! -e "$WORK/tree/prog/user" ]

# Explicit --user-dir=PATH overrides RECOMPLAUNCHER_DATA.
RECOMPLAUNCHER=1 RECOMPLAUNCHER_DATA="$WORK/tree/rldata" SDL_VIDEODRIVER=offscreen \
    "$WORK/tree/prog/$(basename "$BINARY")" "--user-dir=$WORK/tree/clioverride" "--rom=$FIXTURES/good.z64" +quit
[ -f "$WORK/tree/clioverride/games/ragewars/fake-good.pk3" ]
[ -d "$WORK/tree/clioverride/cache" ]

# 11. Command line parsing and --version. Every retired flag is refused with exit 2.
u="$WORK/cli/user"
rm -rf -- "$WORK/cli"
mkdir -p "$WORK/cli"
rc=0
err=$(run_game "$u" "$FIXTURES/good.z64" 2>&1) || rc=$?
[ "$rc" -eq 2 ]
printf '%s\n' "$err" | grep -Fq "the ROM is passed with --rom PATH"
for bad_args in "--capture x.ppm" "--window 640x480" "--retrace 0" "--bogus" "--no-dialog" "--offscreen" "--fps-unlock" \
    "--pak off" "--cpak off" "--verify-assets" "--extract-only"; do
    rc=0
    # shellcheck disable=SC2086
    run_game "$u" $bad_args >/dev/null 2>&1 || rc=$?
    [ "$rc" -eq 2 ]
done
ver=$(run_game "" --version)
printf '%s\n' "$ver" | grep -Fq "supports us-rev1"
printf '%s\n' "$ver" | grep -Fq "supports fake-good"

echo "test_game_install: ok"
