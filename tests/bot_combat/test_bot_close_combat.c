/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Close combat keeps the distance the bot rolled for the chase, whatever the distance of its last aimed shot was. The real
 * function runs over a bot that sees its target 200 units away with room on every side. */
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/VECTOR4F.H"
#include "test_check.h"

#include <stdint.h>
#include <string.h>

extern void Nav_UpdateCloseCombat(SharedPlayer *actor);

CNavData g_navigationGraph;

static NavigationPoint point;
static int state = -1, dispatched;

uint64_t Com_RngSharedStep(void) { return 0; }
void Nav_RunBehaviorHandler(void *brain) { (void)brain; }
s32 Nav_CanSeeTarget(const AiController *brain, const SharedPlayer *target) { (void)brain; (void)target; return 1; }
void Scaled_SetBehaviourState(void *brain, s32 next) { (void)brain; state = next; }
f32 Scaled_ScaleCharacterSettingByDifficulty(void *brain) { (void)brain; return 0.0f; }
f32 Scaled_UpdateDifficultyAimJitter(void *brain) { (void)brain; return 0.0f; }
f32 Nav_SteerTowardPoint(void *brain, CVector3 *at, f32 rate, f32 offset) { (void)brain; (void)at; (void)rate; return offset; }
void Wheel_MeasureWheelClearance(void *player, s32 sector) { (void)player; (void)sector; }
void Portal_DispatchActorBehavior(void *brain) { (void)brain; ++dispatched; }
f32 Graphu64_GetSquaredDistance(CVector3 *a, CVector3 *b)
{
    const CVector3 d = {a->x - b->x, a->y - b->y, a->z - b->z};
    return d.x * d.x + d.y * d.y + d.z * d.z;
}
s32 Wheel_GetDirectionSector(f32 angle) { (void)angle; return 0; }
s32 Route_GetRouteRelation(char *graph, s32 from, s32 to) { (void)graph; (void)from; (void)to; return 1; }
void Nav_SteerAlongRoute(AiController *brain) { (void)brain; }
void Nav_UpdatePlayerSteering(AiController *brain) { (void)brain; }
void Nav_SelectPlayerState(AiController *brain) { (void)brain; }
void *Portal_GetGraphPoint(void *graph, s32 index) { (void)graph; (void)index; return &point; }
s32 Graphu64_NextRandom(void) { return 0; }

/** Runs one step at a chase distance and a last shot distance and returns how the bot moves: 1 forward, -1 back. */
static f32 step(s32 chase, f32 shot)
{
    static SharedPlayer bot, target;
    static AiController brain, other;
    memset(&bot, 0, sizeof bot);
    memset(&target, 0, sizeof target);
    memset(&brain, 0, sizeof brain);
    memset(&other, 0, sizeof other);
    bot.actor.behavior.animation = &bot;
    bot.aiController = &brain;
    target.actor.behavior.animation = &target;
    target.actor.position0.x = 200.0f;
    target.aiController = &other;
    brain.player = &bot;
    brain.target = &target;
    brain.frames = 1;
    brain.visible = 1;
    brain.timer = 100;
    brain.jumpTimer = 100;
    brain.pattern = 2;
    brain.distance2E0 = chase;
    brain.distance = shot;
    for (int i = 0; i < 8; ++i) brain.clearance[i] = 1000.0f;
    state = -1;
    dispatched = 0;
    Nav_UpdateCloseCombat(&bot);
    Test_Check(dispatched == 1 && state == -1, "the bot stays in close combat and works its weapon");
    return bot.liftInput;
}

int main(void)
{
    Test_Check(step(10000, 0.0f) == 1.0f, "a bot too far away closes in");
    Test_Check(step(10000, 1.0e9f) == 1.0f, "a long last shot does not hold it back");
    Test_Check(step(90000, 0.0f) == -1.0f, "a bot too near backs off, a short last shot does not send it in");
    puts("bot_close_combat: ok");
    return 0;
}
