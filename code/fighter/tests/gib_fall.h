/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file gib_fall.h
 * @brief The parts of a cut over the real physics: they are thrown over a flat floor and followed until each one sleeps.
 */
#ifndef GIB_FALL_H
#define GIB_FALL_H

#include <math.h>
#include <stdio.h>

#include "fighter/fighter_doll.h"
#include "fighter/gore.h"
#include "gib_figure.h"
#include "motech/debris.h"
#include "motech/status.h"
#include "test_check.h"

static constexpr float FALL_TICK = 1.0f / 60.0f;
static constexpr float FALL_LAID = 2.5f; /* metres of level under a flying part */
/* A part at rest may lie this far over or in the floor. The engine lets bodies sink by 2 cm. */
static constexpr float FALL_FLUSH = 0.025f;
static constexpr float FALL_FLAT = 0.995f; /* the least height of the unit axis of the side it lies on */
enum { FALL_TICKS = 900 };

/* How the parts lie at the end. */
typedef struct GibFall {
    float over, under; /* the most that the lowest skin of a part lies over and in the floor, in metres */
    float flat;        /* of the part that lies the least flat, 1 for flat */
    bool resting;      /* all of them sleep */
    MoTechBodyState states[GIB_PARTS];
} GibFall;

static inline bool GibFall_Floor(const float low[3], const float high[3], MoTechLevelMesh *out) {
    static MoTechVec3 corners[4]; /* they live until the next call */
    static const uint32_t indices[6] = {0, 1, 2, 0, 2, 3};
    static const uint16_t surfaces[2] = {0};
    corners[0] = motech_vec3(low[0], 0.0f, low[2]);
    corners[1] = motech_vec3(low[0], 0.0f, high[2]);
    corners[2] = motech_vec3(high[0], 0.0f, high[2]);
    corners[3] = motech_vec3(high[0], 0.0f, low[2]);
    *out = (MoTechLevelMesh){corners, indices, surfaces, 4, 2};
    return true;
}

/* The lowest place of the drawn skin of a part. */
static inline float GibFall_Lowest(const Pack_Model *model, const MoTechBodyState *state) {
    float lowest = INFINITY;
    for (uint32_t v = 0; v < model->vertex_count; ++v) {
        lowest = fminf(lowest, GibFigure_Drawn(model, v, state->position, state->rotation).y);
    }
    return lowest;
}

/* How upright the most upright axis of a body stands. */
static inline float GibFall_Flat(MoTechQuat turn) {
    const float x = fabsf(motech_quat_rotate(turn, motech_vec3(1.0f, 0.0f, 0.0f)).y);
    const float y = fabsf(motech_quat_rotate(turn, motech_vec3(0.0f, 1.0f, 0.0f)).y);
    const float z = fabsf(motech_quat_rotate(turn, motech_vec3(0.0f, 0.0f, 1.0f)).y);
    return fmaxf(x, fmaxf(y, z));
}

/* Steps until every part sleeps, or for a time no part should need. */
static inline void GibFall_Settle(FighterDolls *dolls, const MoTechBodyId *bodies) {
    const MoTechCharacterWorld world = FighterDolls_World(dolls);
    bool moves = true;
    for (int t = 0; moves && t < FALL_TICKS; ++t) {
        moves = false;
        for (int p = 0; p < GIB_PARTS; ++p) {
            MoTechBodyState state;
            Test_Check(world.api->body_state(world.world, bodies[p], &state) == MOTECH_OK, "a part is there");
            Test_Check(FighterDolls_Near(dolls, state.position, FALL_LAID) == MOTECH_OK, "over the floor");
            moves = moves || state.resting == 0;
        }
        Test_Check(FighterDolls_Step(dolls, FALL_TICK) == MOTECH_OK, "a step");
    }
}

/* Throws six parts and looks how they lie. */
static inline GibFall GibFall_Run(const MoTechPhysicsApi *api, const GibCut *cut, const GoreThrows *throws) {
    FighterDolls *dolls = nullptr;
    Test_Check(throws->count == GIB_PARTS, "six throws");
    Test_Check(FighterDolls_Create(api, GibFall_Floor, &dolls) == MOTECH_OK, "a world");
    const MoTechCharacterWorld world = FighterDolls_World(dolls);
    MoTechBodyId bodies[GIB_PARTS] = {0};
    for (size_t i = 0; i < throws->count; ++i) {
        const int status = motech_debris_spawn(world.api, world.world, &throws->list[i], &bodies[throws->part[i]]);
        Test_Check(status == MOTECH_OK, "a part flies");
    }
    GibFall_Settle(dolls, bodies);
    GibFall fall = {.flat = 1.0f, .resting = true};
    for (int p = 0; p < GIB_PARTS; ++p) {
        MoTechBodyState *state = &fall.states[p];
        Test_Check(world.api->body_state(world.world, bodies[p], state) == MOTECH_OK, "a part lies there");
        const float lowest = GibFall_Lowest(&cut->models[p], state);
        const float flat = GibFall_Flat(state->rotation);
        fall.over = fmaxf(fall.over, lowest);
        fall.under = fminf(fall.under, lowest);
        fall.flat = fminf(fall.flat, flat);
        fall.resting = fall.resting && state->resting != 0;
        if (!(flat > FALL_FLAT)) {
            const MoTechVec3 half = cut->boxes[p].half;
            (void)fprintf(stderr, "part %d of %.3f by %.3f by %.3f m stands at %.4f, its lowest skin at %.4f m\n", p, (double)half.x,
                          (double)half.y, (double)half.z, (double)flat, (double)lowest);
        }
    }
    FighterDolls_Destroy(dolls);
    return fall;
}

#endif
