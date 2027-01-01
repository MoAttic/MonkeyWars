/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Screen Orientation turns the places of the pointer and of fingers onto the upright picture. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "in_orientation.h"
#include "qcommon/com_screen.h"

static bool near(float a, float b) { return fabsf(a - b) < 0.001f; }

/* A check that runs in every build type. */
#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            (void)fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
            exit(1); \
        } \
    } while (0)

int main(void) {
    int width = 1080, height = 1920;
    Com_ScreenUpright(&width, &height);
    CHECK(width == 1080 && height == 1920);

    SDL_Event click = {.button = {.type = SDL_EVENT_MOUSE_BUTTON_DOWN, .x = 10.0f, .y = 20.0f}};
    IN_OrientationEvent(&click, 1080, 1920);
    CHECK(near(click.button.x, 10.0f) && near(click.button.y, 20.0f));

    /* A picture turned 90 degrees has its top left corner at the top right of the glass. */
    Com_SetScreenTurns(1);
    Com_ScreenUpright(&width, &height);
    CHECK(width == 1920 && height == 1080);
    click.button.x = 1080.0f;
    click.button.y = 0.0f;
    IN_OrientationEvent(&click, 1080, 1920);
    CHECK(near(click.button.x, 0.0f) && near(click.button.y, 0.0f));

    SDL_Event motion = {.motion = {.type = SDL_EVENT_MOUSE_MOTION, .xrel = 0.0f, .yrel = 5.0f}};
    IN_OrientationEvent(&motion, 1080, 1920);
    CHECK(near(motion.motion.xrel, 5.0f) && near(motion.motion.yrel, 0.0f));

    Com_SetScreenTurns(2);
    SDL_Event finger = {.tfinger = {.type = SDL_EVENT_FINGER_DOWN, .x = 0.25f, .y = 0.75f}};
    IN_OrientationEvent(&finger, 1080, 1920);
    CHECK(near(finger.tfinger.x, 0.75f) && near(finger.tfinger.y, 0.25f));
    Com_SetScreenTurns(0);
    return 0;
}
