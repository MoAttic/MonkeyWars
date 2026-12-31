/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Every weapon through both of its fire modes. The primary mode fires with ammunition and refuses without it. The
 * alternate mode runs when it is unlocked and supplied, and is refused when the profile of the seat has it locked, when it
 * is one round short and while the player is stunned. A refusal changes no mode, no state and no ammunition. The real
 * handlers run over the real weapon records, and each tick also runs the draw and the pose callback of the weapon. */
#include "COMMON/AIPROFILE.H"
#include "COMMON/CALLBACK_TYPES.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/INTEGERSTATE244.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/MODEL_RENDER.H"
#include "COMMON/PLAYER_ACTION_STATE.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/WORLD.H"
#include "PORT/GAME_OPTIONS.H"
#include "renderer/r_model.h"
#include "sys/sys_engine.h"
#include "test_check.h"

#include <math.h>
#include <string.h>

extern s32 Actor_RequestActorState(void *actor, void *stateController, s32 action);
extern void Player_SetAchievementFlagByIndex(Profile *player, s32 achievementIndex);
extern void Playerai_DispatchWeaponFireEffect(SharedPlayer *aimPlayer, s32 effect);
extern s32 Weapon_IsTriggerReleasedOrBlocked(LevelActor *actor, void *fireState, SharedPlayer *player);
extern void Weapon_DrawWeaponLookupModel(struct LevelActor *actor, Dest *state, struct ActorRenderSettings *settings);
extern ActorStateCallback Weaponai_UpdateAlternateFire, Weaponai_UpdateAnimatedFiringMode,
    Weaponai_ToggleFiringModeWithAmmoCheck, Weaponai_TryEnterAlternateAmmoMode, Weaponai_UpdateSpinAndAlternateFire,
    Weaponai_TryEnterChargedAlternateMode, Weaponai_TryEnterAmmoCostState, Weaponai_TryEnterAlternateStateEight,
    Weapon_UpdateNormalFireAction, Weaponai_UpdateForceMarkerTrigger, Weapon_UpdateSpecialFireAndAmmo,
    Weapon_EaseSpinForActionFive, Weaponai_DecaySpinAndActivateEffect,
    Weaponai_SettleSpinToThirdTurn;
extern ActorPoseCallback Weapon_ApplyScaledSideYaw, Weapon_ApplySideDependentYaw, Weapon_TranslateEventSixByPitch;

enum { WEAPONS = 22, SEATS = 4, FREE = -1, FULL = 100, PRIMARY = 1, ALTERNATE = 2 };
enum : unsigned { FIRE = 0x2000u, MODE = 0x4000u, SCOPED = 0x20u, SHIELD = 0x18400u };
enum { STATE_IDLE = 2, STATE_PRIMARY = 4, STATE_WIND_UP = 5, STATE_ALTERNATE = 8, STATE_HELD = 11 };
enum { WARHAMMER, BOOMERANG, CROSSBOW, MAG60, SHOTGUN, RIFLE, MINIGUN, PLASMA, FREEZE, FLARE, GRENADES, SCORPION, NAPALM,
    EMACIATOR, INFLATOR, BURSTER, CLAW, BITE, BORE, MINE, IRON_CLAW, TURRET };

/* How a weapon reaches its alternate mode. */
typedef enum {
    TOGGLED,  /* the mode button turns the mode, the trigger fires it */
    PUMPED,   /* the mode button winds up, then the trigger fires */
    CHARGED,  /* the mode button charges by itself, then the trigger fires */
    HELD,     /* the mode button holds the shot ready, the trigger fires it */
    LAUNCHED, /* the mode button fires at once */
    SHIELDED, /* the mode button raises a shield */
    MARKED,   /* releasing the mode button places a marker */
    SET_OFF,  /* the mode button sets off what the primary mode left */
    NONE
} Alternate;

typedef struct {
    s16 slot;  /* the ammunition slot, FREE for none */
    s16 cost;  /* what one shot takes */
    s16 need;  /* what the player must hold to fire it */
} Rounds;

typedef struct {
    const char *name;
    Rounds primary, alternate;
    Alternate kind;
    u32 flags;
    ActorStateCallback *step; /* what the raised weapon runs */
    ActorPoseCallback *pose;
    ActorStateCallback *draw;
} Weapon;

#define NO_ROUNDS {FREE, 0, 0}
static const Weapon weapons[WEAPONS] = {
    {"Warhammer", NO_ROUNDS, NO_ROUNDS, PUMPED, 3, Weaponai_TryEnterAlternateAmmoMode, NULL, Weapon_EaseSpinForActionFive},
    {"Boomerang", {1, 10, 10}, {1, 20, 20}, TOGGLED, 3, Weaponai_UpdateAnimatedFiringMode, NULL, NULL},
    {"Tek Crossbow", {1, 10, 10}, {1, 25, 25}, TOGGLED, 35, Weaponai_UpdateAlternateFire, NULL, NULL},
    {"Mag 60", {0, 1, 3}, {0, 25, 25}, HELD, 3, Weaponai_TryEnterAmmoCostState, NULL, NULL},
    {"Shotgun", {0, 1, 5}, {0, 12, 48}, PUMPED, 7, Weaponai_TryEnterAlternateAmmoMode, NULL, NULL},
    {"Assault Rifle", {0, 1, 1}, {0, 1, 1}, TOGGLED, 3, Weaponai_UpdateAlternateFire, NULL, NULL},
    {"Minigun", {0, 2, 2}, {1, 0, 1}, SHIELDED, 3, Weapon_UpdateNormalFireAction, Weapon_ApplyScaledSideYaw,
     Weaponai_DecaySpinAndActivateEffect},
    {"Plasma Rifle", {1, 10, 10}, {1, 5, 5}, TOGGLED, 39, Weaponai_UpdateAlternateFire, NULL, NULL},
    {"Freeze Gun", {1, 3, 3}, {1, 50, 50}, TOGGLED, 3, Weaponai_UpdateAlternateFire, NULL, NULL},
    {"Flare Gun", {1, 10, 10}, {1, 50, 50}, TOGGLED, 3, Weaponai_UpdateAlternateFire, NULL, NULL},
    {"Grenades", {2, 1, 1}, {2, 1, 1}, LAUNCHED, 3, Weaponai_TryEnterAlternateStateEight, NULL, NULL},
    {"Scorpion", {2, 1, 1}, NO_ROUNDS, MARKED, 7, Weaponai_UpdateForceMarkerTrigger, NULL, NULL},
    {"Napalm Gel", {2, 1, 1}, NO_ROUNDS, SET_OFF, 3, Weapon_UpdateSpecialFireAndAmmo, NULL, NULL},
    {"Emaciator", {1, 10, 10}, {1, 100, 100}, TOGGLED, 3, Weaponai_ToggleFiringModeWithAmmoCheck,
     Weapon_ApplySideDependentYaw, Weaponai_SettleSpinToThirdTurn},
    {"Inflator", {1, 10, 10}, {1, 50, 50}, PUMPED, 3, Weaponai_UpdateSpinAndAlternateFire, NULL, Weapon_EaseSpinForActionFive},
    {"Chest Burster", {1, 5, 5}, {1, 50, 50}, CHARGED, 3, Weaponai_TryEnterChargedAlternateMode,
     Weapon_TranslateEventSixByPitch, NULL},
    {"Raptor Claw", NO_ROUNDS, NO_ROUNDS, TOGGLED, 3, Weaponai_UpdateAlternateFire, NULL, NULL},
    {"Mite Bite", NO_ROUNDS, NO_ROUNDS, TOGGLED, 3, Weaponai_UpdateAlternateFire, NULL, NULL},
    {"Cerebral Bore", {3, 1, 1}, NO_ROUNDS, NONE, 3, Weaponai_UpdateAlternateFire, NULL, NULL},
    {"PFM Mine", {4, 1, 1}, NO_ROUNDS, NONE, 3, Weaponai_UpdateAlternateFire, NULL, NULL},
    {"Iron Claw", {6, 1, 1}, NO_ROUNDS, NONE, 3, Weaponai_UpdateAlternateFire, NULL, NULL},
    {"Sentry Turret", {5, 1, 1}, NO_ROUNDS, NONE, 3, Weaponai_UpdateAlternateFire, NULL, NULL},
};

extern void Weaponai_ApplyWeaponSwitch(void *part, void *body);

static SharedPlayer player;
static AiController brain;
static Shared_PlayerSettingsRecord settings;
static ControllerProfile pad;
static _Alignas(16) u8 definition[1024]; /* a character record of zeros: its values shape no shot */
static struct Dest *const state = &player.weapon.behavior;
static int held; /* the weapon the player holds */
static bool bot;
static int drawn; /* the models that reached the renderer */
static s32 drawn_image; /* the texture variation of the last one */

/* The link option --wrap sends each model draw of the game here. */
void count_draw(void **resource, void *matrix, s32 segment, void *lights, struct LitModel *lit,
    s32 variation) __asm__("__wrap_Geometry_DrawModelResource");

void count_draw(void **resource, void *matrix, s32 segment, void *lights, struct LitModel *lit, s32 variation)
{
    (void)resource, (void)matrix, (void)segment, (void)lights, (void)lit;
    drawn_image = variation;
    ++drawn;
}

/** Fails with the weapon, the seat and the mode in the message. */
static void check(bool condition, const char *what)
{
    if (condition) return;
    (void)fprintf(stderr, "%s, %s of seat %d, state %d, mode %d, ammunition %d %d %d: ", weapons[held].name,
            bot ? "bot" : "player", (int)player.playerIndex, state->state, (int)state->fireMode, player.ammo[0],
            player.ammo[1], player.ammo[2]);
    Test_Check(false, what);
}

static void arm(const Rounds *rounds, int count)
{
    if (rounds->slot != FREE) player.ammo[rounds->slot] = (s16)count;
}

static const StateEntry *entry(void) { return state->entry; }

/** Runs one frame of the held weapon with the buttons down, as the weapon actor does: its state, its draw callback and
 *  the pose of its parts. */
static void tick(unsigned buttons)
{
    const WeaponRecord *record = g_weaponInfoByType[held];
    player.actionFlags = (s32)(buttons & ~(unsigned)player.inputFlags);
    player.inputFlags = (s32)buttons;
    brain.fireRequested = (buttons & FIRE) != 0;
    if (state->chargeLevel > 0.0f) state->chargeLevel -= g_frameElapsedTime;
    if (state->chargeReserve > 0.0f) state->chargeReserve -= g_frameElapsedTime;
    if (entry()->update) entry()->update(&player.weapon, state);
    if (record->draw) record->draw(&player.weapon, state);
    for (int part = 0; record->update && part < 8; ++part) {
        f32 matrix[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};
        struct Shared_PoseContext pose = {.index = part, .actor = &player.weapon};
        record->update(matrix, &pose);
        for (int i = 0; i < 16; ++i) check(isfinite(matrix[i / 4][i % 4]), "a pose is finite");
    }
    for (int i = 0; i < AMMO_CLASS_COUNT; ++i) check(player.ammo[i] >= 0, "no ammunition goes below zero");
    check(pad.effectPool.baseLevel >= 0.0f && pad.effectPool.baseLevel <= 1.0f, "the rumble of a spin stays in range");
}

/** Raises a weapon in the hands of a seat with no ammunition, outside a one player trial. */
static void raise_weapon(int weapon, int seat, bool computer)
{
    memset(&player, 0, sizeof player);
    memset(&brain, 0, sizeof brain);
    memset(&settings, 0, sizeof settings);
    memset(&pad, 0, sizeof pad);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&g_world, 0, sizeof g_world);
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    g_gameSession.simFrozen = 1; /* a shot spends its ammunition and spawns no effect in a paused world */
    g_gameSession.players[0].active.count = 1;
    g_frameElapsedTime = 1.0f;
    held = weapon;
    bot = computer;
    player.record = &settings;
    player.actor.definition = player.weapon.definition = definition;
    player.aiController = &brain;
    player.controller = &pad;
    player.character = g_playerActionStateHandlers;
    player.playerIndex = seat;
    player.computerControlled = computer;
    player.actionState = 5;
    player.health = 100;
    player.spin = 1.0f;
    player.icons = 1;
    player.selectedWeapon = -1;
    player.requestedWeapon = (s16)weapon;
    player.weapon.kind = 1;
    player.weapon.flags = 0x300000;
    state->animation = &player;
    state->table = g_weaponInfoByType[weapon]->states;
    check(Actor_RequestActorState(&player.weapon, state, 0) && player.selectedWeapon == weapon, "the weapon is raised");
    check(Actor_RequestActorState(&player.weapon, state, STATE_IDLE), "the raised weapon is ready");
    check(state->fireMode == PRIMARY && state->fireEnabled == 1, "a raised weapon starts in its primary mode");
}

/** Fires the shot of a mode as the animation of the weapon does. */
static void shoot(int mode)
{
    const WeaponRecordClasses *classes = &g_weaponInfoByType[held]->classes;
    void *const *list = use_hd_actor_weapon_models(bot, 1) ? &classes->weaponClass : &classes->computerClasses[0];
    Playerai_DispatchWeaponFireEffect(&player, ((const s16 *)list[mode - 1])[2]);
}

/** Checks one shot of a mode: it takes its cost once, whether the state or its animation fires it. */
static void check_shot(const Rounds *rounds, int mode, int before)
{
    if (rounds->slot == FREE) {
        for (int i = 0; i < AMMO_CLASS_COUNT; ++i) check(player.ammo[i] == 0, "a weapon with no rounds takes none");
        return;
    }
    if (player.ammo[rounds->slot] == before) shoot(mode);
    const int left = before - rounds->cost;
    check(player.ammo[rounds->slot] == (left > 0 ? left : 0), "a shot takes its cost");
}

/** Ends the running animation with the buttons down, which makes the state choose what comes next. */
static void finish(unsigned buttons)
{
    state->busy = 1;
    tick(buttons);
}

static void test_inventory(void)
{
    for (int i = 0; i < WEAPONS; ++i) {
        const WeaponRecord *record = g_weaponInfoByType[i];
        const Weapon *want = &weapons[i];
        const s16 *primary = record->classes.weaponClass, *alternate = record->classes.alternateClass;
        raise_weapon(i, 0, false);
        check(primary ? primary[0] == want->primary.slot && primary[3] == want->primary.cost : want->primary.slot == FREE,
              "the primary rounds");
        /* The shield of the minigun has no class: it draws on energy rounds while it is up. */
        check(alternate ? alternate[0] == want->alternate.slot && alternate[3] == want->alternate.cost
                        : want->alternate.slot == FREE || want->kind == SHIELDED,
              "the alternate rounds");
        check(!record->classes.thirdClass, "no weapon has a third mode");
        check(record->flags == want->flags && record->update == want->pose && record->draw == want->draw, "the callbacks");
        check(entry()->update == want->step, "the handler of the raised weapon");
    }
}

/** Holds the trigger with ammunition: the primary mode fires, takes its cost and ends when the trigger is released. */
static void test_primary(int weapon, bool computer, int count)
{
    const Rounds *rounds = &weapons[weapon].primary;
    raise_weapon(weapon, 0, computer);
    arm(rounds, count);
    if (weapon == BORE) {
        tick(FIRE);
        check(state->state == STATE_IDLE && player.ammo[rounds->slot] == count, "the bore waits for a locked target");
        player.icons = 2;
    }
    tick(FIRE);
    check(state->state == STATE_PRIMARY && state->fireMode == PRIMARY, "the trigger fires the primary mode");
    check_shot(rounds, PRIMARY, count);
    finish(0);
    check(state->state == STATE_IDLE, "a released trigger ends the shot");
}

/** Holds the trigger of the two spinning weapons until the rounds are gone. */
static void test_spun_primary(int weapon)
{
    raise_weapon(weapon, 0, false);
    arm(&weapons[weapon].primary, FULL);
    int ticks = 0;
    for (; ticks < 2000 && (ticks == 0 || state->state == STATE_PRIMARY); ++ticks) tick(FIRE);
    check(ticks > 2 && ticks < 2000 && player.ammo[weapons[weapon].primary.slot] == 0, "a held spin fires until it is dry");
    check(player.requestedWeapon == WARHAMMER || (tick(0), player.requestedWeapon == WARHAMMER), "then it is put away");
}

/** Holds the trigger without enough ammunition: nothing fires and the next weapon is asked for. */
static void test_dry_primary(int weapon, bool computer, int count)
{
    const Rounds *rounds = &weapons[weapon].primary;
    raise_weapon(weapon, 0, computer);
    arm(rounds, count);
    player.icons = 2;
    for (int i = 0; i < 4; ++i) {
        tick(FIRE);
        check(state->state == STATE_IDLE && state->fireMode == PRIMARY, "an empty weapon fires nothing");
        check(player.ammo[rounds->slot] == count, "an empty weapon takes no rounds");
        check(player.requestedWeapon == WARHAMMER, "an empty weapon is put away");
    }
}

/** Enters the alternate mode, fires it once and leaves it. */
static void run_alternate(void)
{
    const Weapon *weapon = &weapons[held];
    const Rounds *rounds = &weapon->alternate;
    arm(&weapon->primary, FULL);
    arm(rounds, FULL);
    switch (weapon->kind) {
    case TOGGLED:
        tick(MODE);
        check(state->fireMode == ALTERNATE, "the mode button turns the mode");
        check(player.zoomed == ((weapon->flags & SCOPED) != 0), "a scope zooms with the mode");
        if (held == BOOMERANG) {
            for (int i = 0; i < 40; ++i) tick(0);
            check(player.spin == 2.0f && player.spinFrame >= 0 && player.spinFrame < 8, "the blades wind up");
        }
        tick(FIRE);
        check(state->state == STATE_ALTERNATE && state->fireMode == ALTERNATE, "the trigger fires the alternate mode");
        check(held != FLARE || state->chargeLevel > 0.0f, "the flare gun cools down");
        break;
    case PUMPED:
        tick(MODE);
        check(state->state == STATE_WIND_UP && state->fireMode == ALTERNATE, "the mode button winds up");
        finish(0);
        check(state->state == (held == SHOTGUN ? STATE_IDLE : STATE_WIND_UP), "a wound up weapon waits for the trigger");
        finish(FIRE);
        check(state->state == STATE_ALTERNATE && state->fireMode == PRIMARY, "the trigger lets the wound up shot go");
        break;
    case CHARGED:
        tick(MODE);
        check(state->state == STATE_WIND_UP && state->fireMode == ALTERNATE, "the mode button charges");
        for (int i = 0; i < 60 && state->state == STATE_WIND_UP; ++i) tick(0);
        check(state->state == STATE_IDLE && state->fireMode == ALTERNATE, "the charge fills");
        tick(FIRE);
        check(state->state == STATE_ALTERNATE && state->fireMode == PRIMARY && state->pitch == 0.0f, "the trigger spends it");
        break;
    case HELD:
        tick(MODE);
        check(state->state == STATE_HELD, "the mode button holds the shot ready");
        player.weapon.currentTrack.time = 4.0f;
        tick(MODE);
        check(state->fireMode == ALTERNATE && player.marker == 1 && player.actionState == 39, "the player braces");
        tick(MODE | FIRE);
        check(state->state == STATE_ALTERNATE && player.marker == 0 && player.actionState == 2, "the trigger fires it");
        break;
    case LAUNCHED:
        tick(MODE);
        check(state->state == STATE_ALTERNATE && state->fireMode == PRIMARY, "the mode button fires at once");
        break;
    case SHIELDED:
        tick(MODE);
        check(((unsigned)player.fxFlags & SHIELD) == SHIELD && player.fxTime == 25.0f, "the mode button raises the shield");
        check(state->fireMode == PRIMARY && player.ammo[0] == FULL, "the shield takes no bullets");
        return;
    case MARKED:
        player.aimTarget = &settings;
        tick(MODE);
        check(state->triggered == 1 && player.zoom == 0.0f, "a held button places nothing yet");
        tick(0);
        check(state->triggered == 0 && player.zoom == 150.0f && player.zoomMode == 1, "a released button attracts");
        tick(MODE);
        tick(MODE | FIRE);
        check(player.zoom == 0.0f && state->alternate == 1 && state->state == STATE_IDLE, "the trigger takes the marker back");
        tick(0);
        check(state->alternate == 0 && player.zoom == 0.0f, "the release after it places none");
        check(player.ammo[weapon->primary.slot] == FULL, "a marker takes no rounds");
        return;
    case SET_OFF:
    case NONE:
        for (int i = 0; i < 3; ++i) tick(i ? 0 : MODE);
        check(state->fireMode == PRIMARY && state->state == STATE_IDLE && player.zoomed == 0, "there is no mode to turn to");
        check(weapon->primary.slot != FREE && player.ammo[weapon->primary.slot] == FULL && player.requestedWeapon == held,
              "the button costs nothing");
        return;
    }
    check_shot(rounds, ALTERNATE, rounds->slot == FREE ? 0 : FULL);
    arm(rounds, FULL);
    if (weapon->kind == HELD) {
        finish(MODE);
        check(state->state == STATE_HELD && player.marker == 1, "a button still held readies the next shot");
        tick(0);
        check(player.marker == 0 && state->fireMode == PRIMARY, "a released button lets it down");
    } else {
        if (weapon->kind == LAUNCHED) {
            finish(MODE);
            check(state->state == STATE_ALTERNATE, "a button still held launches again");
        }
        finish(0);
    }
    check(state->state == STATE_IDLE, "the shot ends");
    if (weapon->kind == TOGGLED) {
        check(held != BOOMERANG || state->fireEnabled == 0, "a thrown boomerang is out of the hand");
        state->fireEnabled = 1;
        tick(MODE);
        check(state->fireMode == PRIMARY && player.zoomed == 0, "the mode button turns the mode back");
    }
}

/** Works the mode button of a weapon that must refuse it, then checks that nothing of the weapon moved. */
static void check_refused(const char *why)
{
    s16 ammo[AMMO_CLASS_COUNT];
    memcpy(ammo, player.ammo, sizeof ammo);
    for (int i = 0; i < 8; ++i) {
        tick(i % 4 < 3 ? MODE : 0);
        check(state->fireMode == PRIMARY && state->state == STATE_IDLE, why);
        check(player.marker == 0 && player.zoomed == 0 && player.zoom == 0.0f && !((unsigned)player.fxFlags & SHIELD), why);
        check(state->triggered == 0 && state->alternate == 0 && player.actionState == 5, why);
        check(memcmp(ammo, player.ammo, sizeof ammo) == 0, "a refused mode takes no rounds");
    }
}

/** Locks the alternate mode of one seat in a one player trial and unlocks it for the three others. */
static void lock(int seat)
{
    g_gameSettings.controllerMode = 1;
    for (int i = 0; i < SEATS; ++i)
        if (i != seat) Player_SetAchievementFlagByIndex(&g_localPlayerProfiles[i], held);
}

static bool gated(Alternate kind) { return kind != SET_OFF && kind != NONE; }

static void test_alternate(int weapon)
{
    const Weapon *want = &weapons[weapon];
    raise_weapon(weapon, 0, false);
    run_alternate();
    raise_weapon(weapon, 1, true);
    if (want->kind != HELD) run_alternate();
    for (int seat = 0; seat < SEATS; ++seat) {
        raise_weapon(weapon, seat, false);
        g_gameSettings.controllerMode = 1;
        if (gated(want->kind)) Player_SetAchievementFlagByIndex(&g_localPlayerProfiles[seat], weapon);
        run_alternate();
    }
    raise_weapon(weapon, 3, true);
    lock(3);
    if (want->kind != HELD) run_alternate(); /* no profile locks a bot */
}

static void test_locked(int weapon)
{
    const Weapon *want = &weapons[weapon];
    for (int seat = 0; gated(want->kind) && seat < SEATS; ++seat) {
        raise_weapon(weapon, seat, false);
        lock(seat);
        arm(&want->primary, FULL);
        arm(&want->alternate, FULL);
        player.aimTarget = &settings;
        check_refused("a locked mode is refused");
        tick(FIRE);
        check(state->state == STATE_PRIMARY && state->fireMode == PRIMARY, "a locked mode leaves the primary mode");
    }
}

static void test_short(int weapon)
{
    const Weapon *want = &weapons[weapon];
    if (want->alternate.slot == FREE) return;
    raise_weapon(weapon, 0, false);
    arm(&want->primary, FULL);
    arm(&want->alternate, want->alternate.need - 1);
    /* The rounds of a weapon whose modes share a slot may be short for both. */
    const bool fires = want->primary.slot != want->alternate.slot || want->alternate.need > want->primary.need;
    check_refused("a mode one round short is refused");
    check(player.requestedWeapon == (fires ? weapon : WARHAMMER), "a weapon that can still fire stays in the hand");
    tick(FIRE);
    check(state->state == (fires ? STATE_PRIMARY : STATE_IDLE) && state->fireMode == PRIMARY, "the primary mode by its rounds");

    if (want->kind == TOGGLED) {
        /* A mode that runs short while it is on falls back to the primary mode. */
        raise_weapon(weapon, 0, false);
        arm(&want->primary, FULL);
        tick(MODE);
        arm(&want->alternate, want->alternate.need - 1);
        tick(0);
        check(state->fireMode == PRIMARY && player.zoomed == 0 && state->state == STATE_IDLE, "a dry mode turns back");
        check(player.requestedWeapon == (fires ? weapon : WARHAMMER), "and the weapon stays while it can fire");
    } else if (want->kind == PUMPED && weapon == INFLATOR) {
        raise_weapon(weapon, 0, false);
        arm(&want->alternate, FULL);
        tick(MODE);
        arm(&want->alternate, want->alternate.need - 1);
        finish(FIRE);
        check(state->state == STATE_WIND_UP && player.ammo[1] == want->alternate.need - 1, "a dry wind up lets nothing go");
    } else if (want->kind == HELD) {
        raise_weapon(weapon, 0, false);
        arm(&want->alternate, FULL);
        tick(MODE);
        arm(&want->alternate, want->alternate.need - 1);
        tick(MODE | FIRE);
        check(state->state == STATE_HELD && player.marker == 0 && player.requestedWeapon == WARHAMMER, "a dry shot is put away");
    }
}

static void test_stunned(int weapon)
{
    const Weapon *want = &weapons[weapon];
    raise_weapon(weapon, 0, false);
    arm(&want->primary, FULL);
    arm(&want->alternate, FULL);
    player.aimTarget = &settings;
    player.icons = 2;
    player.jumpCooldown = 1.0f;
    check_refused("a stunned player turns no mode");
    tick(FIRE);
    check(state->state == STATE_IDLE, "a stunned player fires nothing");
}

/** Draws the held model once and returns how many models reached the renderer. */
static int draws(void)
{
    static u8 lookup[256]; /* a model lookup of zeros: the faked renderer reads none of it */
    drawn = 0;
    Weapon_DrawWeaponLookupModel(&player.weapon, state, (struct ActorRenderSettings *)lookup);
    return drawn;
}

/** The held model is drawn only when there is something to show: a view, the boomerang in the hand, and ammunition for
 *  the weapons from the bore up. */
static void test_hidden_model(int weapon)
{
    static GameplayCamera view;
    raise_weapon(weapon, 0, false);
    player.view = NULL;
    check(draws() == 0, "a seat with no view draws no model");
    player.view = &view;
    check(draws() == (weapon >= BORE ? 0 : 1), "an empty weapon from the bore up shows no model");
    arm(&weapons[weapon].primary, FULL);
    check(draws() == 1, "a supplied weapon shows its model");
    state->fireEnabled = 0;
    check(draws() == (weapon == BOOMERANG ? 0 : 1), "only a thrown boomerang leaves the hand");
}

/** The animated surfaces of a weapon run by the game clock from its first draw on, at a spawn as after a switch. */
static void test_first_images(int weapon)
{
    static GameplayCamera view;
    raise_weapon(weapon, 0, false);
    player.view = &view;
    arm(&weapons[weapon].primary, FULL);
    check(draws() == 1 && drawn_image == R_VARIATION_CYCLE, "a spawned weapon runs through the images of its surfaces");
    player.spinFrame = 3; /* the blades of the weapon before */
    player.selectedWeapon = (s16)((weapon + 1) % WEAPONS);
    Weaponai_ApplyWeaponSwitch(&player.weapon, state);
    check(player.selectedWeapon == weapon && draws() == 1 && drawn_image == R_VARIATION_CYCLE,
          "a weapon switched to forgets the image of the one before");
}

static void test_trigger_release(void)
{
    raise_weapon(RIFLE, 0, true);
    brain.fireRequested = 1;
    check(!Weapon_IsTriggerReleasedOrBlocked(&player.weapon, state, &player), "a bot that asks for a shot holds the trigger");
    check(brain.fireRequested == 0, "one request holds it once");
    check(Weapon_IsTriggerReleasedOrBlocked(&player.weapon, state, &player), "then it is released");
    raise_weapon(RIFLE, 0, false);
    player.inputFlags = FIRE;
    check(Weapon_IsTriggerReleasedOrBlocked(&player.weapon, state, &player), "an empty weapon holds nothing");
    arm(&weapons[RIFLE].primary, FULL);
    check(!Weapon_IsTriggerReleasedOrBlocked(&player.weapon, state, &player), "a held trigger with rounds");
}

static void fires(int weapon)
{
    const Rounds *primary = &weapons[weapon].primary;
    for (int computer = 0; computer < 2; ++computer) {
        test_primary(weapon, computer, primary->slot == FREE ? 0 : FULL);
        test_primary(weapon, computer, primary->need);
    }
}

static void dry(int weapon)
{
    const Rounds *primary = &weapons[weapon].primary;
    if (primary->slot == FREE) return; /* a blade needs no rounds */
    for (int computer = 0; computer < 2; ++computer) {
        test_dry_primary(weapon, computer, 0);
        test_dry_primary(weapon, computer, primary->need - 1);
    }
}

static void spun(int weapon)
{
    if (weapon == MINIGUN || weapon == EMACIATOR) test_spun_primary(weapon);
}

static void trigger(int weapon)
{
    if (weapon == RIFLE) test_trigger_release();
}

/** The behaviours, each run over every weapon. */
static const struct {
    const char *name;
    void (*run)(int weapon);
} behaviours[] = {
    {"primary", fires},           {"dry", dry},         {"alternate", test_alternate}, {"locked", test_locked},
    {"short", test_short},        {"stunned", test_stunned},
    {"hidden_model", test_hidden_model},                {"spun", spun},                {"trigger", trigger},
    {"first_images", test_first_images},
};

int main(int argc, char **argv)
{
    Test_Check(argc == 2, "one behaviour is named");
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine && Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK, "the options the weapons read");
    Sys_EngineBind(engine);
    test_inventory();
    size_t at = 0;
    while (at < sizeof behaviours / sizeof behaviours[0] && strcmp(argv[1], behaviours[at].name) != 0) ++at;
    Test_Check(at < sizeof behaviours / sizeof behaviours[0], "no behaviour of that name");
    for (int weapon = 0; weapon < WEAPONS; ++weapon) behaviours[at].run(weapon);
    Sys_EngineBind(nullptr);
    motech_engine_destroy(engine);
    return 0;
}
