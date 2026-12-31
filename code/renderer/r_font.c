/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "r_font.h"

#include "renderer/r_glyph.h"

#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int language;
    unsigned code;
    int width, height;
    int cell_width;
    uint8_t *texels;
    int used;
} Slot;

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static Slot *g_slots;
static size_t g_capacity, g_count;
static atomic_int g_language;

static size_t hash_of(int language, unsigned code) {
    uint64_t h = (uint64_t)(unsigned)language * 0x9E3779B97F4A7C15ull ^ (uint64_t)code * 0xC2B2AE3D27D4EB4Full;
    h ^= h >> 29u;
    return (size_t)h;
}

static Slot *find(int language, unsigned code) {
    if (!g_capacity)
        return NULL;
    for (size_t i = hash_of(language, code) % g_capacity;; i = (i + 1) % g_capacity) {
        const bool held = g_slots[i].language == language && g_slots[i].code == code;
        if (!g_slots[i].used || held)
            return &g_slots[i];
    }
}

static int grow(void) {
    const size_t capacity = g_capacity ? g_capacity * 2 : 256;
    Slot *slots = calloc(capacity, sizeof *slots);
    if (!slots)
        return 0;
    Slot *old = g_slots;
    const size_t old_capacity = g_capacity;
    g_slots = slots;
    g_capacity = capacity;
    for (size_t i = 0; i < old_capacity; ++i)
        if (old[i].used)
            *find(old[i].language, old[i].code) = old[i];
    free(old);
    return 1;
}

/* Whether a glyph has an area. A quarter of the address space bounds the four bytes a texel expands to. */
static bool bitmap_sized(int width, int height) {
    if (width <= 0 || height <= 0)
        return false;
    return (size_t)width <= SIZE_MAX / 4u / (size_t)height;
}

void R_FontRememberCell(int language, unsigned code, const uint8_t *texels, int width, int height, int cell_width) {
    if (!texels || !bitmap_sized(width, height))
        return;
    const int cell = cell_width > 0 ? cell_width : width;
    const size_t bytes = ((size_t)width * (size_t)height + 1u) / 2u;
    pthread_mutex_lock(&g_lock);
    if ((g_count + 1) * 2 > g_capacity && !grow()) {
        pthread_mutex_unlock(&g_lock);
        return;
    }
    Slot *slot = find(language, code);
    if (!slot->used) {
        uint8_t *copy = malloc(bytes);
        if (copy) {
            memcpy(copy, texels, bytes);
            *slot = (Slot){language, code, width, height, cell, copy, 1};
            ++g_count;
        }
    }
    pthread_mutex_unlock(&g_lock);
}

void R_FontRemember(int language, unsigned code, const uint8_t *texels, int width, int height) {
    R_FontRememberCell(language, code, texels, width, height, width);
}

static int font_lookup_cell(int language, unsigned code, R_FontGlyph *out, int *cell_out) {
    int found = 0;
    pthread_mutex_lock(&g_lock);
    Slot *slot = find(language, code);
    if (slot && slot->used) {
        found = 1;
        if (out) {
            out->width = slot->width;
            out->height = slot->height;
            out->texels = slot->texels;
        }
        if (cell_out)
            *cell_out = slot->cell_width > 0 ? slot->cell_width : slot->width;
    }
    pthread_mutex_unlock(&g_lock);
    return found;
}

int R_FontLookup(int language, unsigned code, R_FontGlyph *out) {
    return font_lookup_cell(language, code, out, NULL);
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
    const size_t count = g_count;
    pthread_mutex_unlock(&g_lock);
    return count;
}

void R_FontClear(void) {
    pthread_mutex_lock(&g_lock);
    for (size_t i = 0; i < g_capacity; ++i)
        if (g_slots[i].used)
            free(g_slots[i].texels);
    free(g_slots);
    g_slots = NULL;
    g_capacity = g_count = 0;
    pthread_mutex_unlock(&g_lock);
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
 * Decodes one UTF-8 scalar value and refuses overlong forms, surrogates and values above U+10FFFF.
 * @param text Cursor at the first byte of the sequence, advanced past it on success.
 * @param code Receives the scalar value.
 * @return True when a whole valid sequence was read.
 */
static bool utf8_next(const unsigned char **text, unsigned *code) {
    const unsigned char *s = *text;
    unsigned value;
    unsigned extra;
    unsigned least;
    if (s[0] < 0x80) {
        *code = s[0];
        *text = s + 1;
        return true;
    }
    if (s[0] >= 0xC2 && s[0] <= 0xDF) {
        value = s[0] & 0x1Fu;
        extra = 1;
        least = 0x80;
    } else if ((s[0] & 0xF0u) == 0xE0u) {
        value = s[0] & 0x0Fu;
        extra = 2;
        least = 0x800;
    } else if (s[0] >= 0xF0 && s[0] <= 0xF4) {
        value = s[0] & 0x07u;
        extra = 3;
        least = 0x10000;
    } else {
        return false;
    }
    for (unsigned i = 1; i <= extra; ++i) {
        if ((s[i] & 0xC0u) != 0x80u)
            return false;
        value = (value << 6u) | ((unsigned)s[i] & 0x3Fu);
    }
    const bool surrogate = value >= 0xD800u && value <= 0xDFFFu;
    if (value < least || value > 0x10FFFFu || surrogate)
        return false;
    *code = value;
    *text = s + extra + 1;
    return true;
}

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
 * Tells whether a glyph scale can be drawn with.
 * @param scale The scale.
 * @return True for a finite one above zero.
 */
static bool scale_ok(float scale) { return isfinite(scale) && scale > 0.0f; }

/**
 * Tells whether three numbers are finite.
 * @param a First.
 * @param b Second.
 * @param c Third.
 * @return True when all are.
 */
static bool finite3(float a, float b, float c) { return isfinite(a) && isfinite(b) && isfinite(c); }

/**
 * Finds how far the pen moves over a glyph. Only language 0 pulls some pairs together.
 * @param language The game's text language.
 * @param code Character code of the glyph.
 * @param rest The text after it.
 * @param cell_adv Advance of its cell.
 * @return The advance in view pixels.
 */
static float glyph_step(int language, unsigned code, const unsigned char *rest, float cell_adv) {
    if (language != 0)
        return cell_adv;
    unsigned next = 0;
    if (*rest && !utf8_next(&rest, &next))
        next = 0;
    return cell_adv * language0_advance_factor(code, next);
}

/**
 * Lays out one line of UTF-8 text with fractional advances.
 * @param language The game's text language.
 * @param utf8 Null-terminated UTF-8 text, a single line.
 * @param x Left pen origin in view pixels.
 * @param y Top origin in view pixels.
 * @param scale Uniform glyph scale, finite and above zero.
 * @param out Receives one place per drawn glyph, may be NULL to count only.
 * @param capacity Places the out array holds.
 * @param count Receives the number of places the line needs.
 * @return MOTECH_OK, MOTECH_ERR_INVALID or MOTECH_ERR_NOT_FOUND.
 */
int R_FontLayoutXY(int language, const char *utf8, float x, float y, float scale_x, float scale_y, R_FontPlace *out,
                   size_t capacity, size_t *count) {
    const bool given = utf8 && count;
    const bool placeable = isfinite(x) && isfinite(y);
    const bool scaled = scale_ok(scale_x) && scale_ok(scale_y);
    if (!given || !placeable || !scaled)
        return MOTECH_ERR_INVALID;
    float pen = x;
    size_t placed = 0;
    const unsigned char *cursor = (const unsigned char *)utf8;
    while (*cursor) {
        unsigned code;
        if (!utf8_next(&cursor, &code))
            return MOTECH_ERR_INVALID;
        /* A space is half as wide as a digit. */
        const bool space = code == ' ';
        R_FontGlyph glyph;
        int cell_width = 0;
        if (!font_lookup_cell(language, space ? '0' : code, &glyph, &cell_width))
            return MOTECH_ERR_NOT_FOUND;
        const float cell_adv = R_GlyphAdvance(cell_width, scale_x);
        if (space) {
            pen += cell_adv * 0.5f;
            continue;
        }
        const float w = (float)glyph.width * scale_x, h = (float)glyph.height * scale_y;
        if (!finite3(pen, w, h))
            return MOTECH_ERR_INVALID; /* a huge scale or origin ran past the range of a float */
        if (out) {
            if (placed >= capacity)
                return MOTECH_ERR_INVALID;
            out[placed] = (R_FontPlace){code, pen, y, w, h};
        }
        ++placed;
        pen += glyph_step(language, code, cursor, cell_adv);
    }
    *count = placed;
    return MOTECH_OK;
}

int R_FontLayout(int language, const char *utf8, float x, float y, float scale, R_FontPlace *out, size_t capacity,
                 size_t *count) {
    return R_FontLayoutXY(language, utf8, x, y, scale, scale, out, capacity, count);
}
