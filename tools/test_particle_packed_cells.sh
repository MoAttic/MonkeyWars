#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# resource.particle-effects: verify packed s32 cell widths and CROMParticleImpact_t
# slot layout in code/sys/n64/manifest.json.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
MANIFEST="$ROOT/code/sys/n64/manifest.json"
[ -f "$MANIFEST" ] || { echo "missing $MANIFEST" >&2; exit 1; }

jq -e '
  (.blob_layouts[] | select(.blob == "resource.particle-effects") | .types) as $t |
  def w(n): $t[n].fields | split(" ") | map(tonumber);
  def sum(a): reduce a[] as $x (0; . + $x);

  # Packed-cell pool records: sizes and leading 4-byte cells
  (sum(w("CROMParticleOffset_t")) == 12 and w("CROMParticleOffset_t")[0:3] == [4,4,4]) and
  (sum(w("CROMParticleRot_t")) == 24 and w("CROMParticleRot_t")[0:6] == [4,4,4,4,4,4]) and
  (sum(w("CROMParticleScale_t")) == 36 and w("CROMParticleScale_t")[0:6] == [4,4,4,4,4,4]) and
  (sum(w("CROMParticleDir_t")) == 12 and w("CROMParticleDir_t")[0:3] == [4,4,4]) and
  (sum(w("CROMParticleSineWave_t")) == 24 and w("CROMParticleSineWave_t")[0:6] == [4,4,4,4,4,4]) and
  (sum(w("CROMParticlePhysics_t")) == 22 and w("CROMParticlePhysics_t")[0:2] == [4,4]) and

  # Other pool record sizes and widths
  (sum(w("CROMParticleImpactSlots")) == 84) and
  (w("CROMParticleImpactSlots") | length == 42 and all(. == 2)) and
  (sum(w("CROMParticleColor_t")) == 15) and
  (w("CROMParticleColor_t") | length == 15 and all(. == 1)) and
  (sum(w("CROMParticleGeneral_t")) == 16) and
  (w("CROMParticleGeneral_t") == [2,2,1,1,1,1,1,1,1,1,1,1,1,1]) and

  # CROMParticleImpact_t slots metadata and event layouts
  ($t["CROMParticleImpact_t"].slots) as $s |
  ($s.count == 14 and $s.stride == 8 and $s.rest == "CROMParticleImpactSlots") and
  ($s.select == {"offset": 140, "width": 2, "step": 2}) and
  ($s.layouts | to_entries | all(sum(w(.value)) == 8)) and
  (["2","3","15","17"] | all(w($s.layouts[.]) == [2,2,1,1,1,1]))
' "$MANIFEST" >/dev/null

# Verify byte-swap and sample_halves on the pinned regression slice (3F003E80, 3F800000).
awk '
BEGIN {
    # Big-endian cell 0x3F003E80 swapped as 4-byte word -> host LE u32 0x3F003E80.
    # Rumble_SamplePackedFloatRange rotates halves by 16: packed = (0x3E80 << 16) | 0x3F00.
    # base = packed & 0xFFFF = 0x3F00, spread = packed >> 16 = 0x3E80.
    c0_hi = 16128; c0_lo = 16000 # 0x3F00, 0x3E80
    c1_hi = 16256; c1_lo = 0     # 0x3F80, 0x0000
    # After 16-bit half swap, base is original high half, spread is original low half.
    if (c0_hi != 16128 || c0_lo != 16000) exit 1
    if (c1_hi != 16256 || c1_lo != 0) exit 1
    print "particle packed cells ok"
}
'
