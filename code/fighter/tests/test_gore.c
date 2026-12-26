/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The levels of the gib setting, the throws of the parts and the splat of a bounce. */
#include <math.h>

#include "fighter/gore.h"
#include "motech/status.h"
#include "test_check.h"

static void check_levels(void) {
    GoreTier tier;
    Test_Check(Gore_Tier(GORE_OFF, &tier) == MOTECH_OK && !tier.split && !tier.stock, "OFF shows no gore");
    Test_Check(Gore_Tier(GORE_ORIGINAL, &tier) == MOTECH_OK && !tier.split && tier.stock, "ORIGINAL is the cartridge");
    GoreTier enhanced, high;
    Test_Check(Gore_Tier(GORE_ENHANCED, &enhanced) == MOTECH_OK && Gore_Tier(GORE_HIGH, &high) == MOTECH_OK, "two split");
    Test_Check(enhanced.split && high.split && high.overkill < enhanced.overkill, "HIGH splits sooner");
    Test_Check(Gore_Tier(GORE_LEVELS, &tier) == MOTECH_ERR_INVALID && Gore_Tier(-1, &tier) == MOTECH_ERR_INVALID,
               "no other level");
    Test_Check(Gore_Splits(&enhanced, GORE_BLAST, 0) && Gore_Splits(&enhanced, GORE_HEAD_FIRST, 0), "blown up");
    Test_Check(!Gore_Splits(&enhanced, GORE_ALONG, 0.4f) && Gore_Splits(&high, GORE_ALONG, 0.4f), "overkill");
}

static void check_reactions(void) {
    Test_Check(Gore_ReactionOf(297, 18, false, false) == GORE_HEAD_FIRST, "the Bore");
    Test_Check(Gore_ReactionOf(1002, -1, false, true) == GORE_BLAST, "a rocket");
    Test_Check(Gore_ReactionOf(1051, 8, false, true) == GORE_SHATTER, "the Freeze Gun");
    Test_Check(Gore_ReactionOf(7, 4, false, false) == GORE_SCATTER, "the shotgun");
    Test_Check(Gore_ReactionOf(0, 0, true, false) == GORE_SLASH, "the hammer");
    Test_Check(Gore_ReactionOf(1009, 3, false, false) == GORE_ALONG, "a bullet");
}

static const GibBox BOXES[GIB_PARTS] = {
    {{0, 1.2f, 0}, {0.2f, 0.3f, 0.15f}, true}, {{0, 1.75f, 0}, {0.1f, 0.12f, 0.1f}, true},
    {{-0.4f, 1.1f, 0}, {0.08f, 0.35f, 0.08f}, true}, {{0.4f, 1.1f, 0}, {0.08f, 0.35f, 0.08f}, true},
    {{0, 0.5f, 0}, {0.2f, 0.5f, 0.15f}, true}};

static MoTechBodyDesc body(void) {
    return (MoTechBodyDesc){.shape = MOTECH_SHAPE_BOX, .motion = MOTECH_MOTION_FREE, .size = {0.04f, 0.04f, 0.04f},
                            .rotation = motech_quat_identity(), .mass = 70, .friction = 0.8f, .group = 4, .mask = 2};
}

static void check_throws(void) {
    const MoTechBodyDesc whole = body();
    MoTechRng rng;
    motech_rng_seed(&rng, 1, 1);
    GoreThrows throws;
    GoreBlow blow = {GORE_ALONG, {0, 0, 1}, {0, 0, 0}, 8};
    Test_Check(Gore_Plan(&blow, BOXES, &whole, &rng, &throws) == MOTECH_OK && throws.count == GIB_PARTS, "five throws");
    float mass = 0;
    for (size_t i = 0; i < throws.count; ++i) {
        mass += throws.list[i].body.mass;
        Test_Check(throws.list[i].impulse.z > 0, "a bullet throws every part its way");
    }
    Test_Check(fabsf(mass - 70) < 0.01f, "the parts share the mass of the fighter");

    blow = (GoreBlow){GORE_BLAST, {0, 0, 0}, {-3, 1, 0}, 10};
    Test_Check(Gore_Plan(&blow, BOXES, &whole, &rng, &throws) == MOTECH_OK, "a blast");
    for (size_t i = 0; i < throws.count; ++i) {
        Test_Check(throws.list[i].impulse.x > 0 && throws.list[i].impulse.y > 0, "up and away from its middle");
    }

    blow = (GoreBlow){GORE_HEAD_FIRST, {0, 0, 1}, {0, 0, 0}, 8};
    Test_Check(Gore_Plan(&blow, BOXES, &whole, &rng, &throws) == MOTECH_OK, "the Bore");
    const float head = throws.list[GIB_HEAD].impulse.y / throws.list[GIB_HEAD].body.mass;
    const float legs = fabsf(throws.list[GIB_LEGS].impulse.y) / throws.list[GIB_LEGS].body.mass;
    Test_Check(head > 8 && legs < 2, "the head bursts away and the rest drops");

    const MoTechRng before = rng;
    blow.speed = -1;
    Test_Check(Gore_Plan(&blow, BOXES, &whole, &rng, &throws) == MOTECH_ERR_INVALID && rng.state == before.state,
               "a refused plan draws nothing");
}

static int s_rays;
static int raycast(MoTechPhysicsWorld *world, const MoTechRay *ray, MoTechRayHit *hit) {
    (void)world;
    ++s_rays;
    Test_Check(ray->direction.y < 0 && ray->mask == 2, "it looks where the part came from");
    *hit = (MoTechRayHit){.point = {0, 0, 0}, .normal = {0, 1, 0}};
    return 1;
}

static void check_splat(void) {
    const MoTechPhysicsApi api = {.raycast = raycast};
    const MoTechCharacterWorld world = {&api, nullptr};
    GoreBounce bounce = {.before = {0, -6, 0}, .after = {0, 2, 0}, .fall = 0.3f, .min_speed = 2, .reach = 0.8f, .mask = 2};
    MoTechRayHit hit;
    Test_Check(Gore_Splat(&world, &bounce, &hit) == 1 && hit.normal.y == 1, "a bounce leaves a splat");
    bounce.after = (MoTechVec3){0, -6.3f, 0};
    Test_Check(Gore_Splat(&world, &bounce, &hit) == 0 && s_rays == 1, "falling is no bounce");
    bounce.reach = 0;
    Test_Check(Gore_Splat(&world, &bounce, &hit) == MOTECH_ERR_INVALID, "no reach is refused");
}

int main(void) {
    check_levels();
    check_reactions();
    check_throws();
    check_splat();
    return 0;
}
