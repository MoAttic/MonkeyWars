#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The pacing oracle. A runner scenario plays twice with one pinned random seed and a tick capture (docs/Capture.md), so the
# game steps one tick a picture and waits for its loads, however slow the host is. Two things are compared:
#   the shared random record 600 fixed ticks after the seed: the step, the draws of the host stream and the state of the
#   game's event generator. Every random choice of the match moves it, so a tick that is dropped, run twice or run in
#   another order changes it. The two runs must agree, and agree with the recorded golden.
#   the stills of three match frames. The two runs must draw the same pixels. They are not in the golden, because another
#   graphics driver may round a pixel its own way.
# Run it with a user ROM:
#   test_frame_oracle.sh --runner BIN --scenario NAME --rom ROM --golden FILE --work DIR [--record]
# --record writes the record of this build as the new golden instead of comparing. Use one golden file per scenario.
set -eu
# A hung run must fail, not hold the worker: each run has this many seconds.
LIMIT=${FRAME_ORACLE_LIMIT:-240}
STILLS="30 150 250"

BIN=""; ROM=""; GOLDEN=""; WORK=""; RECORD=0; SCENARIO=""
while [ "$#" -gt 0 ]; do
    case "$1" in
        --runner) BIN=$2; shift 2 ;;
        --scenario) SCENARIO=$2; shift 2 ;;
        --rom) ROM=$2; shift 2 ;;
        --golden) GOLDEN=$2; shift 2 ;;
        --work) WORK=$2; shift 2 ;;
        --record) RECORD=1; shift ;;
        *) echo "unknown option: $1" >&2; exit 2 ;;
    esac
done
[ -n "$BIN" ] && [ -n "$SCENARIO" ] && [ -n "$ROM" ] && [ -n "$GOLDEN" ] && [ -n "$WORK" ] || {
    echo "usage: test_frame_oracle.sh --runner BIN --scenario NAME --rom ROM --golden FILE --work DIR [--record]" >&2
    exit 2
}

mkdir -p "$WORK"
run() {
    tag=$1
    rm -rf "$WORK/user-$tag" "$WORK/shots-$tag"
    mkdir -p "$WORK/user-$tag" "$WORK/shots-$tag"
    SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy timeout "$LIMIT" "$BIN" --runner "$SCENARIO" \
        --runner-report "$WORK/$tag.json" --rom "$ROM" --user-dir "$WORK/user-$tag" +set g_rngSeed 7 \
        +set cl_shotDir "$WORK/shots-$tag" +set cl_matchShots "$(echo "$STILLS" | tr ' ' ',')" \
        > "$WORK/$tag.out" 2> "$WORK/$tag.err" || {
        tail -n 20 "$WORK/$tag.err" >&2
        echo "FAIL: run $tag of $SCENARIO did not pass" >&2
        exit 1
    }
    # One match, one record. A scenario that seats no match or a second one has no single record to compare.
    record=$(grep -E '^rng: step 600 [0-9a-f]{56}$' "$WORK/$tag.err" || true)
    if [ "$(printf '%s\n' "$record" | grep -c .)" -ne 1 ]; then
        echo "FAIL: run $tag of $SCENARIO printed no single random record: [$record]" >&2
        exit 1
    fi
    printf '%s\n' "$record"
}

first=$(run one)
second=$(run two)
if [ "$first" != "$second" ]; then
    echo "FAIL: two runs of the same build differ: [$first] and [$second]" >&2
    exit 1
fi
for tick in $STILLS; do
    still=$(printf 'match_%06d.ppm' "$tick")
    cmp "$WORK/shots-one/$still" "$WORK/shots-two/$still" || {
        echo "FAIL: two runs of the same build draw match frame $tick differently" >&2
        exit 1
    }
done
if [ "$RECORD" -eq 1 ]; then
    printf '%s\n' "$first" > "$GOLDEN"
    echo "recorded: $first"
    exit 0
fi
[ -f "$GOLDEN" ] || { echo "FAIL: no golden at $GOLDEN, record one with --record" >&2; exit 1; }
want=$(cat "$GOLDEN")
if [ "$first" != "$want" ]; then
    echo "FAIL: the pacing moved. golden [$want] got [$first]" >&2
    exit 1
fi
echo "frame oracle ok: $first"
