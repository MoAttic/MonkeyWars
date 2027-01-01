/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "tiny/tiny_view.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/** The pixels of a row that are worked on together. Perspective is exact at both ends of them. */
enum { CHUNK = 16 };
/** What changes over a triangle: the depth, one over w, and the rest divided by w. */
enum { AT_DEPTH, AT_INVERSE, AT_U, AT_V, AT_RED, AT_GREEN, AT_BLUE, AT_ALPHA, VALUES };
/** The color channels of a pixel. */
enum { RED, GREEN, BLUE, ALPHA, CHANNELS };
/** The corners of a triangle, and the most that a cut at the near plane leaves. */
enum { CORNERS = 3, CUT_CORNERS = 4 };
/** One whole in the fixed point of a color factor, and the brightest channel. */
enum { WHOLE = 256, BRIGHT = 255 };
/** The bits after the point of a texture place and of a color on its way over a chunk. */
enum { PLACE_BITS = 16, FACTOR_BITS = 8 };

static constexpr uint32_t OPAQUE_ALPHA = 0xFF000000u;
/** Two channels of a pixel with room for eight bits above each. */
static constexpr uint32_t PAIR = 0x00FF00FFu;
/** A w below this lies at the eye. */
static constexpr float LEAST_W = 1e-6f;
/** The farthest texture place, in texels, that fits its fixed point. */
static constexpr float FAR_PLACE = 8192.0f;

/** A vertex after the matrix. */
typedef struct Point {
    float clip[4];
    float uv[2];
    float color[CHANNELS];
} Point;

/** The pixels of a chunk on their way to the picture. Each step works on all CHUNK lanes, so the
 * compiler can take several at once. */
typedef struct Chunk {
    uint32_t count;       /* lanes inside the triangle, from the left */
    uint32_t live[CHUNK]; /* all bits for a pixel that shows, no bit for one that does not */
    float depth[CHUNK];
    uint32_t texel[CHUNK];
    uint16_t color[CHANNELS][CHUNK];
} Chunk;

struct TinyView {
    uint32_t width, height;
    uint32_t *pixels;
    float *depth;
    Point *points;
    size_t point_room;
    size_t triangles;
    Chunk chunk; /* the one being drawn */
};

/** A corner on the screen. */
typedef struct Corner {
    float x, y;
    float value[VALUES];
} Corner;

/** A texture with what its sampler needs. */
typedef struct Image {
    const uint8_t *texels;
    uint32_t width, height;
    bool clamp_u, clamp_v, smooth;
} Image;

/** The fog of a pass. The factor grows from 0 at near_at to 1 after a depth of one over scale. */
typedef struct Fog {
    bool on;
    float near_at, scale;
    uint16_t color[CHANNELS];
} Fog;

/** Everything that stays the same over a batch. */
typedef struct Paint {
    TinyView *view;
    Image image;
    Fog fog;
    uint32_t left, top, right, bottom; /* the pixels that may change */
    float view_x, view_y, half_width, half_height;
    float depth_low, depth_range;
    uint32_t cull, blend;
    uint16_t cut; /* the least alpha that shows, 0 for no cut */
    bool textured, depth_test, depth_write;
} Paint;

/** A triangle on the screen: its corners from the top down and how its values change. */
typedef struct Slope {
    const Corner *from;
    float across[VALUES], down[VALUES];
} Slope;

TinyView *Tiny_ViewCreate(uint32_t width, uint32_t height) {
    const bool sized = width > 0 && height > 0;
    if (!sized || width > TINY_VIEW_EDGE || height > TINY_VIEW_EDGE)
        return nullptr;
    TinyView *view = calloc(1, sizeof *view);
    if (view == nullptr)
        return nullptr;
    const size_t count = (size_t)width * height;
    *view = (TinyView){.width = width, .height = height};
    view->pixels = calloc(count, sizeof *view->pixels);
    view->depth = calloc(count, sizeof *view->depth);
    if (view->pixels == nullptr || view->depth == nullptr) {
        Tiny_ViewDestroy(view);
        return nullptr;
    }
    return view;
}

void Tiny_ViewDestroy(TinyView *view) {
    if (view == nullptr)
        return;
    free(view->pixels);
    free(view->depth);
    free(view->points);
    free(view);
}

const uint32_t *Tiny_ViewPixels(const TinyView *view) {
    return view->pixels;
}

size_t Tiny_ViewTriangles(const TinyView *view) {
    return view->triangles;
}

/** A share from 0 to 1 as a whole number up to a largest one. */
static uint16_t fixed_share(float share, uint16_t most) {
    const float held = fminf(fmaxf(share, 0.0f), 1.0f);
    return (uint16_t)(held * (float)most + 0.5f);
}

/** Packs the channels of a pixel. */
static uint32_t pack_pixel(uint32_t red, uint32_t green, uint32_t blue) {
    return red | green << 8u | blue << 16u | OPAQUE_ALPHA;
}

/** Clears what a pass asks for, over the whole picture. */
static void clear_view(TinyView *view, const R_Pass *pass) {
    const size_t count = (size_t)view->width * view->height;
    if ((pass->clear_flags & R_CLEAR_COLOR) != 0) {
        const uint32_t color = pack_pixel(fixed_share(pass->clear_color[RED], BRIGHT),
                                          fixed_share(pass->clear_color[GREEN], BRIGHT),
                                          fixed_share(pass->clear_color[BLUE], BRIGHT));
        for (size_t i = 0; i < count; i++)
            view->pixels[i] = color;
    }
    if ((pass->clear_flags & R_CLEAR_DEPTH) != 0)
        for (size_t i = 0; i < count; i++)
            view->depth[i] = pass->clear_depth;
}

/** True for a texture side that a mask repeats and that the fixed point of a place holds. */
static bool side_ok(uint32_t side) {
    return side > 0 && side <= 4096u && (side & (side - 1u)) == 0;
}

/** True for a wrap this picture draws. */
static bool wrap_ok(uint32_t wrap) {
    return wrap == R_WRAP_REPEAT || wrap == R_WRAP_CLAMP;
}

/** Reads the texture of a batch. False for one this picture does not sample. */
static bool read_image(Image *image, const R_Pass *pass, const R_Batch *batch,
                       const R_SamplerState *sampler) {
    const R_Material *material = &pass->mesh.materials[batch->material_index];
    if (material->later_texture[0] != 0 || material->texture_index >= pass->mesh.texture_count)
        return false;
    const R_Texture *texture = &pass->mesh.textures[material->texture_index];
    const bool point =
        sampler->filter == R_FILTER_NEAREST || pass->texture_filter == R_TEXFILTER_POINT;
    *image = (Image){.texels = texture->rgba8,
                     .width = texture->width,
                     .height = texture->height,
                     .clamp_u = sampler->wrap_u == R_WRAP_CLAMP,
                     .clamp_v = sampler->wrap_v == R_WRAP_CLAMP,
                     .smooth = !point};
    if (!point && pass->texture_filter != R_TEXFILTER_HARDWARE)
        return false;
    const bool wrapped = wrap_ok(sampler->wrap_u) && wrap_ok(sampler->wrap_v);
    return wrapped && side_ok(texture->width) && side_ok(texture->height);
}

/** Reads the fog of a pass. False for a fog this picture does not draw. */
static bool read_fog(Fog *fog, const R_FogState *state) {
    *fog = (Fog){.on = state->enabled};
    if (!state->enabled)
        return true;
    if (state->mode != R_FOG_LINEAR_DEPTH || state->mix == R_FOG_MIX_ALPHA)
        return false;
    fog->near_at = state->near_plane;
    fog->scale = 1.0f / (state->far_plane - state->near_plane);
    if (state->mix == R_FOG_MIX_COLOR)
        for (size_t c = RED; c <= BLUE; c++)
            fog->color[c] = fixed_share(state->color[c], BRIGHT);
    return true;
}

/** True when a draw state asks for nothing but what this picture draws. */
static bool state_ok(const R_DrawState *state) {
    const bool plain = state->tint_amount == 0.0f && state->soft == 0.0f;
    const bool shifted = state->tile_shift_s != 0 || state->tile_shift_t != 0;
    const bool combined = state->combiner_mode != R_COMBINER_MODULATE &&
                          state->combiner_mode != R_COMBINER_UNTEXTURED;
    if (!plain || shifted || combined)
        return false;
    const bool compared = state->alpha_compare == R_ALPHA_COMPARE_NONE ||
                          state->alpha_compare == R_ALPHA_COMPARE_THRESHOLD;
    return compared && state->blend_mode <= R_BLEND_ADDITIVE;
}

/** True when a pass asks for nothing but what this picture draws. */
static bool pass_ok(const R_Pass *pass) {
    return !pass->lit && !pass->composite && !pass->baked;
}

/** Cuts one side of the pixels that may change to a span. */
static void narrow(uint32_t *low, uint32_t *high, int64_t start, int64_t end) {
    if (start > (int64_t)*low)
        *low = start < (int64_t)*high ? (uint32_t)start : *high;
    if (end < (int64_t)*high)
        *high = end > (int64_t)*low ? (uint32_t)end : *low;
}

/** Sets where a pass stands on the screen. */
static void place_pass(Paint *paint, const R_Pass *pass) {
    const TinyView *view = paint->view;
    R_Viewport at = {0.0f, 0.0f, (float)view->width, (float)view->height, 0.0f, 1.0f, true};
    if (pass->viewport.enabled)
        at = pass->viewport;
    paint->half_width = at.width * 0.5f;
    paint->half_height = at.height * 0.5f;
    paint->view_x = at.x + paint->half_width;
    paint->view_y = at.y + paint->half_height;
    paint->depth_low = at.min_depth;
    paint->depth_range = at.max_depth - at.min_depth;
    paint->right = view->width;
    paint->bottom = view->height;
    const float low[2] = {floorf(at.x), floorf(at.y)};
    const float high[2] = {ceilf(at.x + at.width), ceilf(at.y + at.height)};
    narrow(&paint->left, &paint->right, (int64_t)low[0], (int64_t)high[0]);
    narrow(&paint->top, &paint->bottom, (int64_t)low[1], (int64_t)high[1]);
    if (pass->scissor.enabled) {
        const R_Scissor *cut = &pass->scissor;
        narrow(&paint->left, &paint->right, cut->x, (int64_t)cut->x + cut->width);
        narrow(&paint->top, &paint->bottom, cut->y, (int64_t)cut->y + cut->height);
    }
}

/** Reads the state of a batch. False for one this picture does not draw. */
static bool read_state(Paint *paint, const R_Pass *pass, const R_Batch *batch) {
    const R_DrawState *state = &pass->draw_states[batch->draw_state_index];
    if (!state_ok(state))
        return false;
    paint->cull = state->cull_mode;
    paint->blend = state->blend_mode;
    paint->depth_test = state->depth_test;
    paint->depth_write = state->depth_test && state->depth_write;
    paint->cut = 0;
    if (state->alpha_compare == R_ALPHA_COMPARE_THRESHOLD)
        paint->cut = fixed_share(state->alpha_cutoff, BRIGHT);
    paint->textured = state->combiner_mode == R_COMBINER_MODULATE;
    return !paint->textured || read_image(&paint->image, pass, batch, &state->sampler);
}

/** Moves every vertex of a mesh through the matrix of its pass. */
static bool move_points(TinyView *view, const R_Pass *pass) {
    const size_t count = pass->mesh.vertex_count;
    if (count > view->point_room) {
        Point *grown = realloc(view->points, count * sizeof *grown);
        if (grown == nullptr)
            return false;
        view->points = grown;
        view->point_room = count;
    }
    const float *m = pass->projection.matrix;
    for (size_t i = 0; i < count; i++) {
        const R_Vertex *from = &pass->mesh.vertices[i];
        const float *p = from->position;
        Point *to = &view->points[i];
        for (size_t row = 0; row < 4u; row++)
            to->clip[row] = m[row] * p[0] + m[4u + row] * p[1] + m[8u + row] * p[2] + m[12u + row];
        memcpy(to->uv, from->uv, sizeof to->uv);
        memcpy(to->color, from->color, sizeof to->color);
    }
    return true;
}

/** True when all corners lie past one side of the view. */
static bool outside(const Point corner[CORNERS]) {
    for (size_t axis = 0; axis < 2u; axis++) {
        size_t low = 0;
        size_t high = 0;
        for (size_t i = 0; i < CORNERS; i++) {
            low += corner[i].clip[axis] < -corner[i].clip[3];
            high += corner[i].clip[axis] > corner[i].clip[3];
        }
        if (low == CORNERS || high == CORNERS)
            return true;
    }
    return false;
}

/** The point a share of the way from one point to another. */
static Point between(const Point *a, const Point *b, float share) {
    Point out;
    for (size_t i = 0; i < 4u; i++)
        out.clip[i] = a->clip[i] + (b->clip[i] - a->clip[i]) * share;
    for (size_t i = 0; i < 2u; i++)
        out.uv[i] = a->uv[i] + (b->uv[i] - a->uv[i]) * share;
    for (size_t i = 0; i < CHANNELS; i++)
        out.color[i] = a->color[i] + (b->color[i] - a->color[i]) * share;
    return out;
}

/** Cuts a triangle at the near plane, a depth of 0. Returns how many corners are left. */
static size_t cut_near(const Point corner[CORNERS], Point out[CUT_CORNERS]) {
    size_t count = 0;
    for (size_t i = 0; i < CORNERS; i++) {
        const Point *a = &corner[i];
        const Point *b = &corner[(i + 1u) % CORNERS];
        const bool seen = a->clip[2] >= 0.0f;
        if (seen && count < CUT_CORNERS)
            out[count++] = *a;
        if (seen != (b->clip[2] >= 0.0f) && count < CUT_CORNERS)
            out[count++] = between(a, b, a->clip[2] / (a->clip[2] - b->clip[2]));
    }
    return count;
}

/** Puts a point on the screen. False for one at the eye. */
static bool to_screen(const Paint *paint, const Point *point, Corner *out) {
    if (point->clip[3] < LEAST_W)
        return false;
    const float inverse = 1.0f / point->clip[3];
    out->x = paint->view_x + point->clip[0] * inverse * paint->half_width;
    out->y = paint->view_y - point->clip[1] * inverse * paint->half_height;
    out->value[AT_DEPTH] = paint->depth_low + point->clip[2] * inverse * paint->depth_range;
    out->value[AT_INVERSE] = inverse;
    out->value[AT_U] = point->uv[0] * inverse;
    out->value[AT_V] = point->uv[1] * inverse;
    for (size_t i = 0; i < CHANNELS; i++)
        out->value[AT_RED + i] = point->color[i] * inverse;
    return true;
}

/** The first pixel whose middle lies at or past an edge, held to a range. */
static uint32_t pixel_at(float edge, uint32_t low, uint32_t high) {
    const float pixel = ceilf(edge - 0.5f);
    if (!(pixel > (float)low))
        return low;
    return pixel < (float)high ? (uint32_t)pixel : high;
}

/** Where an edge crosses a height. The corners of an edge come from the top down. */
static float cross_at(const Corner *a, const Corner *b, float y) {
    return a->x + (y - a->y) * (b->x - a->x) / (b->y - a->y);
}

/** Copies lanes of four bytes. */
static void copy_lanes(void *to, const void *from, uint32_t count) {
    if (count == CHUNK)
        memcpy(to, from, CHUNK * sizeof(uint32_t)); /* a fixed size needs no call */
    else
        memcpy(to, from, count * sizeof(uint32_t));
}

/** Tests the depth of a chunk. False when no pixel of it shows. */
static bool test_depth(const Paint *paint, Chunk *chunk, const float *stored, const float line[2]) {
    float there[CHUNK];
    copy_lanes(there, stored, chunk->count);
    const uint32_t open = paint->depth_test ? 0u : UINT32_MAX;
    const int32_t count = (int32_t)chunk->count;
    uint32_t any = 0;
    for (int32_t i = 0; i < CHUNK; i++) {
        const float depth = line[0] + line[1] * (float)i;
        const uint32_t nearer = depth < there[i] ? UINT32_MAX : 0u;
        const uint32_t inside = i < count ? UINT32_MAX : 0u;
        chunk->depth[i] = depth;
        chunk->live[i] = (nearer | open) & inside;
        any |= chunk->live[i];
    }
    return any != 0;
}

/** One texel of an image. */
static uint32_t texel_of(const Image *image, uint32_t x, uint32_t y) {
    uint32_t texel = 0;
    memcpy(&texel, image->texels + ((size_t)y * image->width + x) * sizeof texel, sizeof texel);
    return texel;
}

/** A texel number inside an image side. */
static uint32_t wrap_texel(int32_t at, uint32_t side, bool clamped) {
    if (!clamped)
        return (uint32_t)at & (side - 1u);
    if (at < 0)
        return 0;
    return (uint32_t)at < side ? (uint32_t)at : side - 1u;
}

/** The channels of a pixel, each with room for eight bits above it. */
static uint64_t spread(uint32_t pixel) {
    return (uint64_t)(pixel >> 8u & PAIR) << 32u | (pixel & PAIR);
}

/** The nearest texel, or the mix of the four around a place in fixed point. */
static uint32_t sample(const Image *image, int32_t u, int32_t v) {
    const uint32_t x = wrap_texel(u >> PLACE_BITS, image->width, image->clamp_u);
    const uint32_t y = wrap_texel(v >> PLACE_BITS, image->height, image->clamp_v);
    if (!image->smooth)
        return texel_of(image, x, y);
    const uint32_t right = wrap_texel((u >> PLACE_BITS) + 1, image->width, image->clamp_u);
    const uint32_t below = wrap_texel((v >> PLACE_BITS) + 1, image->height, image->clamp_v);
    const uint32_t across = (uint32_t)u >> (PLACE_BITS - FACTOR_BITS) & (WHOLE - 1u);
    const uint32_t down = (uint32_t)v >> (PLACE_BITS - FACTOR_BITS) & (WHOLE - 1u);
    /* The four weights add up to WHOLE, so no channel runs into the next one. */
    const uint32_t both = across * down >> FACTOR_BITS;
    const uint64_t sum = spread(texel_of(image, x, y)) * (WHOLE - across - down + both) +
                         spread(texel_of(image, right, y)) * (across - both) +
                         spread(texel_of(image, x, below)) * (down - both) +
                         spread(texel_of(image, right, below)) * both;
    return ((uint32_t)(sum >> 8u) & PAIR) | ((uint32_t)(sum >> 32u) & ~PAIR);
}

/** A texture place in fixed point, half a texel back for the mix of four. */
static int32_t place_of(const Image *image, float coord, uint32_t side) {
    const float texels = coord * (float)side - (image->smooth ? 0.5f : 0.0f);
    return (int32_t)(fminf(fmaxf(texels, -FAR_PLACE), FAR_PLACE) * (float)(1 << PLACE_BITS));
}

/** Reads the texels of the live pixels between two texture places. */
static void fetch_texels(const Paint *paint, Chunk *chunk, const float first[VALUES],
                         const float last[VALUES]) {
    const Image *image = &paint->image;
    const int32_t gaps = chunk->count > 1u ? (int32_t)chunk->count - 1 : 1;
    int32_t u = place_of(image, first[AT_U], image->width);
    int32_t v = place_of(image, first[AT_V], image->height);
    const int32_t step_u = (place_of(image, last[AT_U], image->width) - u) / gaps;
    const int32_t step_v = (place_of(image, last[AT_V], image->height) - v) / gaps;
    for (uint32_t i = 0; i < CHUNK; i++) {
        if (chunk->live[i] != 0)
            chunk->texel[i] = sample(image, u, v);
        u += step_u;
        v += step_v;
    }
}

/** A share held from 0 to 1. */
static float hold_share(float share) {
    const float low = share > 0.0f ? share : 0.0f;
    return low < 1.0f ? low : 1.0f;
}

/** Sets one channel of a chunk: the texel times the color of the surface. */
static void shade_channel(Chunk *chunk, uint32_t channel, float first, float last) {
    /* One whole of a factor on its way over the chunk. Sixteen bits hold it. */
    enum { LINE_BITS = 7, LINE_WHOLE = WHOLE << LINE_BITS };
    const int32_t gaps = chunk->count > 1u ? (int32_t)chunk->count - 1 : 1;
    const int32_t start = (int32_t)(hold_share(first) * (float)LINE_WHOLE);
    const int32_t step = ((int32_t)(hold_share(last) * (float)LINE_WHOLE) - start) / gaps;
    const uint32_t shift = channel * 8u;
    uint16_t *out = chunk->color[channel];
    uint16_t factor[CHUNK];
    for (uint32_t i = 0; i < CHUNK; i++) /* a lane outside the triangle may wrap and is not shown */
        factor[i] = (uint16_t)((uint16_t)((uint32_t)start + (uint32_t)step * i) >> LINE_BITS);
    for (uint32_t i = 0; i < CHUNK; i++) {
        const uint16_t texel = (uint16_t)(chunk->texel[i] >> shift & BRIGHT);
        out[i] = (uint16_t)((uint16_t)((uint32_t)texel * factor[i]) >> 8u);
    }
}

/** Takes the pixels whose alpha is too low out of a chunk. */
static void cut_alpha(const Paint *paint, Chunk *chunk) {
    for (uint32_t i = 0; i < CHUNK; i++)
        chunk->live[i] &= chunk->color[ALPHA][i] >= paint->cut ? UINT32_MAX : 0u;
}

/** Mixes the fog into a chunk, by the depth of each pixel. */
static void mix_fog(const Fog *fog, Chunk *chunk) {
    uint16_t share[CHUNK];
    for (uint32_t i = 0; i < CHUNK; i++) {
        const float factor = hold_share((chunk->depth[i] - fog->near_at) * fog->scale);
        share[i] = (uint16_t)(int32_t)(factor * (float)WHOLE + 0.5f);
    }
    for (size_t c = RED; c <= BLUE; c++) {
        uint16_t *out = chunk->color[c];
        const uint32_t haze = fog->color[c];
        for (uint32_t i = 0; i < CHUNK; i++) {
            const uint16_t kept = (uint16_t)((uint32_t)out[i] * (WHOLE - (uint32_t)share[i]));
            const uint16_t added = (uint16_t)(haze * share[i]);
            out[i] = (uint16_t)((uint16_t)(kept + added) >> 8u);
        }
    }
}

/** Blends the colors of a chunk over the pixels under them. */
static void blend_chunk(uint32_t blend, Chunk *chunk, const uint32_t under[CHUNK]) {
    const uint32_t light = blend == R_BLEND_ADDITIVE ? UINT32_MAX : 0u;
    uint16_t share[CHUNK];
    for (uint32_t i = 0; i < CHUNK; i++) /* alpha 255 counts as one whole */
        share[i] = (uint16_t)(chunk->color[ALPHA][i] + (chunk->color[ALPHA][i] >> 7u));
    for (uint32_t c = RED; c <= BLUE; c++) {
        uint16_t *out = chunk->color[c];
        for (uint32_t i = 0; i < CHUNK; i++) {
            const uint32_t rest = WHOLE - (share[i] & ~light);
            const uint16_t kept = (uint16_t)((under[i] >> (c * 8u) & BRIGHT) * rest);
            const uint16_t added = (uint16_t)((uint32_t)out[i] * share[i]);
            const uint16_t sum = (uint16_t)((kept >> 8u) + (added >> 8u));
            out[i] = sum < BRIGHT ? sum : BRIGHT;
        }
    }
}

/** Writes the live pixels of a chunk and their depth. */
static void store_chunk(const Paint *paint, Chunk *chunk, size_t at) {
    uint32_t pixels[CHUNK];
    copy_lanes(pixels, paint->view->pixels + at, chunk->count);
    if (paint->blend != R_BLEND_NONE)
        blend_chunk(paint->blend, chunk, pixels);
    for (uint32_t i = 0; i < CHUNK; i++) {
        const uint32_t over =
            pack_pixel(chunk->color[RED][i], chunk->color[GREEN][i], chunk->color[BLUE][i]);
        pixels[i] = (over & chunk->live[i]) | (pixels[i] & ~chunk->live[i]);
    }
    copy_lanes(paint->view->pixels + at, pixels, chunk->count);
    if (!paint->depth_write)
        return;
    float depth[CHUNK];
    copy_lanes(depth, paint->view->depth + at, chunk->count);
    for (uint32_t i = 0; i < CHUNK; i++)
        depth[i] = chunk->live[i] != 0 ? chunk->depth[i] : depth[i];
    copy_lanes(paint->view->depth + at, depth, chunk->count);
}

/** The values of a pixel after the division by w. */
static void divide(const float at[VALUES], float out[VALUES]) {
    const float w = 1.0f / fmaxf(at[AT_INVERSE], LEAST_W);
    for (size_t i = AT_U; i < VALUES; i++)
        out[i] = at[i] * w;
}

/** Draws up to CHUNK pixels of a row. */
static void draw_chunk(const Paint *paint, const Slope *slope, const float at[VALUES], size_t pixel,
                       uint32_t count) {
    Chunk *chunk = &paint->view->chunk;
    chunk->count = count;
    const float line[2] = {at[AT_DEPTH], slope->across[AT_DEPTH]};
    if (!test_depth(paint, chunk, paint->view->depth + pixel, line))
        return;
    float end[VALUES];
    for (size_t i = 0; i < VALUES; i++)
        end[i] = at[i] + slope->across[i] * (float)(count - 1u);
    float first[VALUES] = {0};
    float last[VALUES] = {0};
    divide(at, first);
    divide(end, last);
    if (paint->textured)
        fetch_texels(paint, chunk, first, last);
    else
        memset(chunk->texel, BRIGHT, sizeof chunk->texel);
    for (uint32_t c = RED; c < CHANNELS; c++)
        shade_channel(chunk, c, first[AT_RED + c], last[AT_RED + c]);
    if (paint->cut > 0)
        cut_alpha(paint, chunk);
    if (paint->fog.on)
        mix_fog(&paint->fog, chunk);
    store_chunk(paint, chunk, pixel);
}

/** Draws the pixels of a row between two edges. */
static void draw_row(const Paint *paint, const Slope *slope, uint32_t y, const float edges[2]) {
    const uint32_t start = pixel_at(fminf(edges[0], edges[1]), paint->left, paint->right);
    const uint32_t end = pixel_at(fmaxf(edges[0], edges[1]), paint->left, paint->right);
    const size_t row = (size_t)y * paint->view->width;
    const float down = (float)y + 0.5f - slope->from->y;
    for (uint32_t x = start; x < end; x += CHUNK) {
        const float across = (float)x + 0.5f - slope->from->x;
        float at[VALUES];
        for (size_t i = 0; i < VALUES; i++)
            at[i] = slope->from->value[i] + slope->across[i] * across + slope->down[i] * down;
        draw_chunk(paint, slope, at, row + x, end - x < CHUNK ? end - x : CHUNK);
    }
}

/** Puts three corners in order from the top down. */
static void sort_down(const Corner *order[CORNERS]) {
    for (size_t pass = 0; pass + 1u < CORNERS; pass++)
        for (size_t i = 0; i + 1u < CORNERS - pass; i++)
            if (order[i + 1u]->y < order[i]->y) {
                const Corner *lower = order[i];
                order[i] = order[i + 1u];
                order[i + 1u] = lower;
            }
}

/** True when the batch hides the side that a triangle of this area shows. A front face has a
 * negative area, since its corners go against the clock and y points down. */
static bool culled(const Paint *paint, float area) {
    if (!isfinite(area) || area == 0.0f)
        return true;
    if (paint->cull == R_CULL_NONE)
        return false;
    return (area < 0.0f) == (paint->cull == R_CULL_FRONT);
}

/** Draws a triangle of the screen. */
static void draw_screen(const Paint *paint, const Corner *a, const Corner *b, const Corner *c) {
    const float ab[2] = {b->x - a->x, b->y - a->y};
    const float ac[2] = {c->x - a->x, c->y - a->y};
    const float area = ab[0] * ac[1] - ac[0] * ab[1];
    if (culled(paint, area))
        return;
    paint->view->triangles++;
    Slope slope = {.from = a};
    for (size_t i = 0; i < VALUES; i++) {
        const float to_b = b->value[i] - a->value[i];
        const float to_c = c->value[i] - a->value[i];
        slope.across[i] = (to_b * ac[1] - to_c * ab[1]) / area;
        slope.down[i] = (to_c * ab[0] - to_b * ac[0]) / area;
    }
    const Corner *order[CORNERS] = {a, b, c};
    sort_down(order);
    const uint32_t end = pixel_at(order[2]->y, paint->top, paint->bottom);
    for (uint32_t y = pixel_at(order[0]->y, paint->top, paint->bottom); y < end; y++) {
        const float middle = (float)y + 0.5f;
        const bool upper = middle < order[1]->y;
        const float edges[2] = {cross_at(order[0], order[2], middle),
                                upper ? cross_at(order[0], order[1], middle)
                                      : cross_at(order[1], order[2], middle)};
        draw_row(paint, &slope, y, edges);
    }
}

/** Draws a triangle of moved points. */
static void draw_triangle(const Paint *paint, const Point corner[CORNERS]) {
    if (outside(corner))
        return;
    Point cut[CUT_CORNERS];
    const size_t count = cut_near(corner, cut);
    Corner screen[CUT_CORNERS];
    for (size_t i = 0; i < count; i++)
        if (!to_screen(paint, &cut[i], &screen[i]))
            return;
    for (size_t i = 2; i < count; i++)
        draw_screen(paint, &screen[0], &screen[i - 1u], &screen[i]);
}

/** Draws the triangles of a batch. */
static void draw_batch(const Paint *paint, const R_Mesh *mesh, const R_Batch *batch) {
    const uint32_t *index = mesh->indices + batch->first_index;
    const Point *points = paint->view->points;
    for (size_t i = 0; i + CORNERS <= batch->index_count; i += CORNERS) {
        const Point corner[CORNERS] = {points[index[i]], points[index[i + 1u]],
                                       points[index[i + 2u]]};
        draw_triangle(paint, corner);
    }
}

/** Draws one pass. False for a state this picture does not draw and without memory. */
static bool draw_pass(TinyView *view, const R_Pass *pass) {
    clear_view(view, pass);
    if (!pass->has_mesh)
        return true;
    Paint paint = {.view = view};
    if (!pass_ok(pass) || !read_fog(&paint.fog, &pass->fog) || !move_points(view, pass))
        return false;
    place_pass(&paint, pass);
    for (size_t i = 0; i < pass->mesh.batch_count; i++) {
        if (!read_state(&paint, pass, &pass->mesh.batches[i]))
            return false;
        draw_batch(&paint, &pass->mesh, &pass->mesh.batches[i]);
    }
    return true;
}

bool Tiny_ViewDraw(TinyView *view, const R_CommandList *list) {
    view->triangles = 0;
    const bool scaled = list->world_width != 0 || list->world_height != 0;
    if (scaled || !R_Validate(list))
        return false;
    for (size_t i = 0; i < list->pass_count; i++)
        if (!draw_pass(view, &list->passes[i]))
            return false;
    return true;
}
