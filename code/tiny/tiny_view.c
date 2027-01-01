/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "tiny/tiny_view.h"

#include <math.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

#include "tiny/tiny_raster.h"

/* A picture is drawn in two halves. The first one walks the list once and leaves layers: a clear,
 * or the triangles of a batch on the screen. The second one splits the rows into bands, one for
 * each part of the work of the threads. A band runs every layer for its own rows, so no two threads
 * write one pixel. Solid layers that follow each other are drawn from the nearest to the farthest,
 * which hides the most before it is colored. */

/** The most corners that a cut at the near plane leaves. */
enum { CUT_CORNERS = 4 };
/** A thread that is done early takes another band, and a band this size stays in its cache. */
enum { BANDS_A_THREAD = 4, BAND_PIXELS = 32768 };
/** One triangle out of this many is measured. */
enum { TRIANGLES_A_MEASURE = 7 };

static constexpr uint32_t OPAQUE_ALPHA = 0xFF000000u;
/** A w below this lies at the eye. */
static constexpr float LEAST_W = 1e-6f;

/** A vertex after the matrix. */
typedef struct Point {
    float clip[4];
    float uv[2];
    float color[CHANNELS];
} Point;

/** One step of the picture: a clear, or the triangles of a batch. */
typedef struct Layer {
    Paint paint;
    size_t first, count;  /* its triangles */
    uint32_t top, bottom; /* the rows they reach */
    float farthest;       /* the largest depth of a corner */
    size_t place;         /* in the list */
    uint32_t clear_flags; /* R_ClearFlags, 0 for a batch */
    uint32_t clear_color;
    float clear_depth;
    bool solid; /* hides what lies behind it */
    bool screen;
} Layer;

/** The depth of the band that a thread draws. It is small, so it stays near the processor. */
typedef struct Scratch {
    atomic_bool taken;
    float *depth;
    uint8_t *owner;
} Scratch;

struct TinyView {
    uint32_t width, height;
    uint32_t *pixels;
    MoTechWorkers workers;
    uint32_t bands;
    Scratch *scratch; /* one for each thread */
    Point *points;
    size_t point_room;
    Triangle *triangles;
    size_t triangle_count, triangle_room;
    Layer *layers;
    size_t layer_count, layer_room;
    StageTimer timer;
    StageTimer *band_timers; /* one for each band */
    TinyStages stages;
};

/** The bands that the rows of a picture are split into. */
static uint32_t band_count(const TinyViewSpec *spec) {
    const uint32_t lent = spec->workers.threads * BANDS_A_THREAD;
    const uint32_t sized = spec->width * spec->height / BAND_PIXELS + 1u;
    const uint32_t bands = lent > sized ? lent : sized;
    return bands < spec->height ? bands : spec->height;
}

/** Gives every thread room for the depth of the largest band. */
static bool make_scratch(TinyView *view) {
    view->scratch = calloc(view->workers.threads, sizeof *view->scratch);
    if (view->scratch == nullptr)
        return false;
    const size_t count = (size_t)view->width * (view->height / view->bands + 1u);
    for (size_t i = 0; i < view->workers.threads; i++) {
        Scratch *scratch = &view->scratch[i];
        scratch->depth = calloc(count, sizeof *scratch->depth);
        scratch->owner = calloc(count, sizeof *scratch->owner);
        if (scratch->depth == nullptr || scratch->owner == nullptr)
            return false;
    }
    return true;
}

/** Takes a scratch that no other thread has. There is one for each of them. */
static Scratch *take_scratch(const TinyView *view) {
    size_t i = 0;
    while (atomic_exchange(&view->scratch[i].taken, true))
        i = (i + 1u) % view->workers.threads;
    return &view->scratch[i];
}

TinyView *Tiny_ViewCreate(const TinyViewSpec *spec) {
    const bool sized = spec->width > 0 && spec->height > 0;
    if (!sized || spec->width > TINY_VIEW_EDGE || spec->height > TINY_VIEW_EDGE)
        return nullptr;
    const MoTechWorkers *workers = &spec->workers;
    if (!workers->run || workers->threads < 1 || workers->threads > MOTECH_WORKERS_MOST)
        return nullptr;
    TinyView *view = calloc(1, sizeof *view);
    if (view == nullptr)
        return nullptr;
    const size_t count = (size_t)spec->width * spec->height;
    view->workers = *workers;
    view->bands = band_count(spec);
    view->timer = (StageTimer){.now_ns = spec->now_ns};
    view->width = spec->width;
    view->height = spec->height;
    view->pixels = calloc(count, sizeof *view->pixels);
    view->band_timers = calloc(view->bands, sizeof *view->band_timers);
    const bool drawn = view->pixels != nullptr && view->band_timers != nullptr;
    if (!drawn || !make_scratch(view)) {
        Tiny_ViewDestroy(view);
        return nullptr;
    }
    return view;
}

void Tiny_ViewDestroy(TinyView *view) {
    if (view == nullptr)
        return;
    for (size_t i = 0; view->scratch != nullptr && i < view->workers.threads; i++) {
        free(view->scratch[i].depth);
        free(view->scratch[i].owner);
    }
    free(view->scratch);
    free(view->pixels);
    free(view->band_timers);
    free(view->points);
    free(view->triangles);
    free(view->layers);
    free(view);
}

const uint32_t *Tiny_ViewPixels(const TinyView *view) {
    return view->pixels;
}

size_t Tiny_ViewTriangles(const TinyView *view) {
    return view->triangle_count;
}

const TinyStages *Tiny_ViewStages(const TinyView *view) {
    return &view->stages;
}

/** Gives a list room for more entries. Returns the list, or nullptr without memory, which leaves
 * the old list as it was. */
static void *grown(void *list, size_t *room, size_t count, size_t size) {
    if (list != nullptr && count <= *room)
        return list;
    const size_t doubled = count > *room * 2u ? count : *room * 2u;
    const size_t wanted = doubled > 0 ? doubled : 1u;
    void *larger = realloc(list, wanted * size);
    if (larger != nullptr)
        *room = wanted;
    return larger;
}

/** Adds an empty layer to the picture. Returns nullptr without memory. */
static Layer *add_layer(TinyView *view) {
    Layer *layers =
        grown(view->layers, &view->layer_room, view->layer_count + 1u, sizeof *view->layers);
    if (layers == nullptr)
        return nullptr;
    view->layers = layers;
    Layer *layer = &view->layers[view->layer_count++];
    *layer = (Layer){.first = view->triangle_count, .place = view->layer_count};
    return layer;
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

/** Adds the layer that clears what a pass asks for, over the whole picture. */
static bool add_clear(TinyView *view, const R_Pass *pass) {
    if ((pass->clear_flags & R_CLEAR_ALL) == 0)
        return true;
    Layer *layer = add_layer(view);
    if (layer == nullptr)
        return false;
    layer->bottom = view->height;
    layer->clear_flags = pass->clear_flags;
    layer->clear_depth = pass->clear_depth;
    layer->clear_color = pack_pixel(fixed_share(pass->clear_color[RED], BRIGHT),
                                    fixed_share(pass->clear_color[GREEN], BRIGHT),
                                    fixed_share(pass->clear_color[BLUE], BRIGHT));
    return true;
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
    while (image->row_bits < 31u && 1u << image->row_bits < image->width)
        image->row_bits++;
    const bool wrapped = wrap_ok(sampler->wrap_u) && wrap_ok(sampler->wrap_v);
    return wrapped && side_ok(texture->width) && side_ok(texture->height);
}

/** Reads the fog of a pass. False for a fog this picture does not draw. */
static bool read_fog(Fog *fog, const R_FogState *state) {
    *fog = (Fog){.on = state->enabled};
    if (!state->enabled)
        return true;
    if (state->mode == R_FOG_VERTEX_FACTOR || state->mix == R_FOG_MIX_ALPHA)
        return false;
    fog->soft = state->mode == R_FOG_ENHANCED;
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
static void place_pass(Paint *paint, const TinyView *view, const R_Pass *pass) {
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
    paint->reads_alpha = paint->cut > 0 || paint->blend != R_BLEND_NONE;
    paint->textured = state->combiner_mode == R_COMBINER_MODULATE;
    return !paint->textured || read_image(&paint->image, pass, batch, &state->sampler);
}

/** Moves every vertex of a mesh through the matrix of its pass. */
static bool move_points(TinyView *view, const R_Pass *pass) {
    const size_t count = pass->mesh.vertex_count;
    Point *points = grown(view->points, &view->point_room, count, sizeof *view->points);
    if (points == nullptr)
        return false;
    view->points = points;
    stage_start(&view->timer, 1);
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
    stage_end(&view->timer, TINY_STAGE_TRANSFORM);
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

/** True when the light of a triangle is a gray at every corner. */
static bool is_gray(const Point corner[CORNERS]) {
    bool gray = true;
    for (size_t i = 0; i < CORNERS; i++) {
        const float *color = corner[i].color;
        gray = gray && color[RED] == color[GREEN] && color[GREEN] == color[BLUE];
    }
    return gray;
}

/** Adds a triangle of the screen to a layer. */
static void add_screen(TinyView *view, Layer *layer, const Corner *const corner[CORNERS],
                       bool gray) {
    const Corner *a = corner[0];
    const Corner *b = corner[1];
    const Corner *c = corner[2];
    const float ab[2] = {b->x - a->x, b->y - a->y};
    const float ac[2] = {c->x - a->x, c->y - a->y};
    const float area = ab[0] * ac[1] - ac[0] * ab[1];
    if (culled(&layer->paint, area))
        return;
    Triangle *out = &view->triangles[view->triangle_count++];
    *out = (Triangle){.from = *a, .gray = gray};
    for (size_t i = 0; i < VALUES; i++) {
        const float to_b = b->value[i] - a->value[i];
        const float to_c = c->value[i] - a->value[i];
        out->across[i] = (to_b * ac[1] - to_c * ab[1]) / area;
        out->down[i] = (to_c * ab[0] - to_b * ac[0]) / area;
    }
    const Corner *order[CORNERS] = {a, b, c};
    sort_down(order);
    for (size_t i = 0; i < CORNERS; i++) {
        out->order[i][0] = order[i]->x;
        out->order[i][1] = order[i]->y;
        layer->farthest = fmaxf(layer->farthest, order[i]->value[AT_DEPTH]);
    }
    out->top = Tiny_PixelAt(order[0]->y, layer->paint.top, layer->paint.bottom);
    out->bottom = Tiny_PixelAt(order[2]->y, layer->paint.top, layer->paint.bottom);
    layer->top = out->top < layer->top ? out->top : layer->top;
    layer->bottom = out->bottom > layer->bottom ? out->bottom : layer->bottom;
}

/** Adds a triangle of moved points to a layer. */
static void add_triangle(TinyView *view, Layer *layer, const Point corner[CORNERS]) {
    stage_start(&view->timer, TRIANGLES_A_MEASURE);
    const bool hidden = outside(corner);
    Corner screen[CUT_CORNERS];
    size_t count = 0;
    if (!hidden) {
        Point left[CUT_CORNERS];
        count = cut_near(corner, left);
        for (size_t i = 0; i < count; i++)
            if (!to_screen(&layer->paint, &left[i], &screen[i]))
                count = 0;
    }
    stage_end(&view->timer, TINY_STAGE_CLIP);
    const bool gray = is_gray(corner);
    for (size_t i = 2; i < count; i++)
        add_screen(view, layer, (const Corner *[CORNERS]){&screen[0], &screen[i - 1u], &screen[i]},
                   gray);
    stage_end(&view->timer, TINY_STAGE_SETUP);
}

/** Adds the layer of a batch. False for a state this picture does not draw and without memory. */
static bool add_batch(TinyView *view, const Paint *paint, const R_Pass *pass,
                      const R_Batch *batch) {
    /* The cut at the near plane makes two triangles of one at most. */
    Triangle *triangles =
        grown(view->triangles, &view->triangle_room,
              view->triangle_count + batch->index_count / CORNERS * 2u, sizeof *view->triangles);
    if (triangles == nullptr)
        return false;
    view->triangles = triangles;
    Layer *layer = add_layer(view);
    if (layer == nullptr)
        return false;
    layer->paint = *paint;
    layer->top = view->height;
    if (!read_state(&layer->paint, pass, batch))
        return false;
    layer->solid = layer->paint.blend == R_BLEND_NONE && layer->paint.depth_write;
    layer->screen = !layer->paint.depth_test;
    view->timer.screen = layer->screen;
    const uint32_t *index = pass->mesh.indices + batch->first_index;
    const Point *points = view->points;
    for (size_t i = 0; i + CORNERS <= batch->index_count; i += CORNERS) {
        const Point corner[CORNERS] = {points[index[i]], points[index[i + 1u]],
                                       points[index[i + 2u]]};
        add_triangle(view, layer, corner);
    }
    view->timer.screen = false;
    layer->count = view->triangle_count - layer->first;
    return true;
}

/** Adds the layers of a pass. False for a state this picture does not draw and without memory. */
static bool add_pass(TinyView *view, const R_Pass *pass) {
    if (!add_clear(view, pass))
        return false;
    if (!pass->has_mesh)
        return true;
    Paint paint = {0};
    if (!pass_ok(pass) || !read_fog(&paint.fog, &pass->fog) || !move_points(view, pass))
        return false;
    place_pass(&paint, view, pass);
    for (size_t i = 0; i < pass->mesh.batch_count; i++)
        if (!add_batch(view, &paint, pass, &pass->mesh.batches[i]))
            return false;
    return true;
}

/** Orders layers by how far they reach, and two alike as the list has them. */
static int nearest_first(const void *a, const void *b) {
    const Layer *left = a;
    const Layer *right = b;
    if (left->farthest != right->farthest)
        return left->farthest < right->farthest ? -1 : 1;
    return (left->place > right->place) - (left->place < right->place);
}

/** Sorts every run of solid layers. A layer without a number keeps its place, and so does a picture
 * with more layers than a number of eight bits tells apart. */
static void sort_layers(TinyView *view) {
    if (view->layer_count > UINT8_MAX)
        return;
    size_t start = 0;
    while (start < view->layer_count) {
        size_t end = start;
        while (end < view->layer_count && view->layers[end].solid)
            end++;
        if (end - start > 1u) {
            for (size_t i = start; i < end; i++)
                view->layers[i].paint.number = (uint8_t)view->layers[i].place;
            qsort(&view->layers[start], end - start, sizeof *view->layers, nearest_first);
        }
        start = end > start ? end : start + 1u;
    }
}

/** Sets the depth of a band. */
static void fill_depth(const Canvas *canvas, size_t count, float depth) {
    for (size_t i = 0; i < count; i++)
        canvas->depth[i] = depth;
}

/** Clears a band of so many pixels. */
static void clear_band(const Canvas *canvas, size_t count, const Layer *layer) {
    uint32_t *pixels = canvas->pixels + canvas->start;
    if ((layer->clear_flags & R_CLEAR_COLOR) != 0)
        for (size_t i = 0; i < count; i++)
            pixels[i] = layer->clear_color;
    if ((layer->clear_flags & R_CLEAR_DEPTH) != 0)
        fill_depth(canvas, count, layer->clear_depth);
}

/** Draws every layer in the rows of one band. */
static void draw_band(void *context, uint32_t part) {
    const TinyView *view = context;
    const uint32_t first = (uint32_t)((uint64_t)view->height * part / view->bands);
    const uint32_t last = (uint32_t)((uint64_t)view->height * (part + 1u) / view->bands);
    const size_t count = (size_t)(last - first) * view->width;
    Scratch *scratch = take_scratch(view);
    const Canvas canvas = {.width = view->width,
                           .pixels = view->pixels,
                           .start = (size_t)first * view->width,
                           .depth = scratch->depth,
                           .owner = scratch->owner};
    StageTimer timer = {.now_ns = view->timer.now_ns};
    stage_start(&timer, 1);
    fill_depth(&canvas, count, 1.0f);
    memset(canvas.owner, 0, count);
    stage_end(&timer, TINY_STAGE_CLEAR);
    for (size_t i = 0; i < view->layer_count; i++) {
        const Layer *layer = &view->layers[i];
        if (layer->top >= last || layer->bottom <= first)
            continue;
        timer.screen = layer->screen;
        if (layer->clear_flags != 0) {
            stage_start(&timer, 1);
            clear_band(&canvas, count, layer);
            stage_end(&timer, TINY_STAGE_CLEAR);
        }
        const Triangle *triangles = view->triangles + layer->first;
        for (size_t t = 0; t < layer->count; t++)
            if (triangles[t].top < last && triangles[t].bottom > first)
                Tiny_RasterTriangle(&canvas, &layer->paint, &triangles[t], first, last, &timer);
    }
    view->band_timers[part] = timer;
    atomic_store(&scratch->taken, false);
}

/** Adds the times of the bands to those of the first half. */
static void add_stages(TinyView *view) {
    view->stages = view->timer.stages;
    for (size_t band = 0; band < view->bands; band++)
        for (size_t i = 0; i < TINY_STAGES; i++) {
            view->stages.ns[i] += view->band_timers[band].stages.ns[i];
            view->stages.reads[i] += view->band_timers[band].stages.reads[i];
        }
}

bool Tiny_ViewDraw(TinyView *view, const R_CommandList *list) {
    view->triangle_count = 0;
    view->layer_count = 0;
    view->timer.stages = (TinyStages){0};
    const bool scaled = list->world_width != 0 || list->world_height != 0;
    if (scaled || !R_Validate(list))
        return false;
    for (size_t i = 0; i < list->pass_count; i++)
        if (!add_pass(view, &list->passes[i]))
            return false;
    sort_layers(view);
    view->workers.run(view->workers.self, draw_band, view, view->bands);
    add_stages(view);
    return true;
}
