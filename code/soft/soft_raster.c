/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "soft/soft_raster.h"

#include <math.h>
#include <string.h>

#include "soft/soft_keep.h"
#include "soft/soft_lanes.h"
#include "soft/soft_light.h"

/* The plain states in whole numbers. The colors of a chunk are two vectors: red and blue in one,
 * green and alpha in the other, each channel with room for eight bits above it. Perspective is
 * exact at both ends of a chunk, and the texture of a surface that leans has it at every pixel. */

/** One whole in the fixed point of a color factor. */
enum { WHOLE = 256 };
/** The bits after the point of a texture place and of a color on its way over a chunk. */
enum { PLACE_BITS = 16, FACTOR_BITS = 8 };
/** One row out of this many is measured. No scene repeats itself by it. */
enum { ROWS_A_MEASURE = 31 };

static constexpr uint32_t OPAQUE_ALPHA = 0xFF000000u;
/** Two channels of a pixel with room for eight bits above each. */
static constexpr uint32_t PAIR = 0x00FF00FFu;
/** What rounds a product of a channel and a factor to the nearest step. */
static constexpr uint16_t HALF = WHOLE / 2;
/** The farthest texture place, in texels, that fits its fixed point. */
static constexpr float FAR_PLACE = 8192.0f;

typedef uint16_t Halves __attribute__((vector_size(CHUNK * 2)));
/** Two channels for each lane. */
typedef uint16_t Pairs __attribute__((vector_size(CHUNK * 4)));
typedef int16_t SignedPairs __attribute__((vector_size(CHUNK * 4)));

static const Halves lane_steps = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};

/** The pixels of a chunk on their way to the picture. */
typedef struct Chunk {
    Words live; /* all bits for a pixel that shows, no bit for one that does not */
    Floats depth;
    Pairs red_blue, green_alpha;
    uint32_t count; /* lanes inside the triangle, from the left */
    bool whole;     /* every lane shows */
} Chunk;

/** What draws the rows of a triangle. */
typedef struct Brush {
    Chunk chunk;
    const Canvas *canvas;
    const Paint *paint;
    const Triangle *triangle;
    StageTimer *timer;
} Brush;

/** Divides the way over a chunk by its steps and drops the fraction, as an integer division does.
 * The way is at most 2 to the power of 30, for which the factors give the exact answer. */
SOFT_INLINED uint32_t step_of(int32_t way, uint32_t count) {
    enum { SHIFT = 34 };
#define SOFT_PART(gaps) (((uint64_t)1u << SHIFT) / (gaps) + 1u)
    static const uint64_t parts[CHUNK + 1] = {0,
                                              0,
                                              0,
                                              SOFT_PART(2),
                                              SOFT_PART(3),
                                              SOFT_PART(4),
                                              SOFT_PART(5),
                                              SOFT_PART(6),
                                              SOFT_PART(7),
                                              SOFT_PART(8),
                                              SOFT_PART(9),
                                              SOFT_PART(10),
                                              SOFT_PART(11),
                                              SOFT_PART(12),
                                              SOFT_PART(13),
                                              SOFT_PART(14),
                                              SOFT_PART(15)};
#undef SOFT_PART
    if (count <= 2u)
        return (uint32_t)way;
    const uint64_t length = way < 0 ? (uint64_t)-(int64_t)way : (uint64_t)way;
    const uint32_t step = (uint32_t)(length * parts[count] >> SHIFT);
    return way < 0 ? 0u - step : step;
}

/** Lets a surface show at the pixels where it ties with a later one that was drawn before it. */
static void settle_ties(Chunk *chunk, const Words *tied, const uint32_t *owner, uint32_t number) {
    for (uint32_t i = 0; i < chunk->count; i++)
        if ((*tied)[i] != 0 && number < owner[i])
            chunk->live[i] = UINT32_MAX;
}

/** Notes which pixels of a chunk show. False when none does. */
SOFT_INLINED bool any_live(Chunk *chunk) {
    chunk->whole = __builtin_reduce_and(chunk->live) != 0;
    return chunk->whole || __builtin_reduce_or(chunk->live) != 0;
}

/** Takes the pixels of a chunk that Soft_FindTriangle kept for the triangle. */
SOFT_INLINED bool take_found(const Brush *brush, Chunk *chunk, size_t pixel, const float line[2]) {
    Words owner = {0};
    load_lanes(&owner, brush->canvas->owner + (pixel - brush->canvas->start), chunk->count);
    chunk->depth = line[0] + line[1] * lane_places;
    chunk->live =
        (Words)(lane_numbers < (int32_t)chunk->count) & (Words)(owner == brush->triangle->number);
    return any_live(chunk);
}

/** Tests the depth of a chunk. False when no pixel of it shows. */
SOFT_INLINED bool test_depth(const Brush *brush, Chunk *chunk, size_t pixel, const float line[2]) {
    const Paint *paint = brush->paint;
    Floats there = {0};
    load_lanes(&there, brush->canvas->depth + (pixel - brush->canvas->start), chunk->count);
    const Words inside = (Words)(lane_numbers < (int32_t)chunk->count);
    chunk->depth = line[0] + line[1] * lane_places;
    chunk->live = inside;
    if (paint->depth_test)
        chunk->live &= (Words)(chunk->depth < there);
    if (paint->sorted) {
        const Words tied = (Words)(chunk->depth == there) & inside;
        if (__builtin_reduce_or(tied) != 0)
            settle_ties(chunk, &tied, brush->canvas->owner + (pixel - brush->canvas->start),
                        brush->triangle->number);
    }
    return any_live(chunk);
}

/** One texel of an image. */
SOFT_INLINED uint32_t texel_of(const SoftLevel *image, uint32_t at) {
    uint32_t texel = 0;
    memcpy(&texel, image->texels + (size_t)at * sizeof texel, sizeof texel);
    return texel;
}

/** The numbers of texels inside an image side: held at its ends, or repeated by a mask. */
SOFT_INLINED Words wrap_texels(Signs at, uint32_t side, bool clamped) {
    const int32_t last = (int32_t)side - 1;
    if (!clamped)
        return (Words)(at & last);
    const Signs low = at & (at > 0);
    const Signs past = low > last;
    return (Words)((low & ~past) | (last & past));
}

/** Puts one number into both channels of a lane. */
SOFT_INLINED Pairs both_of(Words share) {
    return (Pairs)(share | share << 16u);
}

/** Where the lanes of a chunk lie in a texture. The places wrap around as the texture does. */
typedef struct Walk {
    Words u, v;
} Walk;

/** Fills lanes that are one step apart. */
SOFT_INLINED void step_lanes(Words *out, uint32_t from, uint32_t step) {
    typedef uint32_t Four __attribute__((vector_size(16)));
    Four lanes[CHUNK / 4];
    lanes[0] = (Four){from, from + step, from + 2u * step, from + 3u * step};
    for (size_t i = 1; i < CHUNK / 4; i++)
        lanes[i] = lanes[i - 1u] + 4u * step;
    memcpy(out, lanes, sizeof *out);
}

/** The texels around every lane, from the upper left one. */
enum { TAPS = 4 };

/** Numbers the texels that every lane takes: one, or four to mix. */
SOFT_INLINED void number_taps(const SoftLevel *image, const R_SamplerState *wraps, const Walk *walk,
                              Words at[TAPS]) {
    const Signs u = (Signs)walk->u >> PLACE_BITS;
    const Signs v = (Signs)walk->v >> PLACE_BITS;
    const bool clamp_u = wraps->wrap_u == R_WRAP_CLAMP;
    const bool clamp_v = wraps->wrap_v == R_WRAP_CLAMP;
    const Words x = wrap_texels(u, image->width, clamp_u);
    const Words right = wrap_texels(u + 1, image->width, clamp_u);
    const Words y = wrap_texels(v, image->height, clamp_v) * image->width;
    const Words below = wrap_texels(v + 1, image->height, clamp_v) * image->width;
    at[0] = y + x;
    at[1] = y + right;
    at[2] = below + x;
    at[3] = below + right;
}

/** Reads one texel for every lane. */
SOFT_INLINED Words gather(const SoftLevel *image, const Words *at) {
    uint32_t number[CHUNK];
    uint32_t texel[CHUNK];
    memcpy(number, at, sizeof number);
    for (size_t i = 0; i < CHUNK; i++)
        texel[i] = texel_of(image, number[i]);
    Words out;
    memcpy(&out, texel, sizeof out);
    return out;
}

/** The weights of the four texels around every lane by the share of the way to the next column and
 * row. They add up to WHOLE, so no channel runs into the next one. The three point filter cuts the
 * cell by the diagonal through its two other corners, and takes the three of the nearer half. */
SOFT_INLINED void weigh_taps(const Walk *walk, bool three, Words weights[TAPS]) {
    const Words across = walk->u >> (PLACE_BITS - FACTOR_BITS) & (WHOLE - 1u);
    const Words down = walk->v >> (PLACE_BITS - FACTOR_BITS) & (WHOLE - 1u);
    if (!three) {
        const Words both = (Words)((Pairs)across * (Pairs)down) >> FACTOR_BITS;
        weights[0] = (uint32_t)WHOLE - across - down + both;
        weights[1] = across - both;
        weights[2] = down - both;
        weights[3] = both;
        return;
    }
    const Words sum = across + down;
    const Words far = (Words)(sum >= (uint32_t)WHOLE);
    weights[0] = ((uint32_t)WHOLE - sum) & ~far;
    weights[1] = (across & ~far) | (((uint32_t)WHOLE - down) & far);
    weights[2] = (down & ~far) | (((uint32_t)WHOLE - across) & far);
    weights[3] = (sum - (uint32_t)WHOLE) & far;
}

/** Mixes the four texels around every lane. */
SOFT_INLINED void mix_taps(const SoftLevel *image, Chunk *chunk, const Words at[TAPS],
                           const Words weights[TAPS]) {
    Pairs low = {0};
    Pairs high = {0};
    for (size_t i = 0; i < TAPS; i++) {
        const Words texel = gather(image, &at[i]);
        const Pairs weight = both_of(weights[i]);
        low += (Pairs)(texel & PAIR) * weight;
        high += (Pairs)(texel >> 8u & PAIR) * weight;
    }
    chunk->red_blue = (low + HALF) >> 8u;
    chunk->green_alpha = (high + HALF) >> 8u;
}

/** A texture place in fixed point, half a texel back for the mix of four. */
SOFT_INLINED int32_t place_of(float coord, uint32_t side, bool smooth) {
    const float texels = coord * (float)side - (smooth ? 0.5f : 0.0f);
    return (int32_t)(fminf(fmaxf(texels, -FAR_PLACE), FAR_PLACE) * (float)(1 << PLACE_BITS));
}

/** The whole turns that a repeated image may drop, so a place far along it fits its fixed point. */
SOFT_INLINED float turns_of(float coord, uint32_t wrap) {
    return wrap == R_WRAP_REPEAT ? floorf(coord) : 0.0f;
}

/** Where the lanes of a chunk lie between its ends: in even steps, or by one over the distance at
 * both ends when that changes enough to see. */
SOFT_INLINED void walk_lanes(Words *out, int32_t from, int32_t to, uint32_t count,
                             const Floats *share) {
    if (share == nullptr) {
        step_lanes(out, (uint32_t)from, step_of(to - from, count));
        return;
    }
    const Floats way = *share * (float)(to - from);
    *out = (uint32_t)from + (Words) __builtin_convertvector(way, Signs);
}

/** The share of the way to the last lane that each lane has gone, by its perspective. */
SOFT_INLINED Floats lean_share(const float inverse[2], uint32_t count) {
    const Floats even = lane_places * (1.0f / (float)(count - 1u));
    return even * inverse[1] / (inverse[0] + (inverse[1] - inverse[0]) * even);
}

/** True when one over the distance changes over a chunk so much that even steps would show. They
 * are then off by a quarter of that share of the way. */
SOFT_INLINED bool leans(const float inverse[2]) {
    static constexpr float SEEN = 1.0f / 64.0f;
    return fabsf(inverse[1] - inverse[0]) > fminf(inverse[0], inverse[1]) * SEEN;
}

/** Reads the texels of a chunk between two texture places. inverse is one over the distance there.
 */
SOFT_INLINED void fetch_texels(const Brush *brush, Chunk *chunk, const float first[VALUES],
                               const float last[VALUES], const float inverse[2]) {
    const Paint *paint = brush->paint;
    const R_SamplerState *wraps = &paint->state.sampler;
    static const float PLAIN[2] = {1.0f, 1.0f};
    const SoftLevel *image = &paint->image->level[0];
    if (paint->smooth)
        image = level_near(brush->triangle, paint->image, PLAIN,
                           (const float[3]){1.0f / inverse[0], first[AT_U], first[AT_V]});
    const float turn_u = turns_of(first[AT_U], wraps->wrap_u);
    const float turn_v = turns_of(first[AT_V], wraps->wrap_v);
    const bool smooth = paint->smooth || paint->three_point;
    const int32_t u = place_of(first[AT_U] - turn_u, image->width, smooth);
    const int32_t v = place_of(first[AT_V] - turn_v, image->height, smooth);
    const int32_t end_u = place_of(last[AT_U] - turn_u, image->width, smooth);
    const int32_t end_v = place_of(last[AT_V] - turn_v, image->height, smooth);
    Floats share = {0};
    const bool exact = chunk->count > 2u && leans(inverse);
    if (exact)
        share = lean_share(inverse, chunk->count);
    Walk walk;
    walk_lanes(&walk.u, u, end_u, chunk->count, exact ? &share : nullptr);
    walk_lanes(&walk.v, v, end_v, chunk->count, exact ? &share : nullptr);
    Words at[TAPS];
    number_taps(image, wraps, &walk, at);
    if (smooth) {
        Words weights[TAPS];
        weigh_taps(&walk, paint->three_point, weights);
        mix_taps(image, chunk, at, weights);
        return;
    }
    const Words texel = gather(image, &at[0]);
    chunk->red_blue = (Pairs)(texel & PAIR);
    chunk->green_alpha = (Pairs)(texel >> 8u & PAIR);
}

/** The tile that a texel lies in, along one side. Exact for every place up to FAR_PLACE. */
SOFT_INLINED Words tile_of(Words texel) {
    enum { SHIFT = 21 };
    return texel * ((1u << SHIFT) / TILE_OWN + 1u) >> SHIFT;
}

/** Finds the texels of a chunk in the tiles of a kept wall, counted from the start of the pool.
 * False when the pool has no room for one of the tiles. */
SOFT_INLINED bool find_tiles(const Brush *brush, const Chunk *chunk, const Walk *walk,
                             uint32_t level, Words *out) {
    const KeptLevel *grid = &brush->triangle->kept->level[level];
    const Words x = wrap_texels((Signs)walk->u >> PLACE_BITS, grid->columns * TILE_OWN, true);
    const Words y = wrap_texels((Signs)walk->v >> PLACE_BITS, grid->rows * TILE_OWN, true);
    const Words column = tile_of(x);
    const Words row = tile_of(y);
    Words place = (y - row * TILE_OWN) * TILE_SIDE + (x - column * TILE_OWN);
    /* Counted from one, so a lane that does not show or has its tile is zero. */
    Words left = (row * grid->columns + column + grid->first + 1u) & chunk->live;
    for (uint32_t tile = __builtin_reduce_max(left); tile != 0; tile = __builtin_reduce_max(left)) {
        const int32_t held = Soft_KeepTile(brush->canvas, brush->triangle, tile - 1u, level);
        if (held == NO_TILE)
            return false;
        const Words here = (Words)(left == tile);
        place += (uint32_t)held * TILE_TEXELS & here;
        left &= ~here;
    }
    *out = place & chunk->live; /* any texel for a lane that does not show */
    return true;
}

/** Reads the texels of a chunk of a kept wall, with their light in them. False without room. */
SOFT_INLINED bool fetch_kept(const Brush *brush, Chunk *chunk, const float first[VALUES],
                             const float last[VALUES], const float inverse[2]) {
    const Kept *kept = brush->triangle->kept;
    const float here[3] = {1.0f / inverse[0], first[AT_U], first[AT_V]};
    const float texels = texels_a_pixel(brush->triangle, kept->level[0].scale, here);
    /* Half of them, so a pixel has a texel of its own at least and no wall looks softer. */
    const uint32_t level = level_of(texels * 0.5f, kept->levels);
    const KeptLevel *grid = &kept->level[level];
    Floats share = {0};
    const bool exact = chunk->count > 2u && leans(inverse);
    if (exact)
        share = lean_share(inverse, chunk->count);
    Walk walk;
    Words *const ways[2] = {&walk.u, &walk.v};
    for (size_t axis = 0; axis < 2u; axis++) {
        const float scale = grid->scale[axis];
        const float origin = grid->origin[axis];
        const int32_t from = place_of(first[AT_U + axis] * scale - origin, 1, true);
        const int32_t to = place_of(last[AT_U + axis] * scale - origin, 1, true);
        walk_lanes(ways[axis], from, to, chunk->count, exact ? &share : nullptr);
    }
    Words at[TAPS];
    if (!find_tiles(brush, chunk, &walk, level, &at[0]))
        return false;
    at[1] = at[0] + 1u;
    at[2] = at[0] + (uint32_t)TILE_SIDE;
    at[3] = at[2] + 1u;
    const SoftLevel pool = {.texels = (const uint8_t *)brush->canvas->keep->pool};
    Words weights[TAPS];
    weigh_taps(&walk, brush->paint->three_point, weights);
    mix_taps(&pool, chunk, at, weights);
    return true;
}

/** Gives a chunk the texels of its surface, or white. False for a kept wall without room. */
SOFT_INLINED bool take_texels(const Brush *brush, Chunk *chunk, const float first[VALUES],
                              const float last[VALUES], const float inverse[2]) {
    if (brush->triangle->kept != nullptr)
        return fetch_kept(brush, chunk, first, last, inverse);
    if (brush->paint->textured)
        fetch_texels(brush, chunk, first, last, inverse);
    else
        chunk->red_blue = chunk->green_alpha = (Pairs){0} + (uint16_t)BRIGHT;
    return true;
}

/** A share held from 0 to 1. */
SOFT_INLINED float hold_share(float share) {
    const float low = share > 0.0f ? share : 0.0f;
    return low < 1.0f ? low : 1.0f;
}

/** The factor of the light for every lane on the way between the two ends of a chunk. */
SOFT_INLINED void light_lanes(Halves *out, uint32_t count, float first, float last) {
    /* One whole of a factor on its way over the chunk. Sixteen bits hold it with the half step that
     * rounds it, or every surface would be a step darker than its light. */
    enum { LINE_BITS = 7, LINE_WHOLE = WHOLE << LINE_BITS, LINE_HALF = 1 << (LINE_BITS - 1) };
    const int32_t start = (int32_t)(hold_share(first) * (float)LINE_WHOLE);
    const uint32_t step = step_of((int32_t)(hold_share(last) * (float)LINE_WHOLE) - start, count);
    /* A lane outside the triangle may wrap and is not shown. */
    *out = ((uint16_t)(start + LINE_HALF) + (uint16_t)step * lane_steps) >> LINE_BITS;
}

/** Multiplies two channels of every lane by a factor of each. */
SOFT_INLINED void light_pairs(Pairs *color, const Halves *low, const Halves *high) {
    const Pairs factor =
        __builtin_shufflevector(*low, *high, 0, 16, 1, 17, 2, 18, 3, 19, 4, 20, 5, 21, 6, 22, 7, 23,
                                8, 24, 9, 25, 10, 26, 11, 27, 12, 28, 13, 29, 14, 30, 15, 31);
    *color = (*color * factor + HALF) >> 8u;
}

/** Lights the texels of a chunk. */
SOFT_INLINED void shade_chunk(const Brush *brush, Chunk *chunk, const float first[VALUES],
                              const float last[VALUES]) {
    Halves light[CHANNELS];
    light_lanes(&light[RED], chunk->count, first[AT_RED], last[AT_RED]);
    light[GREEN] = light[BLUE] = light[ALPHA] = light[RED];
    if (!brush->triangle->gray) {
        light_lanes(&light[GREEN], chunk->count, first[AT_GREEN], last[AT_GREEN]);
        light_lanes(&light[BLUE], chunk->count, first[AT_BLUE], last[AT_BLUE]);
    }
    if (brush->paint->reads_alpha)
        light_lanes(&light[ALPHA], chunk->count, first[AT_ALPHA], last[AT_ALPHA]);
    light_pairs(&chunk->red_blue, &light[RED], &light[BLUE]);
    light_pairs(&chunk->green_alpha, &light[GREEN], &light[ALPHA]);
}

/** Takes the pixels whose alpha is too low out of a chunk. */
SOFT_INLINED void cut_alpha(uint16_t cut, Chunk *chunk) {
    const Words alpha = (Words)chunk->green_alpha >> 16u;
    chunk->live &= (Words)((Signs)alpha >= (int32_t)cut);
    chunk->whole = __builtin_reduce_and(chunk->live) != 0;
}

/** True when no pixel of a chunk lies past the start of the fog. The depth runs straight from one
 * end to the other, so the two ends tell. */
SOFT_INLINED bool before_fog(const Fog *fog, const Chunk *chunk) {
    return chunk->depth[0] <= fog->near_at && chunk->depth[chunk->count - 1u] <= fog->near_at;
}

/** Mixes the fog into a chunk, by the depth of each pixel. */
SOFT_INLINED void mix_fog(const Fog *fog, Chunk *chunk) {
    const Floats way = (chunk->depth - fog->near_at) * fog->scale;
    const Floats low = (Floats)((Words)way & (Words)(way > 0.0f));
    const Words inside = (Words)(low < 1.0f);
    const Floats one = (Floats){0} + 1.0f;
    Floats factor = (Floats)(((Words)low & inside) | ((Words)one & ~inside));
    if (fog->soft) {
        const Floats curve = factor * factor * (3.0f - 2.0f * factor);
        factor += SOFT_SHARE * (curve - factor);
    }
    const Pairs share =
        both_of((Words) __builtin_convertvector(factor * (float)WHOLE + 0.5f, Signs));
    const Pairs rest = (uint16_t)WHOLE - share;
    const Words red_blue = (Words){0} + (fog->color[RED] | (uint32_t)fog->color[BLUE] << 16u);
    const Words green = (Words){0} + fog->color[GREEN];
    const Pairs alpha = (Pairs)((Words)chunk->green_alpha & ~(uint32_t)UINT16_MAX);
    chunk->red_blue = (chunk->red_blue * rest + (Pairs)red_blue * share + HALF) >> 8u;
    const Pairs mixed = (chunk->green_alpha * rest + (Pairs)green * share + HALF) >> 8u;
    chunk->green_alpha = (Pairs)((Words)mixed & UINT16_MAX) | alpha;
}

/** Blends the colors of a chunk over the pixels under them. Two shares that make one whole go into
 * one sum. Light that is added may pass the brightest step, and is held there. */
SOFT_INLINED void blend_chunk(uint32_t blend, Chunk *chunk, const Words *pixels) {
    const Words alpha = (Words)chunk->green_alpha >> 16u;
    const Pairs share = both_of(alpha + (alpha >> 7u)); /* alpha 255 counts as one whole */
    const Pairs under[2] = {(Pairs)(*pixels & PAIR), (Pairs)(*pixels >> 8u & PAIR)};
    Pairs *const color[2] = {&chunk->red_blue, &chunk->green_alpha};
    for (size_t i = 0; i < 2u; i++) {
        if (blend != R_BLEND_ADDITIVE) {
            const Pairs rest = (uint16_t)WHOLE - share;
            *color[i] = (*color[i] * share + under[i] * rest + HALF) >> 8u;
            continue;
        }
        const Pairs sum = under[i] + ((*color[i] * share + HALF) >> 8u);
        const Pairs fits = (Pairs)((SignedPairs)sum < BRIGHT);
        *color[i] = (sum & fits) | ((uint16_t)BRIGHT & ~fits);
    }
}

/** The pixels of a chunk. */
SOFT_INLINED void pack_chunk(const Chunk *chunk, Words *out) {
    *out = (Words)chunk->red_blue | ((Words)chunk->green_alpha & BRIGHT) << 8u | OPAQUE_ALPHA;
}

/** Writes a chunk whose every pixel shows and hides what was there. */
SOFT_INLINED void store_whole(const Brush *brush, const Chunk *chunk, size_t at) {
    const size_t in_band = at - brush->canvas->start;
    Words pixels;
    pack_chunk(chunk, &pixels);
    memcpy(brush->canvas->pixels + at, &pixels, sizeof pixels);
    if (!brush->paint->depth_write || brush->paint->found)
        return;
    memcpy(brush->canvas->depth + in_band, &chunk->depth, sizeof chunk->depth);
    const Words number = (Words){0} + brush->triangle->number;
    if (brush->paint->sorted)
        memcpy(brush->canvas->owner + in_band, &number, sizeof number);
}

/** Writes the depth of the live pixels of a chunk. */
SOFT_INLINED void store_depth(const Brush *brush, const Chunk *chunk, size_t at) {
    Words depth = {0};
    load_lanes(&depth, brush->canvas->depth + at, chunk->count);
    depth = ((Words)chunk->depth & chunk->live) | (depth & ~chunk->live);
    store_lanes(brush->canvas->depth + at, &depth, chunk->count);
    if (!brush->paint->sorted)
        return;
    Words owner = {0};
    load_lanes(&owner, brush->canvas->owner + at, chunk->count);
    owner = (chunk->live & brush->triangle->number) | (owner & ~chunk->live);
    store_lanes(brush->canvas->owner + at, &owner, chunk->count);
}

/** Writes the live pixels of a chunk and their depth. */
SOFT_INLINED void store_chunk(const Brush *brush, Chunk *chunk, size_t at) {
    if (chunk->whole && brush->paint->state.blend_mode == R_BLEND_NONE) {
        store_whole(brush, chunk, at);
        return;
    }
    Words under = {0};
    load_lanes(&under, brush->canvas->pixels + at, chunk->count);
    if (brush->paint->state.blend_mode != R_BLEND_NONE)
        blend_chunk(brush->paint->state.blend_mode, chunk, &under);
    Words pixels;
    pack_chunk(chunk, &pixels);
    pixels = (pixels & chunk->live) | (under & ~chunk->live);
    store_lanes(brush->canvas->pixels + at, &pixels, chunk->count);
    if (brush->paint->depth_write && !brush->paint->found)
        store_depth(brush, chunk, at - brush->canvas->start);
}

/** The values of a pixel after the division by w. */
SOFT_INLINED void divide(const float at[VALUES], float out[VALUES]) {
    const float w = 1.0f / fmaxf(at[AT_INVERSE], LEAST_W);
    for (size_t i = AT_U; i < VALUES; i++)
        out[i] = at[i] * w;
}

/** Draws the pixels of a chunk that passed the depth test. from is the way from the first corner of
 * the triangle. False for a kept wall that finds no room for its light. */
SOFT_INLINED bool color_chunk(Brush *brush, const float from[2], size_t pixel) {
    const Triangle *triangle = brush->triangle;
    const Paint *paint = brush->paint;
    Chunk *chunk = &brush->chunk;
    float at[VALUES];
    float end[VALUES];
    for (size_t i = 0; i < VALUES; i++) {
        at[i] =
            triangle->from.value[i] + triangle->across[i] * from[0] + triangle->down[i] * from[1];
        end[i] = at[i] + triangle->across[i] * (float)(chunk->count - 1u);
    }
    float first[VALUES] = {0};
    float last[VALUES] = {0};
    divide(at, first);
    divide(end, last);
    const float inverse[2] = {fmaxf(at[AT_INVERSE], LEAST_W), fmaxf(end[AT_INVERSE], LEAST_W)};
    if (!take_texels(brush, chunk, first, last, inverse))
        return false;
    stage_end(brush->timer, SOFT_STAGE_SAMPLE);
    if (triangle->kept == nullptr) /* its tiles have the light in them */
        shade_chunk(brush, chunk, first, last);
    if (paint->cut > 0)
        cut_alpha(paint->cut, chunk);
    stage_end(brush->timer, SOFT_STAGE_SHADE);
    if (paint->fog.on && !before_fog(&paint->fog, chunk))
        mix_fog(&paint->fog, chunk);
    stage_end(brush->timer, SOFT_STAGE_FOG);
    store_chunk(brush, chunk, pixel);
    stage_end(brush->timer, SOFT_STAGE_BLEND);
    return true;
}

/** The depth of the first pixel of a chunk, and how it changes from one to the next. */
SOFT_INLINED void depth_line(const Triangle *triangle, const float from[2], float line[2]) {
    line[0] = triangle->from.value[AT_DEPTH] + triangle->across[AT_DEPTH] * from[0] +
              triangle->down[AT_DEPTH] * from[1];
    line[1] = triangle->across[AT_DEPTH];
}

/** The part of a row that is known to be out of reach of every shot and shadow. */
typedef struct Calm {
    uint32_t end;  /* of the part */
    uint32_t step; /* the pixels that are asked about at once */
} Calm;

/** True when a shot or a shadow can reach the chunk at x of a row that ends at end. It asks about
 * long stretches first, and halves one that is reached down to the chunk. */
SOFT_INLINED bool is_stirred(const Brush *brush, Calm *calm, uint32_t x, uint32_t y, uint32_t end) {
    while (x >= calm->end) {
        const uint32_t stop = end - x < calm->step ? end : x + calm->step;
        const Span span = {.y = y, .start = x, .end = stop};
        if (!Soft_IsStirred(brush->canvas, brush->triangle, &span)) {
            calm->end = stop;
            calm->step *= 2u;
        } else if (calm->step == CHUNK) {
            return true;
        } else {
            calm->step /= 2u;
        }
    }
    return false;
}

/** Draws the pixels of a row between two edges. */
SOFT_INLINED void draw_row(Brush *brush, uint32_t y, const float edges[2]) {
    const Triangle *triangle = brush->triangle;
    const Paint *paint = brush->paint;
    const uint32_t start = Soft_PixelAt(fminf(edges[0], edges[1]), paint->left, paint->right);
    const uint32_t end = Soft_PixelAt(fmaxf(edges[0], edges[1]), paint->left, paint->right);
    const size_t row = (size_t)y * brush->canvas->width;
    const float down = (float)y + 0.5f - triangle->from.y;
    stage_end(brush->timer, SOFT_STAGE_SETUP);
    if (!paint->plain) {
        const Span span = {.y = y, .start = start, .end = end};
        Soft_ShadeRow(brush->canvas, paint, triangle, &span);
        stage_end(brush->timer, SOFT_STAGE_SHADE);
        return;
    }
    Calm calm = {.end = triangle->stirred ? start : end, .step = CHUNK};
    while (calm.step < end - start)
        calm.step *= 2u;
    for (uint32_t x = start; x < end; x += CHUNK) {
        const float from[2] = {(float)x + 0.5f - triangle->from.x, down};
        float line[2];
        depth_line(triangle, from, line);
        brush->chunk.count = end - x < CHUNK ? end - x : CHUNK;
        const bool shows = paint->found ? take_found(brush, &brush->chunk, row + x, line)
                                        : test_depth(brush, &brush->chunk, row + x, line);
        stage_end(brush->timer, SOFT_STAGE_DEPTH);
        if (!shows)
            continue;
        if (!is_stirred(brush, &calm, x, y, end) && color_chunk(brush, from, row + x))
            continue;
        const Span span = {.y = y, .start = x, .end = x + brush->chunk.count};
        Soft_ShadeRow(brush->canvas, triangle->whole, triangle, &span);
        stage_end(brush->timer, SOFT_STAGE_SHADE);
    }
}

SOFT_VARIANTS
void Soft_RasterTriangle(const Canvas *canvas, const Paint *paint, const Triangle *triangle,
                         uint32_t first, uint32_t end, StageTimer *timer) {
    Brush brush = {.canvas = canvas, .paint = paint, .triangle = triangle, .timer = timer};
    const uint32_t last = triangle->bottom < end ? triangle->bottom : end;
    for (uint32_t y = triangle->top > first ? triangle->top : first; y < last; y++) {
        stage_start(timer, ROWS_A_MEASURE);
        float edges[2];
        Soft_RowEdges(triangle, y, edges);
        draw_row(&brush, y, edges);
    }
}

SOFT_VARIANTS
void Soft_FindTriangle(const Canvas *canvas, const Paint *paint, const Triangle *triangle,
                       uint32_t first, uint32_t end) {
    Brush brush = {.canvas = canvas, .paint = paint, .triangle = triangle};
    const uint32_t last = triangle->bottom < end ? triangle->bottom : end;
    for (uint32_t y = triangle->top > first ? triangle->top : first; y < last; y++) {
        float edges[2];
        Soft_RowEdges(triangle, y, edges);
        const uint32_t stop = Soft_PixelAt(fmaxf(edges[0], edges[1]), paint->left, paint->right);
        const size_t row = (size_t)y * canvas->width;
        for (uint32_t x = Soft_PixelAt(fminf(edges[0], edges[1]), paint->left, paint->right);
             x < stop; x += CHUNK) {
            const float from[2] = {(float)x + 0.5f - triangle->from.x,
                                   (float)y + 0.5f - triangle->from.y};
            float line[2];
            depth_line(triangle, from, line);
            brush.chunk.count = stop - x < CHUNK ? stop - x : CHUNK;
            if (test_depth(&brush, &brush.chunk, row + x, line))
                store_depth(&brush, &brush.chunk, row + x - canvas->start);
        }
    }
}
