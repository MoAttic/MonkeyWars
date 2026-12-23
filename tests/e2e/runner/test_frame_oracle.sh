#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The pacing oracle. The game boots twice on the runner variant and runs to retrace 600. Each run prints the hash of what the
# game had reached and drawn at every tick: the retrace, the graphics tasks, the draw commands and the audio blocks. The two
# must be equal, and equal to the recorded golden, so a change of pace, a dropped frame, or a task that runs early or late
# cannot pass unseen. Run it with a user ROM:
#   test_frame_oracle.sh --runner BIN --rom ROM --golden FILE --work DIR [--record]
# --record writes the hash of this build as the new golden instead of comparing.
# --scenario NAME runs a runner scenario of the live loop to its end instead of the 600 retrace capture, and hashes the
# whole run. Use one golden file per scenario.
# The retrace run uses the null video path (RAGE_NULL_VIDEO): the game's logic is the same, so no GPU device is made and no
# picture is drawn or uploaded. A scenario run counts the frames it presents, so it draws them.
set -eu
# A hung run must fail, not hold the worker: each run has this many seconds. A scenario run plays the live loop with its
# pictures drawn, so it gets longer than the retrace run.
LIMIT=${FRAME_ORACLE_LIMIT:-120}
SCENARIO_LIMIT=${FRAME_ORACLE_SCENARIO_LIMIT:-450}

BIN=""; ROM=""; GOLDEN=""; WORK=""; RECORD=0; SCENARIO=""
while [ "$#" -gt 0 ]; do
    case "$1" in
        --runner) BIN=$2; shift 2 ;;
        --rom) ROM=$2; shift 2 ;;
        --golden) GOLDEN=$2; shift 2 ;;
        --work) WORK=$2; shift 2 ;;
        --record) RECORD=1; shift ;;
        --scenario) SCENARIO=$2; shift 2 ;;
        *) echo "unknown option: $1" >&2; exit 2 ;;
    esac
done
[ -n "$BIN" ] && [ -n "$ROM" ] && [ -n "$GOLDEN" ] && [ -n "$WORK" ] || {
    echo "usage: test_frame_oracle.sh --runner BIN --rom ROM --golden FILE --work DIR [--record]" >&2
    exit 2
}

mkdir -p "$WORK"
# A scenario run of the live loop: the runner plays its script to the end and prints the hash at the window close.
run_scenario() {
    tag=$1
    rm -rf "$WORK/user-$tag"
    mkdir -p "$WORK/user-$tag"
    SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy timeout "$SCENARIO_LIMIT" "$BIN" --runner "$SCENARIO" --runner-report "$WORK/$tag.json" \
        +set r_windowWidth 1920 +set r_windowHeight 1080 --rom "$ROM" --user-dir "$WORK/user-$tag" \
        > "$WORK/$tag.out" 2> "$WORK/$tag.err" || {
        tail -n 5 "$WORK/$tag.err" >&2
        echo "FAIL: the scenario run $tag did not finish" >&2
        exit 1
    }
    grep -o 'frame hash live retrace=[0-9]* hash=[0-9a-f]* lines=[0-9]*' "$WORK/$tag.err" | tail -n 1
}
run() {
    tag=$1
    if [ -n "$SCENARIO" ]; then run_scenario "$tag"; return; fi
    rm -rf "$WORK/user-$tag"
    mkdir -p "$WORK/user-$tag"
    RAGE_NULL_VIDEO=1 SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy timeout "$LIMIT" "$BIN" --rom "$ROM" --user-dir "$WORK/user-$tag" \
        +set r_windowWidth 1920 +set r_windowHeight 1080 --retrace 600 >"$WORK/$tag.out" 2> "$WORK/$tag.err" || {
        tail -n 5 "$WORK/$tag.err" >&2
        echo "FAIL: the retrace run $tag did not finish" >&2
        exit 1
    }
    grep -o 'frame hash retrace=600 hash=[0-9a-f]* lines=[0-9]*' "$WORK/$tag.err" | tail -n 1
}

first=$(run one)
second=$(run two)
[ -n "$first" ] || { echo "FAIL: no frame hash line in the first run" >&2; exit 1; }
if [ "$first" != "$second" ]; then
    echo "FAIL: two runs of the same build differ: [$first] and [$second]" >&2
    exit 1
fi
if [ "$RECORD" -eq 1 ]; then
    printf '%s\n' "$first" > "$GOLDEN"
    echo "recorded: $first"
    exit 0
fi
[ -f "$GOLDEN" ] || { echo "FAIL: no golden at $GOLDEN; record one with --record" >&2; exit 1; }
want=$(cat "$GOLDEN")
if [ "$first" != "$want" ]; then
    echo "FAIL: the pacing moved. golden [$want] got [$first]" >&2
    exit 1
fi
echo "frame oracle ok: $first"
