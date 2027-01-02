/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Each player runs at a pace of its own. Two players take turns through the real body and weapon updates of the game: slow
 * motion, haste and a stun of one reach neither the other nor the step of the world. The scene, the collision world and the
 * menus around a player are stand ins. */
#include "COMMON/PLAYER_TIME_SCALE.H"

#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/PLAYER_ACTION_STATE.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WEAPON_RECORD.H"
#include "test_check.h"

#include <string.h>

extern float g_frameElapsedTime;
extern void Player_UpdateBodyMovementAndActions(SharedPlayer *player);
extern void Weaponai_UpdateCallbacksAndTimers(LevelActor *weapon, struct Dest *behavior);
extern void Weaponai_UpdateAnimatedFiringMode(LevelActor *weapon, struct Dest *behavior);
extern void Playerai_ApplyPeriodicDamage(void *player, s32 period, s32 kind);
extern void Playerai_DrawAimHud(SharedPlayer *player, void *view);
extern void Playerai_StopInactivePlayerSounds(char *pool);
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
QUIET(Playerai_UpdateHeldWeaponModel)
QUIET(Actor_RequestActorState)
QUIET(use_hd_weapon_models)
QUIET(use_hd_actor_weapon_models)
QUIET(Playerai_MoveAttachedSounds)
QUIET(Weaponai_TryRequestFiringState)
void *quiet_model_entry(void *actor) __asm__("__wrap_InstHdr_FindActorModelEntry");
void *quiet_model_entry(void *actor) { return (void)actor, nullptr; }

static f32 animated; /* the step the clip of the last held weapon took */
void note_clip(LevelActor *actor, f32 step) __asm__("__wrap_Gobjinst_UpdateActorRootDisplacement");
void note_clip(LevelActor *actor, f32 step) { (void)actor, animated = step; }

enum { STATES = 48, WEAPON = 1, SPINNING = 1 };
static f32 WORLD; /* the step of the world at the tick rate under test */
static const f32 LONG = 1000.0f; /* a countdown that outlasts every test */

static SharedPlayer players[2];
static Shared_PlayerSettingsRecord records[2];
static struct ActionState states[STATES];
static WeaponRecord weapon;
static const ActorStateTable weapon_states;
static _Alignas(16) u8 definition[512];
static u32 stunned_at; /* the flags a state sets in the middle of its own step */
static f32 stepped; /* the step the last state update took */

static void run_state(SharedPlayer *player, LevelActor *body, f32 frameStep) {
    Test_Check(body == &player->actor, "a state runs on the body of its player");
    Test_Check(g_frameElapsedTime == WORLD, "a state sees the step of the world as it is");
    player->fxFlags |= stunned_at;
    stepped = frameStep;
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
    for (int i = 0; i < 2; ++i) {
        SharedPlayer *player = &players[i];
        player->record = &records[i];
        player->actor.kind = 1;
        player->actor.definition = definition;
        player->weapon.behavior.animation = player;
        player->selectedWeapon = player->requestedWeapon = WEAPON;
        player->actionState = 1;
        player->health = 100;
        player->shield = player->lift = player->powerupCountdown = player->glowDuration = 100.0f;
        player->fxTime = LONG;
        player->movementSpeed = 1.0f;
        player->weapon.behavior.charge = 1.0f;
        player->weapon.behavior.chargeLevel = player->weapon.behavior.chargeReserve = 100.0f;
        player->weapon.behavior.state = SPINNING;
    }
    stunned_at = 0;
    g_frameElapsedTime = WORLD;
}

/** Runs one body for a frame and returns the step it took. */
static f32 run_body(SharedPlayer *player) {
    player->character = states; /* the update puts the table of the game back */
    stepped = -1.0f;
    Player_UpdateBodyMovementAndActions(player);
    Test_Check(g_frameElapsedTime == WORLD, "a body leaves the step of the world alone");
    return stepped;
}

/** The first player goes first, at its own pace, and the second must take the whole step of the world. */
static void check_isolated(f32 scale, const char *pace) {
    const f32 own = WORLD * scale;
    Test_Check(run_body(&players[0]) == own, pace);
    Test_Check(run_body(&players[1]) == WORLD, "the other player keeps its pace");
    const SharedPlayer *first = &players[0], *second = &players[1];
    Test_Check(first->stateTime == own && second->stateTime == WORLD, "each state clock runs at the pace of its player");
    Test_Check(first->movementTimeScale == own && second->movementTimeScale == WORLD, "each moves at its own pace");
    Test_Check(first->bobSpeed == 0.021000001579523087f * Game_StepScale(own) &&
                   second->bobSpeed == 0.021000001579523087f * Game_StepScale(WORLD), "each view bobs at its own pace");
    Test_Check(first->shield == 100.0f - own && second->shield == 100.0f - WORLD, "each shield runs out at its own pace");
    Test_Check(first->lift == 100.0f - own && second->lift == 100.0f - WORLD, "and so does each lift");
    Test_Check(first->powerupCountdown == 100.0f - own && second->powerupCountdown == 100.0f - WORLD, "and each power");
    Test_Check(first->glowDuration == second->glowDuration && first->glowDuration == 100.0f - WORLD,
               "the glow of a player counts the time of the world");
}

static void test_scale(void) {
    static SharedPlayer player;
    Test_Check(Player_TimeScale(&player) == 1.0f, "a player runs at the pace of the world");
    player.timeScale = 0.6f;
    Test_Check(Player_TimeScale(&player) == 0.6f, "a stun sets the pace");
    player.fxFlags = PLAYER_FX_HASTE;
    Test_Check(Player_TimeScale(&player) == 1.33333337f, "haste wins over a stun");
    player.fxFlags |= PLAYER_FX_SLOWMO;
    Test_Check(Player_TimeScale(&player) == 0.25f, "slow motion wins over haste");
    player.timeScale = -1.0f;
    player.fxFlags = 0x5F7F; /* every other effect */
    Test_Check(Player_TimeScale(&player) == 1.0f, "no other effect changes the pace");
    Test_Check(PLAYER_FX_SLOWMO == 0x2000u && PLAYER_FX_HASTE == 0x80u, "the flags keep their bits");
}

static void test_bodies(void) {
    reset();
    check_isolated(1.0f, "a plain player takes the whole step");

    reset();
    players[0].fxFlags = PLAYER_FX_SLOWMO;
    players[0].timeScaleCountdown = LONG;
    players[0].jumpCooldown = players[1].jumpCooldown = LONG;
    check_isolated(0.25f, "a slowed player takes a quarter of the step");
    Test_Check(players[0].timeScaleCountdown == LONG - WORLD, "slow motion itself lasts in the time of the world");
    Test_Check(players[0].jumpCooldown == LONG - WORLD && players[1].jumpCooldown == LONG - WORLD,
               "and holds no freeze on a player for longer");

    reset();
    players[0].fxFlags = PLAYER_FX_HASTE;
    check_isolated(1.33333337f, "a hastened player takes a third more");
    Test_Check(players[0].fxTime == LONG - WORLD, "haste itself lasts in the time of the world");

    reset();
    players[0].timeScale = 0.6f;
    check_isolated(0.6f, "a stunned player takes the step the stun leaves");
    Test_Check(players[0].timeScale == 0.6f - WORLD * 0.042857144f, "a stun decays in the time of the world");
    Test_Check(players[1].timeScale == 0.0f, "and stuns nobody else");
}

static void test_ends(void) {
    reset();
    players[0].timeScale = WORLD * 0.02f;
    (void)run_body(&players[0]);
    Test_Check(players[0].timeScale == 0.0f, "a stun stops at zero");
    Test_Check(run_body(&players[0]) == WORLD, "and the player runs again");

    reset();
    players[0].fxFlags = PLAYER_FX_SLOWMO;
    players[0].timeScaleCountdown = WORLD;
    Test_Check(run_body(&players[0]) == WORLD * 0.25f, "the last slow step is slow");
    Test_Check(players[0].timeScaleCountdown == 0.0f && !(players[0].fxFlags & PLAYER_FX_SLOWMO), "then slow motion ends");
    Test_Check(run_body(&players[0]) == WORLD, "and the next step is whole");

    /* The pace is taken once, at the start of the step. */
    reset();
    players[0].timeScaleCountdown = LONG;
    stunned_at = PLAYER_FX_SLOWMO;
    Test_Check(run_body(&players[0]) == WORLD && players[0].powerupCountdown == 100.0f - WORLD,
               "a player slowed in the middle of a step finishes it at the old pace");
    stunned_at = 0;
    Test_Check(run_body(&players[0]) == WORLD * 0.25f, "and takes the next one slowly");
}

/** Runs the weapon of the first player at a pace and that of the second beside it. */
static void check_weapons(u32 effect, f32 timeScale, f32 scale, const char *pace) {
    reset();
    players[0].fxFlags = effect;
    players[0].timeScale = timeScale;
    for (int i = 0; i < 2; ++i) {
        Weaponai_UpdateCallbacksAndTimers(&players[i].weapon, &players[i].weapon.behavior);
        Test_Check(g_frameElapsedTime == WORLD, "a weapon leaves the step of the world alone");
    }
    const struct Dest *first = &players[0].weapon.behavior, *second = &players[1].weapon.behavior;
    const f32 own = WORLD * scale;
    Test_Check(first->chargeLevel == 100.0f - own && first->chargeReserve == 100.0f - own, pace);
    Test_Check(first->charge == 1.0f - 0.013613569f * own, "the spin slows at the pace of its weapon");
    Test_Check(first->pitch == first->charge * own * 2.0f, "and turns at it");
    Test_Check(second->chargeLevel == 100.0f - WORLD && second->charge == 1.0f - 0.013613569f * WORLD,
               "the weapon of the other player keeps its pace");
}

static void test_weapons(void) {
    check_weapons(0, 0.0f, 1.0f, "a weapon runs at the pace of the world");
    check_weapons(PLAYER_FX_SLOWMO, 0.0f, 0.25f, "slow motion holds a weapon back");
    check_weapons(PLAYER_FX_HASTE, 0.0f, 1.0f, "haste leaves a weapon alone, as on the cartridge");
    check_weapons(0, 0.6f, 1.0f, "and so does a stun");
}

/** Counts the ticks the held weapon of a player waits before its state starts. */
static int wait_ticks(SharedPlayer *player, int thirtieths) {
    static CPlayerPool pool;
    pool.m_ActiveList.head = (void *)player;
    player->weapon.behavior.pending = thirtieths;
    int ticks = 0;
    while (player->weapon.behavior.pending != 0) {
        Playerai_StopInactivePlayerSounds((char *)&pool);
        Test_Check(animated == 0.0f, "a weapon that waits stands still");
        ++ticks;
    }
    Playerai_StopInactivePlayerSounds((char *)&pool);
    return ticks;
}

/** The clip, the clock and the wait of a held weapon, in the update the match runs for every player. */
static void check_held(u32 effect, int slower, const char *pace) {
    enum { WAIT = 30 };
    const f32 own = WORLD / (f32)slower;
    const int second = (int)lroundf((f32)GAME_TIME_UNITS_PER_SECOND / WORLD);
    reset();
    for (int i = 0; i < 2; ++i) {
        players[i].runType = 3; /* in the match */
        players[i].weapon.definition = definition;
        players[i].weapon.behavior.table = &weapon_states;
    }
    players[0].fxFlags = effect;
    Test_Check(wait_ticks(&players[0], WAIT) == second * slower, "the wait of a weapon counts its own time");
    Test_Check(animated == own && players[0].weapon.behavior.stateTimer == own, pace);
    Test_Check(wait_ticks(&players[1], WAIT) == second, "the other weapon waits a second");
    Test_Check(animated == WORLD && players[1].weapon.behavior.stateTimer == WORLD, "and runs at the pace of the world");
}

/** The turns a barrel makes in four seconds, a picture every thirtieth of a second of its weapon. */
static int barrel_turns(SharedPlayer *player) {
    const int ticks = 4 * (int)lroundf((f32)GAME_TIME_UNITS_PER_SECOND / WORLD);
    int turns = 0;
    player->weapon.behavior.fireMode = 1;
    player->spin = 1.0f;
    for (int tick = 0; tick < ticks; ++tick) {
        const s32 shown = player->spinFrame;
        Weaponai_UpdateAnimatedFiringMode(&player->weapon, &player->weapon.behavior);
        turns += player->spinFrame != shown;
    }
    return turns;
}

/** The barrel winds up, winds down and turns at the pace of its weapon. */
static void check_barrel(u32 effect, int slower) {
    reset();
    players[0].fxFlags = effect;
    for (int i = 0; i < 2; ++i) {
        SharedPlayer *player = &players[i];
        const f32 scale = Game_StepScale(i == 0 ? WORLD / (f32)slower : WORLD);
        player->weapon.behavior.fireMode = 2;
        player->spin = 1.0f;
        Weaponai_UpdateAnimatedFiringMode(&player->weapon, &player->weapon.behavior);
        Test_Check(player->spin == 1.0f + 0.05f * scale, "a barrel winds up at the pace of its weapon");
        player->weapon.behavior.fireMode = 1;
        player->spin = 2.0f;
        Weaponai_UpdateAnimatedFiringMode(&player->weapon, &player->weapon.behavior);
        Test_Check(player->spin == 2.0f - 0.5f * scale, "and winds down at it");
        player->spinSeconds = 0.0f;
    }
    Test_Check(barrel_turns(&players[0]) == 120 / slower, "a barrel turns at the pace of its weapon");
    Test_Check(barrel_turns(&players[1]) == 120, "the other barrel keeps its pace");
}

/** The crosshair of a weapon and the drain of a hazard, for the slowed player and the other. */
static void test_side_clocks(void) {
    enum { PERIOD = 5, HAZARD = 32, FULL = 100, SECONDS = 4 };
    const int ticks = SECONDS * (int)lroundf((f32)GAME_TIME_UNITS_PER_SECOND / WORLD);
    reset();
    players[0].fxFlags = PLAYER_FX_SLOWMO;
    for (int i = 0; i < 2; ++i) {
        players[i].actionState = 2;
        players[i].ammo[0] = FULL;
        Playerai_DrawAimHud(&players[i], nullptr);
        for (int tick = 0; tick < ticks; ++tick) Playerai_ApplyPeriodicDamage(&players[i], PERIOD, HAZARD);
    }
    Test_Check(players[0].targetTimer == WORLD * 0.25f && players[1].targetTimer == WORLD,
               "a crosshair runs at the pace of its weapon");
    Test_Check(players[0].ammo[0] == FULL - 6 && players[1].ammo[0] == FULL - 24, "a hazard drains at the pace of the body");
}

/** An actor of a player takes the weapon step of that player, and any other the step of the world. */
static void test_actors(void) {
    static LevelActor prop;
    reset();
    players[0].fxFlags = PLAYER_FX_SLOWMO;
    LevelActor *const held = &players[0].weapon;
    held->kind = 1;
    Test_Check(Actor_FrameStep(held, WORLD) == WORLD, "an actor of no player takes the step of the world");
    held->flags = 0x200000;
    Test_Check(Actor_FrameStep(held, WORLD) == WORLD * 0.25f, "a held weapon slows with its player");
    players[0].fxFlags = PLAYER_FX_HASTE;
    Test_Check(Actor_FrameStep(held, WORLD) == WORLD, "and haste leaves it alone");
    held->behavior.animation = nullptr;
    Test_Check(Actor_FrameStep(held, WORLD) == WORLD && Actor_FrameStep(&prop, WORLD) == WORLD &&
                   Actor_FrameStep(nullptr, WORLD) == WORLD, "a prop and no actor take the step of the world");
}

int main(void) {
    static const int rates[] = {30, 60, 120, 240};
    test_scale();
    for (size_t i = 0; i < sizeof rates / sizeof rates[0]; ++i) {
        WORLD = Game_StepUnits(1.0 / rates[i]);
        test_bodies();
        test_ends();
        test_weapons();
        check_held(0, 1, "a clip runs at the pace of the world");
        check_held(PLAYER_FX_SLOWMO, 4, "slow motion holds the clip of a held weapon back");
        check_held(PLAYER_FX_HASTE, 1, "haste leaves the clip alone");
        check_barrel(0, 1);
        check_barrel(PLAYER_FX_SLOWMO, 4);
        test_side_clocks();
        test_actors();
        printf("player_time_scale: ok at %d ticks a second\n", rates[i]);
    }
    return 0;
}
