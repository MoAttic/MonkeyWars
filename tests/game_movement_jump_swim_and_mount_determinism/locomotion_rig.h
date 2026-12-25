/* SPDX-License-Identifier: GPL-3.0-or-later */
/* One player over a flat floor. The state handlers, the thrust and view code, the state table, the
 * movement tables, the collision profiles and the gravity integrator are the game's own. */
#ifndef LOCOMOTION_RIG_H
#define LOCOMOTION_RIG_H

#include "COMMON/AIPROFILE.H"
#include "COMMON/GAMEPLAY_MOVEMENT.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/MOTION_STEP.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/PLAYER_ACTION_STATE.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/WORLD.H"
#include "WEAPONS/PLAYER_MOVEMENT_INTERFACES.H"
#include "test_check.h"

#include <math.h>
#include <stdint.h>
#include <string.h>

enum {
    STATE_STAND = 2,
    STATE_WALK = 3,
    STATE_CROUCH = 4,
    STATE_JUMP = 5,
    STATE_AIR = 6,
    STATE_LEAP = 7,
    STATE_LEAP_FALL = 8,
    STATE_WADE = 10,
    STATE_FLOAT_STILL = 11,
    STATE_FLOAT_MOVING = 12,
    STATE_FLOAT_POSE = 13,
    STATE_CLIMB = 15
};

enum { PRESS_BOOST_BACK = 4, PRESS_BOOST = 8, PRESS_JUMP = 0x10 };

/* The body's contact bits, as the mover reports them. */
enum {
    BODY_GROUND = 1,
    BODY_CLIMB_TOUCH = 0x80,
    BODY_CLIMB = 0x100,
    BODY_WATER = 0x1000,
    BODY_WADE = 0x2000
};

enum { RIG_SOUNDS = 64 };

typedef struct {
    float stick, strafe, lift, pitch;
    s32 held;    /* buttons down */
    s32 pressed; /* buttons that went down on this tick */
    s32 dodge;
} RigInput;

typedef struct {
    SharedPlayer player;
    Shared_PlayerSettingsRecord record;
    ControllerProfile pad;
    _Alignas(16) u8 definition[1024];
    RigInput in;
    float floorY;
    uint32_t sounds[RIG_SOUNDS];
    int soundCount;
    uint64_t digest;
} Rig;

/* What the wrapped collision world answers and records. */
typedef struct {
    Shared_Surface *surface;
    LevelActor *platform;
    CVector3 platformStep;
    float platformTurn;
    int placements;
    CVector3 spawn;
    int releases;
    int mountRequests;
    s32 mountAction;
} RigWorld;

extern RigWorld g_rigWorld;

/** The player of the running test. */
Rig *Rig_Fresh(int fill);
LevelActor *Rig_Body(Rig *rig);
void Rig_Enter(Rig *rig, int state);
/** One tick at the rate: the current state's handler, then gravity and the floor. */
void Rig_Tick(Rig *rig, int hz);
/** Ticks for the duration, holding the current input. A button press counts on the first tick only.
 */
void Rig_Run(Rig *rig, int hz, float seconds);
/** The step of one tick in the game's time units. */
float Rig_Step(int hz);
bool Rig_Heard(const Rig *rig, uint32_t cue);
void Rig_Mix(Rig *rig);

static inline bool Rig_Near(float a, float b, float tolerance) {
    return fabsf(a - b) <= tolerance;
}

#endif
