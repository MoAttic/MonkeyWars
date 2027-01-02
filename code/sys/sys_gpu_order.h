/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The order in which the solid walls of a view draw: from near to far, so the depth test drops a pixel of a far wall before
 * its light is worked out. The world hands its walls over by material. Where two walls have the same depth in a pixel, the one
 * drawn first shows. So a wall passes only walls whose boxes lie apart from its own, which share no pixel of one depth, and the
 * picture is the same. It names no device.
 */
#ifndef SYS_GPU_ORDER_H
#define SYS_GPU_ORDER_H

#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "sys_gpu_depth.h"
#include "sys_gpu_light.h"

/** The least gap between two boxes that lie apart, in world units, 50 a metre. It is far wider than a step of the depth buffer. */
static constexpr float SYS_GPU_WALL_GAP = 1.0f;

/**
 * Tells whether a pass draws one solid wall of the kept level, whose box stands still. Blended surfaces keep their place, since
 * they show what was drawn before them.
 * @param pass The pass.
 * @return True when its place among other such walls may change.
 */
static inline bool Sys_GpuWallMoves(const R_Pass *pass) {
    const bool kept = pass->has_mesh && pass->mesh.world_mesh != 0 && pass->mesh.batch_count == 1;
    if (!kept || ((uint32_t)pass->clear_flags & (uint32_t)R_CLEAR_ALL) != 0)
        return false;
    const R_DrawState state = Sys_GpuBatchState(pass, &pass->mesh.batches[0]);
    return Sys_GpuBatchSolid(&state) && state.blend_mode == R_BLEND_NONE && !(state.soft > 0.0f);
}

/**
 * Tells whether two walls are of one view, so their depths compare.
 * @param a A wall.
 * @param b Another one.
 * @return True when the same matrix, viewport and scissor draw both.
 */
static inline bool Sys_GpuSameView(const R_Pass *a, const R_Pass *b) {
    const R_Viewport *v = &a->viewport, *w = &b->viewport;
    const R_Scissor *s = &a->scissor, *t = &b->scissor;
    const bool placed = v->enabled == w->enabled && v->x == w->x && v->y == w->y;
    const bool sized = v->width == w->width && v->height == w->height;
    const bool deep = v->min_depth == w->min_depth && v->max_depth == w->max_depth;
    const bool cut_placed = s->enabled == t->enabled && s->x == t->x && s->y == t->y;
    const bool cut_sized = s->width == t->width && s->height == t->height;
    const bool shown = placed && sized && deep;
    const void *const one = a->projection.matrix, *const other = b->projection.matrix;
    const bool seen = memcmp(one, other, sizeof a->projection.matrix) == 0;
    const bool cut = cut_placed && cut_sized;
    return shown && seen && cut;
}

/**
 * Tells how far from the eye a wall begins.
 * @param pass A wall.
 * @return The view distance of the nearest corner of its box, 0 when the eye stands beside it.
 */
static inline float Sys_GpuWallAway(const R_Pass *pass) {
    const MoTechLightBox *box = &pass->mesh.box;
    const float *m = pass->projection.matrix;
    /* Each axis gives its lesser end, so the sum is that of the nearest corner. */
    const float x = fminf(m[3] * box->low.x, m[3] * box->high.x);
    const float y = fminf(m[7] * box->low.y, m[7] * box->high.y);
    const float z = fminf(m[11] * box->low.z, m[11] * box->high.z);
    return fmaxf(x + y + z + m[15], 0.0f);
}

/**
 * Tells whether two walls lie apart.
 * @param a The box of one.
 * @param b The box of the other.
 * @return True when a gap lies between them along an axis.
 */
static inline bool Sys_GpuWallsApart(const MoTechLightBox *a, const MoTechLightBox *b) {
    const float x = fmaxf(a->low.x - b->high.x, b->low.x - a->high.x);
    const float y = fmaxf(a->low.y - b->high.y, b->low.y - a->high.y);
    const float z = fmaxf(a->low.z - b->high.z, b->low.z - a->high.z);
    return fmaxf(x, fmaxf(y, z)) > SYS_GPU_WALL_GAP;
}

/** What the order reads of a wall, side by side, since it compares each one with all others of its run. */
typedef struct Sys_GpuWall {
    MoTechLightBox box;
    float away;     /* how far from the eye it begins */
    uint32_t waits; /* how many walls it has to let draw first, or SYS_GPU_DRAWN */
} Sys_GpuWall;

static constexpr uint32_t SYS_GPU_DRAWN = UINT32_MAX;

/** The order of the passes of a picture. Zero is empty. The memory grows to the largest picture and stays. */
typedef struct Sys_GpuOrder {
    uint32_t *at;            /* the number of the pass to draw at each place */
    uint32_t *first_batches; /* the number of the first batch of each pass among all batches of the picture */
    Sys_GpuWall *walls;      /* room for a run of walls */
    size_t capacity;
} Sys_GpuOrder;

/**
 * Orders a run of walls of one view: each time the nearest one that touches no wall before it that is still to draw.
 * @param at Receives the numbers of the passes of the run.
 * @param walls Room for the run.
 * @param passes The passes.
 * @param first The first wall of the run.
 * @param count The walls in it.
 */
static inline void Sys_GpuOrderWalls(uint32_t *at, Sys_GpuWall *walls, const R_Pass *passes, size_t first, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        const R_Pass *pass = &passes[first + i];
        walls[i] = (Sys_GpuWall){.box = pass->mesh.box, .away = Sys_GpuWallAway(pass)};
        for (size_t before = 0; before < i; ++before)
            walls[i].waits += Sys_GpuWallsApart(&walls[before].box, &walls[i].box) ? 0u : 1u;
    }
    for (size_t place = 0; place < count; ++place) {
        /* The first wall that is left waits for none, so there is always one to take. */
        size_t next = count;
        for (size_t i = 0; i < count; ++i) {
            const bool nearer = next == count || walls[i].away < walls[next].away;
            if (nearer && walls[i].waits == 0)
                next = i;
        }
        at[place] = (uint32_t)(first + next);
        walls[next].waits = SYS_GPU_DRAWN;
        for (size_t later = next + 1; later < count; ++later)
            if (walls[later].waits != SYS_GPU_DRAWN && !Sys_GpuWallsApart(&walls[next].box, &walls[later].box))
                --walls[later].waits;
    }
}

/**
 * Releases the memory and empties the order.
 * @param order The order.
 */
static inline void Sys_GpuOrderFree(Sys_GpuOrder *order) {
    free(order->at);
    free(order->first_batches);
    free(order->walls);
    *order = (Sys_GpuOrder){0};
}

/**
 * Makes room for the order of a picture.
 * @param order The order.
 * @param count The passes of the picture.
 * @return False without memory, with the order empty.
 */
static inline bool Sys_GpuOrderReserve(Sys_GpuOrder *order, size_t count) {
    if (count <= order->capacity)
        return true;
    Sys_GpuOrderFree(order);
    const size_t wanted = count + count / 2u;
    order->at = (uint32_t *)calloc(wanted, sizeof *order->at);
    order->first_batches = (uint32_t *)calloc(wanted, sizeof *order->first_batches);
    order->walls = (Sys_GpuWall *)calloc(wanted, sizeof *order->walls);
    if (!order->at || !order->first_batches || !order->walls) {
        Sys_GpuOrderFree(order);
        return false;
    }
    order->capacity = wanted;
    return true;
}

/**
 * Orders the passes of a picture. Only walls that follow each other in one view change places. A pass that clears or that draws
 * the composite keeps its place, so a device begins its targets where it did.
 * @param order Receives the order, in place of that of the picture before.
 * @param passes The passes.
 * @param count Their count.
 * @return False without memory.
 */
[[nodiscard]] static inline bool Sys_GpuOrderMake(Sys_GpuOrder *order, const R_Pass *passes, size_t count) {
    if (!Sys_GpuOrderReserve(order, count))
        return false;
    uint32_t batches = 0;
    for (size_t p = 0; p < count; ++p) {
        order->first_batches[p] = batches;
        batches += passes[p].has_mesh ? (uint32_t)passes[p].mesh.batch_count : 0u;
    }
    size_t p = 0;
    while (p < count) {
        /* The first pass opens the targets, so it stays the first. */
        size_t end = p + 1;
        if (p == 0 || !Sys_GpuWallMoves(&passes[p])) {
            order->at[p] = (uint32_t)p;
        } else {
            while (end < count && Sys_GpuWallMoves(&passes[end]) && Sys_GpuSameView(&passes[end], &passes[p]))
                ++end;
            Sys_GpuOrderWalls(order->at + p, order->walls, passes, p, end - p);
        }
        p = end;
    }
    return true;
}

#endif
