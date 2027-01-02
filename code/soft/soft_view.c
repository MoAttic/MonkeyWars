/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "soft/soft_view.h"

#include <math.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

#include "renderer/r_present.h"
#include "soft/soft_raster.h"

/* A sheet is drawn in two halves. The first one walks the list once and leaves layers: a clear, or
 * the triangles of a batch on the screen. The second one splits the rows into bands, one for each
 * part of the work of the threads. A band runs every layer for its own rows, so no two threads
 * write one pixel. Solid layers that follow each other are drawn from the nearest to the farthest,
 * which hides the most before it is colored. A list with a world size draws two sheets: the world,
 * and then the full one, whose composite pass reads the world as an image. */

/** The most corners that the cuts at the near and the far plane leave, and the triangles of them.
 */
enum { CUT_CORNERS = 5, CUT_TRIANGLES = CUT_CORNERS - 2 };
/** A thread that is done early takes another band, and a band this size stays in its cache. */
enum { BANDS_A_THREAD = 4, BAND_PIXELS = 32768 };
/** One triangle out of this many is measured. */
enum { TRIANGLES_A_MEASURE = 7 };
/** The longest image side whose places fit the fixed point of a plain state. */
enum { PLAIN_SIDE = 4096 };

static constexpr uint32_t OPAQUE_ALPHA = 0xFF000000u;

/** The image of a draw without one. */
static const uint8_t white_texel[] = {BRIGHT, BRIGHT, BRIGHT, BRIGHT};
static const SoftImage white = {
    .level = {{.texels = white_texel, .width = 1, .height = 1}}, .levels = 1, .masked = true};

/** A vertex after the matrix. */
typedef struct Point {
    float clip[4];
    float uv[2];
    float color[CHANNELS];
} Point;

/** One step of a sheet: a clear, or the triangles of a batch. */
typedef struct Layer {
    Paint paint;
    size_t first, count;             /* its triangles */
    uint32_t top, bottom;            /* the rows they reach */
    float farthest;                  /* the largest depth of a corner */
    size_t place;                    /* in the list */
    bool clears_color, clears_depth; /* neither for a batch */
    uint32_t clear_color;
    float clear_depth;
    bool solid; /* hides what lies behind it */
    bool screen;
} Layer;

/** The depth of the band that a thread draws. It is small, so it stays near the processor. */
typedef struct Scratch {
    atomic_bool taken;
    float *depth;
    uint32_t *owner;
} Scratch;

/** A picture in memory. */
typedef struct Sheet {
    uint32_t width, height;
    uint32_t *pixels;
    uint32_t bands; /* that its rows are split into */
} Sheet;

struct SoftView {
    Sheet full, world;
    SoftImage below;   /* the world sheet as an image */
    const Sheet *onto; /* the one that is drawn */
    const SoftFrame *frame;
    const char *refusal;
    MoTechWorkers workers;
    Scratch *scratch; /* one for each thread */
    size_t scratch_room;
    Point *points; /* of the vertices from first_point on */
    size_t point_room;
    uint32_t first_point;
    Triangle *triangles;
    size_t triangle_count, triangle_room;
    size_t drawn; /* triangles of all sheets */
    Layer *layers;
    size_t layer_count, layer_room;
    StageTimer timer;
    StageTimer *band_timers; /* one for each band */
    size_t timer_room;
    SoftStages stages;
};

/** Keeps why a draw failed. Always false. */
static bool refuse(SoftView *view, const char *reason) {
    view->refusal = reason;
    return false;
}

/** Gives a list room for more entries. Returns the list, or nullptr without memory, which leaves
 * the old list as it was. */
static void *grown(SoftView *view, void *list, size_t *room, size_t count, size_t size) {
    if (list != nullptr && count <= *room)
        return list;
    const size_t doubled = count > *room * 2u ? count : *room * 2u;
    const size_t wanted = doubled > 0 ? doubled : 1u;
    void *larger = realloc(list, wanted * size);
    if (larger != nullptr)
        *room = wanted;
    else
        (void)refuse(view, "no memory for the lists of a picture");
    return larger;
}

/** The bands that the rows of a sheet are split into. */
static uint32_t band_count(const SoftView *view, uint32_t width, uint32_t height) {
    const uint32_t lent = view->workers.threads * BANDS_A_THREAD;
    const uint32_t sized = width * height / BAND_PIXELS + 1u;
    const uint32_t bands = lent > sized ? lent : sized;
    return bands < height ? bands : height;
}

/** Gives every thread room for the depth of the largest band of a sheet. */
static bool fit_scratch(SoftView *view, const Sheet *sheet) {
    const size_t count = (size_t)sheet->width * (sheet->height / sheet->bands + 1u);
    if (count <= view->scratch_room)
        return true;
    view->scratch_room = 0;
    for (size_t i = 0; i < view->workers.threads; i++) {
        Scratch *scratch = &view->scratch[i];
        free(scratch->depth);
        free(scratch->owner);
        scratch->depth = calloc(count, sizeof *scratch->depth);
        scratch->owner = calloc(count, sizeof *scratch->owner);
        if (scratch->depth == nullptr || scratch->owner == nullptr)
            return refuse(view, "no memory for the depth of a picture");
    }
    view->scratch_room = count;
    return true;
}

/** Gives a sheet a size, with room for all that drawing it takes. */
static bool fit_sheet(SoftView *view, Sheet *sheet, uint32_t width, uint32_t height) {
    if (sheet->pixels != nullptr && sheet->width == width && sheet->height == height)
        return true;
    /* The places of pixels are counted in 32 bits with a sign. */
    if (width < 1 || height < 1 || (uint64_t)width * height > INT32_MAX)
        return refuse(view, "a picture without a side, or larger than memory");
    free(sheet->pixels);
    *sheet = (Sheet){.width = width, .height = height, .bands = band_count(view, width, height)};
    StageTimer *timers =
        grown(view, view->band_timers, &view->timer_room, sheet->bands, sizeof *view->band_timers);
    if (timers == nullptr)
        return false;
    view->band_timers = timers;
    if (!fit_scratch(view, sheet))
        return false;
    sheet->pixels = calloc((size_t)width * height, sizeof *sheet->pixels);
    return sheet->pixels != nullptr || refuse(view, "no memory for the pixels of a picture");
}

/** Takes a scratch that no other thread has. There is one for each of them. */
static Scratch *take_scratch(const SoftView *view) {
    size_t i = 0;
    while (atomic_exchange(&view->scratch[i].taken, true))
        i = (i + 1u) % view->workers.threads;
    return &view->scratch[i];
}

SoftView *Soft_ViewCreate(const SoftViewSpec *spec) {
    const MoTechWorkers *workers = &spec->workers;
    if (!workers->run || workers->threads < 1 || workers->threads > MOTECH_WORKERS_MOST)
        return nullptr;
    SoftView *view = calloc(1, sizeof *view);
    if (view == nullptr)
        return nullptr;
    view->workers = *workers;
    view->timer = (StageTimer){.now_ns = spec->now_ns};
    view->scratch = calloc(workers->threads, sizeof *view->scratch);
    if (view->scratch != nullptr && fit_sheet(view, &view->full, spec->width, spec->height))
        return view;
    Soft_ViewDestroy(view);
    return nullptr;
}

void Soft_ViewDestroy(SoftView *view) {
    if (view == nullptr)
        return;
    for (size_t i = 0; view->scratch != nullptr && i < view->workers.threads; i++) {
        free(view->scratch[i].depth);
        free(view->scratch[i].owner);
    }
    free(view->scratch);
    free(view->full.pixels);
    free(view->world.pixels);
    free(view->band_timers);
    free(view->points);
    free(view->triangles);
    free(view->layers);
    free(view);
}

uint32_t *Soft_ViewPixels(const SoftView *view) {
    return view->full.pixels;
}

size_t Soft_ViewTriangles(const SoftView *view) {
    return view->drawn;
}

const SoftStages *Soft_ViewStages(const SoftView *view) {
    return &view->stages;
}

/** Adds an empty layer to the sheet. Returns nullptr without memory. */
static Layer *add_layer(SoftView *view) {
    Layer *layers =
        grown(view, view->layers, &view->layer_room, view->layer_count + 1u, sizeof *view->layers);
    if (layers == nullptr)
        return nullptr;
    view->layers = layers;
    Layer *layer = &view->layers[view->layer_count++];
    *layer = (Layer){.first = view->triangle_count, .place = view->layer_count};
    return layer;
}

/** A share from 0 to 1 as a whole number up to the brightest channel. */
static uint16_t fixed_share(float share) {
    const float held = fminf(fmaxf(share, 0.0f), 1.0f);
    return (uint16_t)(held * (float)BRIGHT + 0.5f);
}

/** Adds the layer that clears what a pass asks for, over the whole sheet. */
static bool add_clear(SoftView *view, const R_Pass *pass, const R_PassTarget *target) {
    if (!target->clear_color && !target->clear_depth)
        return true;
    Layer *layer = add_layer(view);
    if (layer == nullptr)
        return false;
    layer->bottom = view->onto->height;
    layer->clears_color = target->clear_color;
    layer->clears_depth = target->clear_depth;
    layer->clear_depth = pass->clear_depth;
    layer->clear_color = OPAQUE_ALPHA;
    for (uint32_t c = RED; c <= BLUE; c++)
        layer->clear_color |= (uint32_t)fixed_share(target->color[c] * view->frame->look.brightness)
                              << (c * 8u);
    return true;
}

/** Finds an image of a material. False for a texture that the frame does not hold. */
static bool find_image(SoftView *view, uint32_t texture, const SoftImage **out) {
    const SoftImages *images = view->frame->images;
    if (texture != R_TEXTURE_NONE && texture >= images->count)
        return refuse(view, "a texture that the software device was not given");
    *out = texture == R_TEXTURE_NONE ? &white : &images->set[texture];
    return true;
}

/** Reads the fog of a pass. */
static void read_fog(Paint *paint, const R_FogState *state) {
    Fog *fog = &paint->fog;
    *fog = (Fog){.on = state->enabled,
                 .soft = state->mode == R_FOG_ENHANCED,
                 .by_vertex = state->mode == R_FOG_VERTEX_FACTOR,
                 .mix = state->mix,
                 .near_at = paint->depth_low + state->near_plane * paint->depth_range};
    /* A viewport of one depth has the same fog everywhere, and none of it is known. */
    if (paint->depth_range != 0.0f)
        fog->scale =
            1.0f / (fmaxf(state->far_plane - state->near_plane, 1e-6f) * paint->depth_range);
    for (size_t c = RED; c <= BLUE && state->mix == R_FOG_MIX_COLOR; c++) {
        fog->tone[c] = state->color[c];
        fog->color[c] = fixed_share(state->color[c]);
    }
}

/** Cuts one side of the pixels that may change to a span. */
static void narrow(uint32_t *low, uint32_t *high, int64_t start, int64_t end) {
    if (start > (int64_t)*low)
        *low = start < (int64_t)*high ? (uint32_t)start : *high;
    if (end < (int64_t)*high)
        *high = end > (int64_t)*low ? (uint32_t)end : *low;
}

/** Sets where a pass stands on the sheet. */
static void place_pass(Paint *paint, const Sheet *sheet, const R_PassTarget *at) {
    paint->half_width = at->viewport_w * 0.5f;
    paint->half_height = at->viewport_h * 0.5f;
    paint->view_x = at->viewport_x + paint->half_width;
    paint->view_y = at->viewport_y + paint->half_height;
    paint->depth_low = at->min_depth;
    paint->depth_range = at->max_depth - at->min_depth;
    paint->right = sheet->width;
    paint->bottom = sheet->height;
    const float low[2] = {floorf(at->viewport_x), floorf(at->viewport_y)};
    const float high[2] = {ceilf(at->viewport_x + at->viewport_w),
                           ceilf(at->viewport_y + at->viewport_h)};
    narrow(&paint->left, &paint->right, (int64_t)low[0], (int64_t)high[0]);
    narrow(&paint->top, &paint->bottom, (int64_t)low[1], (int64_t)high[1]);
    narrow(&paint->left, &paint->right, at->scissor_x, (int64_t)at->scissor_x + at->scissor_w);
    narrow(&paint->top, &paint->bottom, at->scissor_y, (int64_t)at->scissor_y + at->scissor_h);
}

/** True for an image and a sampler that the plain states take. */
static bool plain_image(const Paint *paint) {
    const SoftLevel *level = &paint->image->level[0];
    const R_SamplerState *sampler = &paint->state.sampler;
    const bool small = level->width <= PLAIN_SIDE && level->height <= PLAIN_SIDE;
    const bool turned = sampler->wrap_u == R_WRAP_MIRROR || sampler->wrap_v == R_WRAP_MIRROR;
    const bool moved = paint->shift[0] != 1.0f || paint->shift[1] != 1.0f;
    const bool mixed = paint->three_point || paint->share > 0.0f;
    return paint->image->masked && small && !turned && !moved && !mixed;
}

/** True for a fog that the plain states take. */
static bool plain_fog(const Paint *paint) {
    const Fog *fog = &paint->fog;
    return !fog->on ||
           (!fog->by_vertex && fog->mix != R_FOG_MIX_ALPHA && paint->depth_range > 0.0f);
}

/** True when a batch asks for nothing but what soft_raster.c draws. */
static bool is_plain(const Paint *paint) {
    const R_DrawState *state = &paint->state;
    const bool combined = state->combiner_mode != R_COMBINER_MODULATE &&
                          state->combiner_mode != R_COMBINER_UNTEXTURED;
    const bool tinted = state->tint_amount != 0.0f || paint->brightness != 1.0f;
    const bool compared = state->alpha_compare != R_ALPHA_COMPARE_NONE &&
                          state->alpha_compare != R_ALPHA_COMPARE_THRESHOLD;
    if (combined || tinted || compared || paint->soft[0] > 0.0f)
        return false;
    const bool pictured = !paint->textured || plain_image(paint);
    return state->blend_mode <= R_BLEND_ADDITIVE && pictured && plain_fog(paint);
}

/** Reads the state of a batch. */
static bool read_state(SoftView *view, Paint *paint, const R_Pass *pass, const R_Batch *batch) {
    const Sys_GpuPicture *look = &view->frame->look;
    const Sys_GpuBatchPlan plan = Sys_GpuPlanBatch(pass, batch, look);
    const R_DrawState *state = &plan.state;
    float soft[4] = {0};
    Sys_GpuSoftUniforms(soft, pass, state->soft);
    memcpy(paint->soft, soft, sizeof paint->soft);
    paint->state = *state;
    paint->depth_test = state->depth_test;
    paint->depth_write = state->depth_test && state->depth_write;
    paint->cut = 0;
    const float cutoff = ceilf(fminf(fmaxf(state->alpha_cutoff, 0.0f), 1.0f) * (float)BRIGHT);
    if (state->alpha_compare == R_ALPHA_COMPARE_THRESHOLD)
        paint->cut = (uint16_t)cutoff;
    paint->reads_alpha = paint->cut > 0 || state->blend_mode != R_BLEND_NONE;
    paint->textured = state->combiner_mode != R_COMBINER_UNTEXTURED;
    paint->smooth = plan.shown_filter == R_FILTER_LINEAR;
    paint->three_point = plan.three_point > 0.0f;
    paint->hard =
        Sys_DrawHard(state->combiner_mode == R_COMBINER_FXAA, 0.0f, look->world_smooth) > 0.0f;
    paint->shift[0] = Sys_GpuTileScale(state->tile_shift_s);
    paint->shift[1] = Sys_GpuTileScale(state->tile_shift_t);
    paint->brightness = pass->composite ? 1.0f : look->brightness;
    paint->noise = (uint32_t)look->noise_seed;
    paint->share = plan.images.share;
    if (!find_image(view, plan.images.texture, &paint->image))
        return false;
    if (paint->share > 0.0f && !find_image(view, plan.images.next_texture, &paint->next))
        return false;
    if (pass->composite)
        paint->image = &view->below;
    paint->plain = is_plain(paint);
    return true;
}

/** Finds the vertices that the batches of a pass reach. A pass may name a small part of a large
 * mesh. */
static R_VertexRange reached_vertices(const R_Mesh *mesh) {
    uint32_t low = UINT32_MAX;
    uint32_t high = 0;
    for (size_t b = 0; b < mesh->batch_count; b++) {
        const uint32_t *index = mesh->indices + mesh->batches[b].first_index;
        for (uint32_t i = 0; i < mesh->batches[b].index_count; i++) {
            low = index[i] < low ? index[i] : low;
            high = index[i] > high ? index[i] : high;
        }
    }
    return low > high ? (R_VertexRange){0} : (R_VertexRange){low, high - low + 1u};
}

/** Moves the vertices of a pass through its matrix. */
static bool move_points(SoftView *view, const R_Pass *pass) {
    const R_VertexRange reached = reached_vertices(&pass->mesh);
    const size_t count = reached.count;
    const bool fogged = pass->fog.enabled && pass->fog.mode == R_FOG_VERTEX_FACTOR;
    Point *points = grown(view, view->points, &view->point_room, count, sizeof *view->points);
    if (points == nullptr)
        return false;
    view->points = points;
    view->first_point = reached.first;
    stage_start(&view->timer, 1);
    const float *m = pass->projection.matrix;
    for (size_t i = 0; i < count; i++) {
        const R_Vertex *from = &pass->mesh.vertices[reached.first + i];
        const float *p = from->position;
        Point *to = &view->points[i];
        for (size_t row = 0; row < 4u; row++)
            to->clip[row] = m[row] * p[0] + m[4u + row] * p[1] + m[8u + row] * p[2] + m[12u + row];
        memcpy(to->uv, from->uv, sizeof to->uv);
        memcpy(to->color, from->color, sizeof to->color);
        if (fogged) /* the alpha is the share of the fog, held at each corner */
            to->color[ALPHA] = fminf(fmaxf(to->color[ALPHA], 0.0f), 1.0f);
    }
    stage_end(&view->timer, SOFT_STAGE_TRANSFORM);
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

/** How far a point lies inside the near plane, a depth of 0, or the far one, a depth of w. */
static float inside_by(const Point *point, bool far) {
    return far ? point->clip[3] - point->clip[2] : point->clip[2];
}

/** Cuts a surface at the near or the far plane in place. Returns how many corners are left. */
static size_t cut_plane(Point corner[CUT_CORNERS], size_t corners, bool far) {
    size_t seen = 0;
    for (size_t i = 0; i < corners; i++)
        seen += inside_by(&corner[i], far) >= 0.0f;
    if (seen == corners)
        return corners;
    Point left[CUT_CORNERS];
    size_t count = 0;
    for (size_t i = 0; i < corners; i++) {
        const Point *a = &corner[i];
        const Point *b = &corner[(i + 1u) % corners];
        const float from = inside_by(a, far);
        const float to = inside_by(b, far);
        if (from >= 0.0f && count < CUT_CORNERS)
            left[count++] = *a;
        if ((from >= 0.0f) != (to >= 0.0f) && count < CUT_CORNERS)
            left[count++] = between(a, b, from / (from - to));
    }
    memcpy(corner, left, count * sizeof *corner);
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
    if (paint->state.cull_mode == R_CULL_NONE)
        return false;
    return (area < 0.0f) == (paint->state.cull_mode == R_CULL_FRONT);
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
static void add_screen(SoftView *view, Layer *layer, const Corner *const corner[CORNERS],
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
    out->top = Soft_PixelAt(order[0]->y, layer->paint.top, layer->paint.bottom);
    out->bottom = Soft_PixelAt(order[2]->y, layer->paint.top, layer->paint.bottom);
    layer->top = out->top < layer->top ? out->top : layer->top;
    layer->bottom = out->bottom > layer->bottom ? out->bottom : layer->bottom;
}

/** Adds a triangle of moved points to a layer. */
static void add_triangle(SoftView *view, Layer *layer, const Point corner[CORNERS]) {
    stage_start(&view->timer, TRIANGLES_A_MEASURE);
    Corner screen[CUT_CORNERS];
    size_t count = 0;
    if (!outside(corner)) {
        Point left[CUT_CORNERS];
        memcpy(left, corner, CORNERS * sizeof *left);
        count = cut_plane(left, CORNERS, false);
        count = cut_plane(left, count, true);
        for (size_t i = 0; i < count; i++)
            if (!to_screen(&layer->paint, &left[i], &screen[i]))
                count = 0;
    }
    stage_end(&view->timer, SOFT_STAGE_CLIP);
    const bool gray = is_gray(corner);
    for (size_t i = 2; i < count; i++)
        add_screen(view, layer, (const Corner *[CORNERS]){&screen[0], &screen[i - 1u], &screen[i]},
                   gray);
    stage_end(&view->timer, SOFT_STAGE_SETUP);
}

/** Adds the layer of a batch. */
static bool add_batch(SoftView *view, const Paint *paint, const R_Pass *pass,
                      const R_Batch *batch) {
    const size_t most = view->triangle_count + batch->index_count / CORNERS * CUT_TRIANGLES;
    Triangle *triangles =
        grown(view, view->triangles, &view->triangle_room, most, sizeof *view->triangles);
    if (triangles == nullptr)
        return false;
    view->triangles = triangles;
    Layer *layer = add_layer(view);
    if (layer == nullptr)
        return false;
    layer->paint = *paint;
    layer->top = view->onto->height;
    if (!read_state(view, &layer->paint, pass, batch))
        return false;
    layer->solid = layer->paint.state.blend_mode == R_BLEND_NONE && layer->paint.depth_write;
    layer->screen = !layer->paint.depth_test;
    view->timer.screen = layer->screen;
    const uint32_t *index = pass->mesh.indices + batch->first_index;
    const Point *points = view->points;
    for (size_t i = 0; i + CORNERS <= batch->index_count; i += CORNERS) {
        const Point corner[CORNERS] = {points[index[i] - view->first_point],
                                       points[index[i + 1u] - view->first_point],
                                       points[index[i + 2u] - view->first_point]};
        add_triangle(view, layer, corner);
    }
    view->timer.screen = false;
    layer->count = view->triangle_count - layer->first;
    return true;
}

/** Adds the layers of the pass with this number. */
static bool add_pass(SoftView *view, size_t number) {
    const R_Pass *pass = &view->frame->list->passes[number];
    R_PassTarget target;
    R_ResolvePassTarget(pass, number, view->onto->width, view->onto->height, &target);
    if (!add_clear(view, pass, &target))
        return false;
    if (!pass->has_mesh)
        return true;
    if (pass->lit)
        return refuse(view, "the software device draws no dynamic lights");
    if (!move_points(view, pass))
        return false;
    Paint paint = {0};
    place_pass(&paint, view->onto, &target);
    read_fog(&paint, &pass->fog);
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

/** Sorts every run of solid layers. A layer without a number keeps its place. */
static void sort_layers(SoftView *view) {
    size_t start = 0;
    while (start < view->layer_count) {
        size_t end = start;
        while (end < view->layer_count && view->layers[end].solid)
            end++;
        if (end - start > 1u) {
            for (size_t i = start; i < end; i++)
                view->layers[i].paint.number = (uint32_t)view->layers[i].place;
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
    for (size_t i = 0; layer->clears_color && i < count; i++)
        pixels[i] = layer->clear_color;
    if (layer->clears_depth)
        fill_depth(canvas, count, layer->clear_depth);
}

/** Draws every layer in the rows of one band. */
static void draw_band(void *context, uint32_t part) {
    const SoftView *view = context;
    const Sheet *sheet = view->onto;
    const uint32_t first = (uint32_t)((uint64_t)sheet->height * part / sheet->bands);
    const uint32_t last = (uint32_t)((uint64_t)sheet->height * (part + 1u) / sheet->bands);
    const size_t count = (size_t)(last - first) * sheet->width;
    Scratch *scratch = take_scratch(view);
    const Canvas canvas = {.width = sheet->width,
                           .pixels = sheet->pixels,
                           .start = (size_t)first * sheet->width,
                           .depth = scratch->depth,
                           .owner = scratch->owner};
    StageTimer timer = {.now_ns = view->timer.now_ns};
    stage_start(&timer, 1);
    fill_depth(&canvas, count, 1.0f);
    memset(canvas.owner, 0, count * sizeof *canvas.owner);
    stage_end(&timer, SOFT_STAGE_CLEAR);
    for (size_t i = 0; i < view->layer_count; i++) {
        const Layer *layer = &view->layers[i];
        if (layer->top >= last || layer->bottom <= first)
            continue;
        timer.screen = layer->screen;
        if (layer->clears_color || layer->clears_depth) {
            stage_start(&timer, 1);
            clear_band(&canvas, count, layer);
            stage_end(&timer, SOFT_STAGE_CLEAR);
        }
        const Triangle *triangles = view->triangles + layer->first;
        for (size_t t = 0; t < layer->count; t++)
            if (triangles[t].top < last && triangles[t].bottom > first)
                Soft_RasterTriangle(&canvas, &layer->paint, &triangles[t], first, last, &timer);
    }
    view->band_timers[part] = timer;
    atomic_store(&scratch->taken, false);
}

/** Adds the times of the bands to those of the picture. */
static void add_stages(SoftView *view) {
    for (size_t band = 0; band < view->onto->bands; band++)
        for (size_t i = 0; i < SOFT_STAGES; i++) {
            view->stages.ns[i] += view->band_timers[band].stages.ns[i];
            view->stages.reads[i] += view->band_timers[band].stages.reads[i];
        }
}

/** Draws the passes from one number to one before another onto a sheet. */
static bool draw_sheet(SoftView *view, const Sheet *sheet, size_t from, size_t end) {
    view->onto = sheet;
    view->triangle_count = 0;
    view->layer_count = 0;
    for (size_t i = from; i < end; i++)
        if (!add_pass(view, i))
            return false;
    sort_layers(view);
    if (view->frame->alone)
        for (uint32_t band = 0; band < sheet->bands; band++)
            draw_band(view, band);
    else
        view->workers.run(view->workers.self, draw_band, view, sheet->bands);
    add_stages(view);
    view->drawn += view->triangle_count;
    return true;
}

/** Draws the passes before the composite one onto the world sheet and gives the number of that
 * pass. */
static bool draw_world(SoftView *view, size_t *composite) {
    const R_CommandList *list = view->frame->list;
    size_t at = 0;
    while (at < list->pass_count && !list->passes[at].composite)
        at++;
    if (at == list->pass_count)
        return refuse(view, "a world size without a composite pass");
    if (!fit_sheet(view, &view->world, list->world_width, list->world_height))
        return false;
    view->below =
        Soft_ImageOver((const uint8_t *)view->world.pixels, list->world_width, list->world_height);
    *composite = at;
    return draw_sheet(view, &view->world, 0, at);
}

const char *Soft_ViewDraw(SoftView *view, const SoftFrame *frame) {
    size_t from = 0;
    view->frame = frame;
    view->refusal = nullptr;
    view->drawn = 0;
    view->stages = (SoftStages){0};
    view->timer.stages = (SoftStages){0};
    if (frame->list->world_width != 0 && !draw_world(view, &from))
        return view->refusal;
    if (!draw_sheet(view, &view->full, from, frame->list->pass_count))
        return view->refusal;
    for (size_t i = 0; i < SOFT_STAGES; i++) {
        view->stages.ns[i] += view->timer.stages.ns[i];
        view->stages.reads[i] += view->timer.stages.reads[i];
    }
    return nullptr;
}
