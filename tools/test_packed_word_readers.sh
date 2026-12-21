#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Readers of words stored as one native word must extract parts by shift/cast,
# not narrower big-endian address views.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
SOURCE="$ROOT"
while [ $# -gt 0 ]; do
    case "$1" in
        --source) SOURCE="$2"; shift 2 ;;
        *) echo "unknown arg: $1" >&2; exit 2 ;;
    esac
done
GAME="$SOURCE/code/game"

# 1. Material group key: pass is key low byte.
GDMG="$GAME/src/ENGINE/GEOMETRY/GEOMETRY_DRAWMATERIALGROUPS.c"
count=$(grep -Fo 'Geometry_SetupMaterial(GUEST_GET(group->source, void *),(s8)group->key)' "$GDMG" | wc -l | tr -d ' ')
[ "$count" -eq 2 ] || { echo "expected 2 Geometry_SetupMaterial calls with (s8)group->key, got $count" >&2; exit 1; }
if grep -Fq 'Group18' "$GDMG" || grep -Eq -- '->mode([^A-Za-z0-9_]|$)' "$GDMG"; then
    echo "legacy Group18 or ->mode found in GEOMETRY_DRAWMATERIALGROUPS.c" >&2
    exit 1
fi

VIEWS="$GAME/include/COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
if grep -Eq 'Group18|Material18' "$VIEWS"; then
    echo "legacy Group18/Material18 found in GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H" >&2
    exit 1
fi

for name in g_opaqueMaterialGroupTree g_opaqueMaterialGroupList \
            g_translucentMaterialGroupTree g_translucentMaterialGroupList; do
    grep -Fq "extern NodeGeometryGroupModelInstances *${name};" "$VIEWS" || {
        echo "missing extern for $name in views header" >&2; exit 1
    }
    hits=$(grep -rEl --include='*.h' --include='*.H' --include='*.c' --include='*.C' \
        "(^|[^A-Za-z0-9_])extern[^;]*([^A-Za-z0-9_])${name}([^A-Za-z0-9_]|$)" "$GAME" || true)
    if [ "$hits" != "$VIEWS" ]; then
        echo "unexpected extern declarations for $name: $hits" >&2
        exit 1
    fi
done

# 2. Bone translation: element integer halves from packed words.
INSTCOL="$GAME/src/ENGINE/UNICOL/INSTCOL/INSTCOL_PROCESSENTITYCONTACTS.c"
grep -Fq 'center.x = (s16)(bone->upper[6] >> 16);' "$INSTCOL" || { echo "missing center.x shift" >&2; exit 1; }
grep -Fq 'center.y = (s16)bone->upper[6];' "$INSTCOL" || { echo "missing center.y cast" >&2; exit 1; }
grep -Fq 'center.z = (s16)(bone->upper[7] >> 16);' "$INSTCOL" || { echo "missing center.z shift" >&2; exit 1; }
if grep -Fq 'whole[' "$INSTCOL"; then
    echo "legacy whole[] found in INSTCOL_PROCESSENTITYCONTACTS.c" >&2; exit 1
fi
BOX="$GAME/include/COMMON/BOX_CONTACT.H"
if grep -Fq 'BoxContactBone' "$BOX"; then
    echo "legacy BoxContactBone found in BOX_CONTACT.H" >&2; exit 1
fi
grep -Fq 'struct PackedMatrixWords *bones;' "$BOX" || { echo "missing PackedMatrixWords *bones in BOX_CONTACT.H" >&2; exit 1; }

# 3. Navigation point flags: attribute word high half by meaning.
COMBAT="$GAME/src/AI/NAV/COMBAT/COMBAT.c"
ccount=$(grep -Fo 'navigation_point_flags((NavigationPoint *)Portal_GetGraphPoint(routes, route)) & 0x400' "$COMBAT" | wc -l | tr -d ' ')
[ "$ccount" -eq 2 ] || { echo "expected 2 navigation_point_flags checks in COMBAT.c, got $ccount" >&2; exit 1; }
if grep -Fq 'pad[0xC]' "$COMBAT" || grep -Fq -- '->flags & 0x400' "$COMBAT"; then
    echo "legacy pad[0xC] or ->flags & 0x400 in COMBAT.c" >&2; exit 1
fi
if grep -rEq --include='*.c' 'struct[[:space:]]*\{[[:space:]]*char pad\[0x[cC]\];[[:space:]]*unsigned short flags;' "$GAME/src"; then
    echo "private halfword flags view found in code/game/src" >&2; exit 1
fi

# 4. Verify the pinned numeric slices (poll 1807 key, poll 12936 bone, poll 11154 nav word).
awk '
function hex2dec(h,    i, c, v, n) {
    v = 0; h = tolower(h); n = length(h)
    for (i = 1; i <= n; i++) {
        c = substr(h, i, 1)
        v = v * 16 + index("0123456789abcdef", c) - 1
    }
    return v
}
function rev_bytes(hex,    out, i, n) {
    n = length(hex); out = ""
    for (i = n - 1; i >= 1; i -= 2) out = out substr(hex, i, 2)
    return out
}
function s16(v) { return (v >= 32768) ? v - 65536 : v }
function s8(v)  { return (v >= 128)   ? v - 256   : v }
BEGIN {
    # Material group key: low byte 0xff -> s8(-1)
    if (s8(255) != -1) exit 1
    # Bone upper[6], upper[7] from poll 12936: BE fe99000d, ff660001 -> LE words 0d0099fe, 010066ff
    be_u6 = hex2dec("fe99000d"); be_u7 = hex2dec("ff660001")
    le_u6 = hex2dec(rev_bytes("0d0099fe")); le_u7 = hex2dec(rev_bytes("010066ff"))
    if (be_u6 != le_u6 || be_u7 != le_u7) exit 1
    cx = s16(int(be_u6 / 65536)); cy = s16(be_u6 % 65536); cz = s16(int(be_u7 / 65536))
    if (cx != -359 || cy != 13 || cz != -154) { print "bone translation mismatch" > "/dev/stderr"; exit 1 }
    # Nav word 0x00004F4E: high half = 0 (flags), low half = 0x4F4E (has bit 0x400 set)
    nav = hex2dec("00004F4E")
    hi = int(nav / 65536); lo = nav % 65536
    if ((int(hi / 1024) % 2) != 0) exit 1
    if ((int(lo / 1024) % 2) != 1) exit 1
    print "packed word readers: ok"
}
'
