/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Two seconds of the real player and weapon updates, at the authored step and at shorter ones. What a player counts on each
 * call follows the step or waits for an authored frame, so both runs give the same play. The scene, the collision world
 * and the menus around a player are stand ins. */
#include "COMMON/FIXED_STEP.H"

#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/PLAYER_ACTION_STATE.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WEAPON_RECORD.H"
#include "test_check.h"

#include <math.h>
#include <string.h>

extern float g_frameElapsedTime;
extern void Player_UpdateBodyMovementAndActions(SharedPlayer *player);
extern void Player_UpdateSwimmingState(SharedPlayer *player, struct LevelActor *body, f32 frameStep);
extern void Playerai_UpdateMountedMovement(SharedPlayer *player, LevelActor *body, f32 frameStep);
extern void Weaponai_UpdateAnimatedFiringMode(LevelActor *weapon, struct Dest *behavior);
extern u32 g_gameFrameCounter;
extern void Playerai_SetInheritedMotionFlags(void *player, void *source, s32 enabled, f32 frameStep);
extern ActorStateCallback Weaponai_DecaySpinAndActivateEffect;

/* What a player stands in while its body and its weapon run. */
#define QUIET(symbol) \
    int quiet_##symbol(void) __asm__("__wrap_" #symbol); \
    int quiet_##symbol(void) { return 0; }
QUIET(Cinema_IsSequenceInWindow)
QUIET(Portal_UpdateActorCurrentNode)
QUIET(InstHdr_GetActorMotionState)
QUIET(Scene_UpdateMovementTriggers)
QUIET(G_LevelThingsKill)
QUIET(G_EffectMix)
QUIET(Player_UpdatePlayerEffectLights)
QUIET(Playerai_UpdateModelBlend)
QUIET(TeamSelect_UpdateDraftPanel)
QUIET(ItemMenu_UpdateToggleMenu)
QUIET(ContPad_PlaceController)
QUIET(Scene_ChangeInstanceModel)
QUIET(Gobjinst_UpdateActorGroundRotation)
QUIET(use_hd_weapon_models)
QUIET(use_hd_actor_weapon_models)
QUIET(Weaponai_TryRequestFiringState)
QUIET(Actor_RequestActorState)
QUIET(Player_UpdateViewAngles)
QUIET(Player_UpdateGroundThrustAndBoost)
void *quiet_model_entry(void *actor) __asm__("__wrap_InstHdr_FindActorModelEntry");
void *quiet_model_entry(void *actor) { return (void)actor, nullptr; }

static int hits; /* the damage a player has taken */
void count_damage(void *player, void *attacker, s32 amount, s32 flags, s32 kind) __asm__("__wrap_Player_ApplyPlayerDamage");
void count_damage(void *player, void *attacker, s32 amount, s32 flags, s32 kind) {
    (void)player, (void)attacker, (void)amount, (void)flags, (void)kind;
    ++hits;
}

enum { STATES = 48, WEAPON = 1, SECONDS = 2, AUTHORED_FRAMES = SECONDS * 30, EFFECTS = 3 };
enum { SPEND, BURST, FLASH }; /* the effect that spends rounds, the one that rises and the one that fades */

/* The shorter steps every run is compared at, as shares of the authored one. */
static const f32 SHORTER[] = {GAME_AUTHORED_STEP / 2.0f, GAME_AUTHORED_STEP / 4.0f};
enum { RATES = sizeof SHORTER / sizeof SHORTER[0] };

static SharedPlayer players[EFFECTS];
static Shared_PlayerSettingsRecord records[EFFECTS];
static struct ActionState states[STATES];
static WeaponRecord weapon;
static const ActorStateTable weapon_states;
static _Alignas(16) u8 definition[512];

static void run_state(SharedPlayer *player, LevelActor *body, f32 frameStep) {
    (void)player, (void)body, (void)frameStep;
}

static void reset(void) {
    static CCollisionInfo2_t collision;
    memset(players, 0, sizeof players);
    memset(records, 0, sizeof records);
    memset(&weapon, 0, sizeof weapon);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    for (int i = 0; i < STATES; ++i) states[i] = (struct ActionState){.update = run_state, .collisionInfo = &collision};
    weapon.states = &weapon_states;
    weapon.draw = Weaponai_DecaySpinAndActivateEffect;
    g_weaponInfoByType[WEAPON] = &weapon;
    for (int i = 0; i < EFFECTS; ++i) {
        SharedPlayer *player = &players[i];
        player->record = &records[i];
        player->actor.kind = 1;
        player->actor.definition = definition;
        player->weapon.behavior.animation = player;
        player->selectedWeapon = player->requestedWeapon = WEAPON;
        player->actionState = 1;
        player->health = 100;
        player->movementSpeed = 1.0f;
        player->forceMarkerCounter = 100;
    }
    players[SPEND].fxFlags = 0x10000;
    players[SPEND].fxTime = 100.0f;
    players[SPEND].ammo[1] = 100;
    players[BURST].fxFlags = 0x20;
    players[BURST].fxStage = 3;
    players[BURST].fxSpeed = 5.0f;
    players[FLASH].fxFlags = 1;
    players[FLASH].fxTime = 1000.0f;
    players[FLASH].fxLevel = 255.0f;
    players[FLASH].rightAxisValue = 1.0f;
}

/** The steps that one authored frame takes at a step length. */
static int steps_of(f32 step) {
    return (int)(GAME_AUTHORED_STEP / step);
}

static void start_step(f32 step) {
    g_frameElapsedTime = step;
    g_tickSeconds = (double)Game_StepSeconds(step);
}

static bool close_to(f32 a, f32 b) {
    return fabsf(a - b) <= 0.01f * fabsf(a);
}

typedef struct RateSample {
    f32 bob, strength, fx_time[EFFECTS], level;
    s32 rounds, markers;
} RateSample;

static void run_bodies(f32 step, RateSample seen[AUTHORED_FRAMES]) {
    reset();
    for (int frame = 0; frame < AUTHORED_FRAMES; ++frame) {
        for (int k = 0; k < steps_of(step); ++k) {
            start_step(step);
            for (int i = 0; i < EFFECTS; ++i) {
                players[i].character = states; /* the update puts the table of the game back */
                Player_UpdateBodyMovementAndActions(&players[i]);
            }
        }
        seen[frame] = (RateSample){.bob = players[SPEND].bobSpeed, .strength = players[SPEND].bobStrength,
                             .level = players[FLASH].fxLevel, .rounds = players[SPEND].ammo[1],
                             .markers = players[SPEND].forceMarkerCounter};
        for (int i = 0; i < EFFECTS; ++i) seen[frame].fx_time[i] = players[i].fxTime;
    }
}

static void test_bodies(void) {
    static RateSample slow[AUTHORED_FRAMES], fast[AUTHORED_FRAMES];
    run_bodies(GAME_AUTHORED_STEP, slow);
    for (int rate = 0; rate < RATES; ++rate) {
    run_bodies(SHORTER[rate], fast);
    for (int frame = 0; frame < AUTHORED_FRAMES; ++frame) {
        Test_Check(close_to(slow[frame].bob, fast[frame].bob) && close_to(slow[frame].strength, fast[frame].strength),
                   "the bob builds at the same pace");
        for (int i = 0; i < EFFECTS; ++i)
            Test_Check(close_to(slow[frame].fx_time[i], fast[frame].fx_time[i]), "an effect lasts the same time");
        Test_Check(close_to(slow[frame].level, fast[frame].level), "a flash fades at the same pace");
        Test_Check(slow[frame].rounds == fast[frame].rounds, "an effect spends the same rounds");
        Test_Check(slow[frame].markers == fast[frame].markers, "the marker drains alike");
    }
    }
    const RateSample *end = &slow[AUTHORED_FRAMES - 1];
    Test_Check(end->rounds == 100 - AUTHORED_FRAMES && end->markers == 0, "one round a frame, and the marker is spent");
    Test_Check(end->fx_time[BURST] == 300.0f && end->level == 255.0f - AUTHORED_FRAMES, "the effects ran");
    Test_Check(end->bob > 1.0f, "the bob grew");
}

static f32 run_spin(f32 step, f32 seen[AUTHORED_FRAMES]) {
    reset();
    SharedPlayer *player = &players[0];
    LevelActor *held = &player->weapon;
    player->spin = 1.0f;
    held->behavior.fireMode = 2;
    for (int frame = 0; frame < AUTHORED_FRAMES; ++frame) {
        if (frame == AUTHORED_FRAMES / 2) held->behavior.fireMode = 1;
        for (int k = 0; k < steps_of(step); ++k) {
            const s32 shown = player->spinFrame;
            start_step(step);
            Weaponai_UpdateAnimatedFiringMode(held, &held->behavior);
            Test_Check(k == steps_of(step) - 1 || player->spinFrame == shown, "the barrel turns once a thirtieth of a second");
            Test_Check(player->spinFrame >= 0 && player->spinFrame < 8, "the barrel frame stays in range");
            Test_Check(player->spinStep == (s32)player->spin && player->spinBuild == g_gameFrameCounter,
                       "the turn and its frame are noted for the draw");
        }
        seen[frame] = player->spin;
    }
    return player->spin;
}

static void test_spin(void) {
    static f32 slow[AUTHORED_FRAMES], fast[AUTHORED_FRAMES];
    Test_Check(run_spin(GAME_AUTHORED_STEP, slow) == 1.0f, "the spin winds down");
    for (int rate = 0; rate < RATES; ++rate) {
        (void)run_spin(SHORTER[rate], fast);
        for (int frame = 0; frame < AUTHORED_FRAMES; ++frame)
            Test_Check(close_to(slow[frame], fast[frame]), "the barrel winds at the same pace");
    }
}

static f32 run_ride(f32 step, f32 seen[AUTHORED_FRAMES]) {
    static LevelActor mount;
    reset();
    memset(&mount, 0, sizeof mount);
    mount.behavior.state = 46;
    SharedPlayer *player = &players[0];
    player->mount = &mount;
    player->movementSpeed = 10.0f;
    for (int frame = 0; frame < AUTHORED_FRAMES; ++frame) {
        for (int k = 0; k < steps_of(step); ++k) {
            start_step(step);
            Playerai_UpdateMountedMovement(player, &player->actor, step);
        }
        seen[frame] = player->bump;
    }
    return player->bump;
}

static f32 run_climb(f32 step, f32 seen[AUTHORED_FRAMES]) {
    reset();
    SharedPlayer *player = &players[0];
    player->actor.motionState = 0x100;
    player->stick = 0.2f;
    player->character = states;
    for (int frame = 0; frame < AUTHORED_FRAMES; ++frame) {
        for (int k = 0; k < steps_of(step); ++k) {
            start_step(step);
            Player_UpdateSwimmingState(player, &player->actor, step);
        }
        seen[frame] = player->turnAccumulator;
    }
    return player->turnAccumulator;
}

static void test_motion(void) {
    static f32 slow[AUTHORED_FRAMES], fast[AUTHORED_FRAMES];
    Test_Check(run_ride(GAME_AUTHORED_STEP, slow) == 200.0f, "the ride bumps once");
    for (int rate = 0; rate < RATES; ++rate) {
        (void)run_ride(SHORTER[rate], fast);
        for (int frame = 0; frame < AUTHORED_FRAMES; ++frame)
            Test_Check(close_to(slow[frame], fast[frame]), "a ride bumps at the same pace");
    }

    const f32 turned = run_climb(GAME_AUTHORED_STEP, slow);
    Test_Check(turned > 0.5f && turned < 1.0f, "a climb turns short of its limit");
    for (int rate = 0; rate < RATES; ++rate) {
        (void)run_climb(SHORTER[rate], fast);
        for (int frame = 0; frame < AUTHORED_FRAMES; ++frame)
            Test_Check(close_to(slow[frame], fast[frame]), "a climb turns at the same pace");
    }
}

/** Runs a ride, or a climb, for one authored frame of the player, while each step of the world stays a whole one. */
static f32 run_own_step(bool climbs, int steps) {
    static LevelActor mount;
    const f32 own = GAME_AUTHORED_STEP / (f32)steps;
    reset();
    SharedPlayer *player = &players[0];
    mount.behavior.state = 46;
    player->mount = &mount;
    player->movementSpeed = 10.0f;
    player->actor.motionState = 0x100;
    player->stick = 0.2f;
    player->character = states;
    start_step(GAME_AUTHORED_STEP);
    for (int k = 0; k < steps; ++k) {
        if (climbs)
            Player_UpdateSwimmingState(player, &player->actor, own);
        else
            Playerai_UpdateMountedMovement(player, &player->actor, own);
    }
    return climbs ? player->turnAccumulator : player->bump;
}

/** A slowed rider and climber cover in four steps of the world what another covers in one. */
static void test_own_step(void) {
    const f32 bump = run_own_step(false, 1), turn = run_own_step(true, 1);
    Test_Check(bump > 0.0f && close_to(bump, run_own_step(false, 4)), "a slowed ride bumps at its own pace");
    Test_Check(turn > 0.0f && close_to(turn, run_own_step(true, 4)), "a slowed climb turns at its own pace");
}

/** A fighter under water takes its first damage after twenty seconds, which is 300 units of game time. */
static void check_drowning(f32 step) {
    static LevelActor water;
    reset();
    water.motionState = 0x1000;
    hits = 0;
    int calls = 0;
    while (hits == 0 && calls < 4000) {
        Playerai_SetInheritedMotionFlags(&players[0], &water, 1, step);
        ++calls;
    }
    Test_Check(hits == 1 && fabsf((f32)calls * step - 300.0f) <= step, "drowning starts after twenty seconds");
    water.motionState = 1;
    Playerai_SetInheritedMotionFlags(&players[0], &water, 1, step);
    Test_Check(players[0].surfaced == 0.0f, "air ends it");
}

int main(void) {
    test_bodies();
    test_spin();
    test_motion();
    test_own_step();
    check_drowning(GAME_AUTHORED_STEP);
    for (int rate = 0; rate < RATES; ++rate) check_drowning(SHORTER[rate]);
    puts("player_step_rate: ok");
    return 0;
}
