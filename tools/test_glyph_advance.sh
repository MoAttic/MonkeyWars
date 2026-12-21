#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Verify OnScreen_DrawTextGlyphs pen advance over drawn glyph quad width follows
# the cartridge Menu_GetGlyphAdvance factors at every scale.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
CC="${1:-${CC:-cc}}"
ADV_SRC="$ROOT/code/game/src/MENU/PAK/MENU/MENU_CREATEMENUFROMTEMPLATE.c"
GLY_SRC="$ROOT/code/game/src/ONSCRN/ONSCREEN_DRAWTEXTGLYPHS.c"

# Extract loop and verify x += advance * sx, sx = width once, and Text_DrawTileGridF call.
awk '
index($0, "while (text && (ch = *text)") { in_loop = 1 }
in_loop {
    loop = loop "\n" $0
    if (index($0, "Cache_UnlockResource(0, font);")) in_loop = 0
}
END {
    if (index(loop, "x += advance * sx;") == 0) {
        print "pen no longer moves by advance times quad scale" > "/dev/stderr"; exit 1
    }
    tmp = loop; sx_n = gsub(/sx = width;/, "", tmp)
    if (sx_n != 1 || index(loop, "Text_DrawTileGridF(font, glyph, x, y, sx, sy, 1, rgba, shadow ? -1 : language, ch)") == 0) {
        print "glyph quad is not drawn with the scale the pen uses" > "/dev/stderr"; exit 1
    }
}
' "$GLY_SRC"

PEN_UNIT=$(awk '
/case 0: result = [0-9.]+f/ {
    s = $0; sub(/^.*case 0: result = /, "", s); sub(/f.*$/, "", s); print s; exit
}
' "$GLY_SRC")
[ -n "$PEN_UNIT" ] || { echo "could not find pen_unit in $GLY_SRC" >&2; exit 1; }

TMP=$(mktemp -d "${TMPDIR:-/tmp}/glyph-advance.XXXXXX")
trap 'rm -rf "$TMP"' EXIT

{
    printf 'typedef int s32; typedef unsigned char u8; typedef float f32;\n'
    awk '
        index($0, "f32 Menu_GetGlyphAdvance") { on = 1 }
        index($0, "f32 Menu_MeasureLine") { on = 0 }
        on && !/^#line/ { print }
    ' "$ADV_SRC"
    cat <<EOF
#include <math.h>
#include <stdio.h>
int main(void) {
    const f32 scales[] = {0.35f, 0.4225f, 1.0f, 2.5f};
    const char glyphs[] = {'M', 'I', 'O', 'W'};
    const double factors[] = {1.2, 0.5, 1.0, 1.0};
    const double pen_unit = ${PEN_UNIT};
    const double tile_width = 32.0;
    for (int s = 0; s < 4; s++) {
        for (int g = 0; g < 4; g++) {
            f32 w = scales[s];
            f32 advance = Menu_GetGlyphAdvance(glyphs[g], 'E', (f32)pen_unit, (f32)pen_unit);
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
