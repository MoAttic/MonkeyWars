#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Artifact smoke test (DESIGN 8.3) against a shipped game executable, with generated fake ROMs (no game data).
# usage: smoke.sh BIN WORK [installer]
# With installer, BIN is MonkeyWars Setup: Shimmy's installer, whose only headless route is --version.
set -eu
BIN=$1
WORK=$2
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$WORK" "$WORK/home"
WORK=$(cd "$WORK" && pwd)
export HOME="$WORK/home"
export XDG_DATA_HOME="$WORK/home/.local/share"
export XDG_CONFIG_HOME="$WORK/home/.config"
FIX="$WORK/fixtures"
cc -std=c11 -O2 "$HERE/make_fixtures.c" -lz -o "$WORK/make_fixtures"
for kind in good v64 n64 pal other-game truncated zip badzip noise; do
    "$WORK/make_fixtures" fake-rom --kind "$kind" --out "$FIX/$kind.z64"
done
fails=0
# expect CODE TEXT ARGS...: exit status CODE and TEXT on stdout or stderr
expect() {
    code=$1 text=$2
    shift 2
    # Give this process its own capture file even if a previous logger is still writing.
    rm -f "$WORK/out"
    set +e
    "$BIN" "$@" >"$WORK/out" 2>&1
    got=$?
    set -e
    if [ "$got" -ne "$code" ] || ! grep -qF -- "$text" "$WORK/out"; then
        echo "FAIL: $* -> exit $got (want $code), '$text' missing:" >&2
        sed 's/^/    /' "$WORK/out" >&2
        fails=$((fails + 1))
    else
        echo "ok: $*"
    fi
}
U="$WORK/user"
rm -rf "$U"
if [ "${3:-}" = installer ]; then
    expect 0 "MonkeyWars installer" --version
    if ldd "$BIN" | grep -q "not found"; then
        ldd "$BIN" >&2
        echo "FAIL: unresolved libraries" >&2
        fails=$((fails + 1))
    fi
    echo "smoke: $fails failures"
    [ "$fails" -eq 0 ]
    exit 0
fi
badzip_runs=1
expect 0 "supports us-rev1" --version
for cart in us de eu eu-x; do
    if ! grep -q "^supports $cart " "$WORK/out"; then
        echo "FAIL: --version does not list $cart" >&2
        fails=$((fails + 1))
    fi
done
missing="does not include any game data"
if "$BIN" --version | grep -q fake-; then echo "FAIL: --version lists a test fixture dump" >&2; fails=$((fails + 1)); fi
expect 3 "$missing" --user-dir "$U" --no-dialog
expect 3 "does not match any known good dump" --user-dir "$U" --no-dialog --rom "$FIX/good.z64"
[ ! -e "$U/base" ] || { echo "FAIL: a refused ROM created base/" >&2; fails=$((fails + 1)); }
expect 3 "does not match any known good dump" --user-dir "$U" --no-dialog --rom "$FIX/pal.z64"
expect 3 "Europe" --user-dir "$U" --no-dialog --rom "$FIX/pal.z64"
expect 3 "does not match any known good dump" --user-dir "$U" --no-dialog --rom "$FIX/v64.z64"
expect 3 "does not match any known good dump" --user-dir "$U" --no-dialog --rom "$FIX/n64.z64"
expect 3 "it is not" --user-dir "$U" --no-dialog --rom "$FIX/other-game.z64"
expect 3 "does not match any known good dump" --user-dir "$U" --no-dialog --rom "$FIX/truncated.z64"
before=$fails
attempt=0
while [ "$attempt" -lt "$badzip_runs" ]; do
    expect 3 "is a damaged zip archive" --user-dir "$U" --no-dialog --rom "$FIX/badzip.z64" >/dev/null
    attempt=$((attempt + 1))
done
echo "badzip: $((fails - before)) failures in $attempt runs"
expect 3 "does not match any known good dump" --user-dir "$U" --no-dialog --rom "$FIX/zip.z64"
expect 3 "not a Nintendo 64 ROM" --user-dir "$U" --no-dialog --rom "$FIX/noise.z64"
expect 2 "the ROM is now passed with --rom PATH" "$FIX/good.z64"
[ ! -e "$U/base" ] || { echo "FAIL: refused ROMs created base/" >&2; fails=$((fails + 1)); }
if ldd "$BIN" | grep -q "not found"; then
    ldd "$BIN" >&2
    echo "FAIL: unresolved libraries" >&2
    fails=$((fails + 1))
fi
echo "smoke: $fails failures"
[ "$fails" -eq 0 ]
