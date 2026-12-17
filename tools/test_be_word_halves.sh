#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Verify by-meaning word-half readers and ban __BYTE_ORDER__ or big-endian byte/halfword indexing outside LIBAUDIO.
set -eu

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
ROOT=$(CDPATH= cd -- "$HERE/.." && pwd -P)
GAME="$ROOT/code/game"

# 1. Rewritten readers check.
t="$GAME/src/AI/DEVICES/MOVINGAI/TRIGGERED_UPDATETRIGGEREDMOTION.c"
for m in 0x42 0x22 0x82; do
    grep -Fq "(segmentNode->flags & $m) == $m" "$t"
done
! grep -Fq 'flags.word' "$t"
! grep -Fq 'flags.half' "$t"
grep -Fq 'u16 flags; /* 0x14 m_wFlags */' "$GAME/include/RENDER/MOVINGAI.H"
grep -Fq 'u16 idleAnimFlags; /* 0x16 m_wIdleAnimFlags */' "$GAME/include/RENDER/MOVINGAI.H"

grep -Fq '(trigger->flags.bytes.state & 0x11) == 0x10' "$GAME/src/ENGINE/LINK/LINK_DISPATCHMATCHINGTRIGGERS.c"
grep -Fq '((node->flags & 3) == 2)' "$GAME/src/ENGINE/SETN64/SETN64.c"
grep -Fq '(u16)(point->attributes >> 16)' "$GAME/include/COMMON/NAVIGATION_GRAPH.H"
grep -Fq 'return (u16)point->attributes;' "$GAME/include/COMMON/NAVIGATION_GRAPH.H"
grep -Fq 'hFirst = (u16)(mode->comRegs.hStart >> 16);' "$GAME/src/FRONTEND/SCREEN.c"
grep -Fq 'baseFloatBits = (s32) ((u32) packedRange & 0xFFFF0000);' "$GAME/src/ENGINE/MATTABLE/MATTABLE.c"
grep -Fq 'opcode = (u8)(commands[0] >> 24);' "$GAME/src/ENGINE/UNICOL/POLYCOL/POLYCOL_TRACEMESHTRIANGLE.c"
[ "$(grep -Fc '(u8)field->value;' "$GAME/src/MENU/PAK/OPTION/OPTION.c")" -eq 8 ]

# 2. Source gate over code/game excluding src/LIBAUDIO.
tmp=$(mktemp)
trap 'rm -f -- "$tmp"' EXIT
find "$GAME" -path "$GAME/src/LIBAUDIO" -prune -o -type f \( -name '*.c' -o -name '*.C' -o -name '*.h' -o -name '*.H' \) -print > "$tmp"

bo=$(xargs grep -Fl '__BYTE_ORDER__' < "$tmp" || true)
if [ -n "$bo" ]; then
    printf 'FAIL: __BYTE_ORDER__ conditional found:\n%s\n' "$bo" >&2
    exit 1
fi

idx_hits=$(xargs grep -En '\([[:space:]]*\([[:space:]]*(u8|s8|char|unsigned char|signed char|u16|s16|unsigned short|short)[[:space:]]*\*[[:space:]]*\)[[:space:]]*&[^;\[\]]*\)[[:space:]]*\[[[:space:]]*[1-9][[:space:]]*\]' < "$tmp" | grep -v 'actionReady' || true)
if [ -n "$idx_hits" ]; then
    printf 'FAIL: big-endian byte/halfword indexing found:\n%s\n' "$idx_hits" >&2
    exit 1
fi

echo "be word halves: ok"
