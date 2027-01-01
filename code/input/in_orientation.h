/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Screen Orientation on the input side: it follows the r_orientation cvar, and it turns the places and movements of
 * the pointer and of fingers from the glass onto the upright picture.
 */
#ifndef IN_ORIENTATION_H
#define IN_ORIENTATION_H

#include <stdbool.h>

#include <SDL3/SDL_events.h>

#include "motech/cvar.h"

/**
 * Puts the setting in force when it changed: the turn of the picture, and on Android the request of the Activity.
 * @param cvars Registry that holds r_orientation.
 * @return False when the cvar is missing, holds no orientation or Android refuses it.
 */
bool IN_OrientationSync(const MoTechCvarRegistry *cvars);

/**
 * Turns one event onto the upright picture. An event without a place or a movement is left as it is.
 * @param event The event, changed in place.
 * @param window_w Width of the window on the glass, in the units of the mouse events.
 * @param window_h Height of the window on the glass.
 */
void IN_OrientationEvent(SDL_Event *event, int window_w, int window_h);

/**
 * Turns one place on the glass onto the upright picture.
 * @param x Place from the left, replaced.
 * @param y Place from the top, replaced.
 * @param window_w Width of the window on the glass.
 * @param window_h Height of the window on the glass.
 */
void IN_OrientationPlace(float *x, float *y, float window_w, float window_h);

#endif
