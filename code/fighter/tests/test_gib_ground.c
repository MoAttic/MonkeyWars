/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The parts of a split fighter over the real physics: from every height and heading each comes to rest with its drawn skin on
 * the floor, flat on a side, and neither over nor in it. The two legs land as two bodies. */
#include <math.h>
#include <stdio.h>

#include "fighter/fighter_doll.h"
#include "fighter/gore.h"
#include "gib_figure.h"
#include "motech/debris.h"
#include "motech/status.h"
#include "motech_jolt.h"
#include "test_check.h"

static constexpr float TICK = 1.0f / 60.0f;
static constexpr float LAID_AROUND = 2.5f; /* metres of level under a flying part */
/* A part at rest may lie this far over or in the floor. The engine lets bodies sink by 2 cm. */
static constexpr float FLUSH = 0.025f;
static constexpr float FLAT = 0.995f; /* the least height of the unit axis of the side it lies on */
enum { SETTLE_TICKS = 900 };

static bool floor_in(const float low[3], const float high[3], MoTechLevelMesh *out) {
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
static float lowest_of(const Pack_Model *model, const MoTechBodyState *state) {
    float lowest = INFINITY;
    for (uint32_t v = 0; v < model->vertex_count; ++v) {
        lowest = fminf(lowest, GibFigure_Drawn(model, v, state->position, state->rotation).y);
    }
    return lowest;
}

/* How upright the most upright axis of a body stands. */
static float flatness(MoTechQuat turn) {
    const float x = fabsf(motech_quat_rotate(turn, motech_vec3(1.0f, 0.0f, 0.0f)).y);
    const float y = fabsf(motech_quat_rotate(turn, motech_vec3(0.0f, 1.0f, 0.0f)).y);
    const float z = fabsf(motech_quat_rotate(turn, motech_vec3(0.0f, 0.0f, 1.0f)).y);
    return fmaxf(x, fmaxf(y, z));
}

/* Runs until every part sleeps, or for a time no part should need. */
static void settle(FighterDolls *dolls, const MoTechBodyId *bodies) {
    const MoTechCharacterWorld world = FighterDolls_World(dolls);
    bool moves = true;
    for (int t = 0; moves && t < SETTLE_TICKS; ++t) {
        moves = false;
        for (int p = 0; p < GIB_PARTS; ++p) {
            MoTechBodyState state;
            Test_Check(world.api->body_state(world.world, bodies[p], &state) == MOTECH_OK, "a part is there");
            Test_Check(FighterDolls_Near(dolls, state.position, LAID_AROUND) == MOTECH_OK, "over the floor");
            moves = moves || state.resting == 0;
        }
        Test_Check(FighterDolls_Step(dolls, TICK) == MOTECH_OK, "a step");
    }
}

static void check_drop(const MoTechPhysicsApi *api, float height, float heading, GoreReaction reaction, float speed) {
    static GibFigure figure;
    GibFigure_Make(&figure, heading, height);
    GibCut cut;
    Test_Check(Gib_Cut(&figure.source, &cut) == MOTECH_OK, "the figure comes apart");
    const GoreBlow blow = {reaction, {0.3f, 0.0f, 1.0f}, {0.5f, height, -1.0f}, speed};
    const MoTechBodyDesc body = FighterDolls_PartBody();
    MoTechRng rng;
    motech_rng_seed(&rng, 1, 1);
    GoreThrows throws;
    Test_Check(Gore_Plan(&blow, cut.boxes, &body, &rng, &throws) == MOTECH_OK && throws.count == GIB_PARTS, "six throws");
    FighterDolls *dolls = nullptr;
    Test_Check(FighterDolls_Create(api, floor_in, &dolls) == MOTECH_OK, "a world");
    const MoTechCharacterWorld world = FighterDolls_World(dolls);
    MoTechBodyId bodies[GIB_PARTS] = {0};
    for (size_t i = 0; i < throws.count; ++i) {
        const int status = motech_debris_spawn(world.api, world.world, &throws.list[i], &bodies[throws.part[i]]);
        Test_Check(status == MOTECH_OK, "a part flies");
    }
    settle(dolls, bodies);
    MoTechBodyState states[GIB_PARTS];
    float over = 0.0f, under = 0.0f;
    for (int p = 0; p < GIB_PARTS; ++p) {
        Test_Check(world.api->body_state(world.world, bodies[p], &states[p]) == MOTECH_OK, "a part lies there");
        const float lowest = lowest_of(&cut.models[p], &states[p]);
        over = fmaxf(over, lowest);
        under = fminf(under, lowest);
        Test_Check(states[p].resting != 0, "every part comes to rest");
        const float flat = flatness(states[p].rotation);
        if (!(flat > FLAT)) {
            const MoTechVec3 half = cut.boxes[p].half;
            (void)fprintf(stderr, "from %.1f m, heading %.2f: part %d of %.3f by %.3f by %.3f m stands at %.4f, its lowest skin at %.4f m\n",
                          (double)height, (double)heading, p, (double)half.x, (double)half.y, (double)half.z, (double)flat, (double)lowest);
        }
        Test_Check(flat > FLAT, "and lies flat on a side");
    }
    (void)printf("from %.1f m, heading %.2f: %.1f mm over the floor at most, %.1f mm in it\n", (double)height,
                 (double)heading, (double)(over * 1000.0f), (double)(-under * 1000.0f));
    Test_Check(over < FLUSH && under > -FLUSH, "the drawn skin lies on the floor");
    const MoTechVec3 legs = motech_vec3_sub(states[GIB_LEFT_LEG].position, states[GIB_RIGHT_LEG].position);
    Test_Check(bodies[GIB_LEFT_LEG] != bodies[GIB_RIGHT_LEG] && motech_vec3_length(legs) > 0.05f, "two legs, two places");
    FighterDolls_Destroy(dolls);
    GibFigure_FreeCut(&cut);
}

int main(void) {
    MoTechJolt *jolt = nullptr;
    Test_Check(motech_jolt_create(&jolt) == MOTECH_OK, "the physics plugin");
    const MoTechPhysicsApi *api = motech_jolt_api(jolt);
    static const float heights[] = {0.0f, 0.5f, 2.0f, 6.0f, 15.0f};
    static const float headings[] = {0.0f, 0.785f, 2.3f};
    for (size_t h = 0; h < sizeof heights / sizeof heights[0]; ++h) {
        for (size_t t = 0; t < sizeof headings / sizeof headings[0]; ++t) {
            check_drop(api, heights[h], headings[t], GORE_ALONG, 5.0f);
            check_drop(api, heights[h], headings[t], GORE_BLAST, 14.0f);
        }
    }
    check_drop(api, 0.0f, 0.785f, GORE_SHATTER, 0.0f); /* nothing throws it, so it only falls */
    motech_jolt_destroy(jolt);
    return 0;
}
