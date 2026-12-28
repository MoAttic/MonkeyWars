/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Player motion states, profile fields, actor state requests and sound handles at their boundaries,
 * with the frame step of a 1 Hz, a 37 Hz and a 984 Hz tick. */
#include "COMMON/AIPROFILE.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/INTEGERSTATE244.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/PLAYER_ACTION_STATE.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/WORLD.H"
#include "PORT/AWARDS.H"
#include "PORT/GAME_AUDIO.H"
#include "PORT/GAME_OPTIONS.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"
#include "WEAPONS/PLAYER_MOVEMENT_INTERFACES.H"
#include "qcommon/com_rng.h"
#include "sys/sys_engine.h"
#include "test_check.h"

#include <limits.h>
#include <math.h>
#include <string.h>

extern s32 Playerai_TryEnterMotionFlagState(void *player, void *bodyActor);
extern s32 Player_TryStartJump(void *player, LevelActor *actor);
extern void Player_UpdateWadingState(SharedPlayer *player, LevelActor *body, float frameStep);
extern void Player_UpdateFloatingState(SharedPlayer *player, LevelActor *body, float frameStep);
extern void Player_UpdateFloatPose(struct SharedPlayer *player, LevelActor *actor, float frameStep);
extern void Player_UpdateSwimmingState(SharedPlayer *player, struct LevelActor *body, float frameStep);
extern void Player_InitializeProfile(void *profile);
extern void Player_InitializeProfiles(void);
extern s32 Player_GetLevelProgress(Profile *profile, s32 index);
extern void Player_SetProfileSlotValue(Profile *profile, int index, char value);
extern void Player_IncrementLevelProgress(Profile *profile, int index);
extern void Player_SetProfileValue15(void *profile, unsigned char value);
extern int Player_AddFiftyToProfileValue15(void *profile);
extern unsigned char Player_GetProfileValue15(Profile *profile);
extern void Player_SetProfileProgress(void *profile, int progress);
extern void Player_AdvanceProfileProgress(void *profile);
extern unsigned int Player_GetProfileProgress(Profile *profile);
extern s32 Player_HasProfileUnlockFlag(u8 *profile, s32 index);

enum { FROZEN_ROUND = 2, IDLE = 2, MOVING = 3, GROUNDED = 4, JUMP = 5, SWIM_POSE = 13 };
enum {
    IN_WATER = 0x100,
    IN_DEEP = 0x1000,
    IN_SHALLOWS = 0x2000,
    BUOYANT = 0x20000,
    FALLING = 0x40000
};

/* Game frames a second. The game itself always builds 30; the others stress the step. */
static const float rates[] = {1.0f, 30.0f, 37.0f, 984.0f};
static SharedPlayer player;
static Shared_PlayerSettingsRecord settings;
static ControllerProfile pad;
static AiController brain;
static _Alignas(16) u8 definition[1024];

static void reset(float hz) {
    memset(&player, 0, sizeof player);
    memset(&settings, 0, sizeof settings);
    memset(&pad, 0, sizeof pad);
    memset(&brain, 0, sizeof brain);
    memset(definition, 0, sizeof definition);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&g_world, 0, sizeof g_world);
    g_frameElapsedTime = (float)GAME_TIME_UNITS_PER_SECOND / hz;
    player.record = &settings;
    player.controller = &pad;
    player.aiController = &brain;
    player.character = g_playerActionStateHandlers;
    player.actor.definition = player.weapon.definition = definition;
    player.weapon.behavior.animation = &player;
    player.actionState = IDLE;
}

static void check_finite(const char *what) {
    Test_Check(isfinite(player.movementSpeed) && isfinite(player.sideSpeed) &&
                   isfinite(player.pitch) && isfinite(player.movementPosition.x) &&
                   isfinite(player.movementPosition.y) && isfinite(player.movementPosition.z) &&
                   isfinite(player.actor.position1.y),
               what);
}

static void test_transitions(void) {
    static const s16 blocked[] = {13, 14, 19, 20, 21};
    for (int i = 0; i < 5; ++i) {
        reset(37.0f);
        player.actionState = blocked[i];
        player.actor.motionState = BUOYANT;
        Test_Check(!Playerai_TryEnterMotionFlagState(&player, &player.actor) &&
                       player.actionState == blocked[i],
                   "a blocked state does not start floating");
    }
    reset(37.0f);
    Test_Check(!Playerai_TryEnterMotionFlagState(&player, &player.actor),
               "no water flag, no float");
    player.actor.motionState = BUOYANT;
    player.movementSpeed = 8.0f;
    player.stateTime = 99.0f;
    Test_Check(Playerai_TryEnterMotionFlagState(&player, &player.actor) &&
                   player.actionState == SWIM_POSE,
               "the water flag starts floating");
    Test_Check(player.movementSpeed == 4.0f && player.stateTime == 0.0f &&
                   player.previousActionState == IDLE,
               "entering damps the motion and restarts the state clock");

    /* A jump needs every gate open. */
    for (int gate = 0; gate <= 5; ++gate) {
        reset(37.0f);
        ((ActorDefinitionHeader *)definition)->flags = gate == 1 ? 0 : 2;
        player.actionFlags = 0x10;
        player.zoomed = gate == 2;
        player.jumpDelay = gate == 3 ? 1.0e9f : 0.0f;
        player.actor.motionState = gate == 4 ? FALLING : 0;
        player.jumpCooldown = gate == 5 ? 0.001f : 0.0f;
        Test_Check(Player_TryStartJump(&player, &player.actor) == (gate == 0),
                   "one closed gate refuses the jump");
        Test_Check(player.actionState == (gate == 0 ? JUMP : IDLE),
                   "a refused jump keeps the state");
    }
}

static void test_landing(void) {
    reset(37.0f);
    player.movementSpeed = -10.0f;
    player.actor.position1.y = -1.0e30f;
    Player_AbsorbImpact(&player, &player.actor);
    Test_Check(player.movementSpeed == -5.0f && player.actor.position1.y > -51.3f &&
                   player.actor.position1.y < -51.1f,
               "a hard landing keeps the least vertical speed");
    player.actor.position1.y = 100.0f;
    Player_AbsorbImpact(&player, &player.actor);
    Test_Check(player.actor.position1.y == 75.0f, "a rising body is only damped");
}

static void test_float_pose(float hz) {
    reset(hz);
    player.actionState = SWIM_POSE;
    player.stateTime = 2.0f;
    Player_UpdateFloatPose(&player, &player.actor, g_frameElapsedTime);
    Test_Check(player.actionState == SWIM_POSE, "the pose lasts through its shortest time");
    player.stateTime = 2.001f;
    player.actor.motionState = BUOYANT;
    Player_UpdateFloatPose(&player, &player.actor, g_frameElapsedTime);
    Test_Check(player.actionState == SWIM_POSE, "the pose lasts in the water");
    player.actor.motionState = 0;
    Player_UpdateFloatPose(&player, &player.actor, g_frameElapsedTime);
    Test_Check(player.actionState == MOVING, "out of the water the pose ends");
    check_finite("the float pose stays finite");
}

/** Counts the ticks until the stroke clock of floating or wading restarts, which is `frames` of
 * game time. */
static void stroke_period(void (*step)(SharedPlayer *, LevelActor *, float), s32 water, float frames,
                          float hz) {
    reset(hz);
    int ticks = 0;
    float before = 0.0f;
    do {
        before = player.soundTime;
        player.verticalSpeed = 6.0f;
        player.actor.motionState = water;
        step(&player, &player.actor, g_frameElapsedTime);
        ++ticks;
    } while (player.soundTime >= before + g_frameElapsedTime * 0.5f && ticks < 5000);
    const float passed = (float)ticks * g_frameElapsedTime;
    Test_Check(passed >= frames - 0.1f && passed <= frames + g_frameElapsedTime + 0.1f,
               "a stroke per period at any rate");
    Test_Check(player.soundTime >= 0.0f && player.soundTime < 15.0f,
               "the stroke clock restarts low");
}

static void test_water(float hz) {
    reset(hz);
    player.actor.motionState = IN_DEEP;
    player.stateTime = 100.0f;
    Player_UpdateFloatingState(&player, &player.actor, g_frameElapsedTime);
    Test_Check(player.actionState == 11, "a still body floats at rest");
    player.verticalSpeed = -0.5f;
    Player_UpdateFloatingState(&player, &player.actor, g_frameElapsedTime);
    Test_Check(player.actionState == 12, "a moving body floats in motion");
    player.actor.motionState = 0;
    player.stateTime = 2.0f;
    Player_UpdateFloatingState(&player, &player.actor, g_frameElapsedTime);
    Test_Check(player.actionState == 12, "floating lasts through two frames");
    player.stateTime = 2.001f;
    Player_UpdateFloatingState(&player, &player.actor, g_frameElapsedTime);
    Test_Check(player.actionState == 10, "then a dry body wades");
    check_finite("floating stays finite");

    reset(hz);
    Player_UpdateWadingState(&player, &player.actor, g_frameElapsedTime);
    Test_Check(player.actionState == MOVING, "wading ends outside the shallows");
    reset(hz);
    player.actor.motionState = IN_SHALLOWS;
    player.pitch = -1.5f;
    player.liftInput = 1.0f;
    Player_UpdateWadingState(&player, &player.actor, g_frameElapsedTime);
    Test_Check(player.actionState == 9 || player.actionState == 10,
               "wading goes on in the shallows");
    check_finite("wading stays finite");

    stroke_period(Player_UpdateFloatingState, IN_DEEP, 45.0f, hz);
    stroke_period(Player_UpdateWadingState, IN_SHALLOWS, 11.25f, hz);

    reset(hz);
    player.pitch = 3.0f;
    Player_UpdateSwimmingState(&player, &player.actor, g_frameElapsedTime);
    Test_Check(player.actionState == JUMP && player.pitch == 0.0f,
               "a swimmer out of the water jumps out");

    reset(hz);
    for (int i = 0; i < 200; ++i) {
        player.actor.motionState = IN_WATER;
        player.liftInput = i < 100 ? 1.0f : -1.0f;
        player.strafe = 1.0f;
        player.stick = 1.0e6f;
        player.pitchInput = -1.0e6f;
        player.stateTime += g_frameElapsedTime;
        Player_UpdateSwimmingState(&player, &player.actor, g_frameElapsedTime);
        check_finite("swimming under huge inputs stays finite");
        Test_Check(fabsf(player.turnAccumulator) < 100.0f && fabsf(player.pitch) < 100.0f,
                   "turn and pitch are bounded");
    }
}

static void test_profile(void) {
    Profile profile, saved;
    static const s32 outside[] = {INT_MIN, -1, 11, 16, 19, INT_MAX};
    Player_InitializeProfile(&profile);
    Test_Check(Player_GetProfileProgress(&profile) == 0 && profile.player == -1,
               "a new profile is empty and unseated");
    Test_Check(Player_GetLevelProgress(&profile, 0) == 2 &&
                   Player_GetLevelProgress(&profile, 18) == 2,
               "a new profile starts its levels at two");
    memcpy(&saved, &profile, sizeof profile);
    for (int i = 0; i < 6; ++i) {
        Player_SetProfileSlotValue(&profile, outside[i], 99);
        Player_IncrementLevelProgress(&profile, outside[i]);
        Test_Check(Player_GetLevelProgress(&profile, outside[i]) == 2,
                   "an unknown level reads the default");
    }
    Test_Check(memcmp((const u8 *)&saved, (const u8 *)&profile, sizeof profile) == 0,
               "an unknown level writes nothing");
    Player_IncrementLevelProgress(&profile, 17);
    Test_Check(Player_GetLevelProgress(&profile, 17) == 3 &&
                   Player_GetLevelProgress(&profile, 18) == 2,
               "levels seventeen and eighteen are apart");

    Player_SetProfileValue15(&profile, 250);
    Test_Check(Player_AddFiftyToProfileValue15(&profile) == 255 &&
                   Player_GetProfileValue15(&profile) == 255,
               "the bonus stops at the most its byte holds");
    Player_SetProfileProgress(&profile, -1);
    Player_AdvanceProfileProgress(&profile);
    Test_Check(Player_GetProfileProgress(&profile) == 0x4ff, "progress wraps through zero");
    Test_Check(Player_HasProfileUnlockFlag((u8 *)&profile, 16) &&
                   Player_HasProfileUnlockFlag(NULL, 17),
               "the two built in unlocks are always open");

    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    Player_InitializeProfiles();
    Test_Check(!Award_Get(0, AWARD_UNLOCK, 0), "an unseated profile reads no award");
    g_localPlayerProfiles[0].player = 0;
    Test_Check(Award_Get(0, AWARD_UNLOCK, 0), "a seated profile reads its starting unlock");
    static const int hostile[][3] = {{-1, AWARD_UNLOCK, 0},
                                     {INT_MIN, AWARD_BADGE, 0},
                                     {INT_MAX, AWARD_ICON, 0},
                                     {0, AWARD_BADGE, -1},
                                     {0, AWARD_BADGE, 36},
                                     {0, AWARD_MEDAL, 14},
                                     {0, AWARD_ICON, INT_MAX},
                                     {0, AWARD_UNLOCK, 32},
                                     {0, -1, 0},
                                     {0, 99, 0}};
    memcpy(&saved, &g_localPlayerProfiles[0], sizeof saved);
    for (int i = 0; i < 10; ++i) {
        Award_Set(hostile[i][0], hostile[i][1], hostile[i][2], 1);
        Test_Check(!Award_Get(hostile[i][0], hostile[i][1], hostile[i][2]),
                   "a hostile award reads as not held");
    }
    Test_Check(memcmp((const u8 *)&saved, (const u8 *)&g_localPlayerProfiles[0], sizeof saved) == 0,
               "a hostile award writes nothing");
}

static void test_state_requests(void) {
    static const s32 unknown[] = {INT_MIN, -1000, -2, -1, 100, 9999, INT_MAX};
    struct Dest *state = &player.weapon.behavior;
    reset(37.0f);
    state->table = g_weaponInfoByType[0]->states;
    Test_Check(Actor_RequestActorState(&player.weapon, state, IDLE), "a known state is taken");
    const void *entry = state->entry;
    for (int i = 0; i < 7; ++i) {
        Test_Check(!Actor_RequestActorState(&player.weapon, state, unknown[i]),
                   "an unknown state is refused");
        Test_Check(state->entry == entry && state->requestedState != unknown[i],
                   "a refusal keeps the running entry");
        Test_Check(Actor_RequestActorState(&player.weapon, state, IDLE) && state->state == IDLE,
                   "a known state recovers from a refusal");
        entry = state->entry;
    }
    g_world.mode = FROZEN_ROUND;
    Test_Check(Actor_RequestActorState(&player.weapon, state, GROUNDED) && state->state == IDLE &&
                   state->entry == entry,
               "a frozen round answers yes and changes nothing");
}

/** Sound ids and handles that name nothing are dropped, with no voice kept. */
static void test_sound_handles(void) {
    const CVector3 far_away = {1.0e30f, -1.0e30f, 0.0f};
    Test_Check(G_SoundFlat(UINT32_MAX) == 0 && G_SoundAt(0, far_away, -1) == 0,
               "an unknown cue starts no voice");
    Test_Check(!G_SoundPlaying(UINT32_MAX) && !G_SoundPlaying(0), "and none is playing");
    G_SoundStop(0);
    G_SoundStop(UINT32_MAX);
    G_SoundStopOwner(-1);
    G_SoundStopExcept(INTPTR_MIN);
    G_SoundStopAll();
}

int main(void) {
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine && Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK,
               "the options the states read");
    Sys_EngineBind(engine);
    Com_RngReseed(7); /* the stroke clock of a float restarts at a random value */
    test_transitions();
    test_landing();
    for (int i = 0; i < 4; ++i) {
        test_float_pose(rates[i]);
        test_water(rates[i]);
    }
    test_profile();
    test_state_requests();
    test_sound_handles();
    Sys_EngineBind(nullptr);
    motech_engine_destroy(engine);
    puts("player_motion_and_state_edges: ok");
    return 0;
}
