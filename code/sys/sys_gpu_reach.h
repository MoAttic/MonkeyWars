/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The lights that can change a pixel of one batch, found the same way for every GPU device. The fragment stage steps
 * through these alone. Every light left out gives the batch nothing in gather_lights of triangle.frag, so the picture is the
 * same. A batch that no light reaches needs neither its normals nor the loop. It names no device.
 */
#ifndef SYS_GPU_REACH_H
#define SYS_GPU_REACH_H

#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "motech/light_reach.h"
#include "sys_gpu_light.h"

/** What a batch takes of the lights of its set. */
typedef struct Sys_GpuTaker {
    const R_LightSet *set;
    const R_Pass *pass;
    MoTechLightBox box;
    size_t suns;     /* the lights of the level that shine by themselves come first */
    size_t level;    /* the end of the lights of the level, with the lamps of its bake */
    bool wall, body; /* a baked wall, or anything else in a level with a light profile */
} Sys_GpuTaker;

/**
 * Measures the box around a batch. The model matrix moves the corners, so a pixel of the batch lies inside the box. A range of
 * a kept mesh stands still and brings its box, so no view walks its indices.
 * @param pass The pass.
 * @param batch A batch of its mesh, with at least one index.
 * @return The box.
 */
static inline MoTechLightBox Sys_GpuBatchBox(const R_Pass *pass, const R_Batch *batch) {
    if (pass->mesh.world_mesh)
        return pass->mesh.box;
    const float *m = pass->model;
    float low[3] = {INFINITY, INFINITY, INFINITY}, high[3] = {-INFINITY, -INFINITY, -INFINITY};
    for (uint32_t i = 0; i < batch->index_count; ++i) {
        const float *at = pass->mesh.vertices[pass->mesh.indices[batch->first_index + i]].position;
        for (size_t axis = 0; axis < 3; ++axis) {
            const float moved = m[axis] * at[0] + m[4 + axis] * at[1] + m[8 + axis] * at[2] + m[12 + axis];
            low[axis] = fminf(low[axis], moved);
            high[axis] = fmaxf(high[axis], moved);
        }
    }
    return (MoTechLightBox){.low = {low[0], low[1], low[2]}, .high = {high[0], high[1], high[2]}};
}

/**
 * Tells whether a body of a level with a light profile can take a lamp of the level. The last one stands for the light without
 * a tile and gives a body nothing, and a lamp that the walls hold off the body gives it nothing either.
 * @param taker The body.
 * @param light Number of the lamp.
 * @return True when it can.
 */
static inline bool Sys_GpuBodyTakes(const Sys_GpuTaker *taker, size_t light) {
    const R_BodyLight *around = taker->pass->body_light;
    if (taker->set->room_count > 0 && light + 1 == taker->level)
        return false;
    const bool lamp = taker->set->lights[light].inverse_range > 0.0f;
    return !lamp || !around || around->share[light] > 0.0f;
}

/**
 * Tells whether a light can change a pixel of a batch.
 * @param taker The batch.
 * @param light Number of the light.
 * @return False only for a light that gives the batch nothing.
 */
static inline bool Sys_GpuTakes(const Sys_GpuTaker *taker, size_t light) {
    const MoTechLightRow *row = &taker->set->lights[light];
    const bool of_level = light < taker->level;
    if (!motech_light_row_reaches(row, &taker->box))
        return false;
    if (!of_level)
        return true;
    /* The bake of a wall holds its lamps already. One changes the wall only where a body casts from it. */
    if (taker->wall)
        return light < taker->suns ||
               motech_light_row_shades(row, taker->set->tiles, (uint32_t)taker->set->tile_count, &taker->box);
    return !taker->body || Sys_GpuBodyTakes(taker, light);
}

/**
 * Tells whether a lamp stands behind every face of a wall. The flat side of the wall keeps the light of such a lamp off.
 * @param taker The batch.
 * @param light Number of the light.
 * @return True for a lamp that gives a wall of the kept level nothing.
 */
static inline bool Sys_GpuBehind(const Sys_GpuTaker *taker, size_t light) {
    const R_Mesh *mesh = &taker->pass->mesh;
    return taker->wall && mesh->world_mesh != 0 && !motech_light_row_faces(&taker->set->lights[light], &taker->box, &mesh->faces);
}

/**
 * Says what a lit pass takes of the lights of its set. The box is left empty: it is that of a batch or of a triangle.
 * @param set Light set of the pass.
 * @param pass A lit pass.
 * @return The taker.
 */
static inline Sys_GpuTaker Sys_GpuTakerOf(const R_LightSet *set, const R_Pass *pass) {
    const bool profiled = set->linear && pass->rig;
    return (Sys_GpuTaker){.set = set,
                          .pass = pass,
                          .suns = set->rig_count,
                          .level = set->rig_count + (profiled ? set->room_count : 0),
                          .wall = profiled && pass->baked,
                          .body = profiled && !pass->baked};
}

/** A light in the list of a batch, one row of the stream. The shader reads no tile of the light outside of first_tile to end_tile. */
typedef struct Sys_GpuListedLight {
    float light, first_tile, end_tile;
    float sun; /* 1 for a light without a place, whose light does not spread */
} Sys_GpuListedLight;

/* The floats of a row of the stream: a Sys_GpuListedLight, or the numbers of four lights. */
enum { SYS_GPU_ROW_FLOATS = 4 };
static_assert(sizeof(Sys_GpuListedLight) == SYS_GPU_ROW_FLOATS * sizeof(float), "a listed light is one row");

/**
 * Says where the rows of the lights start in the list of a batch. Their numbers fill whole rows in front of them.
 * @param count The lights.
 * @return The floats before the first Sys_GpuListedLight.
 */
static inline size_t Sys_GpuListedAt(size_t count) {
    return (count + SYS_GPU_ROW_FLOATS - 1u) / SYS_GPU_ROW_FLOATS * SYS_GPU_ROW_FLOATS;
}

/**
 * Says how long the list of a batch is.
 * @param count The lights.
 * @return Its floats.
 */
static inline size_t Sys_GpuListedFloats(size_t count) { return Sys_GpuListedAt(count) + count * SYS_GPU_ROW_FLOATS; }

/**
 * Lists the lights that can change a pixel of a batch, in their order: the number of each, then a Sys_GpuListedLight for each.
 * @param out Receives the list, with room for Sys_GpuListedFloats of all lights of the set.
 * @param set Light set of the pass.
 * @param pass A lit pass.
 * @param batch A batch of its mesh.
 * @param behind Receives how many lamps are near but left out, since they stand behind the batch.
 * @return How many lights.
 */
static inline uint32_t Sys_GpuReachingLights(float *out, const R_LightSet *set, const R_Pass *pass, const R_Batch *batch,
                                             uint32_t *behind) {
    *behind = 0;
    if (pass->rig && pass->self_lit)
        return 0;
    Sys_GpuTaker taker = Sys_GpuTakerOf(set, pass);
    taker.box = Sys_GpuBatchBox(pass, batch);
    /* A wall and the weapon take the lights of the level with no light of the frame on the pass too. */
    size_t end = Sys_GpuLightsUsed(set, pass);
    const bool held = pass->rig && pass->weapon_pass;
    if (taker.wall || held)
        end = end > taker.level ? end : taker.level;
    uint32_t found = 0;
    float *rows = out + Sys_GpuListedAt(set->light_count);
    /* A pass without the rig has the light of the level in its colours, so it takes the others alone. */
    for (size_t light = pass->rig ? 0 : taker.suns; light < end; ++light) {
        if (!Sys_GpuTakes(&taker, light))
            continue;
        if (Sys_GpuBehind(&taker, light)) {
            ++*behind;
            continue;
        }
        const MoTechLightRow *row = &set->lights[light];
        const MoTechTileRun run = motech_light_row_tiles(row, set->tiles, (uint32_t)set->tile_count, &taker.box);
        const Sys_GpuListedLight listed = {.light = (float)light,
                                           .first_tile = (float)run.first,
                                           .end_tile = (float)run.end,
                                           .sun = row->inverse_range > 0.0f ? 0.0f : 1.0f};
        memcpy(rows + (size_t)found * SYS_GPU_ROW_FLOATS, &listed, sizeof listed);
        out[found++] = (float)light;
    }
    const size_t at = Sys_GpuListedAt(found);
    for (size_t i = found; i < at; ++i)
        out[i] = 0.0f;
    memmove(out + at, rows, found * sizeof(Sys_GpuListedLight));
    return found;
}

/**
 * What a lit batch is, for a device that holds a program for each. SYS_ROLE_NONE is a batch that is not lit. A quiet wall shows its
 * bake and nothing else: no light reaches it, so its normal changes no pixel. A level with a light profile has walls, bodies, the
 * weapon in the hand and things, such as a pickup.
 */
typedef enum Sys_GpuRole {
    SYS_ROLE_NONE = 0,
    SYS_ROLE_WALL,
    SYS_ROLE_BODY,
    SYS_ROLE_WEAPON,
    SYS_ROLE_QUIET_WALL,
    SYS_ROLE_LOOSE,   /* no level lights it: the lights of the frame add to the shade in its colours */
    SYS_ROLE_PREVIEW, /* the same with a light of its own, one behind it or relief */
    SYS_ROLE_RIG,     /* in a level without a light profile */
    SYS_ROLE_RIG_WEAPON,
    SYS_ROLE_SELF,    /* a self lit surface of a level */
    SYS_ROLE_THING,
    SYS_ROLES
} Sys_GpuRole;

/**
 * Tells whether a batch asks for a light of its own, for a light behind it or for the looks of a pickup or a self lit surface.
 * @param pass The pass.
 * @param material Material of the batch.
 * @return True when it does.
 */
static inline bool Sys_GpuOwnLook(const R_Pass *pass, const R_Material *material) {
    const bool rimmed = pass->lighting.enabled && pass->lighting.rim > 0.0f;
    const bool relief = pass->relief && material->normal_map != 0;
    const bool own_light = pass->own_shadow != 0 || relief || rimmed;
    return own_light || pass->self_lit || pass->pickup;
}

/**
 * Tells what a batch is that no level lights.
 * @param pass The pass.
 * @param relief Whether its surface is mapped.
 * @return SYS_ROLE_PREVIEW for one with a light of its own, a light behind it or relief, else SYS_ROLE_LOOSE.
 */
static inline Sys_GpuRole Sys_GpuRoleLoose(const R_Pass *pass, bool relief) {
    const bool rimmed = pass->lighting.enabled && pass->lighting.rim > 0.0f;
    return pass->own_shadow != 0 || relief || rimmed ? SYS_ROLE_PREVIEW : SYS_ROLE_LOOSE;
}

/**
 * Tells what a lit batch is. A light of its own, a light behind it and relief are of a pass that no level lights (own_shadow_ok in
 * r_main.c and pass_own in r_model.c), or of a self lit one. A mapped surface that the level lights takes its map in that light.
 * @param set Light set of the pass, or NULL.
 * @param pass The pass.
 * @param material Material of the batch.
 * @param reaching How many lights reach it, with those behind it. The program of a quiet wall rounds the same light another way,
 * so a wall keeps the lit one while a lamp is near on either side.
 * @return Its role, SYS_ROLE_NONE without a light set.
 */
static inline Sys_GpuRole Sys_GpuRoleOf(const R_LightSet *set, const R_Pass *pass, const R_Material *material, uint32_t reaching) {
    if (!set)
        return SYS_ROLE_NONE;
    const bool relief = pass->relief && material->normal_map != 0;
    if (!pass->rig)
        return Sys_GpuRoleLoose(pass, relief);
    if (pass->self_lit)
        return SYS_ROLE_SELF;
    if (!set->linear)
        return pass->weapon_pass ? SYS_ROLE_RIG_WEAPON : SYS_ROLE_RIG;
    if (pass->baked)
        return reaching != 0 ? SYS_ROLE_WALL : SYS_ROLE_QUIET_WALL;
    if (pass->weapon_pass)
        return SYS_ROLE_WEAPON;
    return pass->body && !pass->pickup && !relief ? SYS_ROLE_BODY : SYS_ROLE_THING;
}

#endif
