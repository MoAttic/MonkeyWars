/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef NATIVE_LOOK_H
#define NATIVE_LOOK_H

#include "native_look_math.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Tuning of the PC layout's look (ENGINE/CONTPAD, AI/PLAYER_UPDATEPLAYERCAMERA). Angles are staged in radians. */
#define NATIVE_LOOK_RAD_PER_DEGREE 0.017453292519943295
#define NATIVE_LOOK_RAD_PER_DEGREE_F 0.017453294f
/* Turn for one unit of NativeModernInput.mouse, which is a pixel of relative motion times the mouse sensitivity setting: the
 * setting is the player's, this is the angle the unit stands for. Tuned. */
#define NATIVE_LOOK_MOUSE_DEGREES_PER_UNIT 0.025
/* The game clock advances 15 units a second. A look rate of one stick unit (NativeModernInput.aim, sensitivity units) turns
 * 10/15 degree for each game clock unit, which is 10 degrees a second for each stick unit. Tuned. */
#define NATIVE_LOOK_STICK_DEGREES_PER_CLOCK_UNIT (10.0 / 15.0)
/* The arena's full stick, in stick units (native_input.c STICK_MAX), and what one unit of it turned in the legacy view: 80 units
 * at 0.71619713 degrees is 57.2958 degrees, one radian, the pitch a full stick reaches. */
#define NATIVE_LOOK_STICK_FULL 80.0f
#define NATIVE_LOOK_LEGACY_DEGREES_PER_STICK_UNIT 0.71619713f
/* A held look button counts as the stick pushed to a fifth of full travel (80 / 5). */
#define NATIVE_LOOK_DIGITAL_LEVEL 16.0

typedef struct {
    double x, y;
} NativeMouseLook;

typedef struct {
    float x, y;
} NativeStick;

typedef struct {
    NativeStick move, aim; /* Movement levels and look rate in sensitivity units. */
    NativeMouseLook mouse; /* Relative pixel displacement scaled by mouse sensitivity. */
    int has_sample;
} NativeModernInput;

/* Read the latest levels and consume the accumulated mouse displacement. */
NativeModernInput native_modern_input_read(int player);
void native_look_stage(int player, NativeMouseLook angles);

/* Read and consume yaw and pitch displacement in radians. */
NativeMouseLook native_look_take_step(int player);

/* Gives back a mouse delta the game could not apply this tick (a cooldown, the weapon wheel), so the next tick that can turn
 * the view applies it instead of dropping it. */
void native_look_defer_mouse(int player, NativeMouseLook mouse);

/* Late latch, for the renderer. The mouse turn in radians since the last game tick read the mouse, with every count up to this
 * call in it: yaw (right is positive) in x, pitch (up is positive) in y. Each render picture calls it once with its alpha
 * between the ticks. It is an offset from the pose the interpolation builds, plus what the window before showed, which falls
 * away as alpha rises, so the camera does not step back at a tick and a turn is never doubled. */
NativeMouseLook native_look_late_offset(int player, double alpha);
/* The offset of the first player whose offset is not zero, 1 when there is one, else 0 with a zero offset. */
int native_look_late_primary(NativeMouseLook *offset, double alpha);

/* The smoothed turn per player (native_look_math.h) the standing state reads, and the spring scale the aim marker reads. The game
 * thread alone uses them. */
NativeTurnTrack *native_turn_tracker(int player);
float native_turn_spring_scale_now(void);

/* Report the active profile's scheme for WALK and look routing (0 NORMAL, 1 ARCADE, 2 PC). Returns 0 and changes nothing,
 * after saying so on stderr, for a player or a scheme that is not one. */
int native_look_scheme(int player, int scheme);

#ifdef __cplusplus
}
#endif
#endif
