/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The pictures of the floating glass panel. See glass_shade.h.
 */
#include "ui/glass_shade.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"
#include "qcommon/com_curves.h"
#include "qcommon/com_hash.h"

/* ---- the brush -------------------------------------------------------------------------------------------------------- */

/** A colour with parts from 0 to 255. */
typedef struct Colour {
    float r, g, b;
} Colour;

/** Holds a value to 0 and 1. */
static float clamp_share(float value) {
    return fminf(fmaxf(value, 0.0f), 1.0f);
}

/** Goes a share of the way from one colour to another. */
static Colour blend_colours(Colour from, Colour to, float share) {
    return (Colour){from.r + (to.r - from.r) * share, from.g + (to.g - from.g) * share, from.b + (to.b - from.b) * share};
}

/** Writes a colour under a light, with straight alpha. */
static void write_texel(uint8_t *texel, Colour colour, float light, float alpha) {
    const float parts[4] = {colour.r * light, colour.g * light, colour.b * light, 255.0f * alpha};
    for (int i = 0; i < 4; i++) {
        texel[i] = (uint8_t)lroundf(fminf(fmaxf(parts[i], 0.0f), 255.0f));
    }
}

/**
 * Gives the blots of a grain, which is the same on every run.
 * @param across The way across in blots, 0 or more.
 * @param down The way down in blots, 0 or more.
 * @return A value from 0 to 1.
 */
static float blot_of(float across, float down) {
    const int column = (int)across, row = (int)down;
    const float x = across - (float)column, y = down - (float)row;
    float blot = 0.0f;
    for (int i = 0; i < 4; i++) { /* the four corners round the place, each by how near it is */
        const uint32_t key[2] = {(uint32_t)(column + i % 2), (uint32_t)(row + i / 2)};
        const float high = (float)(Com_Fnv32Bytes(COM_FNV32_OFFSET, key, sizeof key) >> 16U & 0xFFU) / 255.0f;
        const float beside = i % 2 == 0 ? 1.0f - x : x;
        const float level = i / 2 == 0 ? 1.0f - y : y;
        blot += high * beside * level;
    }
    return blot;
}

/** The slope of a cut corner: both of its parts. */
static constexpr float DIAGONAL = 0.70710678f;

/* ---- the line --------------------------------------------------------------------------------------------------------- */

/** The texels of a cell of the line, about one to a pixel of a 4K window. */
constexpr int LINE_TEXELS = 10;
/** The cells each side of the line is soft over. */
static constexpr float LINE_SOFT = 0.3f;
/** The bronze where the finish is left and where it is rubbed off. */
static constexpr Colour BRONZE = {208.0f, 140.0f, 46.0f}, RUBBED = {76.0f, 56.0f, 38.0f};
/** The blots of the wear in cells, the large and the small ones, and the share each part of the wear has. */
static constexpr float WEAR_LARGE = 6.0f, WEAR_SMALL = 2.0f, SHARE_LARGE = 0.5f, SHARE_SMALL = 0.25f, SHARE_STONE = 0.25f;
/** The wear at which the finish starts to show, and how much more shows all of it. */
static constexpr float WEAR_FROM = 0.36f, WEAR_REACH = 0.26f;
/** The rows of cells the stone covers behind a menu, and the samples its light is measured by. */
static constexpr float STONE_ROWS = 222.0f;
constexpr int STONE_SAMPLES = 256;

/** The stone with its mean light and how far its light strays from that. */
typedef struct Stone {
    const MoTechImage *rock;
    float mean, spread;
} Stone;

/** Gives the light of the stone round a place in cells, from 0 to 255. */
static float stone_light(const MoTechImage *rock, float x, float y) {
    constexpr int TAPS = 4;
    const float texels = (float)rock->height / STONE_ROWS;
    float light = 0.0f;
    for (int i = 0; i < TAPS * TAPS; i++) {
        const uint32_t column = (uint32_t)((x + 0.3f * (float)(i % TAPS)) * texels) % rock->width;
        const uint32_t row = (uint32_t)((y + 0.3f * (float)(i / TAPS)) * texels) % rock->height;
        const uint8_t *texel = rock->rgba + 4 * ((size_t)row * rock->width + column);
        light += (float)texel[0] + (float)texel[1] + (float)texel[2];
    }
    return light / (float)(3 * TAPS * TAPS);
}

/** Measures the light of the stone, so a dark one wears the line as much as a bright one. */
static Stone stone_of(const MoTechImage *rock) {
    float sum = 0.0f, squares = 0.0f;
    for (int i = 0; i < STONE_SAMPLES; i++) {
        const float light = stone_light(rock, 0.9f * (float)i, (float)(i * 37 % (int)STONE_ROWS));
        sum += light;
        squares += light * light;
    }
    const float mean = sum / (float)STONE_SAMPLES;
    return (Stone){rock, mean, sqrtf(fmaxf(squares / (float)STONE_SAMPLES - mean * mean, 0.0f))};
}

/** Gives how much of the finish is left at a place of the line, from 0 to 1. */
static float finish_at(const Stone *stone, float x, float y) {
    const float strays = (stone_light(stone->rock, x, y) - stone->mean) / fmaxf(stone->spread, 1.0f);
    const float wear = SHARE_LARGE * blot_of(x / WEAR_LARGE, y / WEAR_LARGE) + SHARE_SMALL * blot_of(x / WEAR_SMALL, y / WEAR_SMALL) +
                       SHARE_STONE * clamp_share(0.5f + 0.25f * strays);
    return Com_Smoothstep(clamp_share((wear - WEAR_FROM) / WEAR_REACH));
}

/** The way from a place to the nearest side of a panel, below 0 past it, and how far that side faces down: -1 up, 1 down. */
typedef struct Side {
    float in, faces;
} Side;

/** Finds the nearest side of a panel. */
static Side side_at(const GlassShape *shape, float x, float y) {
    const float left = x, right = shape->wide - x, top = y, foot = shape->high - y;
    const float across = fminf(left, right);
    const Side sides[] = {{across, 0.0f},
                          {top, -1.0f},
                          {foot, 1.0f},
                          {(across + top - shape->slope) * DIAGONAL, -DIAGONAL},
                          {(across + foot - shape->slope) * DIAGONAL, DIAGONAL}};
    Side nearest = sides[0];
    for (size_t i = 1; i < sizeof sides / sizeof sides[0]; i++) {
        nearest = sides[i].in < nearest.in ? sides[i] : nearest;
    }
    return nearest;
}

/** Gives the light on the line. It falls from above, so the foot is the darkest, and the outer half of the line is raised. */
static float line_light(const GlassShape *shape, Side side) {
    const float level = side.faces > 0.0f ? 0.95f - 0.42f * side.faces : 0.95f - 0.08f * side.faces;
    const float outward = 1.0f - 2.0f * side.in / shape->line;
    return level * (1.0f + 0.14f * outward * (side.faces > 0.0f ? -1.0f : 1.0f));
}

/** Makes the line of a panel. */
static int compose_line(const GlassShape *shape, const MoTechImage *rock, uint8_t **rgba, uint32_t *width, uint32_t *height) {
    const int columns = (int)lroundf(shape->wide * (float)LINE_TEXELS), rows = (int)lroundf(shape->high * (float)LINE_TEXELS);
    uint8_t *pixels = calloc((size_t)columns * (size_t)rows, 4);
    if (!pixels) {
        return MOTECH_ERR_NOMEM;
    }
    const Stone stone = stone_of(rock);
    for (int i = 0; i < columns * rows; i++) {
        const float x = ((float)(i % columns) + 0.5f) / (float)LINE_TEXELS, y = ((float)(i / columns) + 0.5f) / (float)LINE_TEXELS;
        const Side side = side_at(shape, x, y);
        uint8_t *texel = pixels + 4 * (size_t)i;
        if (side.in <= 0.0f || side.in >= shape->line) {
            memcpy(texel, (const uint8_t[4]){(uint8_t)RUBBED.r, (uint8_t)RUBBED.g, (uint8_t)RUBBED.b, 0}, 4);
            continue;
        }
        const float alpha = clamp_share(side.in / LINE_SOFT) * clamp_share((shape->line - side.in) / LINE_SOFT);
        write_texel(texel, blend_colours(RUBBED, BRONZE, finish_at(&stone, x, y)), line_light(shape, side), alpha);
    }
    *rgba = pixels;
    *width = (uint32_t)columns;
    *height = (uint32_t)rows;
    return MOTECH_OK;
}

/* ---- the bar ---------------------------------------------------------------------------------------------------------- */

/** The width of the bar in texels, and its corners, its soft edge and the lip along its foot in them. */
constexpr int BAR_WIDE = 408;
static constexpr float BAR_CORNER = 14.0f, BAR_SOFT = 5.0f, BAR_LIP = 4.0f;
/** The dark glass, the light on its lip and the yellow under the pointer, which is strongest along the middle. */
static constexpr Colour BAR_DARK = {10.0f, 10.0f, 11.0f}, BAR_EDGE = {44.0f, 42.0f, 38.0f}, BAR_YELLOW = {232.0f, 168.0f, 28.0f};
static constexpr float BAR_ALPHA = 0.88f, YELLOW_ALPHA = 0.5f, YELLOW_FOOT = 0.45f;

/** Gives how far a place lies inside the rounded edge of the bar, in texels, below 0 past it. */
static float bar_depth(float x, float y) {
    const float across = fabsf(x - 0.5f * (float)BAR_WIDE) - 0.5f * (float)BAR_WIDE + BAR_CORNER;
    const float down = fabsf(y - 0.5f * (float)GLASS_SHADE_BAR_HIGH) - 0.5f * (float)GLASS_SHADE_BAR_HIGH + BAR_CORNER;
    return BAR_CORNER - hypotf(fmaxf(across, 0.0f), fmaxf(down, 0.0f)) - fminf(fmaxf(across, down), 0.0f);
}

/** Makes the bar, or its light. */
static int compose_bar(bool light, uint8_t **rgba, uint32_t *width, uint32_t *height) {
    uint8_t *pixels = calloc((size_t)BAR_WIDE * (size_t)GLASS_SHADE_BAR_HIGH, 4);
    if (!pixels) {
        return MOTECH_ERR_NOMEM;
    }
    for (int i = 0; i < BAR_WIDE * GLASS_SHADE_BAR_HIGH; i++) {
        const float x = (float)(i % BAR_WIDE) + 0.5f, y = (float)(i / BAR_WIDE) + 0.5f;
        const float depth = bar_depth(x, y), solid = Com_Smoothstep(clamp_share(depth / BAR_SOFT));
        const float foot = clamp_share((y - (float)GLASS_SHADE_BAR_HIGH + BAR_CORNER) / BAR_CORNER), rim = (depth - BAR_LIP) / BAR_LIP;
        uint8_t *texel = pixels + 4 * (size_t)i;
        if (light) {
            const float aside = fabsf(2.0f * y / (float)GLASS_SHADE_BAR_HIGH - 1.0f);
            write_texel(texel, BAR_YELLOW, 1.0f, solid * YELLOW_ALPHA * (1.0f - (1.0f - YELLOW_FOOT) * aside * aside));
        } else {
            write_texel(texel, blend_colours(BAR_DARK, BAR_EDGE, foot * expf(-rim * rim)), 1.0f, solid * BAR_ALPHA);
        }
    }
    *rgba = pixels;
    *width = (uint32_t)BAR_WIDE;
    *height = (uint32_t)GLASS_SHADE_BAR_HIGH;
    return MOTECH_OK;
}

/* ---- the arrows ------------------------------------------------------------------------------------------------------- */

/** The texels of the height of the gold. */
constexpr int ARROW_TEXELS = 64;
/** The gold at the top and at the foot, the same under the pointer, and the glow. */
static constexpr Colour GOLD_TOP = {255.0f, 188.0f, 58.0f}, GOLD_FOOT = {178.0f, 104.0f, 12.0f}, LIT_TOP = {255.0f, 248.0f, 134.0f},
                        LIT_FOOT = {255.0f, 172.0f, 36.0f}, GLOW = {255.0f, 176.0f, 48.0f};
/** The strongest alpha of the glow. */
static constexpr float GLOW_ALPHA = 0.45f;
/** A dent: the blots of the gold in texels, how high one has to be and how dark it gets. */
static constexpr float DENT_WIDE = 9.0f, DENT_HIGH = 5.0f, DENT_FROM = 0.62f, DENT_DARK = 0.45f;

/** Measures the way to the edge of an arrow that points left, in texels from its tip and its middle, below 0 on it. */
static float arrow_edge(float x, float y) {
    const float length = GLASS_ARROW_WIDE * (float)ARROW_TEXELS, half = 0.5f * (float)ARROW_TEXELS;
    return fmaxf(x - length, (fabsf(y) * length - x * half) / hypotf(length, half));
}

/** Measures how far a place lies from a line between two others. */
static float line_apart(float x, float y, float from_x, float from_y, float to_x, float to_y) {
    const float across = to_x - from_x, down = to_y - from_y;
    const float along = clamp_share(((x - from_x) * across + (y - from_y) * down) / (across * across + down * down));
    return hypotf(x - from_x - along * across, y - from_y - along * down);
}

/** Measures how far a place past an arrow lies from it, round its corners too, in texels. */
static float arrow_apart(float x, float y) {
    const float length = GLASS_ARROW_WIDE * (float)ARROW_TEXELS, half = 0.5f * (float)ARROW_TEXELS, aside = fabsf(y);
    return fminf(line_apart(x, aside, 0.0f, 0.0f, length, half), line_apart(x, aside, length, 0.0f, length, half));
}

/** Makes an arrow. */
static int compose_arrow(bool right, bool light, uint8_t **rgba, uint32_t *width, uint32_t *height) {
    const float room = GLASS_ARROW_ROOM * (float)ARROW_TEXELS;
    const int columns = (int)lroundf(GLASS_ARROW_WIDE * (float)ARROW_TEXELS + 2.0f * room);
    const int rows = (int)lroundf((float)ARROW_TEXELS + 2.0f * room);
    uint8_t *pixels = calloc((size_t)columns * (size_t)rows, 4);
    if (!pixels) {
        return MOTECH_ERR_NOMEM;
    }
    for (int i = 0; i < columns * rows; i++) {
        const int column = i % columns, row = i / columns;
        const float x = (float)(right ? columns - 1 - column : column) + 0.5f - room, y = (float)row + 0.5f - 0.5f * (float)rows;
        const float edge = arrow_edge(x, y), gold = clamp_share(0.5f - edge), down = clamp_share(y / (float)ARROW_TEXELS + 0.5f);
        const float dent = clamp_share((blot_of((float)column / DENT_WIDE, (float)row / DENT_HIGH) - DENT_FROM) / (1.0f - DENT_FROM));
        const float near = clamp_share(1.0f - arrow_apart(x, y) / room), glow = light ? (1.0f - gold) * GLOW_ALPHA * near * near : 0.0f;
        const Colour face = light ? blend_colours(LIT_TOP, LIT_FOOT, down) : blend_colours(GOLD_TOP, GOLD_FOOT, down);
        const float alpha = gold + glow, share = alpha > 0.0f ? gold / alpha : 0.0f;
        write_texel(pixels + 4 * (size_t)i, blend_colours(GLOW, face, share), 1.0f - DENT_DARK * dent * share, alpha);
    }
    *rgba = pixels;
    *width = (uint32_t)columns;
    *height = (uint32_t)rows;
    return MOTECH_OK;
}

int GlassShade_Compose(const char *key, const MoTechImage *rock, uint8_t **rgba, uint32_t *width, uint32_t *height) {
    if (strcmp(key, GLASS_SHADE_LINE) == 0) {
        return compose_line(&GLASS_SHAPE_LARGE, rock, rgba, width, height);
    }
    if (strcmp(key, GLASS_SHADE_LINE_SMALL) == 0) {
        return compose_line(&GLASS_SHAPE_SMALL, rock, rgba, width, height);
    }
    if (strcmp(key, GLASS_SHADE_BAR) == 0) {
        return compose_bar(false, rgba, width, height);
    }
    if (strcmp(key, GLASS_SHADE_BAR_LIT) == 0) {
        return compose_bar(true, rgba, width, height);
    }
    static const char *const arrows[] = {GLASS_SHADE_ARROW_LEFT, GLASS_SHADE_ARROW_RIGHT, GLASS_SHADE_ARROW_LIT_LEFT, GLASS_SHADE_ARROW_LIT_RIGHT};
    for (size_t i = 0; i < sizeof arrows / sizeof arrows[0]; i++) {
        if (strcmp(key, arrows[i]) == 0) {
            return compose_arrow(i % 2 != 0, i >= 2, rgba, width, height);
        }
    }
    return MOTECH_ERR_NOT_FOUND;
}
