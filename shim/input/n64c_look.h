/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_LOOK_H
#define N64C_LOOK_H

#ifdef __cplusplus
extern "C" {
#endif

/* Tuning of the PC layout's look (ENGINE/CONTPAD, AI/PLAYER_UPDATEPLAYERCAMERA). Angles are staged in radians. */
#define N64C_LOOK_RAD_PER_DEGREE 0.017453292519943295
#define N64C_LOOK_RAD_PER_DEGREE_F 0.017453294f
/* Turn for one unit of N64cModernInput.mouse, which is a pixel of relative motion times the mouse sensitivity setting: the
 * setting is the player's, this is the angle the unit stands for. Tuned. */
#define N64C_LOOK_MOUSE_DEGREES_PER_UNIT 0.025
/* The game clock advances 15 units a second. A look rate of one stick unit (N64cModernInput.aim, sensitivity units) turns
 * 10/15 degree for each game clock unit, which is 10 degrees a second for each stick unit. Tuned. */
#define N64C_LOOK_STICK_DEGREES_PER_CLOCK_UNIT (10.0 / 15.0)
/* The arena's full stick, in stick units (n64c_input.c STICK_MAX), and what one unit of it turned in the legacy view: 80 units
 * at 0.71619713 degrees is 57.2958 degrees, one radian, the pitch a full stick reaches. */
#define N64C_LOOK_STICK_FULL 80.0f
#define N64C_LOOK_LEGACY_DEGREES_PER_STICK_UNIT 0.71619713f
/* A held look button counts as the stick pushed to a fifth of full travel (80 / 5). */
#define N64C_LOOK_DIGITAL_LEVEL 16.0

typedef struct {
    double x, y;
} N64cMouseLook;

typedef struct {
    float x, y;
} N64cStick;

typedef struct {
    N64cStick move, aim; /* Movement levels and look rate in sensitivity units. */
    N64cMouseLook mouse; /* Relative pixel displacement scaled by mouse sensitivity. */
    int has_sample;
} N64cModernInput;

/* Read the latest levels and consume the accumulated mouse displacement. */
N64cModernInput n64c_modern_input_read(int player);
void n64c_look_stage(int player, N64cMouseLook angles);

/* Read and consume yaw and pitch displacement in radians. */
N64cMouseLook n64c_look_take_step(int player);

/* Report the active profile's scheme for WALK and look routing (0 NORMAL, 1 ARCADE, 2 PC). Returns 0 and changes nothing,
 * after saying so on stderr, for a player or a scheme that is not one. */
int n64c_look_scheme(int player, int scheme);

#ifdef __cplusplus
}
#endif
#endif
