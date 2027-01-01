/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef ONSCRN_GLYPH_ADVANCE_H
#define ONSCRN_GLYPH_ADVANCE_H
/**
 * @module How far the glyphs of the HUD text reach, by the spacing of the cartridge.
 */
#include "TYPES.H"

/**
 * Gives the advance of one character.
 * @param ch The character.
 * @param next_ch The one after it, as an L or an A before a t closes up.
 * @param scale The cell of a character.
 * @param special_advance The cell of a symbol of a button.
 * @return The advance, in the unit of the cells.
 */
f32 Menu_GetGlyphAdvance(s32 ch, u8 next_ch, f32 scale, f32 special_advance);

/**
 * Gives the width of a line, up to its end or its first newline.
 * @param p The line, or NULL for none.
 * @param sx The cell of a character.
 * @param sy The cell of a symbol of a button.
 * @return The width, in the unit of the cells.
 */
f32 Menu_MeasureLine(u8 *p, f32 sx, f32 sy);

#endif
