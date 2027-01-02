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

/** The room that an order needs, each with as many places as the picture has passes. */
typedef struct Sys_GpuOrderRoom {
    float *away;     /* how far from the eye a wall begins */
    uint32_t *waits; /* how many walls it has to let draw first, or SYS_GPU_DRAWN */
} Sys_GpuOrderRoom;

static constexpr uint32_t SYS_GPU_DRAWN = UINT32_MAX;

/**
 * Orders a run of walls of one view: each time the nearest one that touches no wall before it that is still to draw.
 * @param order Receives the numbers of the passes, from place first on.
 * @param room The room.
 * @param passes The passes.
 * @param first The first wall of the run.
 * @param end The pass behind its last wall.
 */
static inline void Sys_GpuOrderWalls(uint32_t *order, const Sys_GpuOrderRoom *room, const R_Pass *passes, size_t first, size_t end) {
    for (size_t i = first; i < end; ++i) {
        room->away[i] = Sys_GpuWallAway(&passes[i]);
        room->waits[i] = 0;
        for (size_t before = first; before < i; ++before)
            room->waits[i] += Sys_GpuWallsApart(&passes[before].mesh.box, &passes[i].mesh.box) ? 0u : 1u;
    }
    for (size_t place = first; place < end; ++place) {
        /* The first wall that is left waits for none, so there is always one to take. */
        size_t next = end;
        for (size_t i = first; i < end; ++i) {
            const bool nearer = next == end || room->away[i] < room->away[next];
            if (nearer && room->waits[i] == 0)
                next = i;
        }
        order[place] = (uint32_t)next;
        room->waits[next] = SYS_GPU_DRAWN;
        for (size_t later = next + 1; later < end; ++later)
            if (room->waits[later] != SYS_GPU_DRAWN && !Sys_GpuWallsApart(&passes[next].mesh.box, &passes[later].mesh.box))
                --room->waits[later];
    }
}

/**
 * Orders the passes of a picture. Only walls that follow each other in one view change places.
 * @param order Receives the number of the pass to draw at each place, with room for count.
 * @param room The room.
 * @param passes The passes.
 * @param count Their count.
 */
static inline void Sys_GpuOrder(uint32_t *order, const Sys_GpuOrderRoom *room, const R_Pass *passes, size_t count) {
    size_t p = 0;
    while (p < count) {
        /* The first pass opens the targets, so it stays the first. */
        size_t end = p + 1;
        if (p == 0 || !Sys_GpuWallMoves(&passes[p])) {
            order[p] = (uint32_t)p;
        } else {
            while (end < count && Sys_GpuWallMoves(&passes[end]) && Sys_GpuSameView(&passes[end], &passes[p]))
                ++end;
            Sys_GpuOrderWalls(order, room, passes, p, end);
        }
        p = end;
    }
}

#endif
