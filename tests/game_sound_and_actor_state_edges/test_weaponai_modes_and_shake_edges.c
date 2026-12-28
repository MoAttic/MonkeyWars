/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Weapon AI ammunition costs, firing gates, spin, charge cues and camera shake with empty, negative
 * and largest counts and the frame step of a 1 Hz, a 37 Hz and a 984 Hz tick. */
#include "COMMON/AIPROFILE.H"
#include "COMMON/CALLBACK_TYPES.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/INTEGERSTATE244.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/PLAYER_ACTION_STATE.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/STATERECAT10.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/WORLD.H"
#include "PORT/GAME_OPTIONS.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"
#include "WEAPONS/WEAPONAI_DECAYSPINANDACTIVATEEFFECT.H"
#include "sys/sys_engine.h"
#include "test_check.h"

#include <math.h>
#include <string.h>

extern u32 Weapon_UpdateShakeAxis(CShakeAxis *axis);
extern s32 Weaponai_TryRequestFiringState(void *actor, void *attack);
extern ActorStateCallback Weaponai_SettleSpinToThirdTurn, Weaponai_UpdateSpinAndRepeatCue,
    Weaponai_UpdateChargeAndRepeatCue, Weaponai_UpdateAnimatedFiringMode,
    Weaponai_UpdateSpinAndAlternateFire;

enum {
    BOOMERANG = 1,
    MAG60 = 3,
    SHOTGUN = 4,
    FLARE = 9,
    INFLATOR = 14,
    BURSTER = 15,
    BORE = 18,
    WEAPONS = 22
};
enum { FIRE = 0x2000, MODE = 0x4000, SHIELD = 0x18400, IDLE = 2, FIRING = 4, WIND_UP = 5 };

/* Game frames a second. The game itself always builds 30; the others stress the step. */
static const float rates[] = {1.0f, 30.0f, 37.0f, 984.0f};
static SharedPlayer player;
static AiController brain;
static Shared_PlayerSettingsRecord settings;
static ControllerProfile pad;
static _Alignas(16) u8 definition[1024];
static struct Dest *const state = &player.weapon.behavior;

static void set_rate(float hz) {
    g_frameElapsedTime = (float)GAME_TIME_UNITS_PER_SECOND / hz;
}

/** Raises a weapon with no ammunition in the hands of a person outside a one player trial. */
static void raise_weapon(int weapon, float hz) {
    memset(&player, 0, sizeof player);
    memset(&brain, 0, sizeof brain);
    memset(&settings, 0, sizeof settings);
    memset(&pad, 0, sizeof pad);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&g_world, 0, sizeof g_world);
    g_gameSession.simFrozen = 1; /* a shot spawns no effect in a paused world */
    g_gameSession.players[0].active.count = 1;
    set_rate(hz);
    player.record = &settings;
    player.actor.definition = player.weapon.definition = definition;
    player.aiController = &brain;
    player.controller = &pad;
    player.character = g_playerActionStateHandlers;
    player.actionState = 5;
    player.health = 100;
    player.spin = 1.0f;
    player.icons = 1;
    player.selectedWeapon = player.requestedWeapon = (s16)weapon;
    player.weapon.kind = 1;
    state->animation = &player;
    state->table = g_weaponInfoByType[weapon]->states;
    Test_Check(Actor_RequestActorState(&player.weapon, state, IDLE), "the weapon is ready");
    state->fireMode = 1;
    state->fireEnabled = 1;
}

/** Every weapon and mode needs exactly its table cost, two weapons their own. */
static void test_ammo_costs(void) {
    for (int weapon = 0; weapon < WEAPONS; ++weapon) {
        for (int mode = 1; mode <= 2; ++mode) {
            const WeaponRecordClasses *classes = &g_weaponInfoByType[weapon]->classes;
            const s16 *cost = mode == 1 ? classes->weaponClass : classes->alternateClass;
            const s32 slot = cost ? cost[0] : -1;
            raise_weapon(weapon, 37.0f);
            state->fireMode = mode;
            if (slot == -1) {
                Test_Check(Player_HasAmmoForMode(&player, weapon) == -1,
                           "a mode with no rounds is always supplied");
                continue;
            }
            s32 need = cost[3];
            if (weapon == MAG60)
                need = mode == 1 ? 3 : 25;
            if (weapon == SHOTGUN)
                need = mode == 1 ? 5 : 48;
            const s32 held[] = {INT16_MIN, -1, 0, need - 1, need, INT16_MAX};
            for (int i = 0; i < 6; ++i) {
                player.ammo[slot] = (s16)held[i];
                Test_Check(Player_HasAmmoForMode(&player, weapon) == (held[i] >= need),
                           "the cost is the boundary");
            }
        }
    }
}

static void test_firing_gates(void) {
    raise_weapon(FLARE, 37.0f);
    player.ammo[1] = 9;
    Test_Check(!Weaponai_CanStartFiring(&player.weapon, state), "nine rounds are one short");
    player.ammo[1] = 10;
    Test_Check(Weaponai_CanStartFiring(&player.weapon, state), "ten rounds fire");
    state->chargeReserve = 0.001f;
    Test_Check(!Weaponai_CanStartFiring(&player.weapon, state), "a weapon still cooling holds");
    state->chargeReserve = -1.0e30f;
    player.jumpCooldown = 0.001f;
    Test_Check(!Weaponai_CanStartFiring(&player.weapon, state), "a stunned player holds");
    player.jumpCooldown = -1.0e30f;
    player.locked = 1;
    Test_Check(!Weaponai_CanStartFiring(&player.weapon, state), "a locked player holds");
    player.locked = 0;
    state->fireMode = 2;
    player.ammo[1] = 50;
    Test_Check(Weaponai_CanStartFiring(&player.weapon, state), "fifty rounds fire the second mode");
    state->chargeLevel = 0.001f;
    Test_Check(!Weaponai_CanStartFiring(&player.weapon, state), "a hot second mode holds");

    raise_weapon(BORE, 37.0f);
    player.ammo[3] = 1;
    Test_Check(!Weaponai_CanStartFiring(&player.weapon, state), "the bore waits for its lock");
    player.icons = 2;
    Test_Check(Weaponai_CanStartFiring(&player.weapon, state), "and fires with it");

    /* A bot's request is read once. */
    raise_weapon(FLARE, 37.0f);
    player.ammo[1] = 10;
    player.weapon.flags = 0x300000;
    player.computerControlled = 1;
    brain.fireRequested = 1;
    Test_Check(Weaponai_TryRequestFiringState(&player.weapon, state) == 1 && state->state == FIRING,
               "the request fires");
    Test_Check(brain.fireRequested == 0 &&
                   Weaponai_TryRequestFiringState(&player.weapon, state) == 0,
               "and is then used up");
}

static void test_alternate_charge_cost(float hz) {
    const int held[] = {INT16_MIN, -1, 0, 49, 50, INT16_MAX};
    for (int i = 0; i < 6; ++i) {
        raise_weapon(INFLATOR, hz);
        player.ammo[1] = (s16)held[i];
        player.actionFlags = MODE;
        Weaponai_UpdateSpinAndAlternateFire(&player.weapon, state);
        const bool winds = held[i] >= 50;
        Test_Check(state->state == (winds ? WIND_UP : IDLE) && state->fireMode == (winds ? 2 : 1),
                   "the second mode winds up from fifty rounds");
        Test_Check(player.ammo[1] == held[i], "winding up takes no rounds");
    }
}

/** The blade wheel of the boomerang stays between one and two frames an authored frame, and winds up in twenty of them. */
static void test_animated_spin(float hz) {
    raise_weapon(BOOMERANG, hz);
    player.ammo[1] = INT16_MAX;
    player.spin = -1.0e6f;
    Weaponai_UpdateAnimatedFiringMode(&player.weapon, state);
    Test_Check(player.spin == 1.0f, "a slow wheel is raised to one");
    state->fireMode = 2;
    const int steps = (int)ceilf(21.0f / Game_StepScale(g_frameElapsedTime));
    for (int i = 0; i < steps; ++i) {
        Weaponai_UpdateAnimatedFiringMode(&player.weapon, state);
        Test_Check(player.spin >= 1.0f && player.spin <= 2.0f && player.spinFrame >= 0 &&
                       player.spinFrame < 8,
                   "the wheel stays in range");
    }
    Test_Check(player.spin == 2.0f, "the wheel reaches full speed");
}

static void test_minigun_spin(float hz) {
    for (int sign = -1; sign <= 1; sign += 2) {
        raise_weapon(0, hz);
        state->state = FIRING;
        state->charge = (f32)sign * 1.0e6f;
        Weaponai_DecaySpinAndActivateEffect(&player.weapon, state);
        Test_Check(state->charge == (f32)sign * 1.0e6f && pad.effectPool.baseLevel == 1.0f,
                   "a firing spin is held");
        state->state = IDLE;
        state->charge = (f32)sign * 0.5f;
        state->pitch = 0.0f;
        for (int i = 0; i < 5000 && state->charge != 0.0f; ++i) {
            const f32 before = fabsf(state->charge);
            Weaponai_DecaySpinAndActivateEffect(&player.weapon, state);
            Test_Check(fabsf(state->charge) < before && state->charge * (f32)sign >= 0.0f,
                       "spin winds down to rest");
            Test_Check(pad.effectPool.baseLevel >= 0.0f && pad.effectPool.baseLevel <= 1.0f,
                       "rumble stays in range");
        }
        Test_Check(state->charge == 0.0f && isfinite(state->pitch), "the barrel stops");
    }
    const int held[] = {INT16_MIN, -1, 0, 1, INT16_MAX};
    for (int i = 0; i < 5; ++i) {
        raise_weapon(0, hz);
        player.ammo[1] = (s16)held[i];
        player.inputFlags = MODE;
        Weaponai_DecaySpinAndActivateEffect(&player.weapon, state);
        Test_Check((((u32)player.fxFlags & (u32)SHIELD) == (u32)SHIELD) == (held[i] > 0),
                   "the shield needs a round");
        Test_Check(player.fxTime == (held[i] > 0 ? 25.0f : 0.0f) && player.ammo[1] == held[i],
                   "and takes none");
    }
}

/** The three barrels come to rest on a third of a turn from any angle. */
static void test_third_turn(float hz) {
    static const f32 starts[] = {-1.0f, 0.0f, 1.2f, 3.0f, 5.5f, 44.0f, 1.0e4f};
    const f32 third = 2.0943952f;
    for (int i = 0; i < 7; ++i) {
        raise_weapon(0, hz);
        state->state = IDLE;
        state->pitch = starts[i];
        state->charge = -1.0f;
        const int ticks = (int)(90.0f / g_frameElapsedTime);
        for (int tick = 0; tick < ticks; ++tick) {
            Weaponai_SettleSpinToThirdTurn(&player.weapon, state);
            Test_Check(isfinite(state->pitch) && state->charge == 0.0f, "settling stays finite");
        }
        Test_Check(fabsf(state->pitch - third * roundf(state->pitch / third)) < 0.01f,
                   "a barrel rests on a third");
    }
}

static void test_charge_cues(float hz) {
    raise_weapon(BURSTER, hz);
    player.ammo[1] = INT16_MAX;
    player.inputFlags = FIRE;
    state->cueTimer = 0.0f;
    f32 charge = 0.0f;
    for (int i = 0; i < 100; ++i) {
        Weaponai_UpdateSpinAndRepeatCue(&player.weapon, state);
        Test_Check(state->cueTimer > 0.0f && state->cueTimer <= 2.5f, "the cue clock restarts");
        Test_Check(state->charge >= charge && state->charge <= 8.0f * 0.1f,
                   "the charge rises to its target");
        charge = state->charge;
    }
    player.inputFlags = 0;
    Weaponai_UpdateSpinAndRepeatCue(&player.weapon, state);
    Test_Check(state->state == IDLE && state->charge == charge,
               "a released trigger stops the charge");

    if (g_frameElapsedTime > 1.125f)
        return; /* a tick longer than the cue period leaves the second clock behind */
    raise_weapon(BURSTER, hz);
    player.ammo[1] = INT16_MAX;
    player.inputFlags = FIRE;
    state->cueTimer = 0.0f;
    for (int i = 0; i < 1000; ++i) {
        Weaponai_UpdateChargeAndRepeatCue(&player.weapon, state);
        Test_Check(state->cueTimer > 0.0f && state->cueTimer <= 1.125f && isfinite(state->charge),
                   "a steady cue clock");
    }
}

/** A kick of 9 shakes, never grows and dies out. How long that takes depends on the step. */
static void test_shake(float hz) {
    set_rate(hz);
    for (int mode = 0; mode <= 1; ++mode) {
        CShakeAxis axis = {.mode = mode, .value = 9.0f};
        u32 still = 0;
        for (int i = 0; i < 20000 && !still; ++i) {
            const f32 before = axis.value;
            still = Weapon_UpdateShakeAxis(&axis);
            Test_Check(isfinite(axis.m_Angle) && axis.m_Amp >= 0.0f && axis.m_Amp <= 18.0f &&
                           axis.value >= 0.0f && axis.value <= before,
                       "a shake stays in range");
        }
        Test_Check(still, "a shake dies out");
    }
    CShakeAxis quiet = {.mode = 1};
    Test_Check(Weapon_UpdateShakeAxis(&quiet) && quiet.m_Angle == 90.0f, "no kick, no shake");
    CShakeAxis negative = {.mode = 1, .value = -1.0e30f, .m_Amp = -5.0f};
    Test_Check(Weapon_UpdateShakeAxis(&negative) && negative.m_Amp == 0.0f,
               "a negative kick shakes nothing");
    CShakeAxis huge = {.mode = 1, .value = 1.0e30f};
    Test_Check(!Weapon_UpdateShakeAxis(&huge) && isfinite(huge.m_Amp) && isfinite(huge.m_Angle),
               "a huge kick is finite");
    CShakeAxis held = {.mode = 7, .value = 3.0f};
    for (int i = 0; i < 100; ++i)
        Weapon_UpdateShakeAxis(&held);
    Test_Check(held.m_Amp == 6.0f && held.value < 3.0f, "an unknown mode keeps its amplitude");
}

int main(void) {
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine && Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK,
               "the options the weapons read");
    Sys_EngineBind(engine);
    test_ammo_costs();
    test_firing_gates();
    for (int i = 0; i < 4; ++i) {
        test_alternate_charge_cost(rates[i]);
        test_animated_spin(rates[i]);
        test_minigun_spin(rates[i]);
        test_third_turn(rates[i]);
        test_charge_cues(rates[i]);
        test_shake(rates[i]);
    }
    Sys_EngineBind(nullptr);
    motech_engine_destroy(engine);
    puts("weaponai_modes_and_shake_edges: ok");
    return 0;
}
