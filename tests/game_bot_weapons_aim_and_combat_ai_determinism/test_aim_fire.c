/* SPDX-License-Identifier: GPL-3.0-or-later */
/* How a bot aims and when it pulls the trigger: the turn rate follows the angle left, the
 * difficulty tier narrows the aim jitter and the firing cone, a launched shot gets an arc that
 * reaches its target, and bursts are separated by pauses. */
#include "fixture.h"

extern f32 Nav_SteerTowardPoint(AiController *brain, CVector3 *target, f32 rate, f32 offset);
extern void Scaled_UpdateTargetPitch(AiController *brain);
extern f32 Scaled_UpdateDifficultyAimJitter(void *brain);
extern f32 Scaled_GetScaledAggression(AiController *brain);
extern f32 Scaled_ScaleCharacterSettingByDifficulty(AiController *brain);
extern f32 Scaled_GetScaledAttackRange(AiController *brain);
extern f32 Scaled_GetDifficultyEngagementAdjustment(AiController *brain);
extern s32 Nav_RefineBallisticAim(AiController *brain);
extern void Portal_DispatchActorBehavior(void *brain);
extern AiConfig g_actorBehaviorActionConfigs[];

#define DEGREES(angle) ((angle) * 0.017453294f)

static bool close_to(f32 value, f32 expected, f32 tolerance) {
    return fabsf(value - expected) <= tolerance;
}

/** Puts the target `angle` radians off the facing of a bot that looks along negative z. */
static void place_at_angle(int bot, f32 angle) {
    Bots_Place(bot, -sinf(angle) * 100.0f, -cosf(angle) * 100.0f);
}

/** The turn input a bot gives for a target some degrees off its facing. */
static f32 turn(f32 degrees, f32 offset) {
    Bots_Init(2, 0xA5, 1, HARD);
    place_at_angle(1, DEGREES(degrees));
    g_bot[0]->stick = 7.0f;
    Nav_SteerTowardPoint(g_brain[0], &g_bot[1]->actor.position0, 2.0f, DEGREES(offset));
    return g_bot[0]->stick;
}

static void test_turn_limits(void) {
    static const struct {
        f32 degrees, input;
    } bands[] = {{90, 1}, {45, 0.5f}, {20, 0.25f}, {7, 0.125f}, {3, 0.1f}, {1, 7}};
    for (size_t i = 0; i < sizeof bands / sizeof bands[0]; ++i) {
        Test_Check(turn(bands[i].degrees, 0) == bands[i].input, "the turn slows near the target");
        Test_Check(turn(-bands[i].degrees, 0) == (bands[i].input == 7 ? 7 : -bands[i].input),
                   "both directions turn alike");
    }
    Test_Check(turn(170, 20) == -1.0f, "an error past half a turn takes the short way round");

    Bots_Init(2, 0xA5, 1, HARD);
    place_at_angle(1, DEGREES(150));
    for (int i = 0; i < 100; ++i) {
        g_bot[0]->stick = 0.0f;
        Nav_SteerTowardPoint(g_brain[0], &g_bot[1]->actor.position0, 2.0f, 0.0f);
        Test_Check(fabsf(g_bot[0]->stick) <= 1.0f, "the turn input never passes full deflection");
        g_bot[0]->actor.yaw += g_bot[0]->stick * 0.1f;
    }
    /* The table arc cosine reads small angles a little low, so the 2 degree dead zone ends near
     * 2.25. */
    Test_Check(close_to(g_bot[0]->actor.yaw, DEGREES(150), DEGREES(2.5f)),
               "the bot comes to face it");
}

static void test_pitch(void) {
    Bots_Init(2, 0x5A, 1, HARD);
    g_brain[0]->speed[0] = 45.0f;
    g_brain[0]->speed[1] = 90.0f;
    Nav_SteerTowardPoint(g_brain[0], &g_bot[1]->actor.position0, 2.0f, 0.0f);
    Test_Check(close_to(g_bot[0]->pitchInput, -0.5f, 1e-4f), "half the pitch range for 45 degrees");
    g_bot[0]->weapon.behavior.fireMode = ALTERNATE;
    Nav_SteerTowardPoint(g_brain[0], &g_bot[1]->actor.position0, 2.0f, 0.0f);
    Test_Check(close_to(g_bot[0]->pitchInput, -1.0f, 1e-4f),
               "the alternate mode has its own pitch");

    /* Eye height is 100 for both, and the aim is 90 percent of the target's. */
    static const struct {
        f32 x, y, degrees;
    } cases[] = {{1000, 0, -0.573f}, {1000, 1000, 44.71f}, {0, 500, 90}, {0, -500, -90}};
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        Bots_Init(2, 0x5A, 1, HARD);
        g_bot[1]->actor.position0.x = cases[i].x;
        g_bot[1]->actor.position0.y = cases[i].y;
        Bots_Engage(0, 1);
        Scaled_UpdateTargetPitch(g_brain[0]);
        Test_Check(close_to(g_brain[0]->speed[0], cases[i].degrees, 0.01f) &&
                       g_brain[0]->speed[1] == g_brain[0]->speed[0],
                   "the aim pitch points at the target");
        /* A person on another machine has no camera on the host. */
        g_bot[1]->computerControlled = 0;
        g_bot[1]->view = nullptr;
        Scaled_UpdateTargetPitch(g_brain[0]);
        Test_Check(close_to(g_brain[0]->speed[0], cases[i].degrees, 0.01f),
                   "a bot aims at a person without a camera as at a bot");
    }
    g_brain[0]->target = nullptr;
    Scaled_UpdateTargetPitch(g_brain[0]);
    Test_Check(g_brain[0]->speed[0] == 0.0f, "without a target the aim is level");
}

/** The widest the random aim offset of one tier wanders. */
static f32 jitter(int difficulty, int fill) {
    f32 widest = 0.0f;
    Bots_Init(1, fill, 11, difficulty);
    for (int i = 0; i < 4000; ++i) {
        const f32 aim = Scaled_UpdateDifficultyAimJitter(g_brain[0]);
        widest = fmaxf(widest, fabsf(aim));
    }
    return widest;
}

static void test_tiers(void) {
    static const f32 limit[] = {1.2217305f, 0.8726647f, 0.5235988f};
    static const f32 scale[] = {0.9f, 1.0f, 1.1f};
    f32 widest[3];
    for (int tier = EASY; tier <= HARD; ++tier) {
        widest[tier] = jitter(tier, 0xA5);
        Test_Check(widest[tier] <= limit[tier] + 0.2618f, "the jitter stays inside its tier");
        Test_Check(close_to(Scaled_GetScaledAggression(g_brain[0]), 0.5f * scale[tier], 1e-5f) &&
                       close_to(Scaled_ScaleCharacterSettingByDifficulty(g_brain[0]),
                                0.5f * scale[tier], 1e-5f) &&
                       close_to(Scaled_GetScaledAttackRange(g_brain[0]), scale[tier], 1e-5f) &&
                       close_to(Scaled_GetDifficultyEngagementAdjustment(g_brain[0]),
                                0.5f * scale[tier], 1e-5f),
                   "each tier scales the character numbers");
    }
    Test_Check(widest[EASY] > widest[MEDIUM] && widest[MEDIUM] > widest[HARD],
               "a better tier aims steadier");
    Test_Check(jitter(MEDIUM, 0x5A) == widest[MEDIUM], "the jitter repeats from one seed");
}

/** How far the flight of a shot at a pitch passes from the target, in height. */
static f32 miss(f32 pitch, f32 distance, f32 height) {
    const f32 cosine = cosf(pitch * 0.0174532942f);
    const f32 flown = tanf(pitch * 0.0174532942f) * distance +
                      g_bots.gravity * distance * distance /
                          (2.0f * g_bots.speed * g_bots.speed * cosine * cosine);
    return fabsf(flown - height);
}

static void test_ballistic_arc(void) {
    static int resource;
    Bots_Init(2, 0xA5, 1, HARD);
    g_world.batchSlotPool.resource = (void *)&resource;
    g_bots.speed = 2000.0f;
    g_bots.gravity = -500.0f;
    g_bot[0]->selectedWeapon = 10;
    g_bot[1]->actor.position0.x = 1000.0f;
    g_bot[1]->actor.position0.y = 100.0f;
    Bots_Engage(0, 1);
    int steps = 1;
    while (!Nav_RefineBallisticAim(g_brain[0]) && steps < 30)
        ++steps;
    Test_Check(steps > 1 && steps <= 12, "the arc search ends within its step budget");
    Test_Check(miss(g_brain[0]->targetPitch, 1000.0f, 100.0f) <= 1.0f,
               "the arc reaches the target");

    g_bot[0]->selectedWeapon = 1;
    Test_Check(Nav_RefineBallisticAim(g_brain[0]) == 1, "a direct weapon needs no search");
    Test_Check(close_to(g_brain[0]->initialPitch, 5.71f, 0.01f),
               "it points straight at the target");
}

/** A bot that fires timed bursts of three at a target some radians off its facing. */
static void burst_setup(int difficulty, f32 angle) {
    Bots_Init(2, 0xA5, 5, difficulty);
    memset(g_actorBehaviorActionConfigs, 0, 22 * sizeof(AiConfig));
    g_actorBehaviorActionConfigs[0] = (AiConfig){.primaryDelayBase = 10,
                                                 .primaryDurationBase = 3,
                                                 .alternateCountdownBase = 1000,
                                                 .pulseChancePercent = 200};
    place_at_angle(1, angle);
    Bots_Engage(0, 1);
    g_brain[0]->actionDuration = 3;
}

/** One frame of the trigger: whether the bot fires, with the request consumed as the weapon
 * consumes it. */
static int trigger(void) {
    Portal_DispatchActorBehavior(g_brain[0]);
    const int fired = g_brain[0]->fireRequested;
    g_brain[0]->fireRequested = 0;
    return fired;
}

static void test_burst_gating(void) {
    burst_setup(MEDIUM, 0.0f);
    for (int frame = 0; frame < 70; ++frame)
        Test_Check(trigger() == (frame % 14 < 3), "three shots, one frame to reload, ten to wait");

    burst_setup(MEDIUM, 0.0f);
    g_bot[0]->jumpCooldown = 1.0f;
    for (int frame = 0; frame < 30; ++frame)
        Test_Check(!trigger(), "a bot that is down holds fire");

    /* The cone is 0.288, 0.262 and 0.236 radians from easy to hard. */
    for (int tier = EASY; tier <= HARD; ++tier) {
        burst_setup(tier, 0.25f);
        Test_Check(trigger() == (tier != HARD), "a hard bot waits for a truer aim");
        burst_setup(tier, 1.0f);
        Test_Check(!trigger(), "no tier fires wide of the target");
    }
}

int main(void) {
    test_turn_limits();
    test_pitch();
    test_tiers();
    test_ballistic_arc();
    test_burst_gating();
    puts("bot_ai_aim_fire: ok");
    return 0;
}
