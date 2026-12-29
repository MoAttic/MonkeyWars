/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef IN_LOOK_H
#define IN_LOOK_H

#include <stdbool.h>

#include "motech/look.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Tuning of the PC layout's look (ENGINE/CONTPAD, AI/PLAYER_UPDATEPLAYERCAMERA). Angles are staged in radians. */
#define IN_LOOK_RAD_PER_DEGREE 0.017453292519943295
#define IN_LOOK_RAD_PER_DEGREE_F 0.017453294f
/* Turn for one unit of IN_ModernInput.mouse, which is a count of relative motion times the mouse sensitivity setting: the
 * setting is the player's, this is the angle the unit stands for. The turn is linear in the unit: acceleration and
 * smoothing, which a player may turn on, act on the counts before (in_mouse.h). */
#define IN_LOOK_MOUSE_DEGREES_PER_UNIT 0.025
/* The game clock advances 15 units a second. A look rate of one stick unit (IN_ModernInput.aim, sensitivity units) turns
 * 10/15 degree for each game clock unit, which is 10 degrees a second for each stick unit. Tuned. */
#define IN_LOOK_STICK_DEGREES_PER_CLOCK_UNIT (10.0 / 15.0)
/* The arena's full stick, in stick units (in_pad.h IN_STICK_MAX), and what one unit of it turned in the legacy view: 80 units
 * at 0.71619713 degrees is 57.2958 degrees, one radian, the pitch range a full stick reaches. */
#define NATIVE_LOOK_STICK_FULL 80.0f
#define IN_LOOK_LEGACY_DEGREES_PER_STICK_UNIT 0.71619713f
/* A held look button counts as the stick pushed to a fifth of full travel (80 / 5). */
#define IN_LOOK_DIGITAL_LEVEL 16.0

typedef struct {
    double x, y;
} NativeMouseLook;

typedef struct {
    float x, y;
} IN_Stick;

typedef struct {
    IN_Stick move, aim; /* Movement levels and look rate in sensitivity units. */
    NativeMouseLook mouse; /* Relative counts scaled by mouse sensitivity. */
    NativeMouseLook turn;  /* The same counts as radians, yaw right and pitch up positive: IN_LookMouseAngles of mouse. */
    int has_sample;
} IN_ModernInput;

/* Read the latest levels and consume the accumulated mouse displacement. */
IN_ModernInput IN_ModernInputRead(int player);
/* Stages the whole turn of a tick, in radians. stick is the part of it that a stick or a held look button gave. */
void IN_LookStage(int player, NativeMouseLook angles, NativeMouseLook stick);

/* Read and consume yaw and pitch displacement in radians. */
NativeMouseLook IN_LookTakeStep(int player);
/* The stick's part of the turn staged since the game last read the input. The view reads it after the step is taken. */
NativeMouseLook IN_LookStagedStick(int player);

/* Gives back a mouse delta the game could not apply this tick (a cooldown, the weapon wheel), so the next tick that can turn
 * the view applies it instead of dropping it. */
void IN_LookDeferMouse(int player, NativeMouseLook mouse);

/* The radians a count of mouse units turns the view: yaw (right is positive) in x, pitch (up is positive) in y. Linear, with
 * the MoTech look tune and nothing else. A count that is not finite turns nothing, after saying so on stderr. */
NativeMouseLook IN_LookMouseAngles(NativeMouseLook units);

/* The game built a frame. A player whose view did not read the mouse since the frame before has no view to turn, as in a
 * boot screen, a demo or a death, so the counts it holds are dropped and never reach a later picture or view. */
void IN_LookFrameBuilt(void);

/* How far the view of a built frame can still turn: whether it turns sideways at all, and the radians left down and up
 * before the end of its range. */
typedef struct {
    bool yaw;
    double down, up;
} IN_LookRoom;

/* The view of a player took the mouse for the frame that is being built, and this is the room it has left. A frame built
 * with no such call has a view that holds still, as in a cooldown or a ride, so no late offset turns its pictures. */
void IN_LookViewTurned(int player, IN_LookRoom room);

/* How far a stick, a look button or the bot that plays a seat turned the view of that seat in the tick, in radians as the view
 * moved: yaw (right is positive) in x, pitch (up is positive) in y. They turn the view in ticks alone, so the pictures until
 * the next frame show this turn on the way (R_ViewStepSet). The mouse is no part of it: every picture has the whole mouse turn
 * already. A seat is a view of the split screen below COM_SEAT_MAX, as Camera_PlayerOf gives it: the port of a local player,
 * and a place past the ports for a watched bot. The end of the built frame (IN_LookFrameBuilt) drops it, so a view that
 * nothing turned has none. */
void IN_LookViewStepSet(int seat, NativeMouseLook step);
NativeMouseLook IN_LookViewStep(int seat);

/* The mouse units polled since the last tick, which the next tick samples. Each poll replaces what the poll before gave. */
void IN_LookWaiting(int player, NativeMouseLook mouse);

/* Late latch, for the renderer. The mouse turn in radians since the game last read the mouse for a frame it builds, the
 * counts still waiting for a tick included: yaw (right is positive) in x, pitch (up is positive) in y. It is an offset from
 * the pose of the built frame, which is not interpolated, so it is exactly the counts that frame lacks at any picture rate
 * and a turn is never doubled. It never goes past the room of the view, so the next built frame takes nothing back. It turns the
 * view of this player alone (R_FrameLatch). */
NativeMouseLook IN_LookLateOffset(int player);

/* The turn damping of the marker spring. The raw look has none, so it is always 1. */
float IN_TurnSpringScaleNow(void);

/* Report the active profile's scheme for WALK and look routing (0 NORMAL, 1 ARCADE, 2 PC). Returns 0 and changes nothing,
 * after saying so on stderr, for a player or a scheme that is not one. */
int IN_LookScheme(int player, int scheme);

/* The relative mouse capture. The window owner states the console, the pause and the touch mode of the game, then asks
 * with what it reads from the window. The mouse is captured only when a mouse exists, the window is focused and active, and
 * no menu, console, pause or touch mode is up. The system cursor shows when a mouse exists and no capture is on. */
void IN_LookCaptureSet(bool console_open, bool paused, bool touch_mode);
MoTechCaptureDecision IN_LookCaptureDecide(bool has_mouse, bool focused, bool active, bool menu_open);

#ifdef __cplusplus
}
#endif
#endif
