/* SPDX-License-Identifier: GPL-3.0-or-later */
/* No weapon timer of one life may hold back the fire of the next. Each case starts a timer, respawns the player through the
 * game's own round placement and brings a weapon out again, in a match and in the story. A respawn names the weapon as held
 * and as requested at once, so no switch follows that would clear a timer. Runs the real game library. */
#include "COMMON/AIPROFILE.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/INTEGERSTATE2C.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "ARMS/pack_arms.h"
#include "PORT/PACK_ARMS.H"
#include "qcommon/com_rng.h"
#include "test_check.h"

#include <string.h>

extern void Player_PlacePlayerForRound(SharedPlayer *player);
extern void Weaponai_InitializeSwitchAndRequestIdle(void *actor, void *state);
extern s32 Weaponai_CanStartFiring(void *owner, void *state);
extern void Weapon_InitializeChargeForWeaponEight(struct LevelActor *actor, struct Dest *state);
extern void Weapon_SetDelayAndRequestStateEight(LevelActor *actor, struct Dest *state);
extern float g_frameElapsedTime;
extern int g_playerCountedShots[];

enum { MAG60 = 3, FLARE_GUN = 9, CEREBRAL_BORE = 18, LOCKED_ON = 2, WORLD_RUNS = 4, SECOND_MODE = 2 };
enum { MATCH, STORY, KINDS };
enum { WHEEL_PLACE = 2, LEVEL_WEAPON_BASE = 1219, TRIGGER_HELD = 0x2000 };

static SharedPlayer player;
static Shared_PlayerSettingsRecord settings;
static AiController brain;
static _Alignas(16) u8 controller[256];
static _Alignas(16) u8 definition[1024];
static struct Dest *const state = &player.weapon.behavior;

static Pack_WeaponSpec spec;
static Arm arm;

/* The link option --wrap sends the calls of the game here. */
#define WRAPPED(name) __asm__("__wrap_" #name)
void release_handles(SharedPlayer *owner) WRAPPED(Player_ReleaseObjectHandles);
void set_profile_mode(void *profile, s32 mode) WRAPPED(Control_SetProfileMode);
void initialize_health(SharedPlayer *owner) WRAPPED(Playerai_InitializePlayerHealth);
s32 find_placed(void *world, s32 kind, s32 key, void *out, s32 max) WRAPPED(Scene_FindPlacedObjectsByKey);
void set_selection(void *storage, s32 selection, s32 mode) WRAPPED(Scene_SetSelection);
s32 nearest_point(void *graph, void *position) WRAPPED(Portal_FindNearestPointIndex);
s32 request_state(void *actor, void *controller_state, s32 action) WRAPPED(Actor_RequestActorState);
Arm *load_arm(int number) WRAPPED(Arms_Of);
uint32_t hand_cue(const Arm *of, const char *cue, const SharedPlayer *owner) WRAPPED(Arms_HandCue);
void fire_shot(SharedPlayer *owner, Arm *of, uint32_t mode, float power) WRAPPED(Arms_Fire);
void body_fired(SharedPlayer *owner, int mode) WRAPPED(Fighter_Fired);
void stop_sound(uint32_t voice) WRAPPED(G_SoundStop);
s32 set_player_state(SharedPlayer *owner, void *body, s32 next) WRAPPED(Player_SetPlayerState);

s32 set_player_state(SharedPlayer *owner, void *body, s32 next)
{
    (void)owner, (void)body, (void)next;
    return 1;
}

void release_handles(SharedPlayer *owner) { (void)owner; }
void set_profile_mode(void *profile, s32 mode) { (void)profile, (void)mode; }
void initialize_health(SharedPlayer *owner) { owner->health = 100; }
s32 find_placed(void *world, s32 kind, s32 key, void *out, s32 max)
{
    (void)world, (void)kind, (void)key, (void)out, (void)max;
    return 0;
}
void set_selection(void *storage, s32 selection, s32 mode) { (void)storage, (void)selection, (void)mode; }
s32 nearest_point(void *graph, void *position)
{
    (void)graph, (void)position;
    return 0;
}
s32 request_state(void *actor, void *controller_state, s32 action)
{
    (void)actor, (void)controller_state, (void)action;
    return 1;
}
Arm *load_arm(int number) { return number == arm.number ? &arm : NULL; }
uint32_t hand_cue(const Arm *of, const char *cue, const SharedPlayer *owner)
{
    (void)of, (void)cue, (void)owner;
    return 0;
}
void fire_shot(SharedPlayer *owner, Arm *of, uint32_t mode, float power) { (void)owner, (void)of, (void)mode, (void)power; }
void body_fired(SharedPlayer *owner, int mode) { (void)owner, (void)mode; }
void stop_sound(uint32_t voice) { (void)voice; }

static s32 pack_rounds(const SharedPlayer *owner, const WeaponRecord *record, s32 mode)
{
    (void)owner, (void)record, (void)mode;
    return 100;
}
static bool pack_armed(const SharedPlayer *owner, const WeaponRecord *record, s32 mode)
{
    (void)owner, (void)record;
    return mode == 1;
}

/** A living player of a match or of the story, whose level weapon is the Mag 60. */
static void enter(int kind)
{
    memset(&player, 0, sizeof player);
    memset(&settings, 0, sizeof settings);
    memset(&brain, 0, sizeof brain);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&g_gameSession, 0, sizeof g_gameSession);
    memset(&g_world, 0, sizeof g_world);
    PackArms_Reset();
    Arms_SeatsDrop(); /* each case starts with empty hands */
    Com_RngReseed(1); /* the recoil of a shot draws */
    g_gameSettings.local = kind == MATCH;
    g_gameSettings.controllerMode = kind == MATCH ? 0 : 1;
    g_gameSession.menu[0].count = 1;
    g_world.mode = WORLD_RUNS;
    ((AiCharacterDefinition *)definition)->loadout[1] = LEVEL_WEAPON_BASE + MAG60;
    player.record = &settings;
    player.controller = (struct ControllerProfile *)controller;
    player.aiController = &brain;
    player.actor.definition = player.weapon.definition = definition;
    player.health = 100;
    state->animation = &player;
}

/** Brings a weapon out in the hand as the raise of the weapon does. */
static void raise(s32 weapon)
{
    player.requestedWeapon = (s16)weapon;
    Weaponai_InitializeSwitchAndRequestIdle(&player.weapon, state);
    Test_Check(player.selectedWeapon == weapon, "the weapon is in the hand");
}

/** Dies and comes back: the round placement every respawn takes. */
static void respawn(void)
{
    player.health = 0;
    Player_PlacePlayerForRound(&player);
    player.health = 100;
    for (int i = 0; i < AMMO_CLASS_COUNT; ++i) player.ammo[i] = 200;
    player.icons = LOCKED_ON;
}

/** The Cerebral Bore reloads after its shot, and that timer once held back every gun of the next life. */
static void test_bore(void)
{
    for (int kind = 0; kind < KINDS; ++kind) {
        enter(kind);
        raise(CEREBRAL_BORE);
        Weapon_InitializeChargeForWeaponEight(&player.weapon, state);
        Test_Check(state->chargeReserve > 0.0f, "the shot of the Bore starts its reload");
        respawn();
        raise(player.requestedWeapon);
        Test_Check(Weaponai_CanStartFiring(&player.weapon, state) != 0, "the gun of a new life fires at once");
    }
}

/** The second mode of the flare gun waits 20 seconds between shots. A flare gun of the next life owes no wait. */
static void test_flare(void)
{
    for (int kind = 0; kind < KINDS; ++kind) {
        enter(kind);
        raise(FLARE_GUN);
        Weapon_SetDelayAndRequestStateEight(&player.weapon, state);
        Test_Check(state->chargeLevel > 0.0f, "the second mode starts its wait");
        respawn();
        raise(FLARE_GUN);
        state->fireMode = SECOND_MODE;
        Test_Check(Weaponai_CanStartFiring(&player.weapon, state) != 0, "the flare gun of a new life fires at once");
    }
}

/** Puts a pack weapon of one round a clip in the hand. */
static void make_pack(uint32_t magazine, float interval)
{
    spec = (Pack_WeaponSpec){.mode_count = 1, .second_button = PACK_SECOND_NONE};
    spec.views[PACK_DETAIL_HIGH].joint_count = 1;
    spec.ammo = (Pack_WeaponAmmo){.store = PACK_AMMO_NONE, .magazine = magazine, .reload_seconds = 3.0f};
    spec.modes[0] = (Pack_WeaponMode){.trigger = PACK_TRIGGER_SINGLE, .interval = interval, .cost = 1};
    arm = (Arm){.number = PACK_WEAPON_FIRST, .spec = &spec};
    arm.operations = (WeaponOperations){.rounds = pack_rounds, .armed = pack_armed};
    arm.record.operations = &arm.operations;
}

/** Puts the pack weapon on the wheel and in the hand, as a pickup does. */
static void take_pack(void)
{
    player.packs[WHEEL_PLACE] = (WeaponHeld){.record = &arm.record, .number = PACK_WEAPON_FIRST, .owned = 1};
    player.selectedWeapon = player.requestedWeapon = PACK_WEAPON_FIRST;
}

/** One step of the hands with the trigger held or let go. */
static void step(bool held)
{
    player.inputFlags = held ? TRIGGER_HELD : 0;
    g_frameElapsedTime = 1.0f;
    PackArms_Tick(&player.weapon, state);
}

static ArmsSeat *hands(void)
{
    Arm *of;
    ArmsSeat *seat = Arms_SeatOf(&player, &of);
    Test_Check(seat != NULL, "the pack weapon has hands");
    return seat;
}

/** A reload that runs at the death does not go on in the next life. */
static void test_mod_reload(void)
{
    for (int kind = 0; kind < KINDS; ++kind) {
        enter(kind);
        make_pack(1, 0.0f);
        take_pack();
        step(true);
        Test_Check(hands()->hands.phase == ARMS_RELOADING, "an empty clip reloads");
        respawn();
        take_pack();
        Test_Check(hands()->hands.phase == ARMS_READY && hands()->hands.reload <= 0.0f, "no reload outlasts a life");
    }
}

/** The pause between two shots of a slow pack weapon does not hold back the first shot of the next life. */
static void test_mod_pause(void)
{
    for (int kind = 0; kind < KINDS; ++kind) {
        enter(kind);
        make_pack(0, 30.0f);
        take_pack();
        const int before = g_playerCountedShots[0];
        step(true);
        Test_Check(g_playerCountedShots[0] == before + 1, "the slow weapon fires");
        respawn();
        take_pack();
        step(false);
        step(true);
        Test_Check(g_playerCountedShots[0] == before + 2, "the first shot of a new life does not wait");
    }
}

int main(int argc, char **argv)
{
    static const struct {
        const char *name;
        void (*run)(void);
    } cases[] = {{"bore", test_bore}, {"flare", test_flare}, {"mod_reload", test_mod_reload}, {"mod_pause", test_mod_pause}};
    Test_Check(argc == 2, "one case is named");
    size_t at = 0;
    while (at < sizeof cases / sizeof cases[0] && strcmp(argv[1], cases[at].name) != 0) ++at;
    Test_Check(at < sizeof cases / sizeof cases[0], "no case of that name");
    if (at >= sizeof cases / sizeof cases[0]) return 1;
    cases[at].run();
    return 0;
}
