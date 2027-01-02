/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module The plans of the batches of a picture (sys_gpu_plan.h). */
#include "sys_gpu_plan.h"

#include <stdlib.h>

/** The most rows of the stream. The block names a row as a float, which counts to here one by one. */
static constexpr size_t MOST_ROWS = (size_t)1 << 24u;

/** What a body takes of the lights of the level when nothing measured it. */
static const R_BodyLight unlit_body = {0};

/**
 * Grows an array that is filled anew for each picture.
 * @param items The array.
 * @param capacity Its room, updated.
 * @param wanted The entries it has to hold.
 * @param size The bytes of one.
 * @return False without memory, with the array as it was.
 */
static bool reserve(void **items, size_t *capacity, size_t wanted, size_t size) {
    if (wanted <= *capacity)
        return true;
    const size_t next = wanted + wanted / 2u;
    if (next > SIZE_MAX / size)
        return false;
    void *grown = realloc(*items, next * size);
    if (!grown)
        return false;
    *items = grown;
    *capacity = next;
    return true;
}

/**
 * Makes room for the plans of a picture and empties its lists.
 * @param plans The plans.
 * @param passes The passes.
 * @param pass_count Their count.
 * @param light_count The lights of the picture.
 * @return False without memory.
 */
static bool begin(Sys_GpuPlans *plans, const R_Pass *passes, size_t pass_count, size_t light_count) {
    size_t batches = 0;
    for (size_t p = 0; p < pass_count; ++p)
        batches += passes[p].has_mesh ? passes[p].mesh.batch_count : 0;
    plans->count = 0;
    plans->shares = NULL;
    if (!plans->lists && motech_light_lists_create(&plans->lists) != MOTECH_OK)
        return false;
    motech_light_lists_begin(plans->lists);
    return reserve((void **)&plans->plans, &plans->capacity, batches, sizeof *plans->plans) &&
           reserve((void **)&plans->found, &plans->found_capacity, Sys_GpuListedFloats(light_count), sizeof *plans->found);
}

/**
 * Lists what of each light of the level reaches a batch: the visibility channels of a wall, or the shares of a body. Batches
 * beside each other mostly name the same ones, which are then not read again.
 * @param plans The plans.
 * @param set The light set.
 * @param pass A lit pass.
 * @param row Receives the row, untouched in a level without a light profile.
 * @return False without memory.
 */
static bool list_shares(Sys_GpuPlans *plans, const R_LightSet *set, const R_Pass *pass, uint32_t *row) {
    if (!set->linear || !pass->rig)
        return true;
    const R_BodyLight *body = pass->body_light ? pass->body_light : &unlit_body;
    const float *shares = pass->baked ? set->channels : body->share;
    if (shares != plans->shares) {
        if (motech_light_lists_add(plans->lists, shares, set->rig_count + set->room_count, &plans->shares_row) != MOTECH_OK)
            return false;
        plans->shares = shares;
    }
    *row = plans->shares_row;
    return true;
}

/**
 * Adds to the plan of a lit batch what it is and its lists.
 * @param plans The plans.
 * @param plan The plan of the batch.
 * @param set The light set.
 * @param pass Its pass.
 * @param batch The batch.
 * @return False without memory.
 */
static bool plan_lights(Sys_GpuPlans *plans, Sys_GpuBatchPlan *plan, const R_LightSet *set, const R_Pass *pass,
                        const R_Batch *batch) {
    uint32_t behind = 0;
    plan->reaching_count = Sys_GpuReachingLights(plans->found, set, pass, batch, &behind);
    plan->role = Sys_GpuRoleOf(set, pass, &pass->mesh.materials[batch->material_index], plan->reaching_count + behind);
    /* The shader reads both lists for a light that reaches the batch, and for nothing else. */
    if (plan->reaching_count == 0)
        return true;
    return motech_light_lists_add(plans->lists, plans->found, Sys_GpuListedFloats(plan->reaching_count),
                                  &plan->reaching_row) == MOTECH_OK &&
           list_shares(plans, set, pass, &plan->shares_row);
}

bool Sys_GpuPlansMake(Sys_GpuPlans *plans, const R_Pass *passes, size_t pass_count, const R_LightSet *set,
                      const Sys_GpuPicture *picture) {
    if (!begin(plans, passes, pass_count, set ? set->light_count : 0))
        return false;
    const size_t first_row = Sys_GpuLightRows(set) * MOTECH_LIGHT_ROW_ROWS;
    for (size_t p = 0; p < pass_count; ++p) {
        const R_Pass *pass = &passes[p];
        for (size_t i = 0; pass->has_mesh && i < pass->mesh.batch_count; ++i) {
            Sys_GpuBatchPlan *plan = &plans->plans[plans->count++];
            *plan = Sys_GpuPlanBatch(pass, &pass->mesh.batches[i], picture);
            const bool lit = pass->lit && set;
            if (lit && !plan_lights(plans, plan, set, pass, &pass->mesh.batches[i]))
                return false;
            plan->reaching_row += (uint32_t)first_row;
            plan->shares_row += (uint32_t)first_row;
        }
    }
    size_t rows = 0;
    (void)motech_light_lists_rows(plans->lists, &rows);
    return first_row + rows <= MOST_ROWS;
}

const float *Sys_GpuPlansRows(const Sys_GpuPlans *plans, size_t *count) {
    *count = 0;
    return plans->lists ? motech_light_lists_rows(plans->lists, count) : NULL;
}

const float *Sys_GpuPlansList(const Sys_GpuPlans *plans, const R_LightSet *set, uint32_t row) {
    size_t count = 0;
    const float *lists = Sys_GpuPlansRows(plans, &count);
    return lists ? lists + (row - Sys_GpuLightRows(set) * MOTECH_LIGHT_ROW_ROWS) * 4u : NULL;
}

void Sys_GpuPlansFree(Sys_GpuPlans *plans) {
    free(plans->plans);
    free(plans->found);
    motech_light_lists_destroy(plans->lists);
    *plans = (Sys_GpuPlans){0};
}
