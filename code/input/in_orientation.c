/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "in_orientation.h"

#include <stdio.h>

#include "motech/orientation.h"
#include "motech/status.h"
#include "qcommon/com_screen.h"

#ifdef __ANDROID__
#include "shimmy/runtime/orientation.h"
#endif

/* The value in force, MOTECH_ORIENTATION_COUNT before the first one. */
static MoTechOrientation in_force = MOTECH_ORIENTATION_COUNT;

/* Asks Android how the Activity stands. A PC has nothing to ask. */
static bool request(MoTechOrientation value) {
#ifdef __ANDROID__
    int32_t asked = 0;
    return motech_orientation_android_request(value, &asked) == MOTECH_OK && shimmy_android_request_orientation(asked);
#else
    (void)value;
    return true;
#endif
}

bool IN_OrientationSync(const MoTechCvarRegistry *cvars) {
    const MoTechCvar *held = motech_cvar_find(cvars, MOTECH_ORIENTATION_CVAR);
    MoTechOrientation value = MOTECH_ORIENTATION_AUTO;
    uint32_t turns = 0;
    if (!held || motech_orientation_parse(motech_cvar_string(held), &value) != MOTECH_OK)
        return false;
    if (value == in_force)
        return true;
    if (motech_orientation_turns(value, &turns) != MOTECH_OK || !request(value))
        return false;
    in_force = value;
    Com_SetScreenTurns(turns);
    return true;
}

void IN_OrientationPlace(float *x, float *y, float window_w, float window_h) {
    MoTechOrientationPoint place;
    if (motech_orientation_point(Com_ScreenTurns(), (MoTechOrientationPoint){window_w, window_h},
                                 (MoTechOrientationPoint){*x, *y}, &place) != MOTECH_OK)
        return;
    *x = place.x;
    *y = place.y;
}

/* Turns one movement on the glass. */
static void movement(float *x, float *y) {
    MoTechOrientationPoint moved;
    if (motech_orientation_delta(Com_ScreenTurns(), (MoTechOrientationPoint){*x, *y}, &moved) != MOTECH_OK)
        return;
    *x = moved.x;
    *y = moved.y;
}

void IN_OrientationEvent(SDL_Event *event, int window_w, int window_h) {
    if (Com_ScreenTurns() == 0u)
        return;
    const float width = (float)window_w;
    const float height = (float)window_h;
    switch (event->type) {
    case SDL_EVENT_MOUSE_MOTION:
        IN_OrientationPlace(&event->motion.x, &event->motion.y, width, height);
        movement(&event->motion.xrel, &event->motion.yrel);
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        IN_OrientationPlace(&event->button.x, &event->button.y, width, height);
        break;
    case SDL_EVENT_MOUSE_WHEEL:
        IN_OrientationPlace(&event->wheel.mouse_x, &event->wheel.mouse_y, width, height);
        break;
    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_MOTION:
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_CANCELED:
        /* A finger is a share of the window, so the window is 1 by 1. */
        IN_OrientationPlace(&event->tfinger.x, &event->tfinger.y, 1.0f, 1.0f);
        movement(&event->tfinger.dx, &event->tfinger.dy);
        break;
    default:
        break;
    }
}
