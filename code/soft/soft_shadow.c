/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "soft/soft_shadow.h"

#include <math.h>
#include <stdlib.h>

#include "renderer/r_draw.h"
#include "soft/soft_sample.h"
#include "soft/soft_setup.h"
#include "sys/sys_gpu_light.h"

/** One square of the atlas while it is drawn. */
typedef struct Square {
    float *depth;    /* of the whole atlas */
    uint8_t *marked; /* its blocks */
    uint32_t side;   /* texels in a row of it */
    Paint paint;     /* where the square stands, and the image that leaves texels out */
    float cutoff;    /* the least alpha that casts, 0 when every texel does */
} Square;

/** What the threads share. */
typedef struct Job {
    const SoftShadows *shadows;
    const SoftCasters *casters;
} Job;

/** A value of a triangle over a chunk. */
SOFT_INLINED Floats value_over(const Triangle *t, size_t value, Floats right, float down) {
    return t->from.value[value] + t->down[value] * down + t->across[value] * right;
}

/** Draws up to 16 texels of a row. */
SOFT_INLINED void cast_chunk(const Square *square, const Triangle *t, uint32_t x, uint32_t y,
                             uint32_t count) {
    const Floats right = (float)x + 0.5f - t->from.x + lane_places;
    const float down = (float)y + 0.5f - t->from.y;
    const Floats depth = value_over(t, AT_DEPTH, right, down);
    float *at = square->depth + (size_t)y * square->side + x;
    Floats stored = all_of(0.0f);
    load_lanes(&stored, at, count);
    Words live = (Words)(depth < stored);
    if (square->cutoff > 0.0f && any_of(live)) {
        const Paint *paint = &square->paint;
        const SoftLevel *level = &paint->image->level[0];
        const R_SamplerState *wraps = &paint->state.sampler;
        const Floats w = 1.0f / most(value_over(t, AT_INVERSE, right, down), all_of(LEAST_W));
        const Floats u =
            near_image(value_over(t, AT_U, right, down) * w * paint->shift[0], wraps->wrap_u);
        const Floats v =
            near_image(value_over(t, AT_V, right, down) * w * paint->shift[1], wraps->wrap_v);
        const Color texel = texel_at(level, wraps, whole(floor_of(u * (float)level->width)),
                                     whole(floor_of(v * (float)level->height)));
        live &= (Words)(texel.c[ALPHA] >= square->cutoff);
    }
    const Floats left = pick(live, depth, stored);
    store_lanes(at, &left, count);
}

/** Marks the blocks that a triangle can draw into. An edge is worked out again for each row and may
 * round past its corners, so the blocks have a texel to spare. */
static void mark_blocks(const Square *square, const Triangle *triangle) {
    const Paint *paint = &square->paint;
    if (triangle->top >= triangle->bottom)
        return;
    const float a = triangle->order[0][0];
    const float b = triangle->order[1][0];
    const float c = triangle->order[2][0];
    const uint32_t left =
        Soft_PixelAt(fminf(a, fminf(b, c)) - 1.0f, paint->left, paint->right) / SHADOW_BLOCK;
    const uint32_t end = Soft_PixelAt(fmaxf(a, fmaxf(b, c)) + 1.0f, paint->left, paint->right);
    const uint32_t right = (end + SHADOW_BLOCK - 1u) / SHADOW_BLOCK;
    const uint32_t last = (triangle->bottom - 1u) / SHADOW_BLOCK;
    for (uint32_t row = triangle->top / SHADOW_BLOCK; row <= last && left < right; row++)
        memset(square->marked + (size_t)row * (square->side / SHADOW_BLOCK) + left, 1,
               right - left);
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
        if (!Soft_SetTriangle(&square->paint, ends, &triangle, nullptr))
            continue;
        mark_blocks(square, &triangle);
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

/** Adds a block, which begins at this texel of its square, to the coarse map. */
SOFT_VARIANTS
static void add_block(const Square *square, uint32_t x, uint32_t y, float cells[SQUARE_CELLS]) {
    const Paint *paint = &square->paint;
    const uint32_t step = (paint->right - paint->left) / SHADOW_CELLS;
    const uint32_t piece = step < SHADOW_BLOCK ? step : SHADOW_BLOCK;
    const float *block = square->depth + (size_t)(paint->top + y) * square->side + paint->left + x;
    for (uint32_t down = 0; down < SHADOW_BLOCK; down += piece)
        for (uint32_t right = 0; right < SHADOW_BLOCK; right += piece) {
            float *cell = &cells[(y + down) / step * SHADOW_CELLS + (x + right) / step];
            *cell = fminf(*cell, nearest_of(block + (size_t)down * square->side + right,
                                            square->side, piece));
        }
}

/** Fills the coarse map of a square with the nearest depth under each cell. A block without a mark
 * holds ones alone. */
static void fill_cells(const Square *square, float cells[SQUARE_CELLS]) {
    const Paint *paint = &square->paint;
    for (size_t cell = 0; cell < SQUARE_CELLS; cell++)
        cells[cell] = 1.0f;
    for (uint32_t y = paint->top; y < paint->bottom; y += SHADOW_BLOCK) {
        const uint8_t *marked =
            square->marked + (size_t)(y / SHADOW_BLOCK) * (square->side / SHADOW_BLOCK);
        for (uint32_t x = paint->left; x < paint->right; x += SHADOW_BLOCK)
            if (marked[x / SHADOW_BLOCK] != 0)
                add_block(square, x - paint->left, y - paint->top, cells);
    }
}

/** Sets a run of texels to 1, as far away as any. */
static void clear_texels(float *depth, size_t count) {
    for (size_t i = 0; i < count; i++)
        depth[i] = 1.0f;
}

/** Clears the blocks of a square that an earlier frame drew into, whatever square lay there. */
static void clear_square(const Square *square) {
    const Paint *paint = &square->paint;
    for (uint32_t y = paint->top; y < paint->bottom; y += SHADOW_BLOCK) {
        uint8_t *marked =
            square->marked + (size_t)(y / SHADOW_BLOCK) * (square->side / SHADOW_BLOCK);
        for (uint32_t x = paint->left; x < paint->right; x += SHADOW_BLOCK) {
            if (marked[x / SHADOW_BLOCK] == 0)
                continue;
            marked[x / SHADOW_BLOCK] = 0;
            for (uint32_t row = y; row < y + SHADOW_BLOCK; row++)
                clear_texels(square->depth + (size_t)row * square->side + x, SHADOW_BLOCK);
        }
    }
}

/** Finds what the questions about a square need, from its filled coarse map. */
static SquareReach reach_of(const MoTechShadowTile *tile, const float cells[SQUARE_CELLS]) {
    const float *m = tile->world_to_clip;
    float moved[4];
    for (size_t axis = 0; axis < 4u; axis++)
        moved[axis] =
            sqrtf(m[axis] * m[axis] + m[4u + axis] * m[4u + axis] + m[8u + axis] * m[8u + axis]);
    SquareReach out = {.along = {moved[0], moved[1], moved[2]},
                       .away = moved[3],
                       .columns = {SHADOW_CELLS - 1u, 0},
                       .rows = {SHADOW_CELLS - 1u, 0},
                       .nearest = 1.0f};
    for (uint32_t cell = 0; cell < SQUARE_CELLS; cell++) {
        if (!(cells[cell] < 1.0f))
            continue;
        const uint32_t column = cell % SHADOW_CELLS;
        const uint32_t row = cell / SHADOW_CELLS;
        out.columns[0] = column < out.columns[0] ? column : out.columns[0];
        out.columns[1] = column > out.columns[1] ? column : out.columns[1];
        out.rows[0] = row < out.rows[0] ? row : out.rows[0];
        out.rows[1] = row; /* the cells come row by row */
        out.nearest = fminf(out.nearest, cells[cell]);
    }
    return out;
}

/** Clears a square and draws its body. */
static void draw_square(void *context, uint32_t part) {
    const Job *job = context;
    const MoTechShadowTile *tile = &job->casters->set->tiles[part];
    const R_CommandList *list = job->casters->list;
    const float side = (float)job->shadows->side;
    Square square = {
        .depth = job->shadows->depth, .marked = job->shadows->marked, .side = job->shadows->side};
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
    clear_square(&square);
    for (size_t p = 0; p < list->pass_count; p++) {
        const R_Pass *body = &list->passes[p];
        if (body->has_mesh && body->shadow_caster != 0 &&
            body->shadow_caster == (uint32_t)tile->caster)
            cast_pass(&square, job, tile, body);
    }
    float *cells = job->shadows->cells + (size_t)part * SQUARE_CELLS;
    fill_cells(&square, cells);
    job->shadows->reach[part] = reach_of(tile, cells);
}

/** What a stretch spans along one axis of a square, from -1 to 1. */
typedef struct Reached {
    float low, high;
} Reached;

/** Finds that for an axis of clip space. A receiver is moved along its normal by an offset times w,
 * so after the divide no point moves farther than the rows of the matrix let it. */
static Reached reach_axis(const SquareReach *reach, float normal_offset, size_t axis,
                          const float a[4], const float b[4]) {
    const float from = a[axis] / a[3];
    const float to = b[axis] / b[3];
    const float most = fmaxf(fabsf(from), fabsf(to));
    const float slack = 2.0f * normal_offset * (reach->along[axis] + reach->away * most);
    return (Reached){fminf(from, to) - slack, fmaxf(from, to) + slack};
}

/** Finds the cells of a body under what a stretch spans along an axis, with the texels that a soft
 * edge reads around it. False when it lies beside the body. */
static bool cells_under(float texels, float softness, Reached at, const uint32_t body[2],
                        uint32_t out[2]) {
    if (at.low >= 1.0f || at.high <= -1.0f)
        return false;
    const float spare = (softness + 1.5f) / texels;
    const float low = (at.low * 0.5f + 0.5f - spare) * (float)SHADOW_CELLS;
    const float high = (at.high * 0.5f + 0.5f + spare) * (float)SHADOW_CELLS;
    if (low >= (float)(body[1] + 1u) || high < (float)body[0])
        return false;
    const float first = fmaxf(low, (float)body[0]);
    const float last = fminf(high, (float)body[1]);
    out[0] = (uint32_t)first;
    out[1] = (uint32_t)last;
    return true;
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
    const SquareReach *reach = &shadows->reach[number];
    const Reached z = reach_axis(reach, tile->normal_offset, 2, from, to);
    /* A square shades nothing at a depth of 1 or past it. */
    const float farthest = fminf(z.high - tile->depth_bias, 1.0f);
    if (z.low >= 1.0f || farthest <= reach->nearest)
        return false;
    const float texels = tile->scale * (float)shadows->side;
    uint32_t columns[2];
    uint32_t rows[2];
    const Reached x = reach_axis(reach, tile->normal_offset, 0, from, to);
    if (!cells_under(texels, tile->softness, x, reach->columns, columns))
        return false;
    const Reached up = reach_axis(reach, tile->normal_offset, 1, from, to);
    const Reached down = {-up.high, -up.low}; /* row 0 is on top */
    if (!cells_under(texels, tile->softness, down, reach->rows, rows))
        return false;
    const float *cells = shadows->cells + number * SQUARE_CELLS;
    for (uint32_t row = rows[0]; row <= rows[1]; row++)
        for (uint32_t column = columns[0]; column <= columns[1]; column++)
            if (cells[row * SHADOW_CELLS + column] < farthest)
                return true;
    return false;
}

/** Gives the atlas room for so many texels in rows of this length. An atlas that was made anew or
 * has rows of another length holds ones alone. */
static bool fit_atlas(SoftShadows *shadows, size_t count, uint32_t side) {
    if (count <= shadows->room && side == shadows->side)
        return true;
    if (count > shadows->room) {
        free(shadows->depth);
        free(shadows->marked);
        shadows->depth = malloc(count * sizeof *shadows->depth);
        shadows->marked = malloc(count / (SHADOW_BLOCK * SHADOW_BLOCK));
        shadows->room = count;
    }
    if (shadows->depth == nullptr || shadows->marked == nullptr) {
        shadows->room = 0;
        return false;
    }
    clear_texels(shadows->depth, shadows->room);
    memset(shadows->marked, 0, shadows->room / (SHADOW_BLOCK * SHADOW_BLOCK));
    shadows->side = side;
    return true;
}

/** Gives the coarse maps room for so many squares. */
static bool fit_cells(SoftShadows *shadows, size_t squares) {
    if (squares <= shadows->squares)
        return true;
    free(shadows->cells);
    free(shadows->reach);
    shadows->cells = calloc(squares * SQUARE_CELLS, sizeof *shadows->cells);
    shadows->reach = calloc(squares, sizeof *shadows->reach);
    const bool made = shadows->cells != nullptr && shadows->reach != nullptr;
    shadows->squares = made ? squares : 0;
    return made;
}

bool Soft_ShadowsDraw(SoftShadows *shadows, const SoftCasters *casters) {
    const R_LightSet *set = casters->set;
    const uint32_t tiles = (uint32_t)set->tile_count;
    const size_t count =
        (size_t)motech_shadow_atlas_rows(set->tiles, tiles, set->atlas_side) * set->atlas_side;
    if (!fit_atlas(shadows, count, set->atlas_side) || !fit_cells(shadows, tiles))
        return false;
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
    free(shadows->marked);
    free(shadows->cells);
    free(shadows->reach);
    *shadows = (SoftShadows){0};
}
