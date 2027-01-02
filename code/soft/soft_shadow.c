/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "soft/soft_shadow.h"

#include <math.h>
#include <stdlib.h>

#include "motech/shadow.h"
#include "renderer/r_draw.h"
#include "soft/soft_sample.h"
#include "soft/soft_setup.h"
#include "sys/sys_gpu_light.h"

/** One square of the atlas while it is drawn. */
typedef struct Square {
    float *depth;  /* of the whole atlas */
    uint32_t side; /* texels in a row of it */
    Paint paint;   /* where the square stands, and the image that leaves texels out */
    float cutoff;  /* the least alpha that casts, 0 when every texel does */
} Square;

/** What the threads share. */
typedef struct Job {
    const SoftShadows *shadows;
    const SoftCasters *casters;
} Job;

/** Draws up to 16 texels of a row. */
SOFT_INLINED void cast_chunk(const Square *square, const Triangle *t, uint32_t x, uint32_t y,
                             uint32_t count) {
    const Floats right = (float)x + 0.5f - t->from.x + lane_places;
    const float down = (float)y + 0.5f - t->from.y;
    Floats value[AT_V + 1];
    for (size_t i = 0; i <= AT_V; i++)
        value[i] = t->from.value[i] + t->down[i] * down + t->across[i] * right;
    float *at = square->depth + (size_t)y * square->side + x;
    Floats stored = all_of(0.0f);
    load_lanes(&stored, at, count);
    Words live = (Words)(value[AT_DEPTH] < stored);
    if (square->cutoff > 0.0f && any_of(live)) {
        const Paint *paint = &square->paint;
        const SoftLevel *level = &paint->image->level[0];
        const R_SamplerState *wraps = &paint->state.sampler;
        const Floats w = 1.0f / most(value[AT_INVERSE], all_of(LEAST_W));
        const Floats u = near_image(value[AT_U] * w * paint->shift[0], wraps->wrap_u);
        const Floats v = near_image(value[AT_V] * w * paint->shift[1], wraps->wrap_v);
        const Color texel = texel_at(level, wraps, whole(floor_of(u * (float)level->width)),
                                     whole(floor_of(v * (float)level->height)));
        live &= (Words)(texel.c[ALPHA] >= square->cutoff);
    }
    const Floats left = pick(live, value[AT_DEPTH], stored);
    store_lanes(at, &left, count);
}

/** Draws the depth of a triangle into its square. */
SOFT_VARIANTS
static void cast_triangle(const Square *square, const Triangle *triangle) {
    const Paint *paint = &square->paint;
    for (uint32_t y = triangle->top; y < triangle->bottom; y++) {
        float edges[2];
        Soft_RowEdges(triangle, y, edges);
        const uint32_t end = Soft_PixelAt(fmaxf(edges[0], edges[1]), paint->left, paint->right);
        for (uint32_t x = Soft_PixelAt(fminf(edges[0], edges[1]), paint->left, paint->right);
             x < end; x += CHUNK)
            cast_chunk(square, triangle, x, y, end - x < CHUNK ? end - x : CHUNK);
    }
}

/** Takes the image of a batch that leaves texels out. */
static void read_cut(Square *square, const Job *job, const R_Pass *body, const R_Batch *batch) {
    const R_DrawState state = Sys_GpuBatchState(body, batch);
    const SoftImages *images = job->casters->images;
    const uint32_t texture = R_MaterialCaster(&body->mesh.materials[batch->material_index],
                                              job->casters->list->clock_passed);
    square->cutoff = texture < images->count ? Sys_GpuCastCutoff(&state) : 0.0f;
    if (square->cutoff <= 0.0f)
        return;
    square->paint.image = &images->set[texture];
    square->paint.state.sampler = state.sampler;
    square->paint.shift[0] = Sys_GpuTileScale(state.tile_shift_s);
    square->paint.shift[1] = Sys_GpuTileScale(state.tile_shift_t);
}

/** Draws a triangle of moved corners. */
static void cast_corners(const Square *square, Point corner[CUT_CORNERS]) {
    Corner screen[CUT_CORNERS];
    const size_t count = Soft_CutTriangle(corner);
    for (size_t i = 0; i < count; i++)
        if (!Soft_ToScreen(&square->paint, &corner[i], &screen[i]))
            return;
    for (size_t i = 2; i < count; i++) {
        Triangle triangle;
        const Corner *const ends[CORNERS] = {&screen[0], &screen[i - 1u], &screen[i]};
        /* Both sides of a face cast, so a thin or open part leaves no hole. */
        if (Soft_SetTriangle(&square->paint, ends, &triangle, nullptr))
            cast_triangle(square, &triangle);
    }
}

/** Draws a pass of a body as the light of a square sees it. */
static void cast_pass(Square *square, const Job *job, const MoTechShadowTile *tile,
                      const R_Pass *body) {
    float to_clip[16];
    R_MatrixMultiply(to_clip, tile->world_to_clip, body->model);
    for (size_t b = 0; b < body->mesh.batch_count; b++) {
        const R_Batch *batch = &body->mesh.batches[b];
        const uint32_t *index = body->mesh.indices + batch->first_index;
        read_cut(square, job, body, batch);
        for (uint32_t i = 0; i + CORNERS <= batch->index_count; i += CORNERS) {
            Point corner[CUT_CORNERS] = {0};
            for (size_t c = 0; c < CORNERS; c++) {
                const R_Vertex *from = &body->mesh.vertices[index[i + c]];
                Soft_ToClip(to_clip, from->position, corner[c].clip);
                memcpy(corner[c].uv, from->uv, sizeof from->uv);
            }
            cast_corners(square, corner);
        }
    }
}

/** The nearest of a block of depths with this many texels on a side. */
SOFT_INLINED float nearest_of(const float *depth, uint32_t stride, uint32_t texels) {
    Floats nearest = all_of(1.0f);
    for (uint32_t y = 0; y < texels; y++)
        for (uint32_t x = 0; x < texels; x += CHUNK) {
            Floats there = all_of(1.0f);
            load_lanes(&there, depth + (size_t)y * stride + x,
                       texels - x < CHUNK ? texels - x : CHUNK);
            nearest = least(nearest, there);
        }
    return __builtin_reduce_min(nearest);
}

/** Fills the coarse map of a square with the nearest depth under each cell. */
SOFT_VARIANTS
static void fill_cells(const Square *square, float cells[SQUARE_CELLS]) {
    const Paint *paint = &square->paint;
    const uint32_t step = (paint->right - paint->left) / SHADOW_CELLS;
    for (uint32_t cell = 0; cell < SQUARE_CELLS; cell++) {
        const uint32_t left = paint->left + cell % SHADOW_CELLS * step;
        const uint32_t top = paint->top + cell / SHADOW_CELLS * step;
        cells[cell] =
            nearest_of(square->depth + (size_t)top * square->side + left, square->side, step);
    }
}

/** Clears a square and draws its body. */
static void draw_square(void *context, uint32_t part) {
    const Job *job = context;
    const MoTechShadowTile *tile = &job->casters->set->tiles[part];
    const R_CommandList *list = job->casters->list;
    const float side = (float)job->shadows->side;
    Square square = {.depth = job->shadows->depth, .side = job->shadows->side};
    Paint *paint = &square.paint;
    paint->left = (uint32_t)(tile->offset[0] * side);
    paint->top = (uint32_t)(tile->offset[1] * side);
    paint->right = paint->left + (uint32_t)(tile->scale * side);
    paint->bottom = paint->top + (uint32_t)(tile->scale * side);
    paint->half_width = paint->half_height = tile->scale * side * 0.5f;
    paint->view_x = (float)paint->left + paint->half_width;
    paint->view_y = (float)paint->top + paint->half_height;
    paint->depth_range = 1.0f;
    paint->state.cull_mode = R_CULL_NONE;
    for (uint32_t y = paint->top; y < paint->bottom; y++)
        for (uint32_t x = paint->left; x < paint->right; x++)
            square.depth[(size_t)y * square.side + x] = 1.0f;
    for (size_t p = 0; p < list->pass_count; p++) {
        const R_Pass *body = &list->passes[p];
        if (body->has_mesh && body->shadow_caster != 0 &&
            body->shadow_caster == (uint32_t)tile->caster)
            cast_pass(&square, job, tile, body);
    }
    fill_cells(&square, job->shadows->cells + (size_t)part * SQUARE_CELLS);
}

/** What a stretch spans along one axis of a square, from -1 to 1. */
typedef struct Reached {
    float low, high;
} Reached;

/** Finds that for an axis of clip space. A receiver is moved along its normal by an offset times w,
 * so after the divide no point moves farther than the rows of the matrix let it. */
static Reached reach_axis(const MoTechShadowTile *tile, size_t axis, const float a[4],
                          const float b[4]) {
    const float *m = tile->world_to_clip;
    const float along =
        sqrtf(m[axis] * m[axis] + m[4u + axis] * m[4u + axis] + m[8u + axis] * m[8u + axis]);
    const float away = sqrtf(m[3] * m[3] + m[7] * m[7] + m[11] * m[11]);
    const float from = a[axis] / a[3];
    const float to = b[axis] / b[3];
    const float most = fmaxf(fabsf(from), fabsf(to));
    const float slack = 2.0f * tile->normal_offset * (along + away * most);
    return (Reached){fminf(from, to) - slack, fmaxf(from, to) + slack};
}

/** The cells under what a stretch spans, with the texels that a soft edge reads around it. */
static void cells_under(const SoftShadows *shadows, const MoTechShadowTile *tile, Reached at,
                        uint32_t out[2]) {
    const float texels = tile->scale * (float)shadows->side;
    const float spare = (tile->softness + 1.5f) / texels;
    const float low = (at.low * 0.5f + 0.5f - spare) * (float)SHADOW_CELLS;
    const float high = (at.high * 0.5f + 0.5f + spare) * (float)SHADOW_CELLS;
    const float last = (float)(SHADOW_CELLS - 1);
    const float first_held = fminf(fmaxf(low, 0.0f), last);
    const float last_held = fminf(fmaxf(high, 0.0f), last);
    out[0] = (uint32_t)first_held;
    out[1] = (uint32_t)last_held;
}

bool Soft_ShadowFalls(const SoftShadows *shadows, const MoTechShadowTile *tile, size_t number,
                      const float a[3], const float b[3]) {
    float from[4];
    float to[4];
    Soft_ToClip(tile->world_to_clip, a, from);
    Soft_ToClip(tile->world_to_clip, b, to);
    if (from[3] < -LEAST_W && to[3] < -LEAST_W) /* all of it lies behind the lamp */
        return false;
    /* A stretch that reaches behind the lamp is no straight line in its picture. */
    if (from[3] < LEAST_W || to[3] < LEAST_W)
        return true;
    const Reached x = reach_axis(tile, 0, from, to);
    const Reached down = reach_axis(tile, 1, from, to);
    const Reached z = reach_axis(tile, 2, from, to);
    const bool beside = x.low >= 1.0f || x.high <= -1.0f;
    const bool past = down.low >= 1.0f || down.high <= -1.0f;
    if (beside || past || z.low >= 1.0f)
        return false;
    uint32_t columns[2];
    uint32_t rows[2];
    cells_under(shadows, tile, x, columns);
    cells_under(shadows, tile, (Reached){-down.high, -down.low}, rows); /* row 0 is on top */
    const float *cells = shadows->cells + number * SQUARE_CELLS;
    const float farthest = z.high - tile->depth_bias;
    for (uint32_t row = rows[0]; row <= rows[1]; row++)
        for (uint32_t column = columns[0]; column <= columns[1]; column++)
            if (cells[row * SHADOW_CELLS + column] < farthest)
                return true;
    return false;
}

/** Gives the coarse maps room for so many squares. */
static bool fit_cells(SoftShadows *shadows, size_t squares) {
    if (squares <= shadows->squares)
        return true;
    free(shadows->cells);
    shadows->cells = calloc(squares * SQUARE_CELLS, sizeof *shadows->cells);
    shadows->squares = shadows->cells != nullptr ? squares : 0;
    return shadows->cells != nullptr;
}

bool Soft_ShadowsDraw(SoftShadows *shadows, const SoftCasters *casters) {
    const R_LightSet *set = casters->set;
    const uint32_t tiles = (uint32_t)set->tile_count;
    const size_t count =
        (size_t)motech_shadow_atlas_rows(set->tiles, tiles, set->atlas_side) * set->atlas_side;
    if (count > shadows->room) {
        free(shadows->depth);
        shadows->depth = malloc(count * sizeof *shadows->depth);
        shadows->room = shadows->depth != nullptr ? count : 0;
        if (shadows->depth == nullptr)
            return false;
    }
    if (!fit_cells(shadows, tiles))
        return false;
    shadows->side = set->atlas_side;
    Job job = {.shadows = shadows, .casters = casters};
    if (casters->alone)
        for (uint32_t tile = 0; tile < tiles; tile++)
            draw_square(&job, tile);
    else
        casters->workers.run(casters->workers.self, draw_square, &job, tiles);
    return true;
}

void Soft_ShadowsFree(SoftShadows *shadows) {
    free(shadows->depth);
    free(shadows->cells);
    *shadows = (SoftShadows){0};
}
