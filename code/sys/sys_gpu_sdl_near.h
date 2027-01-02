/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The lights of one wall draw as one small uniform block, for the wall programs of the desktop device. A pixel reads the
 * rows of every light that reaches its draw. From a storage buffer each read goes through memory, and a uniform block lies beside
 * the shader. The block holds copies and no other number, so the picture is the same. It needs no GPU.
 *
 * Its rows, four floats each: the MoTechLightRow of each light in the order of the list, then a Sys_GpuNearLight for each, then
 * the ball of each tile that the lights name, one row a tile. The matrices of the tiles stay in the storage buffer, since only a
 * pixel in a ball reads one.
 */
#ifndef SYS_GPU_SDL_NEAR_H
#define SYS_GPU_SDL_NEAR_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "sys_gpu_plan.h"

/* The rows of the block: SDL_GPU binds 4096 bytes for a uniform buffer and no more. triangle.frag has the same count. */
enum { SYS_GPU_NEAR_ROWS = 256, SYS_GPU_NEAR_FLOATS = SYS_GPU_NEAR_ROWS * SYS_GPU_ROW_FLOATS };

/** A light of the block. */
typedef struct Sys_GpuNearLight {
    float light, first_tile, end_tile; /* as Sys_GpuListedLight has them */
    float place; /* eight times the row of the ball of first_tile, plus two times the visibility channel, plus one for a sun */
} Sys_GpuNearLight;
static_assert(sizeof(Sys_GpuNearLight) == SYS_GPU_ROW_FLOATS * sizeof(float), "a light of the block is one row");

/** The channels of the visibility image of a wall. */
enum { SYS_GPU_NEAR_CHANNELS = 4 };

/**
 * Reads a light of the list of a batch.
 * @param list The list (Sys_GpuPlansList).
 * @param count The lights in it.
 * @param at Which one.
 * @return The light.
 */
static inline Sys_GpuListedLight Sys_GpuListedOf(const float *list, size_t count, size_t at) {
    Sys_GpuListedLight listed;
    memcpy(&listed, list + Sys_GpuListedAt(count) + at * SYS_GPU_ROW_FLOATS, sizeof listed);
    return listed;
}

/**
 * Counts the rows that the block of a wall takes.
 * @param plans The plans of the picture.
 * @param set The light set that they were made with.
 * @param plan The plan of a batch.
 * @return The rows, 0 without a light. More than SYS_GPU_NEAR_ROWS do not fit, and such a wall draws with the whole lit body.
 */
static inline size_t Sys_GpuNearRows(const Sys_GpuPlans *plans, const R_LightSet *set, const Sys_GpuBatchPlan *plan) {
    const size_t count = plan->reaching_count;
    if (count == 0)
        return 0;
    const float *list = Sys_GpuPlansList(plans, set, plan->reaching_row);
    size_t rows = count * (MOTECH_LIGHT_ROW_ROWS + 1u);
    for (size_t i = 0; i < count && rows <= SYS_GPU_NEAR_ROWS; ++i) {
        const Sys_GpuListedLight listed = Sys_GpuListedOf(list, count, i);
        rows += (size_t)(listed.end_tile - listed.first_tile);
    }
    return rows;
}

/**
 * Fills the block of a wall.
 * @param out Receives the rows that Sys_GpuNearRows counted, at most SYS_GPU_NEAR_FLOATS floats.
 * @param plans The plans of the picture.
 * @param set The light set that they were made with.
 * @param plan The plan of a wall with a light.
 */
static inline void Sys_GpuNearFill(float *out, const Sys_GpuPlans *plans, const R_LightSet *set, const Sys_GpuBatchPlan *plan) {
    const size_t count = plan->reaching_count, level = set->rig_count + set->room_count;
    const float *list = Sys_GpuPlansList(plans, set, plan->reaching_row);
    const float *shares = Sys_GpuPlansList(plans, set, plan->shares_row);
    float *lights = out, *listings = out + count * MOTECH_LIGHT_ROW_ROWS * SYS_GPU_ROW_FLOATS;
    size_t ball = count * (MOTECH_LIGHT_ROW_ROWS + 1u);
    for (size_t i = 0; i < count; ++i) {
        const Sys_GpuListedLight listed = Sys_GpuListedOf(list, count, i);
        const size_t light = (size_t)listed.light, end = (size_t)listed.end_tile;
        memcpy(lights + i * MOTECH_LIGHT_ROW_ROWS * SYS_GPU_ROW_FLOATS, &set->lights[light], sizeof set->lights[light]);
        const size_t channel = light < level ? (size_t)(shares[light] + 0.5f) : 0u;
        const Sys_GpuNearLight made = {.light = listed.light,
                                       .first_tile = listed.first_tile,
                                       .end_tile = listed.end_tile,
                                       .place = (float)(ball * 8u + channel % SYS_GPU_NEAR_CHANNELS * 2u + (listed.sun > 0.5f ? 1u : 0u))};
        memcpy(listings + i * SYS_GPU_ROW_FLOATS, &made, sizeof made);
        for (size_t tile = (size_t)listed.first_tile; tile < end; ++tile, ++ball) {
            memcpy(out + ball * SYS_GPU_ROW_FLOATS, set->tiles[tile].ball, sizeof set->tiles[tile].ball);
            out[ball * SYS_GPU_ROW_FLOATS + 3u] = set->tiles[tile].ball_square;
        }
    }
}

#endif
