/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Each player runs at a pace of its own. Two players take turns through the real body and weapon updates of the game: slow
 * motion, haste and a stun of one reach neither the other nor the step of the world. The scene, the collision world and the
 * menus around a player are stand ins. */
#include "COMMON/PLAYER_TIME_SCALE.H"

#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/PLAYER_ACTION_STATE.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WEAPON_RECORD.H"
#include "test_check.h"

#include <string.h>

extern float g_frameElapsedTime;
extern void Player_UpdateBodyMovementAndActions(SharedPlayer *player);
extern void Weaponai_UpdateCallbacksAndTimers(LevelActor *weapon, struct Dest *behavior);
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
QUIET(Cteamselect_UpdateTeamWheel)
QUIET(ItemMenu_UpdateToggleMenu)
QUIET(ContPad_PlaceController)
QUIET(Scene_ChangeInstanceModel)
QUIET(Gobjinst_UpdateActorGroundRotation)
QUIET(Playerai_UpdateHeldWeaponModel)
QUIET(Actor_RequestActorState)
QUIET(use_hd_weapon_models)
QUIET(use_hd_actor_weapon_models)
void *quiet_model_entry(void *actor) __asm__("__wrap_InstHdr_FindActorModelEntry");
void *quiet_model_entry(void *actor) { return (void)actor, nullptr; }

enum { STATES = 48, WEAPON = 1, SPINNING = 1 };
static f32 WORLD; /* the step of the world at the tick rate under test */
static const f32 LONG = 1000.0f; /* a countdown that outlasts every test */

static SharedPlayer players[2];
static Shared_PlayerSettingsRecord records[2];
static struct ActionState states[STATES];
static WeaponRecord weapon;
static uintptr_t weapon_states[8];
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
    weapon.states = weapon_states;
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
    check_isolated(0.25f, "a slowed player takes a quarter of the step");
    Test_Check(players[0].timeScaleCountdown == LONG - WORLD, "slow motion itself lasts in the time of the world");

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

int main(void) {
    static const int rates[] = {30, 60, 120, 240};
    test_scale();
    for (size_t i = 0; i < sizeof rates / sizeof rates[0]; ++i) {
        WORLD = Game_StepUnits(1.0 / rates[i]);
        test_bodies();
        test_ends();
        test_weapons();
        printf("player_time_scale: ok at %d ticks a second\n", rates[i]);
    }
    return 0;
}
