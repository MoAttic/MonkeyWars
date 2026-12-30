/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Stress of the touch bridge: many fingers, hostile coordinates, a saturated event ring,
 * odd surface sizes and the SDL finger events over real windows of the dummy video driver.
 */
#include <SDL3/SDL.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "in_actions.h"
#include "in_sdl.h"
#include "in_test_support.h"
#include "in_touch.h"
#include "in_tune.h"
#include "motech/touch.h"
#include "touch_zones.h"

static MoTechCvarRegistry *registry;

/* What the game would believe after every queued event: the last value of each pad button and left
 * stick axis. */
typedef struct Pad {
    float button[MOTECH_TOUCH_BUTTONS];
    float menu[MOTECH_TOUCH_BUTTONS];
    float axis[2];
    int events;
} Pad;

static Pad pad;

/**
 * Takes every queued event into the model and checks that each is finite and in range.
 */
static void drain(void) {
    MoTechInputEvent event;
    pad.events = 0;
    while (IN_SdlPop(&event)) {
        ++pad.events;
        TEST_CHECK(isfinite(event.value) && isfinite(event.dx) && isfinite(event.dy));
        TEST_CHECK(event.value >= -1.0f && event.value <= 1.0f);
        for (uint32_t i = 0; i < MOTECH_TOUCH_BUTTONS; ++i) {
            if (event.type == MOTECH_INPUT_BUTTON && event.code == IN_CODE_PAD(0, i))
                pad.button[i] = event.value;
            if (event.type == MOTECH_INPUT_BUTTON && event.code == IN_CODE_PAD(IN_PAD_MENU_SEAT, i))
                pad.menu[i] = event.value;
        }
        for (int i = 0; i < 2; ++i)
            if (event.type == MOTECH_INPUT_AXIS &&
                event.code == IN_CODE_PAD(0, IN_PAD_ANALOG_BASE + i))
                pad.axis[i] = event.value;
    }
}

/**
 * Checks that nothing is held.
 */
static void all_released(void) {
    for (uint32_t i = 0; i < MOTECH_TOUCH_BUTTONS; ++i)
        TEST_CHECK(pad.button[i] == 0.0f && pad.menu[i] == 0.0f);
    TEST_CHECK(pad.axis[0] == 0.0f && pad.axis[1] == 0.0f);
}

/**
 * Sets the in_touch cvar.
 * @param on True for 1.
 */
static void set_touch(bool on) {
    TEST_CHECK(motech_cvar_set(registry, "in_touch", on ? "1" : "0") == MOTECH_OK);
}

/**
 * Reads the layout of a surface and makes the bridge use it.
 * @param width Surface width.
 * @param height Surface height.
 * @return The layout.
 */
static MoTechTouchLayout surface(float width, float height) {
    MoTechViewportOrientation orientation;
    MoTechTouchLayout layout;
    TEST_CHECK(motech_viewport_orientation(width, height, &orientation) == MOTECH_OK);
    TEST_CHECK(motech_touch_layout(width, height, orientation, &layout) == MOTECH_OK);
    TEST_CHECK(IN_TouchSurface(width, height) == MOTECH_OK);
    return layout;
}

/**
 * Puts a finger on the middle of a rectangle of the layout, or lifts it.
 * @param layout The layout.
 * @param id Finger id.
 * @param rect Rectangle.
 * @param down True for a touch.
 * @return The status of the bridge.
 */
static int tap(const MoTechTouchLayout *layout, uint32_t id, MoTechViewportRect rect, bool down) {
    return IN_TouchFinger(id, (rect.x + rect.w / 2) / layout->width,
                          (rect.y + rect.h / 2) / layout->height, down);
}

/**
 * Ten fingers fill the table, the eleventh is refused and changes nothing, and lifting all leaves
 * nothing held.
 * @param width Surface width.
 * @param height Surface height.
 */
static void many_fingers(float width, float height) {
    const MoTechTouchLayout l = surface(width, height);
    static const uint32_t ids[MOTECH_TOUCH_MAX_FINGERS] = {0, UINT32_MAX, 1, 2, 3, 4, 5, 6, 7, 8};
    for (uint32_t i = 0; i < MOTECH_TOUCH_BUTTONS; ++i)
        TEST_CHECK(tap(&l, ids[i], Touch_Button(&l, i), true) == MOTECH_OK);
    TEST_CHECK(tap(&l, ids[4], Touch_Stick(&l), true) == MOTECH_OK);
    for (int i = 5; i < MOTECH_TOUCH_MAX_FINGERS; ++i)
        TEST_CHECK(tap(&l, ids[i], Touch_Button(&l, 0), true) == MOTECH_OK);
    drain();
    for (uint32_t i = 0; i < MOTECH_TOUCH_BUTTONS; ++i)
        TEST_CHECK(pad.button[i] == 1.0f && pad.menu[i] == 1.0f);
    TEST_CHECK(tap(&l, 100, Touch_Look(&l), true) == MOTECH_ERR_FULL);
    TEST_CHECK(tap(&l, 101, Touch_Look(&l), false) == MOTECH_OK);
    drain();
    TEST_CHECK(pad.button[0] == 1.0f);
    /* A second finger on a taken button never pressed it, so lifting it releases nothing. */
    TEST_CHECK(tap(&l, ids[5], Touch_Button(&l, 0), false) == MOTECH_OK);
    drain();
    TEST_CHECK(pad.button[0] == 1.0f);
    for (int i = 0; i < MOTECH_TOUCH_MAX_FINGERS; ++i) {
        TEST_CHECK(tap(&l, ids[i], Touch_Stick(&l), false) == MOTECH_OK);
        TEST_CHECK(tap(&l, ids[i], Touch_Stick(&l), false) == MOTECH_OK);
    }
    drain();
    all_released();
}

/**
 * Coordinates that are not finite or leave the surface are refused for a new and for a held finger.
 */
static void hostile_coordinates(void) {
    const MoTechTouchLayout l = surface(1337.0f, 777.0f);
    static const float bad[] = {NAN,   -NAN,     INFINITY,           -INFINITY,
                                -1.0f, -FLT_MIN, 1.0f + FLT_EPSILON, FLT_MAX};
    TEST_CHECK(tap(&l, 1, Touch_Button(&l, 2), true) == MOTECH_OK);
    drain();
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i)
        for (uint32_t id = 1; id <= 2; ++id) {
            TEST_CHECK(IN_TouchFinger(id, bad[i], 0.5f, true) == MOTECH_ERR_INVALID);
            TEST_CHECK(IN_TouchFinger(id, 0.5f, bad[i], true) == MOTECH_ERR_INVALID);
            drain();
            TEST_CHECK(pad.events == 0 && pad.button[2] == 1.0f);
        }
    /* A lift needs no position. */
    TEST_CHECK(IN_TouchFinger(1, NAN, INFINITY, false) == MOTECH_OK);
    drain();
    all_released();
    /* The corners of the surface are inside it. */
    for (uint32_t corner = 0; corner < 4; ++corner)
        TEST_CHECK(IN_TouchFinger(corner, (float)(corner & 1u), (float)(corner >> 1u), true) ==
                   MOTECH_OK);
    IN_TouchReset();
    drain();
    all_released();
    static const float sizes[] = {NAN, INFINITY, -INFINITY, 0.0f, -0.0f, -1.0f};
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; ++i) {
        TEST_CHECK(IN_TouchSurface(sizes[i], 777.0f) == MOTECH_ERR_INVALID);
        TEST_CHECK(IN_TouchSurface(1337.0f, sizes[i]) == MOTECH_ERR_INVALID);
    }
    /* The refused sizes kept the layout. */
    TEST_CHECK(tap(&l, 9, Touch_Button(&l, 3), true) == MOTECH_OK);
    drain();
    TEST_CHECK(pad.button[3] == 1.0f);
    IN_TouchReset();
    drain();
    all_released();
}

/**
 * A seeded walk of random fingers, good and bad, always ends with nothing held after a reset.
 * @param width Surface width.
 * @param height Surface height.
 */
static void random_walk(float width, float height) {
    (void)surface(width, height);
    uint32_t seed = 0x4d6f5465u;
    for (int step = 0; step < 1500; ++step) {
        seed = seed * 1664525u + 1013904223u;
        const uint32_t id = (seed >> 8u) % 14u;
        float x = (float)((seed >> 12u) % 101u) / 100.0f;
        const float y = (float)((seed >> 20u) % 101u) / 100.0f;
        const bool bad = (seed >> 28u) == 0u;
        if (bad)
            x = step % 2 ? NAN : -x - 0.01f;
        const bool down = (seed >> 24u) % 3u != 0u;
        const int status = IN_TouchFinger(id, x, y, down);
        TEST_CHECK(status == MOTECH_OK || (down && status == MOTECH_ERR_FULL) ||
                   (down && bad && status == MOTECH_ERR_INVALID));
        drain();
    }
    IN_TouchReset();
    drain();
    all_released();
}

/**
 * Fills the event ring until it refuses.
 */
static void fill_ring(void) {
    const MoTechInputEvent filler = {
        .type = MOTECH_INPUT_MOTION, .device = MOTECH_DEVICE_MOUSE, .dx = 1.0f};
    while (IN_SdlPush(&filler) == MOTECH_OK)
        ;
}

/**
 * A full ring drops what it cannot take and counts it. A release it refused leaves the button
 * listed as held, and a focus loss releases it.
 */
static void saturated_ring(void) {
    const MoTechTouchLayout l = surface(419.0f, 1999.0f);
    MoTechInputEvent held[8];
    const unsigned dropped = IN_SdlDropped();
    fill_ring();
    TEST_CHECK(tap(&l, 1, Touch_Button(&l, 0), true) == MOTECH_ERR_FULL);
    TEST_CHECK(IN_SdlHeld(held, 8) == 0 && IN_SdlDropped() >= dropped + 3);
    drain();
    TEST_CHECK(tap(&l, 1, Touch_Button(&l, 0), false) == MOTECH_OK);
    drain();
    all_released();

    TEST_CHECK(tap(&l, 2, Touch_Button(&l, 1), true) == MOTECH_OK);
    drain();
    for (int cycle = 0; cycle < 4; ++cycle) {
        fill_ring();
        TEST_CHECK(tap(&l, 3, Touch_Stick(&l), true) != MOTECH_ERR_INVALID);
        TEST_CHECK(tap(&l, 3, Touch_Stick(&l), false) != MOTECH_ERR_INVALID);
        drain();
    }
    fill_ring();
    TEST_CHECK(tap(&l, 2, Touch_Button(&l, 1), false) == MOTECH_ERR_FULL);
    drain();
    TEST_CHECK(pad.button[1] == 1.0f && IN_SdlHeld(held, 8) == 2);
    IN_SdlEvent(&(SDL_Event){.type = SDL_EVENT_WINDOW_FOCUS_LOST});
    drain();
    all_released();
    TEST_CHECK(IN_SdlHeld(held, 8) == 0);
    set_touch(false);
    IN_TouchReset();
    set_touch(true);
}

/**
 * Sends one SDL finger event.
 * @param type Event type.
 * @param window Window the finger is on.
 * @param rect Target of the finger in the layout of the window.
 * @param layout Layout of the window.
 */
static void finger_event(uint32_t type, SDL_WindowID window, MoTechViewportRect rect,
                         const MoTechTouchLayout *layout) {
    SDL_Event event = {0};
    event.type = type;
    event.tfinger.windowID = window;
    event.tfinger.fingerID = UINT64_MAX - 7u;
    event.tfinger.x = (rect.x + rect.w / 2) / layout->width;
    event.tfinger.y = (rect.y + rect.h / 2) / layout->height;
    TEST_CHECK(IN_TouchEvent(&event));
}

/* The windows a finger can be on. The bridge reads only the size of one, so the two calls it makes are faked. */
static struct {
    SDL_WindowID id;
    int w, h;
} fake_windows[4];

/* The linker option --wrap sends each SDL call to the symbol in the quotes. */
SDL_Window *Fake_GetWindowFromID(SDL_WindowID id) __asm__("__wrap_SDL_GetWindowFromID");
bool Fake_GetWindowSize(SDL_Window *window, int *w, int *h) __asm__("__wrap_SDL_GetWindowSize");

SDL_Window *Fake_GetWindowFromID(SDL_WindowID id) {
    for (size_t i = 0; i < sizeof fake_windows / sizeof *fake_windows; ++i)
        if (id != 0 && fake_windows[i].id == id)
            return (SDL_Window *)(void *)&fake_windows[i];
    return NULL;
}

bool Fake_GetWindowSize(SDL_Window *window, int *w, int *h) {
    for (size_t i = 0; i < sizeof fake_windows / sizeof *fake_windows; ++i)
        if ((void *)window == (void *)&fake_windows[i]) {
            *w = fake_windows[i].w;
            *h = fake_windows[i].h;
            return true;
        }
    return false;
}

/**
 * SDL finger events lay out over the size of their window, and a change of size releases what was
 * held.
 */
static void window_events(void) {
    static const int sizes[][2] = {{1, 1}, {1337, 777}, {419, 1999}, {20000, 10984}};
    enum { SIZES = sizeof sizes / sizeof *sizes };
    static_assert(SIZES == sizeof fake_windows / sizeof *fake_windows, "one fake window a size");
    MoTechTouchLayout layouts[SIZES];
    for (int i = 0; i < SIZES; ++i) {
        fake_windows[i].id = (SDL_WindowID)(i + 1);
        fake_windows[i].w = sizes[i][0];
        fake_windows[i].h = sizes[i][1];
        layouts[i] = surface((float)sizes[i][0], (float)sizes[i][1]);
    }
    for (int i = 0; i < SIZES; ++i) {
        const SDL_WindowID id = fake_windows[i].id;
        finger_event(SDL_EVENT_FINGER_DOWN, id, Touch_Button(&layouts[i], 0), &layouts[i]);
        finger_event(SDL_EVENT_FINGER_MOTION, id, Touch_Button(&layouts[i], 0), &layouts[i]);
        drain();
        TEST_CHECK(pad.button[0] == 1.0f);
        finger_event(i % 2 ? SDL_EVENT_FINGER_UP : SDL_EVENT_FINGER_CANCELED, id,
                     Touch_Button(&layouts[i], 0), &layouts[i]);
        drain();
        all_released();
    }
    finger_event(SDL_EVENT_FINGER_DOWN, fake_windows[1].id, Touch_Button(&layouts[1], 2),
                 &layouts[1]);
    drain();
    TEST_CHECK(pad.button[2] == 1.0f);
    finger_event(SDL_EVENT_FINGER_MOTION, fake_windows[2].id, Touch_Look(&layouts[2]),
                 &layouts[2]);
    drain();
    all_released();
    finger_event(SDL_EVENT_FINGER_DOWN, 0, Touch_Button(&layouts[1], 2), &layouts[1]);
    drain();
    TEST_CHECK(pad.events == 0);
    finger_event(SDL_EVENT_FINGER_DOWN, fake_windows[2].id, Touch_Button(&layouts[2], 1),
                 &layouts[2]);
    drain();
    set_touch(false);
    finger_event(SDL_EVENT_FINGER_DOWN, fake_windows[2].id, Touch_Button(&layouts[2], 3),
                 &layouts[2]);
    drain();
    all_released();
    set_touch(true);
}

/**
 * Runs the touch stress tests.
 * @return Zero when every check held.
 */
int main(void) {
    registry = motech_cvar_registry_create();
    TEST_CHECK(registry && IN_TuneRegister(registry) == MOTECH_OK);
    /* Before any surface: a finger is refused while the bridge is on, ignored while it is off, and
     * a reset is harmless. */
    IN_TouchReset();
    TEST_CHECK(IN_TouchFinger(1, 0.5f, 0.5f, true) == MOTECH_OK);
    set_touch(true);
    TEST_CHECK(IN_TouchFinger(1, 0.5f, 0.5f, true) == MOTECH_ERR_INVALID);

    static const float sizes[][2] = {{1, 1}, {1337, 777}, {419, 1999}, {20000, 10984}};
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; ++i) {
        many_fingers(sizes[i][0], sizes[i][1]);
        many_fingers(sizes[i][1], sizes[i][0]);
        random_walk(sizes[i][0], sizes[i][1]);
    }
    hostile_coordinates();
    saturated_ring();
    window_events();
    SDL_Quit();
    motech_cvar_registry_destroy(registry);
    puts("input_stress_touch ok");
    return 0;
}
