#!/bin/sh
# Records one promotional gameplay video of the port from the built harness binary, live in a virtual X display.
#
# Usage: tools/promo-video.sh <harness binary> <ROM> <out.mp4> <work dir> <WxH> <fps> <seconds> <skip seconds> [scenario]
#   Galaxy S21 Ultra, landscape, 60 FPS, 40 s of which the first 25 s are the menus and the load:
#   tools/promo-video.sh <binary> <ROM> out.mp4 <work dir> 3200x1440 60 65 25 split-1p-hopeless
#
# The scenario plays itself from the main menu into active combat (the catalog's own steps). The recording runs for the
# given seconds, the skip drops the menu and load time from the front, and the clip is encoded as H.264. The recorded
# frames per second are measured from the clip and the run is refused when the clip falls under 95 percent of the asked
# rate: a software renderer may not hold the rate at a large size, and a clip below it is not a 60 FPS clip.
# The work dir takes the log, the ROM extract and the raw recording and must stay outside every repository.
set -eu

[ $# -ge 8 ] || { sed -n '2,5p' "$0" >&2; exit 2; }
BIN=$1
ROM=$2
OUT=$3
WORK=$4
SIZE=$5
FPS=$6
SECONDS_TOTAL=$7
SKIP=$8
SCENARIO=${9:-split-1p-hopeless}

fail() {
    echo "promo-video: FAIL: $*" >&2
    exit 1
}

[ -x "$BIN" ] || fail "no harness binary at the first argument"
[ -f "$ROM" ] || fail "no ROM at the second argument"
command -v Xvfb >/dev/null || fail "Xvfb is needed"
command -v ffmpeg >/dev/null || fail "ffmpeg is needed"
mkdir -p "$WORK"
rm -rf "$WORK/user" "$WORK/raw.mkv" "$WORK/game.log"
mkdir -p "$WORK/user"

DISPLAY_NUM=$((90 + $$ % 100))
Xvfb ":$DISPLAY_NUM" -screen 0 "${SIZE}x24" -nolisten tcp >"$WORK/xvfb.log" 2>&1 &
XVFB=$!
GAME=
trap 'kill $GAME $XVFB 2>/dev/null || true' EXIT INT TERM

DISPLAY=":$DISPLAY_NUM" SDL_VIDEODRIVER=x11 timeout "$((SECONDS_TOTAL + 120))" "$BIN" --harness "$SCENARIO" --rom "$ROM" \
    --user-dir "$WORK/user" --no-dialog --window "$SIZE" >"$WORK/game.log" 2>&1 &
GAME=$!

ffmpeg -hide_banner -loglevel error -y -f x11grab -framerate "$FPS" -video_size "$SIZE" -i ":$DISPLAY_NUM" \
    -t "$SECONDS_TOTAL" -c:v libx264 -preset ultrafast -crf 18 "$WORK/raw.mkv" || fail "the recording failed"

ffmpeg -hide_banner -loglevel error -y -ss "$SKIP" -i "$WORK/raw.mkv" -c:v libx264 -preset slow -crf 18 -pix_fmt yuv420p \
    -r "$FPS" -an "$OUT" || fail "the encode failed"

# Measured rate: frames the recording got in the kept seconds, counting only frames that differ from the one before.
KEPT=$((SECONDS_TOTAL - SKIP))
FRAMES=$(ffmpeg -hide_banner -i "$OUT" -vf mpdecimate -f null - 2>&1 | sed -n 's/.*frame= *\([0-9][0-9]*\).*/\1/p' | tail -n 1)
[ -n "$FRAMES" ] || fail "the clip's frames could not be counted"
MEASURED=$((FRAMES / KEPT))
echo "promo-video: $OUT $SIZE, $FRAMES distinct frames in $KEPT s, $MEASURED distinct frames per second, asked $FPS"
[ "$((MEASURED * 100))" -ge "$((FPS * 95))" ] || fail "the game drew $MEASURED distinct frames per second, under 95 percent of $FPS"
