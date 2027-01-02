/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The plans of all batches of a picture, made once before its lights go to the GPU. Each plan names the rows that list
 * the lights that reach its batch, and what of each light of the level reaches it. The rows follow the light rows in the same
 * stream (motech/light_lists.h), so no count of lights has a most and the material block holds no list. It names no device.
 */
#ifndef SYS_GPU_PLAN_H
#define SYS_GPU_PLAN_H

#include <stdbool.h>
#include <stddef.h>

#include "motech/light_lists.h"
#include "sys_gpu_material.h"

/** The plans of a picture. Zero is empty. The memory grows to the largest picture and stays. */
typedef struct Sys_GpuPlans {
    Sys_GpuBatchPlan *plans; /* of every batch of the passes that have a mesh, in their order */
    size_t count, capacity;
    MoTechLightLists *lists;
    float *found; /* room for the list of every light of the set (Sys_GpuReachingLights) */
    size_t found_capacity;
    const float *shares; /* the last shares that were listed, and their row */
    uint32_t shares_row;
} Sys_GpuPlans;

/**
 * Plans every batch of a picture.
 * @param plans Receives the plans, in place of those of the picture before.
 * @param passes The passes, with their kept meshes resolved.
 * @param pass_count Their count.
 * @param set The light set that the lit passes share (Sys_GpuFrameLights), or NULL.
 * @param picture The picture.
 * @return False without memory, or with more rows than the shader can count.
 */
[[nodiscard]] bool Sys_GpuPlansMake(Sys_GpuPlans *plans, const R_Pass *passes, size_t pass_count, const R_LightSet *set,
                                    const Sys_GpuPicture *picture);

/**
 * Gives the rows that follow the light rows.
 * @param plans The plans of the picture.
 * @param count Receives how many rows of four floats there are.
 * @return The rows, or NULL for none.
 */
const float *Sys_GpuPlansRows(const Sys_GpuPlans *plans, size_t *count);

/**
 * Gives a list as a processor reads it, in place of the shader that reads its row.
 * @param plans The plans of the picture.
 * @param set The light set that they were made with.
 * @param row The row that a plan names.
 * @return The first float of the list, which stays until the next picture. NULL when the picture lists nothing.
 */
const float *Sys_GpuPlansList(const Sys_GpuPlans *plans, const R_LightSet *set, uint32_t row);

/**
 * Releases the memory and empties the plans.
 * @param plans The plans.
 */
void Sys_GpuPlansFree(Sys_GpuPlans *plans);

#endif
