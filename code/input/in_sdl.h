/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The one SDL gamepad owner and the translation of SDL events into MoTechInputEvent.
 *
 * Sys_PollInput pumps SDL and hands every event to IN_SdlEvent. The translated events wait in a ring that the plugin
 * poll drains. Gamepads are opened here and nowhere else: the first free player slot takes a new pad.
 */
#ifndef IN_SDL_H
#define IN_SDL_H

#include <SDL3/SDL_events.h>
#include <stddef.h>

#include "motech/input.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Translates one SDL event and queues the input events it makes.
 * @param event The event as SDL delivered it.
 */
void IN_SdlEvent(const SDL_Event *event);

/**
 * Queues one event made by the plugin, such as a scripted press of the scenario runner.
 * @param event The event to queue.
 * @return MOTECH_OK, or MOTECH_ERR_FULL when the ring is full.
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
 * Starts or stops rumble on the pad of a player slot.
 * @param player Zero based player.
 * @param strength 0.0 to 1.0, 0 stops the motor.
 * @param milliseconds Duration.
 * @return MOTECH_OK, or a negative MoTechStatus.
 */
int IN_SdlRumble(int player, float strength, uint32_t milliseconds);

/**
 * Closes every pad and empties the ring.
 */
void IN_SdlShutdown(void);

#ifdef __cplusplus
}
#endif

#endif
