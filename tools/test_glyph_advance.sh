#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Verify OnScreen_DrawTextGlyphs pen advance over drawn glyph quad width follows
# the cartridge Menu_GetGlyphAdvance factors at every scale.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
CC="${1:-${CC:-cc}}"
ADV_SRC="$ROOT/code/game/src/MENU/PAK/MENU/MENU_CREATEMENUFROMTEMPLATE.c"
GLY_SRC="$ROOT/code/game/src/ONSCRN/ONSCREEN_DRAWTEXTGLYPHS.c"

# Exercise the actual font table and step with a synthetic character map.
TMP=$(mktemp -d "${TMPDIR:-/tmp}/glyph-advance.XXXXXX")
trap 'rm -rf "$TMP"' EXIT

{
    printf 'typedef int s32; typedef unsigned char u8; typedef float f32;\n'
    awk '
        index($0, "f32 Menu_GetGlyphAdvance") { on = 1 }
        index($0, "f32 Menu_MeasureLine") { on = 0 }
        on && !/^#line/ { print }
    ' "$ADV_SRC"
    printf 'static u8 g_fontAlternateGlyphLookup[256], g_fontGlyphLookup[256];\n'
    awk '
        /^typedef struct/ { on = 1 }
        /^static int validFont/ { on = 0 }
        /^\/\* Icons/ { exit }
        on { print }
    ' "$GLY_SRC"
    cat <<EOF
#include <math.h>
#include <stdio.h>
int main(void) {
    const f32 scales[] = {0.35f, 0.4225f, 1.0f, 2.5f};
    const char glyphs[] = {'M', 'I', 'O', 'W'};
    const double factors[] = {1.2, 0.5, 1.0, 1.0};
    const double pen_unit = 24.0;
    const double tile_width = 32.0;
    for (int s = 0; s < 4; s++) {
        for (int g = 0; g < 4; g++) {
            f32 w = scales[s];
            const u8 pair[] = {(u8)glyphs[g], 'E'};
            f32 advance = glyphStep(pair, 0).advance;
            double pen = (double)(advance * w);
            double ratio = pen / (tile_width * (double)w);
            double want = factors[g] * pen_unit / tile_width;
            if (fabs(ratio - want) > 1e-5) {
                fprintf(stderr, "%c at scale %g: ratio %g != want %g\\n", glyphs[g], (double)w, ratio, want);
                return 1;
            }
        }
    }
    puts("ok pen advance over quad width follows the cartridge factors at every scale");
    return 0;
}
EOF
} > "$TMP/adv.c"

"$CC" -o "$TMP/adv" "$TMP/adv.c" -lm
"$TMP/adv"
