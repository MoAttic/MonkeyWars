/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The parts of a split fighter over the real physics: from every height and heading each comes to rest with its drawn skin on
 * the floor, flat on a side, and neither over nor in it. The two legs land as two bodies. */
#include <stdio.h>

#include "gib_fall.h"
#include "motech_jolt.h"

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
    const GibFall fall = GibFall_Run(api, &cut, &throws);
    const float over = fall.over, under = fall.under;
    const MoTechBodyState *states = fall.states;
    Test_Check(fall.resting, "every part comes to rest");
    Test_Check(fall.flat > FALL_FLAT, "and lies flat on a side");
    (void)printf("from %.1f m, heading %.2f: %.1f mm over the floor at most, %.1f mm in it\n", (double)height,
                 (double)heading, (double)(over * 1000.0f), (double)(-under * 1000.0f));
    Test_Check(over < FALL_FLUSH && under > -FALL_FLUSH, "the drawn skin lies on the floor");
    const MoTechVec3 legs = motech_vec3_sub(states[GIB_LEFT_LEG].position, states[GIB_RIGHT_LEG].position);
    Test_Check(motech_vec3_length(legs) > 0.05f, "two legs, two places");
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
