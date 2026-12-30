/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Headless end to end sweep of the MoTech touch controls over every rate and size of the test matrix: the layout
 * rules for any surface, the stick, the buttons and the look finger driven through the real step, and the refusals. The
 * fingers are placed from the layout rectangles and the expected events come from the geometry, so there is no table.
 */
#include <math.h>
#include <stdint.h>
#include <string.h>

#include "e2e_check.h"
#include "motech/touch.h"
#include "test_matrix.h"
#include "touch_zones.h"

typedef struct Pair {
    const TestMatrixRate *rate;
    const TestMatrixSize *size;
} Pair;

/**
 * Tells whether two rectangles share any area.
 * @param a First rectangle.
 * @param b Second rectangle.
 * @return True when they overlap.
 */
static bool overlaps(MoTechViewportRect a, MoTechViewportRect b)
{
    return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}

/**
 * Tells whether a rectangle lies inside the surface.
 * @param r The rectangle.
 * @param l The layout that holds the surface size.
 * @return True when it has a positive size and lies inside.
 */
static bool inside_surface(MoTechViewportRect r, const MoTechTouchLayout *l)
{
    return r.w > 0.0f && r.h > 0.0f && r.x >= 0.0f && r.y >= 0.0f && r.x + r.w <= l->width && r.y + r.h <= l->height;
}

/**
 * Tells whether a point lies inside a rectangle, left and top edge in.
 * @param r The rectangle.
 * @param x Point x.
 * @param y Point y.
 * @return True when inside.
 */
static bool contains(MoTechViewportRect r, double x, double y)
{
    return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
}

/**
 * Checks the layout of one surface for one orientation: every rectangle fits and nothing collides.
 * @param size Matrix size.
 * @param orientation The orientation asked for.
 * @param l Receives the layout.
 */
static void check_layout(const TestMatrixSize *size, MoTechViewportOrientation orientation, MoTechTouchLayout *l)
{
    E2E_CHECK(motech_touch_layout((float)size->width, (float)size->height, orientation, l) == MOTECH_OK,
              "layout %s orientation %d refused", size->label, (int)orientation);
    E2E_CHECK(l->width == (float)size->width && l->height == (float)size->height, "layout size");
    E2E_CHECK(inside_surface(Touch_Stick(l), l) && inside_surface(Touch_Look(l), l),
              "%s: a zone leaves the surface", size->label);
    E2E_CHECK(!overlaps(Touch_Stick(l), Touch_Look(l)), "%s: the stick and look zones overlap",
              size->label);
    for (uint32_t b = 0; b < MOTECH_TOUCH_BUTTONS; ++b) {
        E2E_CHECK(inside_surface(Touch_Button(l, b), l), "%s: button %u leaves the surface",
                  size->label, b);
        E2E_CHECK(!overlaps(Touch_Button(l, b), Touch_Stick(l)),
                  "%s: button %u overlaps the stick zone", size->label, b);
        for (uint32_t o = 0; o < b; ++o)
            E2E_CHECK(!overlaps(Touch_Button(l, b), Touch_Button(l, o)),
                      "%s: buttons %u and %u overlap", size->label, b, o);
    }
}

/**
 * Checks where the zones sit for the orientation of the surface.
 * @param size Matrix size.
 * @param l Layout of the surface at its own orientation.
 */
static void check_placement(const TestMatrixSize *size, const MoTechTouchLayout *l)
{
    const double w = size->width;
    const double h = size->height;
    for (uint32_t b = 0; b < MOTECH_TOUCH_BUTTONS; ++b) {
        const double cx = Touch_Button(l, b).x + Touch_Button(l, b).w / 2.0;
        const double cy = Touch_Button(l, b).y + Touch_Button(l, b).h / 2.0;
        E2E_CHECK(cx > w / 2.0 && cy > h / 2.0, "%s: button %u is not in the lower right",
                  size->label, b);
    }
    if (size->width >= size->height) {
        E2E_CHECK(Touch_Stick(l).x == 0.0f && E2E_Near(Touch_Stick(l).w, w / 2.0, 1e-3) &&
                      E2E_Near(Touch_Stick(l).h, h, 1e-3),
                  "%s: the landscape stick zone is the left half", size->label);
    } else {
        const double cx = Touch_Stick(l).x + Touch_Stick(l).w / 2.0;
        const double cy = Touch_Stick(l).y + Touch_Stick(l).h / 2.0;
        E2E_CHECK(cx < w / 2.0 && cy > h / 2.0, "%s: the portrait stick zone is not the lower left", size->label);
    }
}

/**
 * Checks the layout refusals.
 */
static void check_layout_refusals(void)
{
    MoTechTouchLayout l;
    memset(&l, 0x5a, sizeof l);
    MoTechTouchLayout copy = l;
    const float bad[] = {0.0f, -1.0f, NAN, INFINITY};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        E2E_CHECK(motech_touch_layout(bad[i], 100.0f, MOTECH_VIEWPORT_LANDSCAPE, &l) == MOTECH_ERR_INVALID, "bad width %zu", i);
        E2E_CHECK(motech_touch_layout(100.0f, bad[i], MOTECH_VIEWPORT_LANDSCAPE, &l) == MOTECH_ERR_INVALID, "bad height %zu", i);
    }
    E2E_CHECK(motech_touch_layout(100.0f, 100.0f, (MoTechViewportOrientation)99, &l) == MOTECH_ERR_INVALID, "bad orientation");
    E2E_CHECK(motech_touch_layout(100.0f, 100.0f, MOTECH_VIEWPORT_LANDSCAPE, nullptr) == MOTECH_ERR_INVALID, "null out");
    E2E_CHECK(E2E_SameBytes(&l, &copy, sizeof l),"a refused layout changed the out value");
    MoTechTouchLayout square;
    MoTechTouchLayout landscape;
    E2E_CHECK(motech_touch_layout(1000.0f, 1000.0f, MOTECH_VIEWPORT_SQUARE, &square) == MOTECH_OK &&
                  motech_touch_layout(1000.0f, 1000.0f, MOTECH_VIEWPORT_LANDSCAPE, &landscape) == MOTECH_OK &&
                  E2E_SameBytes(&square, &landscape, sizeof square),
              "a square surface uses the landscape layout");
}

/**
 * Builds a finger sample.
 * @param id Finger id.
 * @param x Fraction of the width.
 * @param y Fraction of the height.
 * @param down True while touching.
 * @return The sample.
 */
static MoTechTouchPoint finger(uint32_t id, double x, double y, bool down)
{
    return (MoTechTouchPoint){id, (float)x, (float)y, down};
}

/**
 * Runs one step.
 * @param state Touch state.
 * @param l Layout.
 * @param points Finger samples.
 * @param count Number of samples.
 * @param events Receives the events.
 * @return The step status.
 */
static int step(MoTechTouchState *state, const MoTechTouchLayout *l, const MoTechTouchPoint *points, size_t count,
                MoTechTouchEvents *events)
{
    const MoTechTouchFrame frame = {points, count};
    return motech_touch_step(state, l, &frame, events);
}

/**
 * Checks the stick: a finger on its centre, then off it by fractions of the radius, then lifted. The finger circles the
 * stick once at the display rate.
 * @param p Rate and size.
 * @param l Layout.
 */
static void check_stick(const Pair *p, const MoTechTouchLayout *l)
{
    MoTechTouchState state;
    MoTechTouchEvents ev;
    E2E_CHECK(motech_touch_state_init(&state) == MOTECH_OK, "state init");
    const double cx = Touch_Stick(l).x + Touch_Stick(l).w / 2.0;
    const double cy = Touch_Stick(l).y + Touch_Stick(l).h / 2.0;
    const double radius = fmin(Touch_Stick(l).w, Touch_Stick(l).h) / 2.0;
    const double w = l->width;
    const double h = l->height;
    MoTechTouchPoint f = finger(1, cx / w, cy / h, true);
    E2E_CHECK(step(&state, l, &f, 1, &ev) == MOTECH_OK && ev.count == 2 && ev.items[0].code == MOTECH_TOUCH_MOVE_X &&
                  ev.items[1].code == MOTECH_TOUCH_MOVE_Y && E2E_Near(ev.items[0].value, 0.0, 1e-3) &&
                  E2E_Near(ev.items[1].value, 0.0, 1e-3),
              "%s: a finger on the stick centre gave %zu events", p->size->label, ev.count);
    for (unsigned i = 1; i <= p->rate->hz; ++i) {
        const double angle = 2.0 * 3.14159265358979323846 * i / p->rate->hz;
        f = finger(1, (cx + 0.9 * radius * cos(angle)) / w, (cy - 0.9 * radius * sin(angle)) / h, true);
        E2E_CHECK(step(&state, l, &f, 1, &ev) == MOTECH_OK && ev.count == 2, "%s %s: frame %u of the circle",
                  p->rate->label, p->size->label, i);
        E2E_CHECK(ev.items[0].type == MOTECH_INPUT_AXIS && ev.items[0].device == MOTECH_DEVICE_TOUCH &&
                      E2E_Near(ev.items[0].value, 0.9 * cos(angle), 2e-3) &&
                      E2E_Near(ev.items[1].value, 0.9 * sin(angle), 2e-3),
                  "%s %s frame %u: stick gave %g %g, wanted %g %g", p->rate->label, p->size->label, i, ev.items[0].value,
                  ev.items[1].value, 0.9 * cos(angle), 0.9 * sin(angle));
    }
    f = finger(1, 1.0, 0.0, true);
    E2E_CHECK(step(&state, l, &f, 1, &ev) == MOTECH_OK && ev.count == 2 && ev.items[0].value >= 0.0f &&
                  ev.items[0].value <= 1.0f && ev.items[1].value >= 0.0f && ev.items[1].value <= 1.0f,
              "the stick stays inside minus one to one");
    f = finger(1, 1.0, 0.0, false);
    E2E_CHECK(step(&state, l, &f, 1, &ev) == MOTECH_OK && ev.count == 2 && ev.items[0].value == 0.0f &&
                  ev.items[1].value == 0.0f,
              "a lifted stick writes zero on both axes");
    E2E_CHECK(step(&state, l, nullptr, 0, &ev) == MOTECH_OK && ev.count == 0, "an idle step writes nothing");
}

/**
 * Checks the four buttons: each press writes one event with its own code, a lift writes zero, and four buttons plus the
 * stick stay within the event limit.
 * @param p Rate and size.
 * @param l Layout.
 */
static void check_buttons(const Pair *p, const MoTechTouchLayout *l)
{
    MoTechTouchState state;
    MoTechTouchEvents ev;
    E2E_CHECK(motech_touch_state_init(&state) == MOTECH_OK, "state init");
    MoTechTouchPoint all[MOTECH_TOUCH_BUTTONS + 1];
    for (uint32_t b = 0; b < MOTECH_TOUCH_BUTTONS; ++b) {
        const MoTechViewportRect r = Touch_Button(l, b);
        all[b] = finger(10 + b, (r.x + r.w / 2.0) / l->width, (r.y + r.h / 2.0) / l->height, true);
        E2E_CHECK(step(&state, l, &all[b], 1, &ev) == MOTECH_OK && ev.count == 1 &&
                      ev.items[0].type == MOTECH_INPUT_BUTTON && ev.items[0].code == MOTECH_TOUCH_BUTTON_0 + b &&
                      ev.items[0].value == 1.0f,
                  "%s: button %u press gave %zu events", p->size->label, b, ev.count);
        E2E_CHECK(step(&state, l, &all[b], 1, &ev) == MOTECH_OK && ev.count == 0, "a held button writes nothing");
        all[b].down = false;
        E2E_CHECK(step(&state, l, &all[b], 1, &ev) == MOTECH_OK && ev.count == 1 &&
                      ev.items[0].code == MOTECH_TOUCH_BUTTON_0 + b && ev.items[0].value == 0.0f,
                  "%s: button %u release", p->size->label, b);
    }
    const double cx = Touch_Stick(l).x + Touch_Stick(l).w / 2.0;
    const double cy = Touch_Stick(l).y + Touch_Stick(l).h / 2.0;
    for (uint32_t b = 0; b < MOTECH_TOUCH_BUTTONS; ++b)
        all[b].down = true;
    all[MOTECH_TOUCH_BUTTONS] = finger(50, cx / l->width, cy / l->height, true);
    E2E_CHECK(step(&state, l, all, MOTECH_TOUCH_BUTTONS + 1, &ev) == MOTECH_OK && ev.count == 6 &&
                  ev.count <= MOTECH_TOUCH_MAX_EVENTS,
              "%s: four buttons and the stick gave %zu events", p->size->label, ev.count);
    for (size_t i = 0; i < MOTECH_TOUCH_BUTTONS + 1; ++i)
        all[i].down = false;
    E2E_CHECK(step(&state, l, all, MOTECH_TOUCH_BUTTONS + 1, &ev) == MOTECH_OK && ev.count == 6,
              "lifting every finger writes the stick zeros and four releases");
}

/**
 * Looks for a spot in the look zone whose neighbourhood holds no button and no stick.
 * @param l Layout.
 * @param x Receives the x fraction.
 * @param y Receives the y fraction.
 * @return True when a spot was found.
 */
static bool free_look_spot(const MoTechTouchLayout *l, double *x, double *y)
{
    for (int i = 1; i < 40; ++i)
        for (int j = 1; j < 40; ++j) {
            const double fx = i / 40.0;
            const double fy = j / 40.0;
            bool clear = true;
            for (int k = 0; k < 9 && clear; ++k) {
                const double px = (fx + (k % 3 - 1) * 0.004) * l->width;
                const int row = k / 3; /* the probes are a three by three grid */
                const double py = (fy + (row - 1) * 0.004) * l->height;
                clear = contains(Touch_Look(l), px, py) && !contains(Touch_Stick(l), px, py);
                for (uint32_t b = 0; b < MOTECH_TOUCH_BUTTONS && clear; ++b)
                    clear = !contains(Touch_Button(l, b), px, py);
            }
            if (clear) {
                *x = fx;
                *y = fy;
                return true;
            }
        }
    return false;
}

/**
 * Checks the look finger: one drag across a small span at the display rate adds up to the span in surface units.
 * @param p Rate and size.
 * @param l Layout.
 */
static void check_look(const Pair *p, const MoTechTouchLayout *l)
{
    double sx;
    double sy;
    E2E_CHECK(free_look_spot(l, &sx, &sy), "%s: the look zone has no free spot", p->size->label);
    MoTechTouchState state;
    MoTechTouchEvents ev;
    E2E_CHECK(motech_touch_state_init(&state) == MOTECH_OK, "state init");
    const double span = 0.004;
    MoTechTouchPoint f = finger(7, sx - span / 2, sy, true);
    E2E_CHECK(step(&state, l, &f, 1, &ev) == MOTECH_OK && ev.count == 0, "a new look finger writes no motion");
    double sum_x = 0.0;
    double sum_y = 0.0;
    for (unsigned i = 1; i <= p->rate->hz; ++i) {
        f = finger(7, sx - span / 2 + span * i / p->rate->hz, sy, true);
        E2E_CHECK(step(&state, l, &f, 1, &ev) == MOTECH_OK && ev.count <= 1, "%s %s frame %u: look events %zu",
                  p->rate->label, p->size->label, i, ev.count);
        if (ev.count) {
            E2E_CHECK(ev.items[0].type == MOTECH_INPUT_MOTION && ev.items[0].code == MOTECH_TOUCH_LOOK,
                      "a look event is a motion");
            sum_x += ev.items[0].dx;
            sum_y += ev.items[0].dy;
        }
    }
    const double want = span * l->width;
    E2E_CHECK(E2E_Near(sum_x, want, 0.01 * want + 0.01) && E2E_Near(sum_y, 0.0, 0.01 * want + 0.01),
              "%s %s: the look drag summed to %g %g, wanted %g 0", p->rate->label, p->size->label, sum_x, sum_y, want);
}

/**
 * Checks the step refusals: each leaves the state and the events unchanged.
 * @param l Layout.
 */
static void check_step_refusals(const MoTechTouchLayout *l)
{
    MoTechTouchState state;
    E2E_CHECK(motech_touch_state_init(&state) == MOTECH_OK, "state init");
    MoTechTouchPoint held = finger(1, 0.9, 0.9, true);
    MoTechTouchEvents ev;
    E2E_CHECK(step(&state, l, &held, 1, &ev) == MOTECH_OK, "seed finger");
    const MoTechTouchState before = state;
    memset(&ev, 0xab, sizeof ev);
    MoTechTouchEvents sentinel;
    memset(&sentinel, 0xab, sizeof sentinel);
    MoTechTouchPoint dup[2] = {finger(3, 0.5, 0.5, true), finger(3, 0.6, 0.5, true)};
    E2E_CHECK(step(&state, l, dup, 2, &ev) == MOTECH_ERR_INVALID, "a duplicate id");
    const MoTechTouchPoint outside[] = {finger(4, 1.5, 0.5, true), finger(4, -0.1, 0.5, true), finger(4, NAN, 0.5, true),
                                        finger(4, 0.5, INFINITY, true)};
    for (size_t i = 0; i < sizeof outside / sizeof *outside; ++i)
        E2E_CHECK(step(&state, l, &outside[i], 1, &ev) == MOTECH_ERR_INVALID, "a finger off the surface %zu", i);
    MoTechTouchPoint many[MOTECH_TOUCH_MAX_FINGERS + 1];
    for (uint32_t i = 0; i < MOTECH_TOUCH_MAX_FINGERS + 1; ++i)
        many[i] = finger(100 + i, 0.5, 0.5, true);
    E2E_CHECK(step(&state, l, many, MOTECH_TOUCH_MAX_FINGERS + 1, &ev) == MOTECH_ERR_FULL, "too many fingers");
    E2E_CHECK(state.count == before.count && state.ready == before.ready &&
                  E2E_SameBytes(state.fingers, before.fingers, sizeof state.fingers) &&
                  E2E_SameBytes(&ev, &sentinel, sizeof ev),
              "a refused step changed the state or the events");
    MoTechTouchState cold;
    memset(&cold, 0, sizeof cold);
    E2E_CHECK(step(&cold, l, &held, 1, &ev) == MOTECH_ERR_INVALID, "an uninitialized state");
    MoTechTouchLayout flat = *l;
    flat.width = 0.0f;
    E2E_CHECK(step(&state, &flat, &held, 1, &ev) == MOTECH_ERR_INVALID, "a flat layout");
    E2E_CHECK(step(&state, l, nullptr, 1, &ev) == MOTECH_ERR_INVALID, "points missing");
    const MoTechTouchFrame one = {&held, 1};
    E2E_CHECK(motech_touch_step(nullptr, l, &one, &ev) == MOTECH_ERR_INVALID, "a null state");
    E2E_CHECK(motech_touch_state_init(nullptr) == MOTECH_ERR_INVALID, "a null init");
}

/**
 * Runs every touch check for one rate and size pair.
 * @param rate Matrix rate.
 * @param size Matrix size.
 * @param user Unused.
 * @return Zero.
 */
static int run_pair(const TestMatrixRate *rate, const TestMatrixSize *size, void *user)
{
    (void)user;
    const Pair p = {rate, size};
    MoTechViewportOrientation own;
    E2E_CHECK(motech_viewport_orientation((float)size->width, (float)size->height, &own) == MOTECH_OK &&
                  own == (size->width > size->height   ? MOTECH_VIEWPORT_LANDSCAPE
                          : size->width < size->height ? MOTECH_VIEWPORT_PORTRAIT
                                                       : MOTECH_VIEWPORT_SQUARE),
              "orientation of %s", size->label);
    MoTechTouchLayout l;
    for (int o = MOTECH_VIEWPORT_LANDSCAPE; o <= MOTECH_VIEWPORT_SQUARE; ++o)
        check_layout(size, (MoTechViewportOrientation)o, &l);
    check_layout(size, own, &l);
    check_placement(size, &l);
    check_stick(&p, &l);
    check_buttons(&p, &l);
    check_look(&p, &l);
    check_step_refusals(&l);
    return 0;
}

/**
 * Runs the sweep.
 * @return Zero when every check held.
 */
int main(void)
{
    check_layout_refusals();
    return TestMatrix_EachPair(run_pair, nullptr);
}
