/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The hidden console bridge from SDL fingers to seat 1 input events.
 *
 * The console cvar in_touch (0 on every platform, never a row of an Options page) switches the bridge. While it is 1,
 * the fingers feed motech_touch_step over the layout of the window and the events it writes become seat 1 events in the
 * ring of in_sdl.c: the move stick is the left stick axes, the look finger is raw motion, and the four touch buttons are
 * the south, east, west and north pad buttons of seat 1 and of the shared menu owner. While it is 0 every finger is
 * ignored, and a finger set that was held when it went back to 0 is released at the next finger event.
 */
#ifndef IN_TOUCH_H
#define IN_TOUCH_H

#include <SDL3/SDL_events.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Takes one SDL event when it is a finger event.
 * @param event The event as SDL delivered it.
 * @return True when the event is a finger event and was handled here, false for any other event.
 */
bool IN_TouchEvent(const SDL_Event *event);

/**
 * Sets the surface the layout derives from.
 * @param width Surface width, finite and positive, in the units of the look deltas (window pixels).
 * @param height Surface height, finite and positive.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a size that is not finite and positive.
 */
int IN_TouchSurface(float width, float height);

/**
 * Applies one finger sample and queues the seat 1 events the step writes.
 * @param id Finger id, unique among the fingers that are down.
 * @param x Position as a fraction of the surface width, 0 to 1.
 * @param y Position as a fraction of the surface height, 0 to 1, down.
 * @param down True while the finger touches, false when it lifts.
 * @return MOTECH_OK, or the negative status motech_touch_step or the ring returned. A refused sample changes nothing.
 */
int IN_TouchFinger(uint32_t id, float x, float y, bool down);

/**
 * Lifts every finger and queues the releases.
 */
void IN_TouchReset(void);

#ifdef __cplusplus
}
#endif

#endif
