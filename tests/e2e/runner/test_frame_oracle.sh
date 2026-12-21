#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The scheduler determinism oracle. The game boots twice on the runner variant and runs to retrace 600. Each run prints the
# hash of the guest thread event order. The two must be equal, and equal to the recorded golden, so a worker replaced by a
# native step cannot move a thread or message without this test saying so. Run it with a user ROM:
#   test_sched_oracle.sh --runner BIN --rom ROM --golden FILE --work DIR [--record]
# --record writes the hash of this build as the new golden instead of comparing.
# --scenario NAME runs a runner scenario of the live loop to its end instead of the 600 retrace capture, and hashes the
# whole run. Use one golden file per scenario.
# --game-only compares only the game thread and scheduler thread hash. A change that replaces a
# worker thread moves the full hash by design and must keep those.
# The retrace run uses the null video path (RAGE_NULL_VIDEO): the thread order is the game's logic, so no GPU device is made
# and no picture is drawn or uploaded. A scenario run counts the frames it presents, so it draws them.
set -eu
# A hung scheduler must fail the run, not hold the worker: each run has this many seconds. A scenario run plays the live loop
# with its pictures drawn, so it gets longer than the retrace run.
LIMIT=${SCHED_ORACLE_LIMIT:-120}
SCENARIO_LIMIT=${SCHED_ORACLE_SCENARIO_LIMIT:-450}

BIN=""; ROM=""; GOLDEN=""; WORK=""; RECORD=0; GAME_ONLY=0; SCENARIO=""
while [ "$#" -gt 0 ]; do
    case "$1" in
        --runner) BIN=$2; shift 2 ;;
        --rom) ROM=$2; shift 2 ;;
        --golden) GOLDEN=$2; shift 2 ;;
        --work) WORK=$2; shift 2 ;;
        --record) RECORD=1; shift ;;
        --game-only) GAME_ONLY=1; shift ;;
        --scenario) SCENARIO=$2; shift 2 ;;
        *) echo "unknown option: $1" >&2; exit 2 ;;
    esac
done
[ -n "$BIN" ] && [ -n "$ROM" ] && [ -n "$GOLDEN" ] && [ -n "$WORK" ] || {
    echo "usage: test_sched_oracle.sh --runner BIN --rom ROM --golden FILE --work DIR [--record]" >&2
    exit 2
}

mkdir -p "$WORK"
# A scenario run of the live loop: the runner plays its script to the end and prints the hashes at the window close.
run_scenario() {
    tag=$1
    rm -rf "$WORK/user-$tag"
    mkdir -p "$WORK/user-$tag"
    SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy timeout "$SCENARIO_LIMIT" "$BIN" --runner "$SCENARIO" --runner-report "$WORK/$tag.json" \
        --window 1920x1080 --rom "$ROM" --user-dir "$WORK/user-$tag" --offscreen --no-dialog \
        > "$WORK/$tag.out" 2> "$WORK/$tag.err" || {
        tail -n 5 "$WORK/$tag.err" >&2
        echo "FAIL: the scenario run $tag did not finish" >&2
        exit 1
    }
    grep -o 'sched trace live retrace=[0-9]* hash=[0-9a-f]* lines=[0-9]* game=[0-9a-f]* game_lines=[0-9]*' "$WORK/$tag.err" | tail -n 1
}
run() {
    tag=$1
    if [ -n "$SCENARIO" ]; then run_scenario "$tag"; return; fi
    rm -rf "$WORK/user-$tag"
    mkdir -p "$WORK/user-$tag"
    RAGE_NULL_VIDEO=1 SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy timeout "$LIMIT" "$BIN" --rom "$ROM" --user-dir "$WORK/user-$tag" --no-dialog \
        --window 1920x1080 --retrace 600 --offscreen > "$WORK/$tag.out" 2> "$WORK/$tag.err" || {
        tail -n 5 "$WORK/$tag.err" >&2
        echo "FAIL: the retrace run $tag did not finish" >&2
        exit 1
    }
    line=$(grep -o 'sched trace retrace=600 hash=[0-9a-f]* lines=[0-9]* game=[0-9a-f]* game_lines=[0-9]*' "$WORK/$tag.err" | tail -n 1)
    printf '%s\n' "$line"
}

first=$(run one)
second=$(run two)
[ -n "$first" ] || { echo "FAIL: no scheduler trace line in the first run" >&2; exit 1; }
# a worker thread replaced by a native step moves the raw hash and the line count. Only what the game sees must hold. On a
# live run the resource workers also block in an order that follows host load, so the raw hash is not a repeatable
# measure there and --game-only leaves it out of both the run to run check and the golden.
strip() { printf '%s\n' "$1" | sed 's/ hash=[0-9a-f]* lines=[0-9]*//'; }
full=$first
if [ "$GAME_ONLY" -eq 1 ]; then
    first=$(strip "$first")
    second=$(strip "$second")
fi
if [ "$first" != "$second" ]; then
    echo "FAIL: two runs of the same build differ: [$first] and [$second]" >&2
    exit 1
fi
if [ "$RECORD" -eq 1 ]; then
    printf '%s\n' "$full" > "$GOLDEN"
    echo "recorded: $full"
    exit 0
fi
want=$(cat "$GOLDEN")
if [ "$GAME_ONLY" -eq 1 ]; then
    want=$(strip "$want")
fi
if [ "$first" != "$want" ]; then
    echo "FAIL: the guest thread order moved. golden [$want] got [$first]" >&2
    exit 1
fi
echo "sched oracle ok: $first"
