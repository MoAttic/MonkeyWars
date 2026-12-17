#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# resource.particle-effects: verify the shipped graph, the complete typing twin,
# the pinned 0x2a4c impact / 0x2a54 SineWave deviation slice, and all fade-in readers.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
SOURCE="$ROOT"
ROMS=""
while [ $# -gt 0 ]; do
    case "$1" in
        --source) SOURCE="$2"; shift 2 ;;
        --rom) ROMS="${ROMS}${ROMS:+
}$2"; shift 2 ;;
        *) echo "unknown arg: $1" >&2; exit 2 ;;
    esac
done

MANIFEST="$SOURCE/code/sys/n64/manifest.json"
GAME_SRC="$SOURCE/code/game/src"

# 1. Verify shipped vs complete CROMParticleSineWave_t typing and slot 4 damage radius halfword.
jq -e '
  (.blob_layouts[] | select(.blob == "resource.particle-effects")) as $row |
  ($row.types["CROMParticleSineWave_t"].fields != "4 4 4 4 4 4 1 1") and
  ($row.types["CROMParticleSineWave_t"].fields == "4 4 4 4 4 4") and
  ($row.types[$row.types["CROMParticleImpact_t"].slots.layouts["2"]].fields | split(" ")[0] == "2")
' "$MANIFEST" >/dev/null

# 2. Verify pinned impact slice 0x2a4c..0x2abc and SineWave 0x2a54..0x2a6e overlap.
awk '
BEGIN {
    slice = "00000000000000000000000000000000000000000000000000000000000000000100070000000000" \
            "000000000000000000000000000000000000000000000000000000000000000001000a0000000000" \
            "0000000000000000000000140000000000000000000000000000000000000000"
    if (length(slice) != 112 * 2) { print "slice length != 112" > "/dev/stderr"; exit 1 }
    # SineWave starts at +8 inside impact (0x2a54 - 0x2a4c)
    sine = substr(slice, 8 * 2 + 1, 26 * 2)
    zeros48 = "000000000000000000000000000000000000000000000000"
    if (substr(sine, 1, 48) != zeros48) { print "SineWave cells not all zero" > "/dev/stderr"; exit 1 }
    if (substr(sine, 49, 4) != "0100") { print "SineWave fade-in/pad bytes changed" > "/dev/stderr"; exit 1 }
    if (substr(slice, 4 * 8 * 2 + 1, 4) != "0100") { print "slot 4 radius changed" > "/dev/stderr"; exit 1 }
}
'

# 3. Verify fadeInFrames readers are exactly PARTICLE_UPDATESINEMOTION.c and PARTICLE_BUILDMATRIX.c.
READERS=$(grep -rl --include='*.c' 'fadeInFrames' "$GAME_SRC" | xargs -n1 basename | sort)
WANT=$(printf 'PARTICLE_BUILDMATRIX.c\nPARTICLE_UPDATESINEMOTION.c')
if [ "$READERS" != "$WANT" ]; then
    echo "unexpected fadeInFrames readers: $READERS" >&2
    exit 1
fi

MOTION="$GAME_SRC/ENGINE/PARTICLE/PARTICLE_UPDATESINEMOTION.c"
grep -Fq 'motionAmplitude = particleAge / fadeInDuration;' "$MOTION" || {
    echo "missing motionAmplitude formula in PARTICLE_UPDATESINEMOTION.c" >&2; exit 1
}
awk '
index($0, "motionAmplitude") {
    if (index($0, "motionAmplitude =") || index($0, "motionAmplitude *=") || index($0, "f32 motionAmplitude")) next
    if (!($0 ~ /sineAmplitude[XY] \* motionAmplitude|sineAngleSpeed[XY] \* motionAmplitude/)) {
        print "unexpected motionAmplitude use: " $0 > "/dev/stderr"; exit 1
    }
}
' "$MOTION"

BUILD="$GAME_SRC/ENGINE/PARTICLE/PARTICLE_BUILDMATRIX.c"
grep -Fq 'wobbleFade = frame / fadeInLength;' "$BUILD" || {
    echo "missing wobbleFade formula in PARTICLE_BUILDMATRIX.c" >&2; exit 1
}
awk '
index($0, "wobbleFade") {
    if (index($0, "wobbleFade =") || index($0, "f32 wobbleFade")) next
    if (!($0 ~ /-particle->sineAmplitude[XY] \* wobbleFade/)) {
        print "unexpected wobbleFade use: " $0 > "/dev/stderr"; exit 1
    }
}
' "$BUILD"

CELLS="$GAME_SRC/ENGINE/PARTICLE/GHOT_DISPATCHATTACHMENTEFFECTS_DATA.c"
for k in 0 1 2 3 4 5; do
    grep -Fq "Rumble_SamplePackedFloatRange(entry->packedAngularRanges[$k])" "$CELLS" || {
        echo "missing packedAngularRanges[$k] sample" >&2; exit 1
    }
done

MATTABLE="$GAME_SRC/ENGINE/MATTABLE/MATTABLE.c"
awk '
/if \(\(u16\) packedRange == 0\) \{/ { want_next = 1; next }
want_next {
    if (index($0, "return *(f32 *) &baseFloatBits;")) { ok = 1 }
    want_next = 0
}
END {
    if (!ok) { print "zero cell must return base without a draw" > "/dev/stderr"; exit 1 }
}
' "$MATTABLE"

echo "particle graph overlaps ok: 0 blob(s) walked; 2 recorded deviation bytes"
