/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_NATIVE_FONT_H
#define N64C_NATIVE_FONT_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The game's canonical font as the host can read it. The font lives in the game's resource cache and only the game's own
 * text draw reads it, so the text of a stop screen (which comes after the game stopped building lists) has no font of
 * its own. The game text draw hands every glyph it draws to n64c_native_font_remember, and the host reads them back here.
 * A glyph is one 4 bit intensity image, two texels a byte, the high nibble first, rows one after another (the form
 * n64c_glyph_expand_i4 reads). Nothing is capped: the cache grows as the game draws new glyphs. No glyph of
 * the cache is invented, drawn by hand or taken from another font: a character the game never drew has no glyph. */

typedef struct {
    int width, height;
    const uint8_t *texels; /* width * height / 2 rounded up bytes, valid until n64c_native_font_clear */
} N64cFontGlyph;

/* Keeps a copy of the glyph the game drew for character code under language (the game's text language, which picks its
 * font). The first copy of a key stays. Any thread may call it. */
void n64c_native_font_remember(int language, unsigned code, const uint8_t *texels, int width, int height);

/* The remembered glyph. False when the game has not drawn it. */
int n64c_native_font_glyph(int language, unsigned code, N64cFontGlyph *out);

/* How many glyphs are kept. */
size_t n64c_native_font_count(void);

/* Forgets every glyph. */
void n64c_native_font_clear(void);

#ifdef __cplusplus
}
#endif

#endif
