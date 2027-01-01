/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "tiny/tiny_raster.h"

#include <math.h>
#include <string.h>

/* The pixels of a row are worked on in chunks of 16 lanes. The lanes are the vector types of the
 * compiler, which become SSE2, AVX2 or NEON registers, whatever the build is for. The colors of a
 * chunk are two vectors: red and blue in one, green and alpha in the other, each channel with room
 * for eight bits above it. */

/** Part of the one loop of a row, so that each variant of Tiny_RasterTriangle holds all of it. */
#define INLINED static inline __attribute__((always_inline))

/** The pixels of a row that are worked on together. Perspective is exact at both ends of them. */
enum { CHUNK = 16 };
/** One whole in the fixed point of a color factor. */
enum { WHOLE = 256 };
/** The bits after the point of a texture place and of a color on its way over a chunk. */
enum { PLACE_BITS = 16, FACTOR_BITS = 8 };
/** One row out of this many is measured. No scene repeats itself by it. */
enum { ROWS_A_MEASURE = 31 };

static constexpr uint32_t OPAQUE_ALPHA = 0xFF000000u;
/** Two channels of a pixel with room for eight bits above each. */
static constexpr uint32_t PAIR = 0x00FF00FFu;
/** A w below this lies at the eye. */
static constexpr float LEAST_W = 1e-6f;
/** The farthest texture place, in texels, that fits its fixed point. */
static constexpr float FAR_PLACE = 8192.0f;
/** How much of the enhanced fog is the soft curve, as in code/sys/shaders/fog_depth.glsl. */
static constexpr float SOFT_SHARE = 0.65f;

/** One number for each lane. */
typedef float Floats __attribute__((vector_size(CHUNK * 4)));
typedef int32_t Signs __attribute__((vector_size(CHUNK * 4)));
typedef uint32_t Words __attribute__((vector_size(CHUNK * 4)));
typedef uint16_t Halves __attribute__((vector_size(CHUNK * 2)));
typedef uint8_t Bytes __attribute__((vector_size(CHUNK)));
/** Two channels for each lane. */
typedef uint16_t Pairs __attribute__((vector_size(CHUNK * 4)));
typedef int16_t SignedPairs __attribute__((vector_size(CHUNK * 4)));

static const Floats lane_places = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};
static const Signs lane_numbers = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};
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

uint32_t Tiny_PixelAt(float edge, uint32_t low, uint32_t high) {
    const float pixel = ceilf(edge - 0.5f);
    if (!(pixel > (float)low))
        return low;
    return pixel < (float)high ? (uint32_t)pixel : high;
}

/** Copies lanes of four bytes. */
INLINED void copy_lanes(void *to, const void *from, uint32_t count) {
    if (count == CHUNK)
        memcpy(to, from, CHUNK * sizeof(uint32_t)); /* a fixed size needs no call */
    else
        memcpy(to, from, count * sizeof(uint32_t));
}

/** Divides the way over a chunk by its steps and drops the fraction, as an integer division does.
 * The way is at most 2 to the power of 30, for which the factors give the exact answer. */
INLINED uint32_t step_of(int32_t way, uint32_t count) {
    enum { SHIFT = 34 };
#define TINY_PART(gaps) (((uint64_t)1u << SHIFT) / (gaps) + 1u)
    static const uint64_t parts[CHUNK + 1] = {0,
                                              0,
                                              0,
                                              TINY_PART(2),
                                              TINY_PART(3),
                                              TINY_PART(4),
                                              TINY_PART(5),
                                              TINY_PART(6),
                                              TINY_PART(7),
                                              TINY_PART(8),
                                              TINY_PART(9),
                                              TINY_PART(10),
                                              TINY_PART(11),
                                              TINY_PART(12),
                                              TINY_PART(13),
                                              TINY_PART(14),
                                              TINY_PART(15)};
#undef TINY_PART
    if (count <= 2u)
        return (uint32_t)way;
    const uint64_t length = way < 0 ? (uint64_t)-(int64_t)way : (uint64_t)way;
    const uint32_t step = (uint32_t)(length * parts[count] >> SHIFT);
    return way < 0 ? 0u - step : step;
}

/** Lets a surface show at the pixels where it ties with a later one that was drawn before it. */
static void settle_ties(Chunk *chunk, const Words *tied, const uint8_t *owner, uint8_t number) {
    for (uint32_t i = 0; i < chunk->count; i++)
        if ((*tied)[i] != 0 && number < owner[i])
            chunk->live[i] = UINT32_MAX;
}

/** Tests the depth of a chunk. False when no pixel of it shows. */
INLINED bool test_depth(const Brush *brush, Chunk *chunk, size_t pixel, const float line[2]) {
    const Paint *paint = brush->paint;
    Floats there = {0};
    copy_lanes(&there, brush->canvas->depth + (pixel - brush->canvas->start), chunk->count);
    const Words inside = (Words)(lane_numbers < (int32_t)chunk->count);
    chunk->depth = line[0] + line[1] * lane_places;
    chunk->live = inside;
    if (paint->depth_test)
        chunk->live &= (Words)(chunk->depth < there);
    if (paint->number != 0) {
        const Words tied = (Words)(chunk->depth == there) & inside;
        if (__builtin_reduce_or(tied) != 0)
            settle_ties(chunk, &tied, brush->canvas->owner + (pixel - brush->canvas->start),
                        paint->number);
    }
    chunk->whole = __builtin_reduce_and(chunk->live) != 0;
    return chunk->whole || __builtin_reduce_or(chunk->live) != 0;
}

/** One texel of an image. */
INLINED uint32_t texel_of(const Image *image, uint32_t at) {
    uint32_t texel = 0;
    memcpy(&texel, image->texels + (size_t)at * sizeof texel, sizeof texel);
    return texel;
}

/** A texel number inside an image side. */
INLINED uint32_t wrap_texel(int32_t at, uint32_t side, bool clamped) {
    if (!clamped)
        return (uint32_t)at & (side - 1u);
    if (at < 0)
        return 0;
    return (uint32_t)at < side ? (uint32_t)at : side - 1u;
}

/** Puts one number into both channels of a lane. */
INLINED Pairs both_of(Words share) {
    return (Pairs)(share | share << 16u);
}

/** Where the lanes of a chunk lie in a texture. The places wrap around as the texture does. */
typedef struct Walk {
    Words u, v;
} Walk;

/** Fills lanes that are one step apart. */
INLINED void step_lanes(Words *out, uint32_t from, uint32_t step) {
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
INLINED void number_taps(const Image *image, const Walk *walk, Words at[TAPS]) {
    const Signs u = (Signs)walk->u >> PLACE_BITS;
    const Signs v = (Signs)walk->v >> PLACE_BITS;
    if (!image->clamp_u && !image->clamp_v) {
        const Words x = (Words)u & (image->width - 1u);
        const Words right = (Words)(u + 1) & (image->width - 1u);
        const Words y = ((Words)v & (image->height - 1u)) << image->row_bits;
        const Words below = ((Words)(v + 1) & (image->height - 1u)) << image->row_bits;
        at[0] = y + x;
        at[1] = y + right;
        at[2] = below + x;
        at[3] = below + right;
        return;
    }
    for (uint32_t i = 0; i < CHUNK; i++) {
        const uint32_t x = wrap_texel(u[i], image->width, image->clamp_u);
        const uint32_t right = wrap_texel(u[i] + 1, image->width, image->clamp_u);
        const uint32_t y = wrap_texel(v[i], image->height, image->clamp_v) << image->row_bits;
        const uint32_t below = wrap_texel(v[i] + 1, image->height, image->clamp_v)
                               << image->row_bits;
        at[0][i] = y + x;
        at[1][i] = y + right;
        at[2][i] = below + x;
        at[3][i] = below + right;
    }
}

/** Reads one texel for every lane. */
INLINED Words gather(const Image *image, const Words *at) {
    uint32_t number[CHUNK];
    uint32_t texel[CHUNK];
    memcpy(number, at, sizeof number);
    for (size_t i = 0; i < CHUNK; i++)
        texel[i] = texel_of(image, number[i]);
    Words out;
    memcpy(&out, texel, sizeof out);
    return out;
}

/** Mixes the four texels around every lane by the share of the way to the next column and row. */
INLINED void mix_taps(const Image *image, Chunk *chunk, const Walk *walk, const Words at[TAPS]) {
    const Words across = walk->u >> (PLACE_BITS - FACTOR_BITS) & (WHOLE - 1u);
    const Words down = walk->v >> (PLACE_BITS - FACTOR_BITS) & (WHOLE - 1u);
    /* The four weights add up to WHOLE, so no channel runs into the next one. */
    const Words both = (Words)((Pairs)across * (Pairs)down) >> FACTOR_BITS;
    const Words weights[TAPS] = {(uint32_t)WHOLE - across - down + both, across - both, down - both,
                                 both};
    Pairs low = {0};
    Pairs high = {0};
    for (size_t i = 0; i < TAPS; i++) {
        const Words texel = gather(image, &at[i]);
        const Pairs weight = both_of(weights[i]);
        low += (Pairs)(texel & PAIR) * weight;
        high += (Pairs)(texel >> 8u & PAIR) * weight;
    }
    chunk->red_blue = low >> 8u;
    chunk->green_alpha = high >> 8u;
}

/** A texture place in fixed point, half a texel back for the mix of four. */
INLINED int32_t place_of(const Image *image, float coord, uint32_t side) {
    const float texels = coord * (float)side - (image->smooth ? 0.5f : 0.0f);
    return (int32_t)(fminf(fmaxf(texels, -FAR_PLACE), FAR_PLACE) * (float)(1 << PLACE_BITS));
}

/** Reads the texels of a chunk between two texture places. */
INLINED void fetch_texels(const Image *image, Chunk *chunk, const float first[VALUES],
                          const float last[VALUES]) {
    const int32_t u = place_of(image, first[AT_U], image->width);
    const int32_t v = place_of(image, first[AT_V], image->height);
    Walk walk;
    step_lanes(&walk.u, (uint32_t)u,
               step_of(place_of(image, last[AT_U], image->width) - u, chunk->count));
    step_lanes(&walk.v, (uint32_t)v,
               step_of(place_of(image, last[AT_V], image->height) - v, chunk->count));
    Words at[TAPS];
    number_taps(image, &walk, at);
    if (image->smooth) {
        mix_taps(image, chunk, &walk, at);
        return;
    }
    const Words texel = gather(image, &at[0]);
    chunk->red_blue = (Pairs)(texel & PAIR);
    chunk->green_alpha = (Pairs)(texel >> 8u & PAIR);
}

/** A share held from 0 to 1. */
INLINED float hold_share(float share) {
    const float low = share > 0.0f ? share : 0.0f;
    return low < 1.0f ? low : 1.0f;
}

/** The factor of the light for every lane on the way between the two ends of a chunk. */
INLINED void light_lanes(Halves *out, uint32_t count, float first, float last) {
    /* One whole of a factor on its way over the chunk. Sixteen bits hold it. */
    enum { LINE_BITS = 7, LINE_WHOLE = WHOLE << LINE_BITS };
    const int32_t start = (int32_t)(hold_share(first) * (float)LINE_WHOLE);
    const uint32_t step = step_of((int32_t)(hold_share(last) * (float)LINE_WHOLE) - start, count);
    /* A lane outside the triangle may wrap and is not shown. */
    *out = ((uint16_t)start + (uint16_t)step * lane_steps) >> LINE_BITS;
}

/** Multiplies two channels of every lane by a factor of each. */
INLINED void light_pairs(Pairs *color, const Halves *low, const Halves *high) {
    const Pairs factor =
        __builtin_shufflevector(*low, *high, 0, 16, 1, 17, 2, 18, 3, 19, 4, 20, 5, 21, 6, 22, 7, 23,
                                8, 24, 9, 25, 10, 26, 11, 27, 12, 28, 13, 29, 14, 30, 15, 31);
    *color = *color * factor >> 8u;
}

/** Lights the texels of a chunk. */
INLINED void shade_chunk(const Brush *brush, Chunk *chunk, const float first[VALUES],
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
INLINED void cut_alpha(uint16_t cut, Chunk *chunk) {
    const Words alpha = (Words)chunk->green_alpha >> 16u;
    chunk->live &= (Words)((Signs)alpha >= (int32_t)cut);
    chunk->whole = __builtin_reduce_and(chunk->live) != 0;
}

/** True when no pixel of a chunk lies past the start of the fog. The depth runs straight from one
 * end to the other, so the two ends tell. */
INLINED bool before_fog(const Fog *fog, const Chunk *chunk) {
    return chunk->depth[0] <= fog->near_at && chunk->depth[chunk->count - 1u] <= fog->near_at;
}

/** Mixes the fog into a chunk, by the depth of each pixel. */
INLINED void mix_fog(const Fog *fog, Chunk *chunk) {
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
    chunk->red_blue = (chunk->red_blue * rest + (Pairs)red_blue * share) >> 8u;
    const Pairs mixed = (chunk->green_alpha * rest + (Pairs)green * share) >> 8u;
    chunk->green_alpha = (Pairs)((Words)mixed & UINT16_MAX) | alpha;
}

/** Blends two channels of a chunk over those under them. */
INLINED void blend_pairs(Pairs *color, const Pairs *under, const Pairs *share, const Pairs *rest) {
    const Pairs sum = (*under * *rest >> 8u) + (*color * *share >> 8u);
    const Pairs fits = (Pairs)((SignedPairs)sum < BRIGHT);
    *color = (sum & fits) | ((uint16_t)BRIGHT & ~fits);
}

/** Blends the colors of a chunk over the pixels under them. */
INLINED void blend_chunk(uint32_t blend, Chunk *chunk, const Words *pixels) {
    const Words alpha = (Words)chunk->green_alpha >> 16u;
    const Pairs share = both_of(alpha + (alpha >> 7u)); /* alpha 255 counts as one whole */
    Pairs rest = (Pairs){0} + (uint16_t)WHOLE;
    if (blend != R_BLEND_ADDITIVE)
        rest -= share;
    const Pairs red_blue = (Pairs)(*pixels & PAIR);
    const Pairs green_alpha = (Pairs)(*pixels >> 8u & PAIR);
    blend_pairs(&chunk->red_blue, &red_blue, &share, &rest);
    blend_pairs(&chunk->green_alpha, &green_alpha, &share, &rest);
}

/** The pixels of a chunk. */
INLINED void pack_chunk(const Chunk *chunk, Words *out) {
    *out = (Words)chunk->red_blue | ((Words)chunk->green_alpha & BRIGHT) << 8u | OPAQUE_ALPHA;
}

/** Writes a chunk whose every pixel shows and hides what was there. */
INLINED void store_whole(const Brush *brush, const Chunk *chunk, size_t at) {
    const size_t in_band = at - brush->canvas->start;
    Words pixels;
    pack_chunk(chunk, &pixels);
    memcpy(brush->canvas->pixels + at, &pixels, sizeof pixels);
    if (brush->paint->depth_write)
        memcpy(brush->canvas->depth + in_band, &chunk->depth, sizeof chunk->depth);
    if (brush->paint->number != 0)
        memset(brush->canvas->owner + in_band, brush->paint->number, CHUNK);
}

/** Writes the depth of the live pixels of a chunk. */
INLINED void store_depth(const Brush *brush, const Chunk *chunk, size_t at) {
    Words depth = {0};
    copy_lanes(&depth, brush->canvas->depth + at, chunk->count);
    depth = ((Words)chunk->depth & chunk->live) | (depth & ~chunk->live);
    copy_lanes(brush->canvas->depth + at, &depth, chunk->count);
    if (brush->paint->number == 0)
        return;
    uint8_t live[CHUNK];
    const Bytes shown = __builtin_convertvector(chunk->live, Bytes);
    memcpy(live, &shown, sizeof live);
    uint8_t *owner = brush->canvas->owner + at;
    for (uint32_t i = 0; i < chunk->count; i++)
        owner[i] = live[i] != 0 ? brush->paint->number : owner[i];
}

/** Writes the live pixels of a chunk and their depth. */
INLINED void store_chunk(const Brush *brush, Chunk *chunk, size_t at) {
    if (chunk->whole && brush->paint->blend == R_BLEND_NONE) {
        store_whole(brush, chunk, at);
        return;
    }
    Words under = {0};
    copy_lanes(&under, brush->canvas->pixels + at, chunk->count);
    if (brush->paint->blend != R_BLEND_NONE)
        blend_chunk(brush->paint->blend, chunk, &under);
    Words pixels;
    pack_chunk(chunk, &pixels);
    pixels = (pixels & chunk->live) | (under & ~chunk->live);
    copy_lanes(brush->canvas->pixels + at, &pixels, chunk->count);
    if (brush->paint->depth_write)
        store_depth(brush, chunk, at - brush->canvas->start);
}

/** The values of a pixel after the division by w. */
INLINED void divide(const float at[VALUES], float out[VALUES]) {
    const float w = 1.0f / fmaxf(at[AT_INVERSE], LEAST_W);
    for (size_t i = AT_U; i < VALUES; i++)
        out[i] = at[i] * w;
}

/** Draws the pixels of a chunk that passed the depth test. from is the way from the first corner of
 * the triangle. */
INLINED void color_chunk(Brush *brush, const float from[2], size_t pixel) {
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
    if (paint->textured)
        fetch_texels(&paint->image, chunk, first, last);
    else
        chunk->red_blue = chunk->green_alpha = (Pairs){0} + (uint16_t)BRIGHT;
    stage_end(brush->timer, TINY_STAGE_SAMPLE);
    shade_chunk(brush, chunk, first, last);
    if (paint->cut > 0)
        cut_alpha(paint->cut, chunk);
    stage_end(brush->timer, TINY_STAGE_SHADE);
    if (paint->fog.on && !before_fog(&paint->fog, chunk))
        mix_fog(&paint->fog, chunk);
    stage_end(brush->timer, TINY_STAGE_FOG);
    store_chunk(brush, chunk, pixel);
    stage_end(brush->timer, TINY_STAGE_BLEND);
}

/** Draws the pixels of a row between two edges. */
INLINED void draw_row(Brush *brush, uint32_t y, const float edges[2]) {
    const Triangle *triangle = brush->triangle;
    const Paint *paint = brush->paint;
    const uint32_t start = Tiny_PixelAt(fminf(edges[0], edges[1]), paint->left, paint->right);
    const uint32_t end = Tiny_PixelAt(fmaxf(edges[0], edges[1]), paint->left, paint->right);
    const size_t row = (size_t)y * brush->canvas->width;
    const float down = (float)y + 0.5f - triangle->from.y;
    stage_end(brush->timer, TINY_STAGE_SETUP);
    for (uint32_t x = start; x < end; x += CHUNK) {
        const float from[2] = {(float)x + 0.5f - triangle->from.x, down};
        const float line[2] = {triangle->from.value[AT_DEPTH] +
                                   triangle->across[AT_DEPTH] * from[0] +
                                   triangle->down[AT_DEPTH] * from[1],
                               triangle->across[AT_DEPTH]};
        brush->chunk.count = end - x < CHUNK ? end - x : CHUNK;
        const bool shows = test_depth(brush, &brush->chunk, row + x, line);
        stage_end(brush->timer, TINY_STAGE_DEPTH);
        if (shows)
            color_chunk(brush, from, row + x);
    }
}

/** Where an edge crosses a height. The corners of an edge come from the top down. */
INLINED float cross_at(const float a[2], const float b[2], float y) {
    return a[0] + (y - a[1]) * (b[0] - a[0]) / (b[1] - a[1]);
}

/* The processor picks the variant for its registers when the program starts. Both do the same
 * arithmetic, so both give the same pixels. A sanitizer build keeps the plain one, since its
 * runtime is not up yet when the pick is made. */
#if defined(__x86_64__) && !__has_feature(address_sanitizer) && !__has_feature(thread_sanitizer)
__attribute__((target_clones("avx2", "default")))
#endif
void Tiny_RasterTriangle(const Canvas *canvas, const Paint *paint, const Triangle *triangle,
                         uint32_t first, uint32_t end, StageTimer *timer) {
    Brush brush = {.canvas = canvas, .paint = paint, .triangle = triangle, .timer = timer};
    const float *top = triangle->order[0];
    const float *middle = triangle->order[1];
    const float *bottom = triangle->order[2];
    const uint32_t last = triangle->bottom < end ? triangle->bottom : end;
    for (uint32_t y = triangle->top > first ? triangle->top : first; y < last; y++) {
        stage_start(timer, ROWS_A_MEASURE);
        const float height = (float)y + 0.5f;
        const float edges[2] = {cross_at(top, bottom, height),
                                height < middle[1] ? cross_at(top, middle, height)
                                                   : cross_at(middle, bottom, height)};
        draw_row(&brush, y, edges);
    }
}
