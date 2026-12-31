/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The one SDL gamepad owner and the translation of SDL events into MoTechInputEvent.
 *
 * Sys_PollInput pumps SDL and hands every event to IN_SdlEvent. The translated events wait in a ring that the plugin
 * poll drains. Gamepads are opened here and nowhere else: the first free player slot takes a new pad. A pad no player
 * holds stays open, and its buttons and sticks are menu actions of the spare menu seat alone (in_actions.h).
 */
#ifndef IN_SDL_H
#define IN_SDL_H

#include <stdbool.h>
#include <stddef.h>

#include "motech/input.h"

union SDL_Event;

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Translates one SDL event and queues the input events it makes.
 * @param event The event as SDL delivered it.
 */
void IN_SdlEvent(const union SDL_Event *event);

/**
 * States whether the window holds the mouse in relative mode. Motion turns the view only while it does. The motion of a free
 * pointer is a place on the screen, such as the jump to the middle of a new window, so it moves the menu pointer alone.
 * @param captured True while SDL holds the relative mode.
 */
void IN_SdlMouseCaptured(bool captured);

/**
 * Starts or stops SDL text input, which also raises and lowers the on screen keyboard. The plugin calls it once a frame. It is
 * on while the console is open, and while a name entry is up whose screen the player tapped. Text input goes to the window with
 * the keyboard focus, and to the primary window while no window has it, as on Android.
 * @param console_up True while the console is open.
 */
void IN_SdlTextInput(bool console_up);

/**
 * Queues one event made by the plugin, such as a scripted press of the scenario runner.
 * @param event The event to queue.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for no event or a value or delta that is not finite, or MOTECH_ERR_FULL when the
 * ring is full.
 */
int IN_SdlPush(const MoTechInputEvent *event);

/**
 * Takes the oldest queued event.
 * @param out Receives the event.
 * @return 1 when an event was written, 0 when the ring is empty.
 */
int IN_SdlPop(MoTechInputEvent *out);

/**
 * Lists a release event for every button that is held down.
 * @param out Receives up to capacity events.
 * @param capacity Size of out.
 * @return The number of events written.
 */
size_t IN_SdlHeld(MoTechInputEvent *out, size_t capacity);

/**
 * Counts the events dropped because the ring was full.
 * @return The number dropped since start.
 */
unsigned IN_SdlDropped(void);

/**
 * Opens every connected gamepad that no slot holds yet.
 * @return The number of pads opened.
 */
int IN_SdlScan(void);

/**
 * Plugs a player in on the first connected pad no player holds, or takes the pad of a player away. The players above a
 * player that left move down.
 * @param player Zero based player 1 to 3. The first player is always plugged in.
 * @param on True to plug the player in.
 * @return MOTECH_OK, also when the player is in that state already, MOTECH_ERR_INVALID for the first player or a player
 * out of range, MOTECH_ERR_NOT_FOUND when no pad is free, or the refusal of the pad.
 */
int IN_SdlSeatPlug(int player, bool on);

/**
 * Turns the input of a player to the next connected one. The first player also has the keyboard and mouse alone, which
 * frees its pad. A pad another player holds changes places with the pad of this player.
 * @param player Zero based player.
 * @param delta Minus one or one.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a player out of range, MOTECH_ERR_NOT_FOUND when there is no other input, or
 * the refusal of a pad.
 */
int IN_SdlSeatTurn(int player, int delta);

/**
 * Tests a player slot for a connected gamepad.
 * @param player Zero based player.
 * @return True when a pad is open in the slot.
 */
bool IN_SdlPadConnected(int player);

/**
 * Tests a player slot for a rumble motor.
 * @param player Zero based player.
 * @return True when the pad of the slot reports a rumble motor.
 */
bool IN_SdlRumblePresent(int player);

/**
 * Names the pad of a player slot.
 * @param player Zero based player.
 * @return The name SDL gives the pad, or nullptr for an empty slot.
 */
const char *IN_SdlPadName(int player);

/**
 * Tells whether the pad of a player slot may vibrate in an automatic run (in_runner.h).
 * @param player Zero based player.
 * @return True for the one virtual pad a vibration test named.
 */
bool IN_SdlRunnerVibrates(int player);

/**
 * Starts or stops rumble on the pad of a player slot.
 * @param player Zero based player.
 * @param strength 0.0 to 1.0, 0 stops the motor.
 * @param milliseconds Duration.
 * @return MOTECH_OK, or a negative MoTechStatus.
 */
int IN_SdlRumble(int player, float strength, uint32_t milliseconds);

/**
 * Applies the raw input row to the relative mouse of SDL: on gives the counts of the mouse as the device sends them, off lets
 * the pointer speed and curve of the system scale them. SDL reads the hint at once, also while the mouse is captured.
 * @return True when SDL holds the state of the row.
 */
bool IN_SdlMouseRaw(void);

/**
 * Closes every pad and empties the ring.
 */
void IN_SdlShutdown(void);

#ifdef __cplusplus
}
#endif

#endif
