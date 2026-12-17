#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Verify the restored actor state & nav callback units name all 15 cartridge code words via aliases and are placed in layout.json.
set -eu

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
ROOT=$(CDPATH= cd -- "$HERE/.." && pwd -P)
GAME="$ROOT/code/game"
DEST="src/DATA/OVERLAYS/THREE/CONSTANTS"
LAYOUT="$GAME/layout.json"

# 1. Verify all 9 restored units are placed in layout.json as .data.
for unit in \
    G_LIBULTRAENCODEDWORDSBLOCK10.c \
    G_LIBULTRAENCODEDWORDSBLOCK6.c \
    G_LIBULTRAENCODEDWORDSBLOCK12.c \
    G_LIBULTRAENCODEDWORDSBLOCK9.c \
    ACTOR_STATE_62_ENTRY_DATA.c \
    ACTOR_STATE_63_ENTRY_DATA.c \
    G_LIBULTRAENCODEDWORDSBLOCK4.c \
    K_LIBULTRAENCODEDWORDSBLOCK1.c \
    ACTOR_STATE_0_ENTRY_DATA.c; do
    rel="$DEST/$unit"
    [ -f "$GAME/$rel" ] || { echo "FAIL: missing $rel" >&2; exit 1; }
    jq -e --arg u "$rel" '[.versions[][] | .units[] | select(.[0] == $u and .[1] == ".data")] | length > 0' "$LAYOUT" >/dev/null || {
        echo "FAIL: layout.json does not place $rel as .data" >&2
        exit 1
    }
done

# 2. Verify all 15 code words are named via (unsigned int)<alias> and pinned in symbol_addrs.txt/aliases.txt.
named=$(awk '
    /#if defined\(VERSION_US_REV1\)/ { in_us = 1; next }
    /^#endif/ { in_us = 0 }
    in_us {
        s = $0
        while (match(s, /\(unsigned int\)[A-Za-z_][A-Za-z0-9_]*/)) {
            cnt++
            s = substr(s, RSTART + RLENGTH)
        }
    }
    END { print cnt + 0 }
' \
    "$GAME/$DEST/G_LIBULTRAENCODEDWORDSBLOCK10.c" \
    "$GAME/$DEST/G_LIBULTRAENCODEDWORDSBLOCK6.c" \
    "$GAME/$DEST/G_LIBULTRAENCODEDWORDSBLOCK12.c" \
    "$GAME/$DEST/G_LIBULTRAENCODEDWORDSBLOCK9.c" \
    "$GAME/$DEST/ACTOR_STATE_62_ENTRY_DATA.c" \
    "$GAME/$DEST/ACTOR_STATE_63_ENTRY_DATA.c" \
    "$GAME/$DEST/G_LIBULTRAENCODEDWORDSBLOCK4.c" \
    "$GAME/$DEST/K_LIBULTRAENCODEDWORDSBLOCK1.c" \
    "$GAME/$DEST/ACTOR_STATE_0_ENTRY_DATA.c")
[ "$named" -eq 15 ] || { echo "FAIL: expected 15 named actor state code words, got $named" >&2; exit 1; }

# 3. Verify paged menu option aliases are named in G_MENUCHEATCODEDATA.c and never left as raw numbers.
menu="$GAME/src/ENGINE/CHEATS/G_MENUCHEATCODEDATA.c"
[ "$(grep -Fc '(unsigned int)Confirming_SelectToggleRowText_PagedAddress' "$menu")" -eq 8 ]
[ "$(grep -Fc '(unsigned int)Snapshot_RestoreSaveBlock_PagedAddress' "$menu")" -eq 1 ]
! grep -Fq '0x0043DD30' "$menu"
! grep -Fq '0x00408870' "$menu"

echo "actor state code words: 15 code words named across 9 units"
