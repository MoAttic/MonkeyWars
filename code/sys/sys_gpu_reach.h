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

#include "sys_gpu_light.h"

/** The box around the corners of a batch, in the space the lights are in. */
typedef struct Sys_GpuBox {
    float low[3], high[3];
} Sys_GpuBox;

/** What a batch takes of the lights of its set. */
typedef struct Sys_GpuTaker {
    const R_LightSet *set;
    const R_Pass *pass;
    Sys_GpuBox box;
    size_t suns;     /* the lights of the level that shine by themselves come first */
    size_t level;    /* the end of the lights of the level, with the lamps of its bake */
    bool wall, body; /* a baked wall, or anything else in a level with a light profile */
} Sys_GpuTaker;

/**
 * Measures the box around a batch. The model matrix moves the corners, so a pixel of the batch lies inside the box.
 * @param pass The pass.
 * @param batch A batch of its mesh, with at least one index.
 * @return The box.
 */
static inline Sys_GpuBox Sys_GpuBatchBox(const R_Pass *pass, const R_Batch *batch) {
    const float *m = pass->model;
    Sys_GpuBox box = {{INFINITY, INFINITY, INFINITY}, {-INFINITY, -INFINITY, -INFINITY}};
    for (uint32_t i = 0; i < batch->index_count; ++i) {
        const float *at = pass->mesh.vertices[pass->mesh.indices[batch->first_index + i]].position;
        for (size_t axis = 0; axis < 3; ++axis) {
            const float moved = m[axis] * at[0] + m[4 + axis] * at[1] + m[8 + axis] * at[2] + m[12 + axis];
            box.low[axis] = fminf(box.low[axis], moved);
            box.high[axis] = fmaxf(box.high[axis], moved);
        }
    }
    return box;
}

/**
 * Tells whether a part of a box lies in the range of a lamp. The bound is a thousandth wide, so the rounding of a pixel never
 * meets it.
 * @param row Row of the lamp.
 * @param box The box.
 * @return False when the lamp is black at every point of the box.
 */
static inline bool Sys_GpuInRange(const MoTechLightRow *row, const Sys_GpuBox *box) {
    float square = 0.0f;
    for (size_t axis = 0; axis < 3; ++axis) {
        const float off = fmaxf(fmaxf(box->low[axis] - row->position[axis], row->position[axis] - box->high[axis]), 0.0f);
        square += off * off;
    }
    return square * row->inverse_range * row->inverse_range < 1.001f;
}

/**
 * Tells whether a part of the ball around a box lies in the cone of a spot light.
 * @param row Row of the light.
 * @param box The box.
 * @return False when the spot is black at every point of the box. A light without a cone holds everything.
 */
static inline bool Sys_GpuInCone(const MoTechLightRow *row, const Sys_GpuBox *box) {
    if (row->outer_cosine <= 0.0f)
        return true; /* no cone, or one as wide as half of all ways */
    float along = 0.0f, square = 0.0f, ball = 0.0f;
    for (size_t axis = 0; axis < 3; ++axis) {
        const float half = (box->high[axis] - box->low[axis]) * 0.5f;
        const float off = box->low[axis] + half - row->position[axis];
        along += off * row->direction[axis];
        square += off * off;
        ball += half * half;
    }
    const float aside = sqrtf(fmaxf(square - along * along, 0.0f));
    const float sine = sqrtf(fmaxf(1.0f - row->outer_cosine * row->outer_cosine, 0.0f));
    return row->outer_cosine * aside - sine * along <= sqrtf(ball) * 1.001f + 0.01f;
}

/**
 * Gives how far a corner of a box lies inside the six sides of a shadow tile. Each value is linear over the box.
 * @param out Receives the six values, below zero outside.
 * @param tile The tile.
 * @param at The corner.
 * @return The clip w of the corner.
 */
static inline float Sys_GpuTileSides(float out[6], const MoTechShadowTile *tile, const float at[3]) {
    float clip[4];
    for (size_t row = 0; row < 4; ++row) {
        const float *m = tile->world_to_clip + row;
        clip[row] = m[0] * at[0] + m[4] * at[1] + m[8] * at[2] + m[12];
    }
    for (size_t axis = 0; axis < 2; ++axis) {
        out[axis * 2] = clip[3] - clip[axis];
        out[axis * 2 + 1] = clip[3] + clip[axis];
    }
    out[4] = clip[2];
    out[5] = clip[3] - clip[2];
    return clip[3];
}

/**
 * Tells whether a part of a box can read a shadow tile. A tile looks a little off the surface, along its normal, so the box grows
 * by that.
 * @param tile The tile.
 * @param box The box.
 * @return False when every point of the box reads full light there.
 */
static inline bool Sys_GpuTileMeets(const MoTechShadowTile *tile, const Sys_GpuBox *box) {
    float sides[6], most[6] = {-INFINITY, -INFINITY, -INFINITY, -INFINITY, -INFINITY, -INFINITY};
    float deepest = 0.0f;
    for (unsigned corner = 0; corner < 8; ++corner) {
        float at[3];
        for (unsigned axis = 0; axis < 3; ++axis)
            at[axis] = (corner >> axis & 1u) != 0 ? box->high[axis] : box->low[axis];
        deepest = fmaxf(deepest, fabsf(Sys_GpuTileSides(sides, tile, at)));
        for (size_t side = 0; side < 6; ++side)
            most[side] = fmaxf(most[side], sides[side]);
    }
    const float step = fabsf(tile->normal_offset) * deepest;
    bool meets = tile->strength > 0.0f;
    for (size_t side = 0; side < 6; ++side) {
        /* How fast a value can grow over a step: no faster than the sum of its parts. */
        float slope = 0.0f;
        for (size_t axis = 0; axis < 3; ++axis) {
            const float *m = tile->world_to_clip + axis * 4;
            const float other = side < 4 ? m[side / 2] : m[2];
            slope += fabsf(m[3]) + fabsf(other);
        }
        meets = meets && most[side] + slope * step > 0.0f;
    }
    return meets;
}

/**
 * Tells whether a lamp that the bake of a wall holds already can change the wall. It does so only where a body casts from it.
 * @param taker The wall.
 * @param row Row of the lamp.
 * @return True when a shadow of the lamp can fall on the batch.
 */
static inline bool Sys_GpuShadowMeets(const Sys_GpuTaker *taker, const MoTechLightRow *row) {
    const size_t first = (size_t)row->first_tile, end = first + (size_t)row->tile_count;
    bool meets = false;
    for (size_t tile = first; tile < end; ++tile)
        meets = meets || Sys_GpuTileMeets(&taker->set->tiles[tile], &taker->box);
    return meets;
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
    const bool lamp = row->inverse_range > 0.0f;
    if (lamp && !Sys_GpuInRange(row, &taker->box))
        return false;
    if (lamp && !Sys_GpuInCone(row, &taker->box))
        return false;
    if (!of_level)
        return true;
    if (taker->wall)
        return light < taker->suns || Sys_GpuShadowMeets(taker, row);
    return !taker->body || Sys_GpuBodyTakes(taker, light);
}

/**
 * Lists the lights that can change a pixel of a batch, in their order.
 * @param out Receives the numbers of the lights, SYS_REACHING_LIGHTS floats.
 * @param set Light set of the pass.
 * @param pass A lit pass.
 * @param batch A batch of its mesh.
 * @return How many.
 */
static inline uint32_t Sys_GpuReachingLights(float *out, const R_LightSet *set, const R_Pass *pass, const R_Batch *batch) {
    if (pass->rig && pass->self_lit)
        return 0;
    const bool profiled = set->linear && pass->rig;
    const Sys_GpuTaker taker = {.set = set,
                                .pass = pass,
                                .box = Sys_GpuBatchBox(pass, batch),
                                .suns = set->rig_count,
                                .level = set->rig_count + (profiled ? set->room_count : 0),
                                .wall = profiled && pass->baked,
                                .body = profiled && !pass->baked};
    /* A wall and the weapon take the lights of the level with no light of the frame on the pass too. */
    size_t end = Sys_GpuLightsUsed(set, pass);
    const bool held = pass->rig && pass->weapon_pass;
    if (taker.wall || held)
        end = end > taker.level ? end : taker.level;
    uint32_t found = 0;
    /* A pass without the rig has the light of the level in its colours, so it takes the others alone. */
    for (size_t light = pass->rig ? 0 : taker.suns; light < end; ++light)
        if (Sys_GpuTakes(&taker, light))
            out[found++] = (float)light;
    return found;
}

/**
 * What a lit batch is, for a device that holds a program for each. SYS_ROLE_ANY is every other batch. A quiet wall shows its bake
 * and nothing else: no light reaches it, so its normal changes no pixel.
 */
typedef enum Sys_GpuRole { SYS_ROLE_ANY = 0, SYS_ROLE_WALL, SYS_ROLE_BODY, SYS_ROLE_WEAPON, SYS_ROLE_QUIET_WALL, SYS_ROLES } Sys_GpuRole;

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
 * Tells what a batch of a level with a light profile is. A batch whose pass asks for a light of its own, for a light behind it or
 * for the looks of a pickup or a self lit surface is any batch.
 * @param set Light set of the pass, or NULL.
 * @param pass The pass.
 * @param material Material of the batch.
 * @param reaching How many lights reach it.
 * @return Its role.
 */
static inline Sys_GpuRole Sys_GpuRoleOf(const R_LightSet *set, const R_Pass *pass, const R_Material *material, uint32_t reaching) {
    const bool profiled = set && set->linear && pass->rig;
    if (!profiled || Sys_GpuOwnLook(pass, material))
        return SYS_ROLE_ANY;
    /* A pass is one of the three, and one that says it is two is any batch. */
    const int parts = (int)pass->baked + (int)pass->body + (int)pass->weapon_pass;
    if (parts != 1)
        return SYS_ROLE_ANY;
    if (pass->body)
        return SYS_ROLE_BODY;
    if (pass->weapon_pass)
        return SYS_ROLE_WEAPON;
    return reaching != 0 ? SYS_ROLE_WALL : SYS_ROLE_QUIET_WALL;
}

#endif
