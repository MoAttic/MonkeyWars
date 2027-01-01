/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The hidden touch bridge: with in_touch at 0 every finger is ignored, with in_touch at 1 the fingers of every matrix size
 * in both orientations become seat 1 events. Every position is derived from the layout of motech_touch_layout. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "in_actions.h"
#include "in_plugin.h"
#include "in_sdl.h"
#include "in_test_support.h"
#include "in_touch.h"
#include "in_tune.h"
#include "motech/touch.h"
#include "test_matrix.h"
#include "touch_zones.h"

enum { DRAIN_MAX = 64 };

static MoTechCvarRegistry *registry;
static uint64_t next_id = 1;

typedef struct Drained {
    MoTechInputEvent items[DRAIN_MAX];
    size_t count;
} Drained;

/**
 * Takes every queued event out of the ring.
 * @param out Receives the events.
 */
static void drain(Drained *out)
{
    out->count = 0;
    while (out->count < DRAIN_MAX && IN_SdlPop(&out->items[out->count]))
        ++out->count;
    TEST_CHECK(!IN_SdlPop(&(MoTechInputEvent){0}));
}

/**
 * Finds the first drained event with a device, type and code.
 * @param events The drained events.
 * @param type Event type.
 * @param code Event code.
 * @return The event, or nullptr.
 */
static const MoTechInputEvent *find(const Drained *events, uint32_t type, uint32_t code)
{
    for (size_t i = 0; i < events->count; ++i)
        if (events->items[i].type == type && events->items[i].code == code)
            return &events->items[i];
    return nullptr;
}

/**
 * Tests whether a surface point lies inside a rectangle.
 * @param rect The rectangle in surface units.
 * @param x Horizontal position in surface units.
 * @param y Vertical position in surface units.
 * @return True when inside.
 */
static bool inside(MoTechViewportRect rect, float x, float y)
{
    return x >= rect.x && x < rect.x + rect.w && y >= rect.y && y < rect.y + rect.h;
}

/**
 * Sets the in_touch cvar.
 * @param on True for 1.
 */
static void set_touch(bool on)
{
    TEST_CHECK(motech_cvar_set(registry, "in_touch", on ? "1" : "0") == MOTECH_OK);
}

/**
 * Runs the bridge on one surface.
 * @param width Surface width.
 * @param height Surface height.
 */
static void one_surface(unsigned width, unsigned height)
{
    const float w = (float)width, h = (float)height;
    MoTechViewportOrientation orientation;
    MoTechTouchLayout layout;
    TEST_CHECK(motech_viewport_orientation(w, h, &orientation) == MOTECH_OK);
    TEST_CHECK(motech_touch_layout(w, h, orientation, &layout) == MOTECH_OK);
    TEST_CHECK(IN_TouchSurface(w, h) == MOTECH_OK);
    Drained events;

    /* Off: a finger on every button is ignored. */
    set_touch(false);
    for (uint32_t i = 0; i < MOTECH_TOUCH_BUTTONS; ++i) {
        const MoTechViewportRect b = Touch_Button(&layout, i);
        const uint32_t id = (uint32_t)next_id++;
        TEST_CHECK(IN_TouchFinger(id, (b.x + b.w / 2) / w, (b.y + b.h / 2) / h, true) == MOTECH_OK);
        TEST_CHECK(IN_TouchFinger(id, 0, 0, false) == MOTECH_OK);
    }
    drain(&events);
    TEST_CHECK(events.count == 0);

    /* On: each button presses and releases the south, east, west and north key of seat 1 and of its menu actions. */
    set_touch(true);
    for (uint32_t i = 0; i < MOTECH_TOUCH_BUTTONS; ++i) {
        const MoTechViewportRect b = Touch_Button(&layout, i);
        const uint32_t id = (uint32_t)next_id++;
        const float x = (b.x + b.w / 2) / w, y = (b.y + b.h / 2) / h;
        TEST_CHECK(IN_TouchFinger(id, x, y, true) == MOTECH_OK);
        drain(&events);
        const uint32_t seat = IN_CODE_PAD(0, i), menu = IN_CODE_PAD(IN_PAD_MENU_SEAT, i);
        const MoTechInputEvent *own = find(&events, MOTECH_INPUT_BUTTON, seat);
        const MoTechInputEvent *shared = find(&events, MOTECH_INPUT_BUTTON, menu);
        TEST_CHECK(own && shared && own->value == 1.0f && shared->value == 1.0f);
        TEST_CHECK(own->device == MOTECH_DEVICE_GAMEPAD && events.count == 2);
        TEST_CHECK(IN_TouchFinger(id, x, y, false) == MOTECH_OK);
        drain(&events);
        own = find(&events, MOTECH_INPUT_BUTTON, seat);
        TEST_CHECK(own && own->value == 0.0f && events.count == 2);
    }

    /* The stick: up on the screen is a negative left y axis of the pad, and the lift zeroes it. */
    const MoTechViewportRect s = Touch_Stick(&layout);
    const uint32_t stick_id = (uint32_t)next_id++;
    const float sx = (s.x + s.w / 2) / w, sy = (s.y + s.h / 2) / h;
    TEST_CHECK(IN_TouchFinger(stick_id, sx, sy, true) == MOTECH_OK);
    TEST_CHECK(IN_TouchFinger(stick_id, sx, sy - s.h / 4 / h, true) == MOTECH_OK);
    drain(&events);
    const MoTechInputEvent *up = find(&events, MOTECH_INPUT_AXIS, IN_CODE_PAD(0, IN_PAD_ANALOG_BASE + 1));
    TEST_CHECK(up && up->value < 0.0f && up->value >= -1.0f);
    TEST_CHECK(!find(&events, MOTECH_INPUT_AXIS, IN_CODE_PAD(0, IN_PAD_ANALOG_BASE)));
    TEST_CHECK(IN_TouchFinger(stick_id, sx, sy - s.h / 4 / h, false) == MOTECH_OK);
    drain(&events);
    const MoTechInputEvent *rest = find(&events, MOTECH_INPUT_AXIS, IN_CODE_PAD(0, IN_PAD_ANALOG_BASE + 1));
    TEST_CHECK(rest && rest->value == 0.0f);

    /* The look finger: raw motion in surface units, so the same fraction moves further on a larger surface. */
    const float lx = (Touch_Look(&layout).x + Touch_Look(&layout).w * 0.05f) / w,
                ly = (Touch_Look(&layout).y + Touch_Look(&layout).h * 0.05f) / h;
    TEST_CHECK(!inside(Touch_Stick(&layout), lx * w, ly * h));
    for (uint32_t i = 0; i < MOTECH_TOUCH_BUTTONS; ++i)
        TEST_CHECK(!inside(Touch_Button(&layout, i), lx * w, ly * h));
    const uint32_t look_id = (uint32_t)next_id++;
    TEST_CHECK(IN_TouchFinger(look_id, lx, ly, true) == MOTECH_OK);
    const float step_x = 0.004f, step_y = 0.003f;
    TEST_CHECK(IN_TouchFinger(look_id, lx + step_x, ly + step_y, true) == MOTECH_OK);
    drain(&events);
    const MoTechInputEvent *look = find(&events, MOTECH_INPUT_MOTION, 0);
    TEST_CHECK(look && look->device == MOTECH_DEVICE_MOUSE);
    TEST_CHECK(fabsf(look->dx - step_x * w) <= 1e-3f * w + 1e-3f && fabsf(look->dy - step_y * h) <= 1e-3f * h + 1e-3f);
    TEST_CHECK(IN_TouchFinger(look_id, lx + step_x, ly + step_y, false) == MOTECH_OK);
    drain(&events);

    /* A finger outside the surface and a finger that is not finite are refused and change nothing. */
    const uint32_t bad_id = (uint32_t)next_id++;
    TEST_CHECK(IN_TouchFinger(bad_id, 1.5f, 0.5f, true) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_TouchFinger(bad_id, NAN, 0.5f, true) == MOTECH_ERR_INVALID);
    drain(&events);
    TEST_CHECK(events.count == 0);

    /* A stick held when in_touch goes back to 0 is released at the next finger sample. */
    TEST_CHECK(IN_TouchFinger(stick_id, sx, sy - s.h / 4 / h, true) == MOTECH_OK);
    drain(&events);
    set_touch(false);
    TEST_CHECK(IN_TouchFinger(stick_id, sx, sy, true) == MOTECH_OK);
    drain(&events);
    rest = find(&events, MOTECH_INPUT_AXIS, IN_CODE_PAD(0, IN_PAD_ANALOG_BASE + 1));
    TEST_CHECK(rest && rest->value == 0.0f);
    IN_TouchReset();
    drain(&events);
}

/**
 * Fills the event ring until it refuses an event.
 */
static void fill_ring(void)
{
    const MoTechInputEvent filler = {.type = MOTECH_INPUT_MOTION, .device = MOTECH_DEVICE_MOUSE, .dx = 1.0f};
    size_t pushed = 0;
    while (IN_SdlPush(&filler) >= 0)
        TEST_CHECK(++pushed < 100000u);
}

/**
 * Throws every queued event away.
 */
static void empty_ring(void)
{
    MoTechInputEvent event;
    while (IN_SdlPop(&event))
        ;
}

/**
 * A full event ring refuses events but the fingers stay true: a lifted button finger does not come back, and a stick
 * value the ring refused is queued again.
 * @param width Surface width.
 * @param height Surface height.
 */
static void full_ring(unsigned width, unsigned height)
{
    const float w = (float)width, h = (float)height;
    MoTechViewportOrientation orientation;
    MoTechTouchLayout layout;
    TEST_CHECK(motech_viewport_orientation(w, h, &orientation) == MOTECH_OK);
    TEST_CHECK(motech_touch_layout(w, h, orientation, &layout) == MOTECH_OK);
    TEST_CHECK(IN_TouchSurface(w, h) == MOTECH_OK);
    set_touch(true);
    Drained events;
    const MoTechViewportRect b = Touch_Button(&layout, 0), s = Touch_Stick(&layout);
    const float bx = (b.x + b.w / 2) / w, by = (b.y + b.h / 2) / h;
    const float sx = (s.x + s.w / 2) / w, sy = (s.y + s.h / 2) / h, up = sy - s.h / 4 / h;
    const float lx = (Touch_Look(&layout).x + Touch_Look(&layout).w * 0.05f) / w,
                ly = (Touch_Look(&layout).y + Touch_Look(&layout).h * 0.05f) / h;
    const uint32_t axis = IN_CODE_PAD(0, IN_PAD_ANALOG_BASE + 1);

    const uint32_t button_id = (uint32_t)next_id++;
    TEST_CHECK(IN_TouchFinger(button_id, bx, by, true) == MOTECH_OK);
    empty_ring();
    fill_ring();
    TEST_CHECK(IN_TouchFinger(button_id, bx, by, false) == MOTECH_ERR_FULL);
    empty_ring();
    const uint32_t look_id = (uint32_t)next_id++;
    TEST_CHECK(IN_TouchFinger(look_id, lx, ly, true) == MOTECH_OK);
    drain(&events);
    TEST_CHECK(events.count == 0);
    TEST_CHECK(IN_TouchFinger(look_id, lx, ly, false) == MOTECH_OK);

    const uint32_t stick_id = (uint32_t)next_id++;
    TEST_CHECK(IN_TouchFinger(stick_id, sx, sy, true) == MOTECH_OK);
    empty_ring();
    fill_ring();
    TEST_CHECK(IN_TouchFinger(stick_id, sx, up, true) == MOTECH_ERR_FULL);
    empty_ring();
    TEST_CHECK(IN_TouchFinger(stick_id, sx, up, true) == MOTECH_OK);
    drain(&events);
    const MoTechInputEvent *moved = find(&events, MOTECH_INPUT_AXIS, axis);
    TEST_CHECK(moved && moved->value < 0.0f);
    fill_ring();
    TEST_CHECK(IN_TouchFinger(stick_id, sx, up, false) == MOTECH_ERR_FULL);
    empty_ring();
    IN_TouchReset();
    drain(&events);
    const MoTechInputEvent *rest = find(&events, MOTECH_INPUT_AXIS, axis);
    TEST_CHECK(rest && rest->value == 0.0f);
    set_touch(false);
}

/**
 * Runs one matrix size in both orientations.
 * @param size A row of the size matrix.
 * @param user Unused.
 * @return Zero.
 */
static int each_size(const TestMatrixSize *size, void *user)
{
    (void)user;
    one_surface(size->width, size->height);
    one_surface(size->height, size->width);
    return 0;
}

/**
 * Taps reach the menu pointer on the support screen alone: off, a finger queues nothing. On, one finger presses where it
 * goes down and releases where it comes up, and a second finger does nothing.
 */
static void support_taps(void)
{
    MoTechPointerEvent out[IN_POINTER_QUEUE];
    const MoTechPointerPoint down = {10.0f, 20.0f}, up = {30.0f, 40.0f};
    (void)IN_DrainPointerEvents(out, IN_POINTER_QUEUE);
    IN_TapMenu(false);
    TEST_CHECK(!IN_TapFinger(1, down, MOTECH_POINTER_PRESS) && !IN_TapFinger(1, down, MOTECH_POINTER_RELEASE));
    TEST_CHECK(!IN_TapEvent(&(SDL_Event){.type = SDL_EVENT_FINGER_DOWN}));
    TEST_CHECK(IN_DrainPointerEvents(out, IN_POINTER_QUEUE) == 0);
    IN_TapMenu(true);
    TEST_CHECK(IN_TapFinger(1, down, MOTECH_POINTER_PRESS) && IN_TapFinger(2, up, MOTECH_POINTER_PRESS));
    TEST_CHECK(IN_TapFinger(2, up, MOTECH_POINTER_RELEASE) && IN_TapFinger(1, up, MOTECH_POINTER_RELEASE));
    TEST_CHECK(IN_DrainPointerEvents(out, IN_POINTER_QUEUE) == 2);
    TEST_CHECK(out[0].kind == MOTECH_POINTER_PRESS && out[0].point.x == down.x && out[0].point.y == down.y);
    TEST_CHECK(out[1].kind == MOTECH_POINTER_RELEASE && out[1].point.x == up.x && out[1].point.y == up.y);
    TEST_CHECK(IN_TapEvent(&(SDL_Event){.type = SDL_EVENT_FINGER_DOWN}));
    TEST_CHECK(IN_TapEvent(&(SDL_Event){.type = SDL_EVENT_FINGER_CANCELED}));
    TEST_CHECK(IN_DrainPointerEvents(out, IN_POINTER_QUEUE) == 2 && out[1].point.x < 0.0f);
    TEST_CHECK(!IN_TapEvent(&(SDL_Event){.type = SDL_EVENT_KEY_DOWN}));
    IN_TapMenu(false);
}

/**
 * Runs the bridge tests.
 * @return Zero when every check held.
 */
int main(void)
{
    support_taps();
    registry = motech_cvar_registry_create();
    TEST_CHECK(registry && IN_TuneRegister(registry) == MOTECH_OK);
    TEST_CHECK(IN_TuneGet(0, IN_TUNE_TOUCH) == 0);
    TEST_CHECK(IN_TouchFinger(1, 0.5f, 0.5f, true) == MOTECH_OK);
    TEST_CHECK(IN_TouchSurface(0.0f, 10.0f) == MOTECH_ERR_INVALID && IN_TouchSurface(NAN, 10.0f) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_TouchSurface(INFINITY, 10.0f) == MOTECH_ERR_INVALID && IN_TouchSurface(10.0f, -1.0f) == MOTECH_ERR_INVALID);
    TEST_CHECK(!IN_TouchEvent(nullptr) && !IN_TouchEvent(&(SDL_Event){.type = SDL_EVENT_KEY_DOWN}));
    TEST_CHECK(TestMatrix_EachSize(each_size, nullptr) == 0);
    full_ring(20000, 10984);
    full_ring(1337, 777);
    full_ring(419, 1999);
    motech_cvar_registry_destroy(registry);
    puts("touch_bridge ok");
    return 0;
}
