/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Edge cases of the bot attack, close attack, behaviour, combat start and level device units. The
 * flag capture must not read a position that is not a number, infinite or huge as being at the
 * flag. */
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/OBJ.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/WORLD.H"
#include "test_check.h"
#include "match_roles.h"

#include <math.h>
#include <stdint.h>
#include <string.h>

void Action_UpdateBreakableProximity(LevelActor *self, struct Dest *hit);
void Action_UpdateBreakableHit(LevelActor *actor, struct Dest *hit);
void Action_RaiseMotionSpeed(void *unused, char *behavior, float value);
void Triggered_UpdateTriggeredMotion(SharedPlayer *actor, struct Dest *motion);
s32 UpdateCloseAttack(void *brain);
s32 Nav_CheckCloseAttackRoute(AiController *brain);
void Nav_RunBehaviorHandler(void *brain);
void Nav_InitRangedCombat(SharedPlayer *actor);
void Nav_InitCloseCombat(SharedPlayer *actor);
void Nav_InitVisiblePursuit(SharedPlayer *actor);

/* The game data the units read. */
GameSession g_gameSession;
Shared_Game g_gameSettings;
Shared_World g_world;
CNavData g_navigationGraph;
float g_frameElapsedTime;
void *g_breakableNotificationText;

static SharedPlayer *flag_carrier;
static int score_calls;
static int state_requests;
static int handler_calls;
static int reselect_calls;
static int select_calls;
static s32 random_draw;

u8 *Playerai_FindTransientPlayer(u8 *menu) {
    (void)menu;
    return (u8 *)flag_carrier;
}
void Playerai_UpdateTeamScore(void *scorer, void *victim, s32 points) {
    (void)scorer, (void)victim, (void)points;
    ++score_calls;
}
uint32_t G_SoundFlat(uint32_t cue) {
    return cue;
}
CCameraText *Camera_PostScreenMessage(struct ScreenMessageOwner *owner, GameplayCamera *pool,
                                      u8 *text) {
    (void)owner, (void)pool, (void)text;
    return 0;
}
s32 Actor_RequestActorState(void *actor, void *behavior, s32 action) {
    (void)actor, (void)behavior, (void)action;
    ++state_requests;
    return 0;
}
/* The game curve: a half cosine over the fraction, clamped to 0..1. */
f32 Defs_CosineEase(f32 fraction) {
    f32 clamped = fraction < 0.0f ? 0.0f : fraction > 1.0f ? 1.0f : fraction;
    return (1.0f - cosf(clamped * 3.14159298f)) * 0.5f;
}
/* The breakable hit reaches these only with a damage factor, which the test does not set. */
void Events_DispatchCallback(void) {
    Test_Check(0, "no event without a damage factor");
}
void Rumble_SetActorStateBit(void) {
    Test_Check(0, "no state bit without a damage factor");
}
f32 Graphu64_RandomBetween(f32 low, f32 high) {
    (void)low;
    return high;
}
s32 Graphu64_NextRandom(void) {
    return random_draw;
}
void Scaled_ResetBehaviorState(void *brain) {
    (void)brain;
}
s32 Scaled_SetBehaviourState(void *brain, s32 state) {
    (void)brain, (void)state;
    return 0;
}
s32 Reselect_ChooseWeightedAttackBehavior(void *weights) {
    (void)weights;
    ++select_calls;
    return 3;
}
void ReselectCloseAttack(void *brain) {
    (void)brain;
    ++reselect_calls;
}
s32 Nav_CanSeeTarget(const AiController *brain, const SharedPlayer *target) {
    (void)brain, (void)target;
    return 0;
}
void *Scaled_GetControllerPosition(AiController *brain) {
    (void)brain;
    return 0;
}
void *Portal_GetGraphPoint(char *graph, s32 index) {
    (void)graph, (void)index;
    Test_Check(0, "no route node is read without a route");
    return 0;
}
f32 Graphu64_GetPointDistance(void *first, void *second) {
    (void)first, (void)second;
    return NAN;
}

#define HANDLER(name)                                                                              \
    int name(void *brain);                                                                         \
    int name(void *brain) {                                                                        \
        (void)brain;                                                                               \
        ++handler_calls;                                                                           \
        return 1;                                                                                  \
    }
HANDLER(Nav_AdvancePickupRouteSelection)
HANDLER(Nav_CollectEnemyTargets)
HANDLER(Nav_RebuildRequestedGoalRoute)
HANDLER(Nav_RefineBallisticAim)
HANDLER(Nav_SelectChaseObjectGoal)
HANDLER(Nav_SelectPickupGoal)
HANDLER(Nav_SelectPlayerState)
HANDLER(Nav_SelectSecondAmmoGroupVariantOne)
HANDLER(Nav_SelectSecondAmmoGroupVariantTwo)
s32 Nav_SelectStationaryObjectGoal(struct AiController *brain) {
    (void)brain;
    ++handler_calls;
    return 1;
}
s32 Nav_SelectCloseAttackPickupGoal(struct AiController *brain) {
    (void)brain;
    ++handler_calls;
    return 1;
}
HANDLER(Nav_SelectWeaponFromFirstAmmoGroup)
HANDLER(Nav_SelectWeaponFromSecondAmmoGroup)
HANDLER(Nav_SelectWeaponFromThirdAmmoGroup)
HANDLER(Nav_UpdateRouteIntermediateGoal)
HANDLER(Target_UpdateTargetSelection)

/* Returns nonzero when a carrier at this x distance from the flag captures it. */
static int captures(float distance) {
    static SharedPlayer player;
    static LevelActor flag;
    static struct Dest behavior;
    Shared_PlayerSettingsRecord *const record = &g_gameSettings.playerSettings[0];
    static _Alignas(16) u8 definition[256];

    memset(&player, 0, sizeof player);
    memset(&flag, 0, sizeof flag);
    memset(&behavior, 0, sizeof behavior);
    memset(record, 0, sizeof *record);
    Test_Roles(ROLES_CAPTURE_THE_FLAG);
    Test_Check(G_FlagClaim(record), "the carrier has the flag");
    player.record = record;
    player.actor.position0.x = distance;
    flag.definition = (void *)definition;
    flag.type = 1619;
    behavior.requestedState = 1;
    flag_carrier = &player;
    score_calls = 0;
    Action_UpdateBreakableProximity(&flag, &behavior);
    Test_Check(score_calls == !G_HasFlag(record), "a capture scores once and takes the flag");
    return score_calls;
}

static void test_capture_distance(void) {
    Test_Check(captures(0.0f), "the flag is captured at no distance");
    Test_Check(captures(122.99f), "the flag is captured just inside the radius");
    Test_Check(!captures(123.0f), "the flag is not captured at the radius");
    Test_Check(!captures(5000.0f), "a far carrier does not capture");
    Test_Check(!captures(NAN), "a position that is not a number does not capture");
    Test_Check(!captures(INFINITY), "an infinite position does not capture");
    Test_Check(!captures(1.0e30f), "a huge position does not capture");
}

static void test_hit_timers(void) {
    static LevelActor actor;
    static struct Dest hit;
    static _Alignas(16) u8 definition[64];

    /* The hit rule starts at the definition flags, its damage factor 8 bytes on. -1 is none. */
    definition[offsetof(ActorDefinitionHeader, flags) + 8] = 0xff;
    actor.definition = (void *)definition;
    state_requests = 0;
    Action_UpdateBreakableHit(&actor, &hit);
    Test_Check(state_requests == 0, "a zero cue time requests no state");

    Action_RaiseMotionSpeed(0, (char *)&hit, 5.0f);
    hit.stateTimer = 3.0f;
    Action_RaiseMotionSpeed(0, (char *)&hit, 4.0f);
    Test_Check(hit.cueTimer == 5.0f && hit.stateTimer == 3.0f,
               "a lower value keeps the running cue");
    Action_RaiseMotionSpeed(0, (char *)&hit, NAN);
    Test_Check(hit.cueTimer == 5.0f, "a value that is not a number keeps the running cue");
}

/* A platform goes out and back at display rates of 1, 37 and 984 Hz, with a trip time of zero too.
 */
static void test_platform_rates(void) {
    static const float rates[] = {1.0f, 37.0f, 984.0f};
    static const float durations[] = {0.0f, 30.0f};
    static SharedPlayer actor;
    static struct NavigationTrack track;

    actor.actor.definition = (void *)&track;
    track.segment.m_FireAngle = 100.0f;
    for (size_t r = 0; r < sizeof rates / sizeof *rates; ++r) {
        for (size_t d = 0; d < sizeof durations / sizeof *durations; ++d) {
            static struct Dest motion;
            int frames = 0;

            memset(&motion, 0, sizeof motion);
            motion.motionPhase = 1;
            track.segment.duration = durations[d];
            g_frameElapsedTime = 60.0f / rates[r];
            while (motion.motionPhase != 0 && frames < 2000) {
                Triggered_UpdateTriggeredMotion(&actor, &motion);
                Test_Check(motion.platformShake.y <= 0.0f && motion.platformShake.y >= -100.0f,
                           "the platform stays on its path");
                ++frames;
            }
            Test_Check(motion.motionPhase == 0, "the platform comes to rest");
            if (durations[d] > 0.0f)
                Test_Check(motion.platformShake.y == 0.0f, "the platform rests where it started");
        }
    }
}

static void test_close_attack(void) {
    static SharedPlayer player, target;
    static AiController brain;
    static _Alignas(16) u8 definition[64];

    player.actor.definition = (void *)definition;
    brain.player = (void *)&player;
    Test_Check(UpdateCloseAttack(&brain) == 1 && select_calls == 0, "no target picks no attack");
    Test_Check(Nav_CheckCloseAttackRoute(&brain) == 1, "no target checks no route");
    brain.target = (void *)&target;
    brain.mode = -1;
    Test_Check(Nav_CheckCloseAttackRoute(&brain) == 1, "no route node checks no distance");
    brain.state = 4;
    Test_Check(UpdateCloseAttack(&brain) == 1 && reselect_calls == 1 && select_calls == 0,
               "a close state reselects");
    brain.state = 0;
    Test_Check(UpdateCloseAttack(&brain) == 1 && select_calls == 1 && brain.combat == 3,
               "another state selects");
}

static void test_behaviour_bounds(void) {
    static const s32 states[] = {-1, 14, INT32_MAX, INT32_MIN};
    static AiController brain;

    for (size_t i = 0; i < sizeof states / sizeof *states; ++i) {
        brain.state = states[i];
        brain.handlerIndex = 0;
        handler_calls = 0;
        Nav_RunBehaviorHandler(&brain);
        Test_Check(brain.state == 0 && brain.handlerIndex == 0 && handler_calls == 1,
                   "a bad state restarts at zero");
    }
    brain.state = 12;
    for (int i = 0; i < 100; ++i) {
        Nav_RunBehaviorHandler(&brain);
        Test_Check(brain.handlerIndex >= 0 && brain.handlerIndex <= 1, "a one handler row wraps");
    }
}

static void test_combat_start(void) {
    static const s32 draws[] = {0, INT32_MAX};
    static SharedPlayer actor, owner;
    static AiController brain;

    actor.actor.behavior.animation = (void *)&owner;
    owner.aiController = (void *)&brain;
    for (size_t i = 0; i < sizeof draws / sizeof *draws; ++i) {
        random_draw = draws[i];
        Nav_InitRangedCombat(&actor);
        Test_Check(brain.timer >= 12 && brain.timer < 16 && brain.distance2E0 >= 360000 &&
                       brain.distance2E0 < 610000,
                   "ranged combat starts in range");
        Nav_InitCloseCombat(&actor);
        Test_Check(brain.timer >= 2 && brain.timer < 6 && brain.distance2E0 >= 10000 &&
                       brain.distance2E0 < 42400,
                   "close combat starts in range");
        Nav_InitVisiblePursuit(&actor);
        Test_Check(brain.timer >= 12 && brain.timer < 16 && brain.pattern >= 0 && brain.pattern < 2,
                   "pursuit starts in range");
    }
}

int main(void) {
    test_capture_distance();
    test_hit_timers();
    test_platform_rates();
    test_close_attack();
    test_behaviour_bounds();
    test_combat_start();
    return 0;
}
