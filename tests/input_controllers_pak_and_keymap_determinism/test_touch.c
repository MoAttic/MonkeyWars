/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Touch determinism: several fingers press, drag and release over the layout of odd surface sizes,
 * through the bridge, the plugin and the pad read of a game tick, over poisoned fresh processes and
 * odd tick rates. */
#include "det_support.h"
#include "in_actions.h"
#include "in_pad.h"
#include "in_touch.h"
#include "motech/touch.h"
#include "motech/viewport.h"
#include "touch_zones.h"

enum { DURATION_MS = 600, SIZE_COUNT = 4, FINGER_STICK = 7, FINGER_BUTTON = 8, FINGER_LOOK = 9 };

static const struct {
    unsigned width;
    unsigned height;
} sizes[SIZE_COUNT] = {{20000, 10984}, {1337, 777}, {419, 1999}, {640, 480}};

/** A position as fractions of the surface. */
typedef struct Point {
    float x, y;
} Point;

/**
 * Gives the middle of a rectangle.
 * @param rect Rectangle in surface units.
 * @param width Surface width.
 * @param height Surface height.
 * @return The middle as fractions.
 */
static Point middle(MoTechViewportRect rect, float width, float height) {
    return (Point){(rect.x + rect.w / 2) / width, (rect.y + rect.h / 2) / height};
}

/**
 * Each button answers a finger in its middle and at its near corner, and none answers one outside
 * every button.
 * @param hash The digest.
 * @param layout The layout.
 */
static void hit_test(DetHash *hash, const MoTechTouchLayout *layout) {
    const float w = layout->width, h = layout->height;
    for (uint32_t i = 0; i < MOTECH_TOUCH_BUTTONS; ++i) {
        const MoTechViewportRect b = Touch_Button(layout, i);
        const Point at[] = {middle(b, w, h), {(b.x + b.w * 0.02f) / w, (b.y + b.h * 0.02f) / h}};
        for (size_t p = 0; p < sizeof at / sizeof at[0]; ++p) {
            TEST_CHECK(IN_TouchFinger(1, at[p].x, at[p].y, true) == MOTECH_OK);
            (void)Det_Frame(hash);
            for (uint32_t other = 0; other < MOTECH_TOUCH_BUTTONS; ++other) {
                static const int target[MOTECH_TOUCH_BUTTONS] = {IN_ACT_R, IN_ACT_DRIGHT,
                                                                 IN_ACT_DLEFT, IN_ACT_DUP};
                TEST_CHECK(IN_ActionDown(0, target[other]) == (other == i));
                TEST_CHECK(!IN_ActionDown(1, target[other]));
            }
            TEST_CHECK(IN_TouchFinger(1, at[p].x, at[p].y, false) == MOTECH_OK);
            (void)Det_Frame(hash);
        }
    }
    const Point none = {(Touch_Look(layout).x + Touch_Look(layout).w * 0.05f) / w,
                        (Touch_Look(layout).y + Touch_Look(layout).h * 0.05f) / h};
    TEST_CHECK(IN_TouchFinger(1, none.x, none.y, true) == MOTECH_OK);
    TEST_CHECK(Det_Frame(hash) == 0);
    TEST_CHECK(IN_TouchFinger(1, none.x, none.y, false) == MOTECH_OK);
    TEST_CHECK(Det_Frame(hash) == 0);
    Det_Pads(hash, 0);
}

/**
 * A stick, a button and a look finger together. The stick is dragged past its zone to the corner of
 * the surface.
 * @param hash The digest.
 * @param layout The layout.
 * @param run The run.
 */
static void drag(DetHash *hash, const MoTechTouchLayout *layout, const DetRun *run) {
    const float w = layout->width, h = layout->height;
    const Point stick = middle(Touch_Stick(layout), w, h);
    const Point button = middle(Touch_Button(layout, 0), w, h);
    const Point look = {(Touch_Look(layout).x + Touch_Look(layout).w * 0.05f) / w,
                        (Touch_Look(layout).y + Touch_Look(layout).h * 0.05f) / h};
    bool full_up = false;
    for (unsigned frame = 0; frame <= Det_Frames(run->hz, DURATION_MS); ++frame) {
        const unsigned ms = frame * 1000u / run->hz;
        const float part = ms >= 300 ? 1.0f : (float)ms / 300.0f;
        const bool stick_down = ms < 500;
        TEST_CHECK(IN_TouchFinger(FINGER_STICK, stick.x, stick.y * (1.0f - part), stick_down) ==
                   MOTECH_OK);
        TEST_CHECK(IN_TouchFinger(FINGER_BUTTON, button.x, button.y, ms >= 100 && ms < 400) ==
                   MOTECH_OK);
        TEST_CHECK(IN_TouchFinger(FINGER_LOOK, look.x + part * 0.01f, look.y + part * 0.005f,
                                  ms < 450) == MOTECH_OK);
        (void)Det_Frame(hash);
        IN_PadFrame pad;
        TEST_CHECK(IN_PadRead(0, &pad) == MOTECH_OK);
        TEST_CHECK(pad.stick_x >= -IN_STICK_MAX && pad.stick_x <= IN_STICK_MAX);
        TEST_CHECK(pad.stick_y >= -IN_STICK_MAX && pad.stick_y <= IN_STICK_MAX);
        full_up = full_up || pad.stick_y == IN_STICK_MAX;
        Det_U64(hash, pad.buttons);
        Det_U64(hash, (uint8_t)pad.stick_x);
        Det_U64(hash, (uint8_t)pad.stick_y);
        Det_Pads(hash, run->poison);
    }
    TEST_CHECK(full_up);
    IN_TouchReset();
    (void)Det_Frame(hash);
}

/**
 * One fresh run over one surface size.
 * @param run The run. The variant is the size.
 * @return Its digests.
 */
static DetResult scenario(const DetRun *run) {
    DetHash trace = Det_Start();
    DetHash state = Det_Start();
    Det_PluginStart();
    const float w = (float)sizes[run->variant].width, h = (float)sizes[run->variant].height;
    MoTechViewportOrientation orientation;
    MoTechTouchLayout layout;
    TEST_CHECK(motech_viewport_orientation(w, h, &orientation) == MOTECH_OK);
    TEST_CHECK(motech_touch_layout(w, h, orientation, &layout) == MOTECH_OK);
    TEST_CHECK(IN_TouchSurface(w, h) == MOTECH_OK);
    /* The console switch is off until it is set, and an ignored finger makes no event. */
    const Point button = middle(Touch_Button(&layout, 0), w, h);
    TEST_CHECK(IN_TouchFinger(1, button.x, button.y, true) == MOTECH_OK);
    TEST_CHECK(Det_Frame(&trace) == 0);
    Det_Cvar("in_touch", "1");
    hit_test(&trace, &layout);
    drag(&trace, &layout, run);
    IN_PadFrame rest;
    TEST_CHECK(IN_PadRead(0, &rest) == MOTECH_OK);
    TEST_CHECK(rest.stick_x == 0 && rest.stick_y == 0 && rest.buttons == 0);
    Det_U64(&state, rest.buttons);
    Det_PluginStop();
    return (DetResult){trace.value, state.value};
}

const DetSuite det_suite = {scenario, SIZE_COUNT};
