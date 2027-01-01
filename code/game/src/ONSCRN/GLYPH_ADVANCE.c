/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module How far the glyphs of the HUD text reach. See ONSCRN/GLYPH_ADVANCE.H.
 */
#include <stdbool.h>

#include "TYPES.H"
#include "ONSCRN/GLYPH_ADVANCE.H"

/* The share of the cell a character takes. An L or an A before a t closes up. */
static f32 glyph_factor(s32 ch, bool beforeT) {
    switch (ch) {
    case 73:
    case 105:
        return 0.5f;
    case 76:
    case 108:
        return beforeT ? 0.7f : 1.0f;
    case 65:
    case 97:
        return beforeT ? 0.8f : 1.0f;
    case 77:
    case 109:
        return 1.2f;
    case 33:
    case 46:
        return 0.4f;
    default:
        return 1.0f;
    }
}

/* Computes a glyph advance using character widths and special spacing before T. */
f32 Menu_GetGlyphAdvance(s32 ch, u8 next_ch, f32 scale, f32 special_advance) {
    const f32 advance[2] = {scale, special_advance};
    const s32 cur = (u8)ch;

    if (cur == '$' || cur == '&' || cur == '~') {
        return advance[1];
    }
    return glyph_factor(cur, next_ch == 't' || next_ch == 'T') * advance[0];
}

/* Sums the glyph advances that Menu_GetGlyphAdvance returns for each character pair of a string at the given scales, stopping at a newline, the end of the string or a null pointer. */

f32 Menu_MeasureLine(u8 *p, f32 sx, f32 sy) {
    f32 total;
    u8 c;

    total = 0.0f;
    while (p != 0 && (c = *p) != 0 && c != '\n') {
        p++;
        total += Menu_GetGlyphAdvance(c, *p, sx, sy);
    }
    return total;
}
