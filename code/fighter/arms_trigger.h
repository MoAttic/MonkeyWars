/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The hands of a pack weapon and the flight of what it throws, as plain steps over the numbers of monkeywars.weapon/1.
 * Nothing here knows the game: the caller brings the time, the trigger and the rounds, and carries out what a step answers.
 */
#ifndef ARMS_TRIGGER_H
#define ARMS_TRIGGER_H

#include <stdbool.h>
#include <stdint.h>

#include "assets/pack_weapon.h"
#include "motech/vec3.h"

/** What the hands do. */
typedef enum ArmsPhase { ARMS_READY, ARMS_WINDING, ARMS_RELOADING } ArmsPhase;

/** What a step started, one bit each, for the sounds and the clips. */
enum : uint32_t { ARMS_CUE_FIRE = 1, ARMS_CUE_RELOAD = 2, ARMS_CUE_EMPTY = 4, ARMS_CUE_SPIN = 8, ARMS_CUE_CHARGE = 16 };

/** The hands of one player. All zero for a weapon just raised. */
typedef struct ArmsHands {
    ArmsPhase phase;
    float wait;  /* seconds until the next shot */
    float wound; /* seconds the weapon was wound up */
    float reload; /* seconds of the reload left */
    float since; /* seconds since the last shot or since the phase began */
    bool held;   /* the trigger at the step before */
} ArmsHands;

/** The share of its damage and its arrow speed that a bow keeps when it is let go at once. */
static constexpr float ARMS_DRAW_LEAST = 0.25f;

/** The buttons of one step, as the hands of a weapon read them. A player who may not attack holds none of them. */
typedef struct ArmsButtons {
    bool primary; /* the fire button is held */
    bool second;  /* the second button is held */
    bool pressed; /* the second button went down in this step */
    bool bot;     /* a bot, which has the fire button alone */
} ArmsButtons;

/** What the buttons ask of the hands. */
typedef struct ArmsUse {
    uint32_t mode; /* the mode in use, 0 or 1 */
    bool held;     /* the trigger of that mode */
    bool refused;  /* the second button was pressed and there is nothing to turn to */
} ArmsUse;

/**
 * Turns the buttons of a step into the mode and its trigger. A change of the mode starts the hands anew and keeps the cadence.
 * With PACK_SECOND_FIRE the fire button goes first, and a weapon that winds up or reloads keeps its mode to the end.
 * @param hands The hands.
 * @param second What the second button does.
 * @param mode The mode in use, 0 or 1.
 * @param armed Whether each mode has the rounds of a shot, false for a mode that the weapon does not have.
 * @param buttons The buttons.
 * @return The mode and its trigger.
 */
ArmsUse Arms_Use(ArmsHands *hands, Pack_SecondButton second, uint32_t mode, const bool armed[PACK_WEAPON_MODES],
                 const ArmsButtons *buttons);

/**
 * Gives the share of its speed that a projectile leaves with: that of the draw for a bow, else all of it.
 * @param mode The mode.
 * @param power The share of the damage of the shot.
 * @return The share.
 */
float Arms_LaunchShare(const Pack_WeaponMode *mode, float power);

/** One step of the hands. */
typedef struct ArmsInput {
    float seconds;
    bool held;   /* the trigger now */
    bool barred; /* the player may not attack: a wind up or a draw is dropped, not fired */
    bool repeat; /* a bot: a held trigger counts as pressed anew for each shot */
    int32_t rounds;  /* in the store of the weapon, those in the magazine among them. -1 for a weapon that needs none */
    int32_t loaded;  /* in the magazine */
} ArmsInput;

/** What the caller carries out after a step. */
typedef struct ArmsAnswer {
    uint32_t cues;
    bool fired;
    float power;    /* the share of the damage, 1 but for a charge or a draw let go early */
    int32_t rounds, loaded; /* after the step */
} ArmsAnswer;

/**
 * Tells whether the rounds are there for one shot.
 * @param ammo The ammunition of the weapon.
 * @param mode The mode.
 * @param rounds The rounds in the store, -1 for a weapon that needs none.
 * @return True when they are.
 */
bool Arms_Armed(const Pack_WeaponAmmo *ammo, const Pack_WeaponMode *mode, int32_t rounds);

/**
 * Steps the hands.
 * @param hands The hands.
 * @param ammo The ammunition of the weapon.
 * @param mode The mode in use.
 * @param input The step.
 * @return What it fires, spends and starts.
 */
ArmsAnswer Arms_Step(ArmsHands *hands, const Pack_WeaponAmmo *ammo, const Pack_WeaponMode *mode, const ArmsInput *input);

/**
 * Turns a direction by a random part of the spread of a mode.
 * @param way The direction, of unit length.
 * @param spread The half angle of the cone in degrees.
 * @param around A share from 0 to 1 of a full turn about the direction.
 * @param out A share from 0 to 1 of the way from the middle to the rim. Equal shares cover equal parts of the disc.
 * @return The direction of the pellet, of unit length.
 */
MoTechVec3 Arms_Spread(MoTechVec3 way, float spread, float around, float out);

/** A projectile in flight, in metres and seconds. */
typedef struct ArmsFlight {
    MoTechVec3 place, velocity;
    float left; /* seconds until it ends by itself */
    uint32_t bounces;
} ArmsFlight;

/**
 * Starts a flight.
 * @param shot The projectile.
 * @param from Where it starts.
 * @param way Its direction, of unit length.
 * @return The flight.
 */
ArmsFlight Arms_Launch(const Pack_Projectile *shot, MoTechVec3 from, MoTechVec3 way);

/**
 * Steps a flight and leaves the old place in place, so that the caller sweeps from it.
 * @param flight The flight. Its velocity turns toward the target and falls by the gravity.
 * @param shot The projectile.
 * @param target The place it homes on, nullptr for none.
 * @param seconds The step.
 * @return Where it stands after the step when nothing stops it.
 */
MoTechVec3 Arms_Fly(ArmsFlight *flight, const Pack_Projectile *shot, const MoTechVec3 *target, float seconds);

/**
 * Lets a flight bounce off a wall.
 * @param flight The flight.
 * @param at Where it hit.
 * @param normal The normal of the wall, of unit length.
 * @return False when it has no bounce left. The flight then ends there.
 */
bool Arms_Bounce(ArmsFlight *flight, MoTechVec3 at, MoTechVec3 normal);

/**
 * Finds the point to aim at so that a projectile meets a moving target.
 * @param from The muzzle.
 * @param target Where the target stands.
 * @param velocity How it moves, metres in a second.
 * @param speed The speed of the projectile, 0 for a shot that arrives at once.
 * @param lead The share of the way to aim ahead, from 0 to 1.
 * @return The point.
 */
MoTechVec3 Arms_Lead(MoTechVec3 from, MoTechVec3 target, MoTechVec3 velocity, float speed, float lead);

/**
 * Gives the damage of a splash.
 * @param mode The mode.
 * @param distance Metres from its middle to the body.
 * @return Health points, falling evenly to 0 at the radius.
 */
float Arms_Splash(const Pack_WeaponMode *mode, float distance);

#endif
