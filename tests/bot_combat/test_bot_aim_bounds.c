/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Aiming stays defined for a point, a heading or a height that is not finite, a turn never overshoots at any tick rate,
 * and a target nowhere is not seen. */
#include "COMMON/CONTROL.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
#include "test_check.h"

#include <math.h>
#include <string.h>

extern f32 g_frameElapsedTime;
extern f32 Barrel_GetSignedAngleToPoint(void *actor, CVector3 point);
extern void Barrel_AddActorYaw(LevelActor *actor, f32 delta);
extern void Barrel_ApplyClampedTurn(void *actor, void *state, f32 limit, f32 desired);
extern s32 Cbarrel_IsTargetInViewCone(LevelActor *viewer, LevelActor *target, f32 range, f32 across, f32 up);
extern f32 CTeamSelect_ComputeDirectedAngleStep(f32 current, f32 target, s32 direction, f32 rate);

static void test_points_and_headings(void) {
    static LevelActor actor;
    const f32 bad[] = {NAN, INFINITY, -INFINITY};
    for (int i = 0; i < 3; ++i) {
        const CVector3 point = {bad[i], 0.0f, 100.0f};
        actor.yaw = 0.0f;
        Test_Check(Barrel_GetSignedAngleToPoint(&actor, point) == 0.0f, "a point that is not finite has no angle");
        const CVector3 ahead = {10.0f, 0.0f, 100.0f};
        actor.yaw = bad[i];
        Test_Check(Barrel_GetSignedAngleToPoint(&actor, ahead) == 0.0f, "a heading that is not finite has no angle");
        actor.yaw = 1.0f;
        Barrel_AddActorYaw(&actor, bad[i]);
        Test_Check(actor.yaw == 1.0f, "a turn that is not finite leaves the heading");
        Test_Check(CTeamSelect_ComputeDirectedAngleStep(bad[i], 0.0f, 1, 1.0f) == 0.0f, "no step from a bad angle");
        Test_Check(CTeamSelect_ComputeDirectedAngleStep(0.0f, bad[i], -1, 1.0f) == 0.0f, "no step to a bad angle");
    }
}

static void test_view_cone(void) {
    static s32 definition[128] = {1};
    static LevelActor viewer, target;
    viewer.definition = definition;
    target.definition = definition;
    target.position0.x = NAN;
    Test_Check(Cbarrel_IsTargetInViewCone(&viewer, &target, 1000.0f, 1.0f, 1.0f) == 0, "a target nowhere is not seen");
}

/** Turns toward a heading at one tick length and returns the yaw after one tick. */
static f32 turn(f32 tick, f32 limit, f32 desired) {
    static LevelActor actor;
    g_frameElapsedTime = tick;
    actor.yaw = 0.0f;
    Barrel_ApplyClampedTurn(&actor, 0, limit, desired);
    return actor.yaw;
}

static void test_tick_rates(void) {
    const f32 fast = 60.0f / 984.0f, slow = 60.0f / 37.0f;
    Test_Check(fabsf(turn(fast, 0.2f, 1.0f) - 0.2f * fast) < 1.0e-5f, "a short tick turns at the limit");
    Test_Check(fabsf(turn(slow, 0.2f, 1.0f) - 0.2f * slow) < 1.0e-5f, "a long tick turns at the limit");
    Test_Check(fabsf(turn(slow, 1.0f, 0.5f) - 0.5f) < 1.0e-5f, "a long tick stops at the desired heading");
}

int main(void) {
    test_points_and_headings();
    test_view_cone();
    test_tick_rates();
    puts("bot_aim_bounds: ok");
    return 0;
}
