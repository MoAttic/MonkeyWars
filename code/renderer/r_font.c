/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "r_font.h"

#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <string.h>

/**
 * Proportional advance factor matching the cartridge Menu_GetGlyphAdvance table for language 0 non-digit glyphs.
 * Digits stay at 1.0 so numeric HUD readouts remain tabular.
 * @param code Current glyph scalar value.
 * @param next Next glyph scalar value, or 0 at end of line.
 * @return Factor multiplied into the glyph cell advance.
 */
static float language0_advance_factor(unsigned code, unsigned next) {
    switch (code) {
    case 'I':
    case 'i':
        return 0.5f;
    case '!':
    case '.':
        return 0.4f;
    case 'M':
    case 'm':
        return 1.2f;
    case 'L':
    case 'l':
        return (next == 'T' || next == 't') ? 0.7f : 1.0f;
    case 'A':
    case 'a':
        return (next == 'T' || next == 't') ? 0.8f : 1.0f;
    default:
        return 1.0f;
    }
}

/**
 * Gives the share of its cell the pen moves over a glyph (MoTechGlyphPullFn). Only language 0 pulls some pairs together.
 * @param font The game's text language.
 * @param code Code of the glyph.
 * @param next Code of the one after it, or 0 at the end of the line.
 * @return The share.
 */
static float pull_of(int32_t font, uint32_t code, uint32_t next) {
    return font == 0 ? language0_advance_factor(code, next) : 1.0f;
}

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static MoTechGlyphCache g_glyphs = {.pull = pull_of, .blank = '0'}; /* under g_lock. A space is half as wide as a digit. */
static atomic_int g_language;

/* Whether a glyph has an area. A quarter of the address space bounds the four bytes a texel expands to. */
static bool bitmap_sized(int width, int height) {
    if (width <= 0 || height <= 0)
        return false;
    return (size_t)width <= SIZE_MAX / 4u / (size_t)height;
}

void R_FontRememberCell(int language, unsigned code, const uint8_t *texels, int width, int height, int cell_width) {
    if (!texels || !bitmap_sized(width, height))
        return;
    const MoTechGlyph glyph = {.width = width,
                               .height = height,
                               .cell_width = cell_width > 0 ? cell_width : width,
                               .texels = texels,
                               .texel_bytes = ((size_t)width * (size_t)height + 1u) / 2u};
    pthread_mutex_lock(&g_lock);
    /* With no memory for it the glyph is not there, and a line that needs it is refused. */
    (void)motech_glyph_cache_keep(&g_glyphs, (MoTechGlyphKey){.font = language, .code = code}, &glyph);
    pthread_mutex_unlock(&g_lock);
}

void R_FontRemember(int language, unsigned code, const uint8_t *texels, int width, int height) {
    R_FontRememberCell(language, code, texels, width, height, width);
}

int R_FontLookup(int language, unsigned code, R_FontGlyph *out) {
    pthread_mutex_lock(&g_lock);
    const MoTechGlyph *glyph = motech_glyph_cache_find(&g_glyphs, (MoTechGlyphKey){.font = language, .code = code});
    const int found = glyph != NULL;
    if (glyph && out)
        *out = (R_FontGlyph){.width = glyph->width, .height = glyph->height, .texels = glyph->texels, .number = glyph->number};
    pthread_mutex_unlock(&g_lock);
    return found;
}

size_t R_FontMissingGlyphs(int language, char *out, size_t cap) {
    static const char wanted[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    size_t n = 0;
    if (!out || cap == 0)
        return 0;
    for (const char *c = wanted; *c && n + 1 < cap; ++c)
        if (!R_FontLookup(language, (unsigned char)*c, NULL))
            out[n++] = *c;
    out[n] = '\0';
    return n;
}

size_t R_FontCount(void) {
    pthread_mutex_lock(&g_lock);
    const size_t count = g_glyphs.count;
    pthread_mutex_unlock(&g_lock);
    return count;
}

void R_FontClear(void) {
    pthread_mutex_lock(&g_lock);
    motech_glyph_cache_clear(&g_glyphs);
    pthread_mutex_unlock(&g_lock);
}

unsigned R_FontGeneration(void) {
    pthread_mutex_lock(&g_lock);
    const unsigned generation = g_glyphs.generation;
    pthread_mutex_unlock(&g_lock);
    return generation;
}

/**
 * Sets the language the HUD text draws under.
 * @param language The game's text language.
 */
void R_FontLanguageSet(int language) { atomic_store(&g_language, language); }

/**
 * Reads the language the HUD text draws under.
 * @return The language last set, 0 before the first set.
 */
int R_FontLanguage(void) { return atomic_load(&g_language); }

/**
 * Lays out one line of UTF-8 text with fractional advances.
 * @param language The game's text language.
 * @param utf8 Null-terminated UTF-8 text, a single line.
 * @param x Left pen origin in view pixels.
 * @param y Top origin in view pixels.
 * @param scale_x Horizontal glyph scale, finite and above zero.
 * @param scale_y Vertical glyph scale, finite and above zero.
 * @param out Receives one place per drawn glyph, may be NULL to count only.
 * @param capacity Places the out array holds.
 * @param count Receives the number of places the line needs.
 * @return MOTECH_OK, MOTECH_ERR_INVALID or MOTECH_ERR_NOT_FOUND.
 */
int R_FontLayoutXY(int language, const char *utf8, float x, float y, float scale_x, float scale_y, MoTechGlyphPlace *out,
                   size_t capacity, size_t *count) {
    const MoTechGlyphLine line = {.font = language,
                                  .text = utf8,
                                  .size = utf8 ? strlen(utf8) : 0,
                                  .x = x,
                                  .y = y,
                                  .scale_x = scale_x,
                                  .scale_y = scale_y};
    pthread_mutex_lock(&g_lock);
    const int status = motech_glyph_cache_layout(&g_glyphs, &line, out, capacity, count);
    pthread_mutex_unlock(&g_lock);
    return status;
}

int R_FontLayout(int language, const char *utf8, float x, float y, float scale, MoTechGlyphPlace *out, size_t capacity,
                 size_t *count) {
    return R_FontLayoutXY(language, utf8, x, y, scale, scale, out, capacity, count);
}
