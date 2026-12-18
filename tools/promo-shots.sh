#!/bin/sh
# Captures the four promotional 1920x1080 PNGs of the port from the built harness binary: the title screen, the native
# bindings (Control Options) menu, 1 player combat with the HUD and 4 player split screen combat, then one contact sheet.
#
# Usage: tools/promo-shots.sh <harness binary> <ROM> <screenshots dir> <work dir>
#
# The harness's scripted pads run only in a live run (the --capture mode takes no pad input), so each shot is one live run
# in a virtual X display, grabbed once the run's own log shows the wanted screen and a settle time has passed.
# The two gameplay shots run the catalog's own scenarios (split-1p-hopeless, split-4p-hopeless) with their built in steps,
# so the match starts the way a player starts it. Never pass --harness-steps for them: words replace the scenario's steps.
# The two menu shots use step words that walk the menus the way the catalog's menus scenario does.
# Each shot is verified from the log (the screen owner it ended on, or a match in play) and the set is refused when any
# two pictures are identical or nearly so. The work dir takes the logs and the ROM extract and must stay outside every
# repository. It needs Xvfb, ffmpeg and ffprobe.
set -eu

[ $# -eq 4 ] || { sed -n '2,14p' "$0" >&2; exit 2; }
BIN=$1
ROM=$2
OUT=$3
WORK=$4

# Screen owners of the frontend, as harness_catalog.h names them.
OWNER_MAIN_MENU=3
OWNER_QUICKPLAY_NOTICE=25
OWNER_OPTIONS=20001
OWNER_CONTROLS=20004
OWNER_GAME_BINDINGS=20003
# Two pictures closer than this many dB of PSNR count as the same screen.
SAME_DB=35
# Seconds a screen is left to settle after the log shows it, and the most a run may take to show it.
SETTLE_MENU=4
SETTLE_PLAY=6 # the scenario's combat measure ends the run about 20 s after the match starts, so grab inside it
RUN_LIMIT=900

# The main menu rows are Trials, Multiplayer, Player Stats, Options. Options opens on its first row and its Control Options
# row is two down.
BINDINGS_STEPS="owner=$OWNER_MAIN_MENU idle=60 press=DD press=DD press=DD press=A owner=$OWNER_OPTIONS idle=40 press=DD press=DD press=A owner=$OWNER_CONTROLS idle=60 press=DD press=DD press=A owner=$OWNER_GAME_BINDINGS idle=200000"
# Control Options lists Select Players, Configure Input Devices, Game Bindings and Go Back: the last steps open Game Bindings,
# the port's native bindings page, screen owner 20003.
TITLE_STEPS="owner=$OWNER_MAIN_MENU idle=200000"

fail() {
    echo "promo-shots: FAIL: $*" >&2
    exit 1
}

command -v ffmpeg >/dev/null && command -v ffprobe >/dev/null || fail "ffmpeg and ffprobe are needed"
command -v Xvfb >/dev/null || fail "Xvfb is needed"
[ -x "$BIN" ] || fail "no harness binary at the first argument"
[ -f "$ROM" ] || fail "no ROM at the second argument"
mkdir -p "$OUT" "$WORK"
for old in title bindings 1p-combat 4p-split; do rm -f "$OUT/monkeywars-v1.0.18-$old.png"; done
rm -f "$OUT/contact-sheet-v1.0.18.png"

# owners <log>: every screen owner the run reported, in order, on one line.
owners() {
    sed -n 's/^boot-options: menu owner \(-\{0,1\}[0-9]*\)$/\1/p' "$1" | tr '\n' ' '
}

# size_of <png>: width and height of a picture.
size_of() {
    ffprobe -v error -select_streams v:0 -show_entries stream=width,height -of csv=p=0 "$1"
}

# live_grab <name> <scenario> <steps or empty> <wanted: an owner number, or play> <settle seconds>
# One live run in its own X display. The grab waits for the log line that shows the wanted screen, never for a timer alone.
live_grab() {
    name=$1 scenario=$2 steps=$3 want=$4 settle=$5
    log="$WORK/$name.log"
    user="$WORK/user-$name"
    ppm="$WORK/$name.png"
    rm -rf "$user" "$ppm"
    mkdir -p "$user"
    : >"$log"
    num=$((100 + $$ % 800))
    Xvfb ":$num" -screen 0 1920x1080x24 -nolisten tcp >"$WORK/$name.xvfb.log" 2>&1 &
    xvfb=$!
    game=
    trap 'kill $game $xvfb 2>/dev/null || true' EXIT INT TERM
    if [ -n "$steps" ]; then
        DISPLAY=":$num" SDL_VIDEODRIVER=x11 timeout "$RUN_LIMIT" "$BIN" --harness "$scenario" --harness-steps "$steps" \
            --rom "$ROM" --user-dir "$user" --no-dialog --window 1920x1080 >"$log" 2>&1 &
    else
        DISPLAY=":$num" SDL_VIDEODRIVER=x11 timeout "$RUN_LIMIT" "$BIN" --harness "$scenario" \
            --rom "$ROM" --user-dir "$user" --no-dialog --window 1920x1080 >"$log" 2>&1 &
    fi
    game=$!
    if [ "$want" = play ]; then
        # The Quickplay notice, then the gameplay activity after it (the boot also reports one before the menu).
        tail -n +1 -F --pid="$game" "$log" 2>/dev/null | sed -u -n "/^boot-options: menu owner $OWNER_QUICKPLAY_NOTICE\$/,\$p" |
            grep -m 1 -q '^crash: activity: in gameplay' || { kill "$game" "$xvfb" 2>/dev/null; fail "$name: the match never started, see $log"; }
    else
        tail -n +1 -F --pid="$game" "$log" 2>/dev/null | grep -m 1 -q "^boot-options: menu owner $want\$" ||
            { kill "$game" "$xvfb" 2>/dev/null; fail "$name: owner $want never showed, owners seen: $(owners "$log"), see $log"; }
    fi
    # The settle time is an explicit value: the screen's whoosh, or the warm up of the combat, plays out in it.
    ffmpeg -loglevel error -y -f x11grab -video_size 1920x1080 -i ":$num" -frames:v 1 -ss "$settle" "$ppm" ||
        { kill "$game" "$xvfb" 2>/dev/null; fail "$name: the grab failed"; }
    kill "$game" "$xvfb" 2>/dev/null || true
    wait 2>/dev/null || true
    trap - EXIT INT TERM
    seen=$(owners "$log")
    last=${seen% }
    last=${last##* }
    if [ "$want" != play ] && [ "$last" != "$want" ]; then
        fail "$name: the grab ended on owner ${last:-none}, wanted $want, owners seen: $seen"
    fi
    png="$OUT/monkeywars-v1.0.18-$name.png"
    cp "$ppm" "$png"
    [ "$(size_of "$png")" = "1920,1080" ] || fail "$name is not 1920x1080"
    echo "promo-shots: $name ok (owners seen: $seen)"
}

live_grab title menus "$TITLE_STEPS" "$OWNER_MAIN_MENU" "$SETTLE_MENU"
live_grab bindings menus "$BINDINGS_STEPS" "$OWNER_GAME_BINDINGS" "$SETTLE_MENU"
live_grab 1p-combat split-1p-hopeless "" play "$SETTLE_PLAY"
live_grab 4p-split split-4p-hopeless "" play "$SETTLE_PLAY"

A="$OUT/monkeywars-v1.0.18-title.png"
B="$OUT/monkeywars-v1.0.18-bindings.png"
C="$OUT/monkeywars-v1.0.18-1p-combat.png"
D="$OUT/monkeywars-v1.0.18-4p-split.png"

# No two shots may be the same picture: identical files, or a PSNR of the pair above the same-screen bound.
for first in "$A" "$B" "$C" "$D"; do
    for second in "$A" "$B" "$C" "$D"; do
        [ "$first" \< "$second" ] || continue
        cmp -s "$first" "$second" && fail "$first and $second are identical"
        score=$(ffmpeg -hide_banner -i "$first" -i "$second" -lavfi psnr -f null - 2>&1 | sed -n 's/.*average:\([a-z0-9.]*\).*/\1/p' | tail -n 1)
        [ -n "$score" ] || fail "no PSNR for $first and $second"
        case "$score" in
        inf) fail "$first and $second are identical" ;;
        *) [ "$(echo "$score $SAME_DB" | awk '{print ($1 > $2) ? 1 : 0}')" = 0 ] || fail "$first and $second are the same screen, PSNR $score dB" ;;
        esac
    done
done

# One downsized contact sheet, two by two: title, bindings, 1P combat, 4P split.
SHEET="$OUT/contact-sheet-v1.0.18.png"
ffmpeg -loglevel error -y -i "$A" -i "$B" -i "$C" -i "$D" -filter_complex \
    "[0:v]scale=640:360[a];[1:v]scale=640:360[b];[2:v]scale=640:360[c];[3:v]scale=640:360[d];[a][b][c][d]xstack=inputs=4:layout=0_0|w0_0|0_h0|w0_h0" \
    "$SHEET" || fail "the contact sheet could not be written"
echo "promo-shots: four distinct shots and $SHEET written"
