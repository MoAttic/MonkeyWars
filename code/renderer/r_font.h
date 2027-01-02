/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_FONT_H
#define R_FONT_H

#include <stddef.h>
#include <stdint.h>

#include "motech/glyph_cache.h"
#include "motech/status.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The game's canonical font as the host can read it. The font lives in the game's resource cache and only the game's own
 * text draw reads it, so the text of a stop screen (which comes after the game stopped building lists) has no font of
 * its own. The game text draw hands every glyph it draws to R_FontRemember, and the host reads them back here.
 * A glyph is one 4 bit intensity image, two texels a byte, the high nibble first, rows one after another (the form
 * R_GlyphExpandI4 reads). Nothing is capped: the cache grows as the game draws new glyphs. No glyph of
 * the cache is invented, drawn by hand or taken from another font: a character the game never drew has no glyph.
 * A line of text advances by the glyph cell width times the text scale as a float. The pen is never rounded. */

typedef struct {
    int width, height;
    const uint8_t *texels; /* width * height / 2 rounded up bytes, valid until R_FontClear */
    uint32_t number;       /* the glyphs kept before it */
} R_FontGlyph;

/**
 * Keeps a copy of the glyph the game drew for a character code under a language. The first copy of a key stays. Any
 * thread may call it.
 * @param language The game's text language, which picks its font.
 * @param code Unicode scalar value of the character.
 * @param texels Packed I4 texels.
 * @param width Glyph width in texels.
 * @param height Glyph height in texels.
 */
void R_FontRemember(int language, unsigned code, const uint8_t *texels, int width, int height);

/**
 * Keeps a copy of the glyph the game drew with its font advance cell width in texels.
 * @param language The game's text language, which picks its font.
 * @param code Unicode scalar value of the character.
 * @param texels Packed I4 texels.
 * @param width Glyph tile width in texels.
 * @param height Glyph tile height in texels.
 * @param cell_width Horizontal advance cell width in texels (<= 0 falls back to width).
 */
void R_FontRememberCell(int language, unsigned code, const uint8_t *texels, int width, int height, int cell_width);

/**
 * Reads the remembered glyph.
 * @param language The game's text language.
 * @param code Unicode scalar value of the character.
 * @param out Receives the glyph, may be NULL to test for presence.
 * @return 1 when the game drew the glyph, 0 when it has not.
 */
int R_FontLookup(int language, unsigned code, R_FontGlyph *out);

/**
 * Lists the digits and capitals the cache lacks. The game draws a glyph into the cache the first time it shows it, so a page
 * that opens before the game drew any text finds none, and the caller has the game draw these once at no opacity.
 * @param language The game's text language.
 * @param out Receives the characters as a string, cut to the room.
 * @param cap Size of out.
 * @return Number of characters written, 0 for no room.
 */
size_t R_FontMissingGlyphs(int language, char *out, size_t cap);

/**
 * Counts the kept glyphs.
 * @return Number of glyphs in the cache.
 */
size_t R_FontCount(void);

/**
 * Forgets every glyph.
 */
void R_FontClear(void);

/**
 * Counts the calls of R_FontClear. What was read from the cache stays true while this number stays.
 * @return Their number.
 */
unsigned R_FontGeneration(void);

/**
 * Sets the language the HUD text draws under. Any thread may call it.
 * @param language The game's text language.
 */
void R_FontLanguageSet(int language);

/**
 * Reads the language the HUD text draws under.
 * @return The language last set, 0 before the first set.
 */
int R_FontLanguage(void);

/**
 * Lays out one line of UTF-8 text with fractional advances. Each glyph is placed at the pen, the pen then moves by the
 * glyph cell width times scale as a float, and nothing is rounded. A space has no glyph and moves the pen by half the
 * cell of the digit zero. A character the game never drew is refused and no count is written. A text drawn before is not read
 * again (motech/glyph_cache.h), at any place and scale.
 * @param language The game's text language.
 * @param utf8 Null-terminated UTF-8 text, a single line.
 * @param x Left pen origin in view pixels.
 * @param y Top origin in view pixels.
 * @param scale Uniform glyph scale, finite and above zero.
 * @param out Receives one place per drawn glyph, may be NULL to count only.
 * @param capacity Places the out array holds.
 * @param count Receives the number of places the line needs.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for bad arguments, bad UTF-8 or too small a capacity, MOTECH_ERR_NOT_FOUND
 *         for a glyph the game never drew, or MOTECH_ERR_NOMEM.
 */
int R_FontLayout(int language, const char *utf8, float x, float y, float scale, MoTechGlyphPlace *out, size_t capacity,
                 size_t *count);

/**
 * Lays out one line of UTF-8 text with independent horizontal and vertical scales.
 * @param language The game's text language.
 * @param utf8 Null-terminated UTF-8 text, a single line.
 * @param x Left pen origin in view pixels.
 * @param y Top origin in view pixels.
 * @param scale_x Horizontal glyph scale, finite and above zero.
 * @param scale_y Vertical glyph scale, finite and above zero.
 * @param out Receives one place per drawn glyph, may be NULL to count only.
 * @param capacity Places the out array holds.
 * @param count Receives the number of places the line needs.
 * @return MOTECH_OK, MOTECH_ERR_INVALID, MOTECH_ERR_NOT_FOUND or MOTECH_ERR_NOMEM.
 */
int R_FontLayoutXY(int language, const char *utf8, float x, float y, float scale_x, float scale_y, MoTechGlyphPlace *out,
                   size_t capacity, size_t *count);

#ifdef __cplusplus
}
#endif

#endif
