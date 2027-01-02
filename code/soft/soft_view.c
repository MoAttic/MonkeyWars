/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "soft/soft_view.h"

#include <math.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

#include "renderer/r_present.h"
#include "soft/soft_keep.h"
#include "soft/soft_light.h"
#include "soft/soft_raster.h"
#include "soft/soft_setup.h"
#include "soft/soft_shadow.h"
#include "sys/sys_gpu_body.h"
#include "sys/sys_gpu_plan.h"

/* A sheet is drawn in two halves. The first one walks the list once and leaves layers: a clear, or
 * the triangles of a batch on the screen. The second one splits the rows into bands, one for each
 * part of the work of the threads. A band runs every layer for its own rows, so no two threads
 * write one pixel. Solid layers that follow each other are drawn from the nearest to the farthest,
 * which hides the most before it is colored. A list with a world size draws two sheets: the world,
 * and then the full one, whose composite pass reads the world as an image. */

/** A thread that is done early takes another band, and a band this size stays in its cache. */
enum { BANDS_A_THREAD = 4, BAND_PIXELS = 32768 };
/** The marks that a lit triangle has for each light: that it reaches, and that it stirs. */
enum { MARKS_A_TRIANGLE = 2 };
/** One triangle out of this many is measured. */
enum { TRIANGLES_A_MEASURE = 7 };
/** The longest image side whose places fit the fixed point of a plain state. */
enum { PLAIN_SIDE = 4096 };

static constexpr uint32_t OPAQUE_ALPHA = 0xFF000000u;

/** The image of a draw without one. */
static const uint8_t white_texel[] = {BRIGHT, BRIGHT, BRIGHT, BRIGHT};
static const SoftImage white = {
    .level = {{.texels = white_texel, .width = 1, .height = 1}}, .levels = 1, .masked = true};

/** One step of a sheet: a clear, or the triangles of a batch. */
typedef struct Layer {
    Paint paint;
    Paint kept;           /* of its triangles whose light is kept, as soft_raster.c draws them */
    size_t first, count;  /* its triangles */
    uint32_t top, bottom; /* the rows they reach */
    float farthest;       /* the largest depth of a corner */
    size_t place;         /* in the list */
    bool clears_color, clears_depth; /* neither for a batch */
    uint32_t clear_color;
    float clear_depth;
    const SoftLevel *lies; /* the picture of the world, which covers all pixels, else nullptr */
    bool solid;            /* hides what lies behind it */
    size_t run_end; /* the end of the run that starts here and whose pixels are found first, or 0 */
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
    LitTriangle *faces; /* of the lit triangles */
    size_t face_count, face_room;
    Sys_GpuTaker taker;  /* what the batch that is added takes of the lights */
    Lighting *lightings; /* of the lit batches */
    size_t lighting_count, lighting_room;
    uint32_t *marks; /* of the lit triangles, as many words each as their batch needs */
    size_t mark_count, mark_room;
    Sys_GpuPlans plans; /* of every batch of the list */
    size_t next_plan;   /* the number of the batch that is added next */
    SoftShadows shadows;
    SoftKeep keep;
    bool keeps;     /* the walls of the batch that is added may be kept */
    uint64_t walls; /* what Soft_KeepBatch gave for it */
    size_t drawn;   /* triangles of all sheets */
    Layer *layers;
    size_t layer_count, layer_room;
    bool opens_depth; /* a layer of the sheet reads or writes depth before any clears it */
    bool opens_owner; /* a layer of the sheet asks which triangle set a depth */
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
    free(view->faces);
    free(view->lightings);
    free(view->marks);
    Sys_GpuPlansFree(&view->plans);
    Soft_ShadowsFree(&view->shadows);
    Soft_KeepFree(&view->keep);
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
    const bool held = sampler->wrap_u == R_WRAP_CLAMP && sampler->wrap_v == R_WRAP_CLAMP;
    const bool moved = paint->shift[0] != 1.0f || paint->shift[1] != 1.0f;
    const bool changed = turned || moved || paint->share > 0.0f;
    /* Only a side that repeats needs the mask of a power of two. */
    const bool wrapped = paint->image->masked || held;
    return wrapped && small && !changed;
}

/** True for a fog that the plain states take. */
static bool plain_fog(const Paint *paint) {
    const Fog *fog = &paint->fog;
    if (!fog->on)
        return true;
    return !fog->by_vertex && fog->mix != R_FOG_MIX_ALPHA && paint->depth_range > 0.0f;
}

/** True when a batch asks for nothing but what soft_raster.c draws. */
static bool is_plain(const Paint *paint) {
    const R_DrawState *state = &paint->state;
    const bool combined = state->combiner_mode != R_COMBINER_MODULATE &&
                          state->combiner_mode != R_COMBINER_UNTEXTURED;
    const bool tinted = state->tint_amount != 0.0f || paint->brightness != 1.0f;
    const bool compared = state->alpha_compare != R_ALPHA_COMPARE_NONE &&
                          state->alpha_compare != R_ALPHA_COMPARE_THRESHOLD;
    const bool colored = combined || tinted || compared;
    const bool placed = paint->soft[0] > 0.0f || paint->lighting != 0;
    if (colored || placed)
        return false;
    const bool pictured = !paint->textured || plain_image(paint);
    return state->blend_mode <= R_BLEND_ADDITIVE && pictured && plain_fog(paint);
}

/** The texels that an edge of a shadow reads. A combiner program reads four on every tier, as the
 * body of the shader that runs it does. */
static uint32_t shadow_taps(const Sys_GpuBatchPlan *plan, const R_LightSet *set) {
    enum { LOW = 1, MEDIUM = 4, HIGH = 9 };
    const MoTechFragmentBody body = Sys_GpuBodyOf(plan, set);
    if (body == MOTECH_FRAGMENT_LIT_1)
        return LOW;
    return body == MOTECH_FRAGMENT_LIT_9 ? HIGH : MEDIUM;
}

/** The place of a texture that a batch uses, or of none. */
static uint32_t used_texture(bool used, uint32_t texture) {
    return used ? texture : R_TEXTURE_NONE;
}

/** Adds what lights a batch to the list of the sheet. Its images stand in the table of the frame,
 * counted from 1 but for the two of the bake. */
static bool add_lighting(SoftView *view, Paint *paint, const R_Pass *pass, const R_Batch *batch,
                         const Sys_GpuBatchPlan *plan) {
    Lighting *lightings = grown(view, view->lightings, &view->lighting_room,
                                view->lighting_count + 1u, sizeof *view->lightings);
    if (lightings == nullptr)
        return false;
    view->lightings = lightings;
    const R_LightSet *set = pass->lights;
    Lighting *out = &lightings[view->lighting_count++];
    *out = (Lighting){.set = set,
                      .reaching = Sys_GpuPlansList(&view->plans, set, plan->reaching_row),
                      .shares = Sys_GpuPlansList(&view->plans, set, plan->shares_row),
                      .shadows = set->tile_count > 0 ? &view->shadows : nullptr,
                      .taps = shadow_taps(plan, set),
                      .mark_words = (plan->reaching_count + LIGHTS_A_WORD - 1u) / LIGHTS_A_WORD};
    Sys_GpuMaterialUniforms((float *)&out->block, pass, batch, plan, set, &view->frame->look);
    paint->lighting = (uint32_t)view->lighting_count;
    view->taker = Sys_GpuTakerOf(set, pass);
    const R_MaterialImages *images = &plan->images;
    const bool baked = set->linear && pass->baked;
    const bool mapped = images->normal_map != 0;
    const bool fades = mapped && images->share > 0.0f;
    const bool lit =
        find_image(view, used_texture(baked, set->bake_light), &out->bake_light) &&
        find_image(view, used_texture(baked, set->bake_visibility), &out->bake_visibility);
    return lit && find_image(view, used_texture(mapped, images->normal_map - 1u), &out->normal) &&
           find_image(view, used_texture(fades, images->next_normal - 1u), &out->next_normal);
}

/** Reads the state of a batch. */
static bool read_state(SoftView *view, Paint *paint, const R_Pass *pass, const R_Batch *batch) {
    const Sys_GpuPicture *look = &view->frame->look;
    const Sys_GpuBatchPlan *plan = &view->plans.plans[view->next_plan++];
    const R_DrawState *state = &plan->state;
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
    paint->smooth = plan->shown_filter == R_FILTER_LINEAR;
    paint->three_point = plan->three_point > 0.0f;
    paint->hard =
        Sys_DrawHard(state->combiner_mode == R_COMBINER_FXAA, 0.0f, look->world_smooth) > 0.0f;
    paint->shift[0] = Sys_GpuTileScale(state->tile_shift_s);
    paint->shift[1] = Sys_GpuTileScale(state->tile_shift_t);
    paint->brightness = pass->composite ? 1.0f : look->brightness;
    paint->noise = (uint32_t)look->noise_seed;
    paint->share = plan->images.share;
    if (!find_image(view, plan->images.texture, &paint->image))
        return false;
    if (paint->share > 0.0f && !find_image(view, plan->images.next_texture, &paint->next))
        return false;
    if (pass->composite)
        paint->image = &view->below;
    if (pass->lit && !add_lighting(view, paint, pass, batch, plan))
        return false;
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

/** Moves a vertex and its normal into the space of the lights. */
static void light_point(const R_Pass *pass, const float place[3], const float normal[3],
                        float out[LIT_VALUES]) {
    const float *m = pass->model;
    for (size_t row = 0; row < 3u; row++) {
        out[AT_WORLD + row] =
            m[row] * place[0] + m[4u + row] * place[1] + m[8u + row] * place[2] + m[12u + row];
        out[AT_NORMAL + row] =
            m[row] * normal[0] + m[4u + row] * normal[1] + m[8u + row] * normal[2];
    }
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
    for (size_t i = 0; i < count; i++) {
        const R_Vertex *from = &pass->mesh.vertices[reached.first + i];
        Point *to = &view->points[i];
        Soft_ToClip(pass->projection.matrix, from->position, to->clip);
        memcpy(to->uv, from->uv, sizeof to->uv);
        memcpy(to->color, from->color, sizeof to->color);
        if (fogged) /* the alpha is the share of the fog, held at each corner */
            to->color[ALPHA] = fminf(fmaxf(to->color[ALPHA], 0.0f), 1.0f);
        if (pass->lit)
            light_point(pass, from->position, pass->mesh.normals[reached.first + i], to->lit);
    }
    stage_end(&view->timer, SOFT_STAGE_TRANSFORM);
    return true;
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

/** What the whole face of a lit triangle has, from its corners before any cut. */
static LitTriangle face_of(const Point corner[CORNERS]) {
    LitTriangle face = {0};
    for (size_t e = 0; e < 2u; e++) {
        for (size_t i = 0; i < 3u; i++)
            face.edge[e][i] = corner[e + 1u].lit[AT_WORLD + i] - corner[0].lit[AT_WORLD + i];
        for (size_t i = 0; i < 2u; i++)
            face.turn[e][i] = corner[e + 1u].uv[i] - corner[0].uv[i];
    }
    const float *a = face.edge[0];
    const float *b = face.edge[1];
    face.side[0] = a[1] * b[2] - a[2] * b[1];
    face.side[1] = a[2] * b[0] - a[0] * b[2];
    face.side[2] = a[0] * b[1] - a[1] * b[0];
    return face;
}

/** Marks the lights of its batch that reach a triangle, in the room that fit_marks made. */
static void mark_lights(SoftView *view, const Layer *layer, const Point corner[CORNERS],
                        LitTriangle *face) {
    const Lighting *lighting = &view->lightings[layer->paint.lighting - 1u];
    float low[3];
    float high[3];
    for (size_t axis = 0; axis < 3u; axis++) {
        const float at[CORNERS] = {corner[0].lit[axis], corner[1].lit[axis], corner[2].lit[axis]};
        low[axis] = fminf(at[0], fminf(at[1], at[2]));
        high[axis] = fmaxf(at[0], fmaxf(at[1], at[2]));
    }
    view->taker.box = (MoTechLightBox){{low[0], low[1], low[2]}, {high[0], high[1], high[2]}};
    uint32_t *marks = view->marks + view->mark_count;
    face->marks = view->mark_count;
    const size_t words = (size_t)lighting->mark_words * MARKS_A_TRIANGLE;
    view->mark_count += words;
    for (size_t word = 0; word < words; word++)
        marks[word] = 0;
    const uint32_t total = (uint32_t)lighting->block.rig_range[3];
    for (uint32_t turn = 0; turn < total; turn++)
        if (Sys_GpuTakes(&view->taker, (size_t)lighting->reaching[turn])) {
            marks[turn / LIGHTS_A_WORD] |= 1u << turn % LIGHTS_A_WORD;
            face->reached = true;
        }
}

/** True for a batch of baked walls whose lit picture soft_raster.c can draw as a texture. */
static bool can_keep(const Paint *paint, const LitBlock *block) {
    const bool wall = block->level[0] > 0.5f && block->level[3] < 1.5f;
    const bool still = paint->share <= 0.0f && block->own_diffuse[3] < 0.5f;
    const bool mixed = paint->smooth || paint->three_point;
    const bool solid = paint->depth_write && paint->state.blend_mode == R_BLEND_NONE;
    if (!wall || !still || !mixed)
        return false;
    return solid && paint->state.alpha_compare == R_ALPHA_COMPARE_NONE && plain_fog(paint);
}

/** The state that draws the tiles of a kept wall: a texture under the fog, with its light in it. */
static Paint kept_paint(const Paint *from) {
    Paint paint = *from;
    paint.state.combiner_mode = R_COMBINER_MODULATE;
    paint.state.tint_amount = 0.0f;
    paint.state.sampler.wrap_u = paint.state.sampler.wrap_v = R_WRAP_CLAMP;
    paint.shift[0] = paint.shift[1] = 1.0f;
    paint.brightness = 1.0f;
    paint.lighting = 0;
    paint.reads_alpha = false;
    paint.cut = 0;
    paint.plain = true;
    return paint;
}

/** Readies a batch of lit walls for the surfaces that are kept. */
static void keep_batch(SoftView *view, Layer *layer) {
    view->keeps = false;
    if (layer->paint.lighting == 0)
        return;
    const Lighting *lighting = &view->lightings[layer->paint.lighting - 1u];
    if (!can_keep(&layer->paint, &lighting->block))
        return;
    view->walls = Soft_KeepBatch(&layer->paint, lighting);
    view->keeps = true;
    layer->kept = kept_paint(&layer->paint);
}

/** Marks the lights that a kept wall cannot hold: shots, and lights whose shadow falls on it. */
static bool mark_stirs(SoftView *view, const Lighting *lighting, const LitTriangle *face) {
    const R_LightSet *set = lighting->set;
    bool stirred = false;
    uint32_t *marks = view->marks + face->marks;
    for (size_t word = 0; word < lighting->mark_words; word++)
        for (uint32_t left = marks[word]; left != 0; left &= left - 1u) {
            const size_t light = Soft_MarkedLight(lighting, word, left);
            if (light < set->rig_count &&
                !motech_light_row_shades(&set->lights[light], set->tiles, (uint32_t)set->tile_count,
                                         &view->taker.box))
                continue;
            marks[lighting->mark_words + word] |= left & (0u - left);
            stirred = true;
        }
    return stirred;
}

/** Finds the tiles of a wall triangle, and marks the lights that they cannot hold. */
static Kept *keep_triangle(SoftView *view, const Layer *layer, const Point corner[CORNERS],
                           LitTriangle *face, bool *stirred) {
    const Lighting *lighting = &view->lightings[layer->paint.lighting - 1u];
    const KeepAsk ask = {.paint = &layer->paint,
                         .lighting = lighting,
                         .face = face,
                         .corner = corner,
                         .batch = view->walls};
    Kept *kept = Soft_KeepFind(&view->keep, &ask);
    *stirred = kept != nullptr && mark_stirs(view, lighting, face);
    return kept;
}

/** Adds a triangle of the screen to a layer. face is that of a lit one, else nullptr. */
static void add_screen(SoftView *view, Layer *layer, const Corner *const corner[CORNERS], bool gray,
                       const LitTriangle *face) {
    Triangle *out = &view->triangles[view->triangle_count];
    LitTriangle *own = nullptr;
    if (face != nullptr) {
        own = &view->faces[view->face_count];
        *own = *face;
    }
    if (!Soft_SetTriangle(&layer->paint, corner, out, own))
        return;
    out->number = (uint32_t)++view->triangle_count;
    out->gray = gray;
    if (own != nullptr)
        out->face = (uint32_t)view->face_count++;
    for (size_t i = 0; i < CORNERS; i++)
        layer->farthest = fmaxf(layer->farthest, corner[i]->value[AT_DEPTH]);
    layer->top = out->top < layer->top ? out->top : layer->top;
    layer->bottom = out->bottom > layer->bottom ? out->bottom : layer->bottom;
}

/** Adds a triangle of moved points to a layer. */
static void add_triangle(SoftView *view, Layer *layer, const Point corner[CORNERS]) {
    stage_start(&view->timer, TRIANGLES_A_MEASURE);
    Corner screen[CUT_CORNERS];
    Point left[CUT_CORNERS];
    memcpy(left, corner, CORNERS * sizeof *left);
    size_t count = Soft_CutTriangle(left);
    for (size_t i = 0; i < count; i++)
        if (!Soft_ToScreen(&layer->paint, &left[i], &screen[i]))
            count = 0;
    stage_end(&view->timer, SOFT_STAGE_CLIP);
    const bool lit = layer->paint.lighting != 0;
    LitTriangle face = {0};
    Kept *kept = nullptr;
    bool stirred = false;
    if (lit && count > 0) {
        face = face_of(corner);
        mark_lights(view, layer, corner, &face);
        if (view->keeps)
            kept = keep_triangle(view, layer, corner, &face, &stirred);
    }
    const bool gray = is_gray(corner);
    for (size_t i = 2; i < count; i++) {
        Triangle *made = &view->triangles[view->triangle_count];
        const size_t before = view->triangle_count;
        add_screen(view, layer, (const Corner *[CORNERS]){&screen[0], &screen[i - 1u], &screen[i]},
                   gray, lit ? &face : nullptr);
        if (view->triangle_count == before)
            continue;
        made->kept = kept;
        made->stirred = stirred;
    }
    stage_end(&view->timer, SOFT_STAGE_SETUP);
}

/** Gives the list of the faces room for those of a batch. */
static bool fit_faces(SoftView *view, const R_Batch *batch) {
    const size_t most = view->face_count + batch->index_count / CORNERS * CUT_TRIANGLES;
    LitTriangle *faces = grown(view, view->faces, &view->face_room, most, sizeof *view->faces);
    if (faces == nullptr)
        return false;
    view->faces = faces;
    return true;
}

/** Gives the marks room for those of a lit batch, which then reads them while it is added. */
static bool fit_marks(SoftView *view, const Paint *paint, const R_Batch *batch) {
    Lighting *lighting = &view->lightings[paint->lighting - 1u];
    const size_t words = (size_t)lighting->mark_words * MARKS_A_TRIANGLE;
    const size_t most = view->mark_count + batch->index_count / CORNERS * words;
    uint32_t *marks = grown(view, view->marks, &view->mark_room, most, sizeof *view->marks);
    if (marks == nullptr)
        return false;
    view->marks = marks;
    lighting->marks = marks;
    return true;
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
    if (pass->lit && !fit_faces(view, batch))
        return false;
    Layer *layer = add_layer(view);
    if (layer == nullptr)
        return false;
    layer->paint = *paint;
    layer->top = view->onto->height;
    if (!read_state(view, &layer->paint, pass, batch))
        return false;
    if (pass->lit && !fit_marks(view, &layer->paint, batch))
        return false;
    if (pass->composite && layer->paint.plain && !layer->paint.smooth) {
        layer->lies = &view->below.level[0];
        layer->top = 0;
        layer->bottom = view->onto->height;
        return true;
    }
    layer->solid = layer->paint.state.blend_mode == R_BLEND_NONE && layer->paint.depth_write;
    layer->screen = !layer->paint.depth_test;
    keep_batch(view, layer);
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

/** True for a solid layer that no pixel drops out of. */
static bool keeps_all(const Layer *layer) {
    return layer->paint.state.alpha_compare == R_ALPHA_COMPARE_NONE;
}

/** Sorts a run of solid layers. When one of them is lit, the pixels that show are found before any
 * is colored, since light costs more than a second look at the depth. */
static void sort_run(SoftView *view, size_t start, size_t end) {
    bool lit = false;
    for (size_t i = start; i < end; i++)
        lit = lit || view->layers[i].paint.lighting != 0;
    if (!lit && end - start < 2u)
        return;
    for (size_t i = start; i < end; i++) {
        Layer *layer = &view->layers[i];
        layer->paint.sorted = layer->kept.sorted = true;
        layer->paint.found = layer->kept.found = lit && keeps_all(layer);
    }
    qsort(&view->layers[start], end - start, sizeof *view->layers, nearest_first);
    if (lit)
        view->layers[start].run_end = end;
}

/** Sorts every run of solid layers. Any other layer keeps its place. */
static void sort_layers(SoftView *view) {
    size_t start = 0;
    while (start < view->layer_count) {
        size_t end = start;
        while (end < view->layer_count && view->layers[end].solid)
            end++;
        sort_run(view, start, end);
        start = end > start ? end : start + 1u;
    }
}

/** True for a batch that reads or writes depth. */
static bool uses_depth(const Layer *layer) {
    const Paint *paint = &layer->paint;
    return paint->depth_test || paint->depth_write || paint->soft[0] > 0.0f;
}

/** Drops each clear that no later layer shows or asks for, as under the picture of the world, and
 * finds whether the bands have to begin with an empty depth. */
static void drop_clears(SoftView *view) {
    bool color = true; /* what was drawn so far may show */
    bool depth = false;
    view->opens_owner = false;
    for (size_t i = view->layer_count; i-- > 0;) {
        Layer *layer = &view->layers[i];
        if (layer->lies != nullptr) {
            color = false;
        } else if (layer->count > 0) {
            color = true;
            depth = depth || uses_depth(layer);
            view->opens_owner = view->opens_owner || layer->paint.sorted;
        }
        const bool clears_color = layer->clears_color;
        const bool clears_depth = layer->clears_depth;
        layer->clears_color = clears_color && color;
        layer->clears_depth = clears_depth && depth;
        color = color && !clears_color;
        depth = depth && !clears_depth;
    }
    view->opens_depth = depth;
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

/** Finds the pixels of a run that show in the rows from first to last. */
static void find_run(const SoftView *view, const Canvas *canvas, const Layer *start, uint32_t first,
                     uint32_t last) {
    const Layer *end = view->layers + start->run_end;
    for (const Layer *layer = start; layer < end; layer++) {
        const bool seen = layer->top < last && layer->bottom > first;
        const Triangle *triangles = view->triangles + layer->first;
        for (size_t t = 0; layer->paint.found && seen && t < layer->count; t++)
            if (triangles[t].top < last && triangles[t].bottom > first)
                Soft_FindTriangle(canvas, &layer->paint, &triangles[t], first, last);
    }
}

/** Tells every kept wall how it is lit when its tiles do not do. The layers stay where they are
 * now.
 */
static void join_paints(SoftView *view) {
    for (size_t i = 0; i < view->layer_count; i++) {
        const Layer *layer = &view->layers[i];
        for (size_t t = 0; layer->paint.lighting != 0 && t < layer->count; t++)
            view->triangles[layer->first + t].whole = &layer->paint;
    }
}

/** Draws every layer in the rows of one band. */
static void draw_band(void *context, uint32_t part) {
    SoftView *view = context;
    const Sheet *sheet = view->onto;
    const uint32_t first = (uint32_t)((uint64_t)sheet->height * part / sheet->bands);
    const uint32_t last = (uint32_t)((uint64_t)sheet->height * (part + 1u) / sheet->bands);
    const size_t count = (size_t)(last - first) * sheet->width;
    Scratch *scratch = take_scratch(view);
    const Canvas canvas = {.width = sheet->width,
                           .pixels = sheet->pixels,
                           .start = (size_t)first * sheet->width,
                           .depth = scratch->depth,
                           .owner = scratch->owner,
                           .lightings = view->lightings,
                           .faces = view->faces,
                           .keep = &view->keep};
    StageTimer timer = {.now_ns = view->timer.now_ns};
    stage_start(&timer, 1);
    if (view->opens_depth)
        fill_depth(&canvas, count, 1.0f);
    if (view->opens_owner)
        memset(canvas.owner, 0, count * sizeof *canvas.owner);
    stage_end(&timer, SOFT_STAGE_CLEAR);
    for (size_t i = 0; i < view->layer_count; i++) {
        const Layer *layer = &view->layers[i];
        if (layer->run_end != 0) {
            stage_start(&timer, 1);
            find_run(view, &canvas, layer, first, last);
            stage_end(&timer, SOFT_STAGE_DEPTH);
        }
        if (layer->top >= last || layer->bottom <= first)
            continue;
        timer.screen = layer->screen;
        if (layer->clears_color || layer->clears_depth) {
            stage_start(&timer, 1);
            clear_band(&canvas, count, layer);
            stage_end(&timer, SOFT_STAGE_CLEAR);
        }
        if (layer->lies != nullptr) {
            const SoftPicture onto = {sheet->pixels, sheet->width, sheet->height};
            stage_start(&timer, 1);
            Soft_ImageLay(layer->lies, &onto, first, last);
            stage_end(&timer, SOFT_STAGE_BLEND);
        }
        const Triangle *triangles = view->triangles + layer->first;
        for (size_t t = 0; t < layer->count; t++)
            if (triangles[t].top < last && triangles[t].bottom > first)
                Soft_RasterTriangle(&canvas,
                                    triangles[t].kept != nullptr ? &layer->kept : &layer->paint,
                                    &triangles[t], first, last, &timer);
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
    view->face_count = 0;
    view->lighting_count = 0;
    view->mark_count = 0;
    view->layer_count = 0;
    for (size_t i = from; i < end; i++)
        if (!add_pass(view, i))
            return false;
    for (size_t i = 0; i < view->lighting_count; i++)
        view->lightings[i].marks = view->marks; /* a later batch may have moved the list */
    sort_layers(view);
    drop_clears(view);
    join_paints(view);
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

/** Finds the light set of the frame and plans its batches, in the order that the sheets add them.
 */
static bool plan_frame(SoftView *view, const R_LightSet **set) {
    const R_CommandList *list = view->frame->list;
    view->next_plan = 0;
    if (!Sys_GpuFrameLights(list->passes, list->pass_count, set))
        return refuse(view, "two light sets");
    return Sys_GpuPlansMake(&view->plans, list->passes, list->pass_count, *set,
                            &view->frame->look) ||
           refuse(view, "no memory for the plans of a picture");
}

/** Draws the shadows of the frame, which every sheet reads. */
static bool draw_shadows(SoftView *view, const R_LightSet *set) {
    const R_CommandList *list = view->frame->list;
    stage_start(&view->timer, 1);
    if (set == nullptr || set->tile_count == 0) {
        stage_end(&view->timer, SOFT_STAGE_SHADOW);
        return true;
    }
    const SoftCasters casters = {.list = list,
                                 .set = set,
                                 .images = view->frame->images,
                                 .workers = view->workers,
                                 .alone = view->frame->alone};
    const bool drawn = Soft_ShadowsDraw(&view->shadows, &casters);
    stage_end(&view->timer, SOFT_STAGE_SHADOW);
    return drawn || refuse(view, "no memory for the shadows");
}

const char *Soft_ViewDraw(SoftView *view, const SoftFrame *frame) {
    size_t from = 0;
    view->frame = frame;
    view->refusal = nullptr;
    view->drawn = 0;
    view->stages = (SoftStages){0};
    view->timer.stages = (SoftStages){0};
    Soft_KeepFrame(&view->keep, (size_t)view->full.width * view->full.height);
    const R_LightSet *set = nullptr;
    if (!plan_frame(view, &set) || !draw_shadows(view, set))
        return view->refusal;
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
