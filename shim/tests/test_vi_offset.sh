#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Replay the recorded controller slice through the real port clock and frame loop.
set -eu

BINARY=""
ROM=""
FIXTURES=""
WORK=""
while [ "$#" -gt 0 ]; do
    case "$1" in
        --binary) BINARY=$2; shift 2 ;;
        --rom) ROM=$2; shift 2 ;;
        --fixtures) FIXTURES=$2; shift 2 ;;
        --work) WORK=$2; shift 2 ;;
        *) echo "unknown option: $1" >&2; exit 2 ;;
    esac
done
[ -f "$BINARY" ] && [ -f "$ROM" ] && [ -d "$FIXTURES" ] && [ -n "$WORK" ] || {
    echo "usage: test_vi_offset.sh --binary EXE --rom ROM --fixtures DIR --work DIR" >&2
    exit 2
}

mkdir -p "$WORK"
movie="$WORK/input.raw"
trace="$WORK/vi.txt"
rm -f -- "$trace"

# Verify oracle and baseline pads agree and emit input.raw for polls 1..310.
jq -r 'select(.k == "poll") | [.poll, (.pad | join(","))] | @tsv' "$FIXTURES/oracle.jsonl" | sort -n > "$WORK/o_pads"
jq -r 'select(.k == "poll") | [.poll, (.pad | join(","))] | @tsv' "$FIXTURES/port.jsonl" | sort -n > "$WORK/p_pads"
cmp -s "$WORK/o_pads" "$WORK/p_pads" || { echo "FAIL: fixture inputs differ" >&2; exit 1; }
[ "$(wc -l < "$WORK/o_pads" | tr -d '[:space:]')" -eq 310 ] || { echo "FAIL: expected 310 polls" >&2; exit 1; }

awk -F'\t' '{
    n = split($2, w, ",")
    out = ""
    for (i = 1; i <= n; i++) {
        v = strtonum(w[i])
        btn = int(v / 65536) % 65536
        sx = int(v / 256) % 256; if (sx >= 128) sx -= 256
        sy = v % 256; if (sy >= 128) sy -= 256
        item = sprintf("%04x %d %d", btn, sx, sy)
        out = (i == 1 ? item : out " " item)
    }
    print out
}' "$WORK/o_pads" > "$movie"

SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy \
    N64C_TAS_PLAY="$movie" N64C_TAS_TRACE="$trace" N64C_TAS_EXIT_AFTER=0 \
    "$BINARY" --rom "$ROM" --no-dialog --cpak off --user-dir "$WORK/user" \
    --fb 284x222 --window 640x480 >"$WORK/port.log" 2>&1

jq -r 'select(.k == "poll") | "\(.poll) \(.vi)"' "$FIXTURES/oracle.jsonl" | sort -n > "$WORK/o_vi"
sort -n "$trace" > "$WORK/a_vi"
cmp -s "$WORK/o_vi" "$WORK/a_vi" || {
    echo "FAIL: VI counts differ from oracle" >&2
    diff -u "$WORK/o_vi" "$WORK/a_vi" | head -20 >&2
    exit 1
}
echo "310 recorded polls match the oracle VI counts"
