#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Run the poll-9036 animation data through the production weighted picker.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
SOURCE="$ROOT"
WORK=""
CC="${CC:-cc}"

while [ $# -gt 0 ]; do
    case "$1" in
        --work) WORK="$2"; shift 2 ;;
        --source) SOURCE="$2"; shift 2 ;;
        --compiler) CC="$2"; shift 2 ;;
        *) echo "unknown arg: $1" >&2; exit 2 ;;
    esac
done
[ -n "$WORK" ] || WORK=$(mktemp -d "${TMPDIR:-/tmp}/weighted-anim.XXXXXX")
mkdir -p "$WORK"
GAME="$SOURCE/code/game"

extract_fn() {
    awk -v fn="$2" '
    !on && index($0, fn "(") { on = 1; depth = 0; saw_open = 0 }
    on {
        print
        n = length($0)
        for (i = 1; i <= n; i++) {
            c = substr($0, i, 1)
            if (c == "{") { depth++; saw_open = 1 }
            else if (c == "}") depth--
        }
        if (saw_open && depth == 0) exit
    }
    ' "$1"
}

SRC="$WORK/weighted_animation.c"
{
    cat <<'EOF'
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
typedef int16_t s16; typedef uint16_t u16; typedef int32_t s32;
#define VERSION_US_REV1 1
EOF
    awk '
        index($0, "struct WeightedTable {") { on = 1 }
        on { print; if (index($0, "};")) exit }
    ' "$GAME/include/COMMON/LISTHEADER.H"
    printf 'typedef struct WeightedTable WeightedTable;\n'
    awk '
        index($0, "#if defined(VERSION_US_REV1)") { on = 1 }
        on { print; if (index($0, "#endif")) exit }
    ' "$GAME/src/AI/PLAYERAI/OPTIONENABLED/PLAYERAI_INITIALIZEPLAYERHEALTH_DATA.c"
    cat <<'EOF'
static uint32_t seed; static unsigned draws, probes;
s32 Graphu64_NextRandom(void) {
    seed = seed * 0xA84A5B53u + 0x58348C2Du; ++draws;
    return ((seed << 16) | (seed >> 16)) & 0x7fffffffu;
}
static int expected_kind, replay_slice;
s32 Gobjinst_ChooseAnimationVariant(void *actor, s32 kind, s32 excluded) {
    (void)actor; (void)excluded;
    if (replay_slice) {
        if (kind != 20210) return -1;
    } else if (kind != expected_kind + (int)probes * 10) return -1;
    ++probes; Graphu64_NextRandom(); return probes - 1;
}
EOF
    extract_fn "$GAME/src/ENGINE/LISTS/LISTS.c" Lists_ClearWeightedTable
    extract_fn "$GAME/src/ENGINE/LISTS/LISTS.c" Lists_AppendWeightedEntry
    extract_fn "$GAME/src/ENGINE/LISTS/LISTS.c" Lists_ChooseWeightedTableEntry
    extract_fn "$GAME/src/ENGINE/INSTANCE/GOBJINST/GOBJINST_BUILDACTORTRANSFORM.c" Gobjinst_ChooseAvailableAnimationKind
    cat <<'EOF'
int main(void) {
    const unsigned char *data = (const unsigned char *)&g_playerWeightedAnimationChoices;
    const int bases[] = {20210, 20510};
    const int offsets[] = {12, 52};
    if (sizeof(g_playerWeightedAnimationChoices) != 72 || sizeof(WeightedTable) != 104) return 1;
    for (unsigned c = 0; c < 2; ++c) {
        const s16 *table = (const s16 *)(data + offsets[c]);
        for (int i = 0; i < 4; ++i)
            if (table[2*i] != bases[c] + i*10 || table[2*i+1] != 10) return 2;
        if (table[8] != -1 || table[9] != 0) return 3;
        seed = 0x12345678u; draws = probes = 0; expected_kind = bases[c];
        s16 chosen = Gobjinst_ChooseAvailableAnimationKind(NULL, (s16 *)table, 0);
        if (chosen != bases[c] + 30 || seed != 0x9b402f8du || draws != 5 || probes != 4) {
            fprintf(stderr, "selected=%d seed=%08x draws=%u probes=%u\n", chosen, seed, draws, probes);
            return 4;
        }
    }
    replay_slice = 1; probes = draws = 0; seed = 0x42d84c39u;
    if (Gobjinst_ChooseAvailableAnimationKind(NULL, (s16 *)(data + 12), 0) != 20210 ||
        probes != 1 || draws != 2 || seed != 0x75799a5u) return 5;
    puts("weighted_animation: 3 production-path cases passed");
    return 0;
}
EOF
} > "$SRC"

"$CC" -std=c11 -Wall -Werror "$SRC" -o "$WORK/weighted_animation"
"$WORK/weighted_animation"
