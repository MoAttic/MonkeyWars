/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Headless end to end sweep of the MoTech pointer: the window to target map over every window and target size of the
 * test matrix, the hit test of a box grid, and the gesture stream at every display rate. The expected points come from the
 * letterbox arithmetic and the expected gestures from the box a point was built from, never from a table.
 */
#include <math.h>
#include <stdint.h>
#include <string.h>

#include "e2e_check.h"
#include "motech/pointer.h"
#include "test_matrix.h"

enum { GRID = 3, DEEP_ID = 100, COVER_ID = 101, SLIDER_ID = 200, BUTTON_ID = 201, OTHER_ID = 202, STEPPER_ID = 203 };

typedef struct Context {
    const TestMatrixSize *window;
    const TestMatrixSize *target;
    const TestMatrixRate *rate;
} Context;

/**
 * Builds the fitted rectangle of a target inside a window with double arithmetic.
 * @param window Window size.
 * @param target Target size.
 * @return The fitted rectangle.
 */
static MoTechViewportRect fitted(const TestMatrixSize *window, const TestMatrixSize *target)
{
    const double sx = (double)window->width / target->width;
    const double sy = (double)window->height / target->height;
    const double scale = sx < sy ? sx : sy;
    const double w = target->width * scale;
    const double h = target->height * scale;
    return (MoTechViewportRect){(float)((window->width - w) / 2.0), (float)((window->height - h) / 2.0), (float)w,
                                (float)h};
}

/**
 * Checks the window to target map: a grid of target points mapped through the fit comes back, and the bars refuse.
 * @param c Window and target of the pair.
 */
static void check_map(const Context *c)
{
    const MoTechViewportRect fit = fitted(c->window, c->target);
    const MoTechPointerSurface surface = {(float)c->window->width, (float)c->window->height, (float)c->target->width,
                                          (float)c->target->height};
    const double scale = (double)fit.w / c->target->width;
    const double tolerance = 4e-6 * (c->window->width + c->window->height) / scale + 1e-3;
    for (int i = 0; i <= 4; ++i)
        for (int j = 0; j <= 4; ++j) {
            const double u = i / 4.0;
            const double v = j / 4.0;
            const MoTechPointerPoint in = {(float)(fit.x + u * fit.w), (float)(fit.y + v * fit.h)};
            MoTechPointerPoint out = {-1.0f, -1.0f};
            E2E_CHECK(motech_pointer_map(surface, in, &out) == MOTECH_OK, "window %s target %s point %d %d refused",
                      c->window->label, c->target->label, i, j);
            E2E_CHECK(E2E_Near(out.x, u * c->target->width, tolerance) && E2E_Near(out.y, v * c->target->height, tolerance),
                      "window %s target %s point %d %d mapped to %g %g, wanted %g %g", c->window->label,
                      c->target->label, i, j, out.x, out.y, u * c->target->width, v * c->target->height);
        }
    const MoTechPointerPoint sentinel = {-7.0f, -7.0f};
    MoTechPointerPoint out = sentinel;
    if (fit.x > 2.0f) {
        const MoTechPointerPoint left = {fit.x - 2.0f, (float)c->window->height / 2.0f};
        const MoTechPointerPoint right = {fit.x + fit.w + 2.0f, (float)c->window->height / 2.0f};
        E2E_CHECK(motech_pointer_map(surface, left, &out) == MOTECH_ERR_NOT_FOUND, "left bar %s %s", c->window->label,
                  c->target->label);
        E2E_CHECK(motech_pointer_map(surface, right, &out) == MOTECH_ERR_NOT_FOUND, "right bar");
    }
    if (fit.y > 2.0f) {
        const MoTechPointerPoint top = {(float)c->window->width / 2.0f, fit.y - 2.0f};
        const MoTechPointerPoint bottom = {(float)c->window->width / 2.0f, fit.y + fit.h + 2.0f};
        E2E_CHECK(motech_pointer_map(surface, top, &out) == MOTECH_ERR_NOT_FOUND, "top bar %s %s", c->window->label,
                  c->target->label);
        E2E_CHECK(motech_pointer_map(surface, bottom, &out) == MOTECH_ERR_NOT_FOUND, "bottom bar");
    }
    const MoTechPointerPoint beyond = {(float)c->window->width + 5.0f, (float)c->window->height / 2.0f};
    E2E_CHECK(motech_pointer_map(surface, beyond, &out) == MOTECH_ERR_NOT_FOUND, "a point beyond the window");
    E2E_CHECK(out.x == sentinel.x && out.y == sentinel.y, "a refused map changed the out point");
    const MoTechPointerPoint nan_point = {NAN, 1.0f};
    E2E_CHECK(motech_pointer_map(surface, nan_point, &out) == MOTECH_ERR_INVALID, "a NaN point");
    E2E_CHECK(motech_pointer_map(surface, beyond, nullptr) == MOTECH_ERR_INVALID, "a null out");
    MoTechPointerSurface flat = surface;
    flat.target_h = 0.0f;
    const MoTechPointerPoint corner = {1.0f, 1.0f};
    E2E_CHECK(motech_pointer_map(flat, corner, &out) == MOTECH_ERR_INVALID, "a flat target");
}

/**
 * Checks the hit test on a three by three grid of buttons with a deeper box in the middle and a cover that is not focusable.
 * Cell edges are whole numbers, so the left and top edge is in and the right and bottom edge is out exactly.
 * @param target Target size.
 */
static void check_hit(const TestMatrixSize *target)
{
    const float cw = floorf((float)target->width / GRID);
    const float ch = floorf((float)target->height / GRID);
    const float inset = floorf(cw / 4.0f);
    const float inset_y = floorf(ch / 4.0f);
    MoTechPointerBox boxes[GRID * GRID + 2];
    for (int r = 0; r < GRID; ++r)
        for (int c = 0; c < GRID; ++c)
            boxes[r * GRID + c] = (MoTechPointerBox){.id = (uint32_t)(r * GRID + c + 1),
                                                     .kind = MOTECH_POINTER_BUTTON,
                                                     .rect = {(float)c * cw, (float)r * ch, cw, ch},
                                                     .focusable = true};
    boxes[(size_t)GRID * GRID] = (MoTechPointerBox){.id = DEEP_ID,
                                            .kind = MOTECH_POINTER_BUTTON,
                                            .rect = {cw + inset, ch + inset_y, cw - 2 * inset, ch - 2 * inset_y},
                                            .focusable = true};
    boxes[GRID * GRID + 1] = (MoTechPointerBox){.id = COVER_ID,
                                                .kind = MOTECH_POINTER_BUTTON,
                                                .rect = {0.0f, 0.0f, (float)target->width, (float)target->height},
                                                .focusable = false};
    for (int r = 0; r < GRID; ++r)
        for (int c = 0; c < GRID; ++c) {
            const size_t want = (r == 1 && c == 1) ? (size_t)GRID * GRID : (size_t)(r * GRID + c);
            size_t at = 99;
            const MoTechPointerPoint centre = {(float)c * cw + cw / 2.0f, (float)r * ch + ch / 2.0f};
            E2E_CHECK(motech_pointer_hit(boxes, GRID * GRID + 2, centre, &at) == MOTECH_OK && at == want,
                      "%s cell %d %d centre hit %zu, wanted %zu", target->label, c, r, at, want);
            const MoTechPointerPoint corner = {(float)c * cw, (float)r * ch};
            at = 99;
            E2E_CHECK(motech_pointer_hit(boxes, GRID * GRID + 2, corner, &at) == MOTECH_OK &&
                          at == (size_t)(r * GRID + c),
                      "%s cell %d %d top left corner is in the cell, hit %zu", target->label, c, r, at);
        }
    size_t at = 99;
    const MoTechPointerPoint right = {GRID * cw, ch / 2.0f};
    const MoTechPointerPoint bottom = {cw / 2.0f, GRID * ch};
    const MoTechPointerPoint inside = {nextafterf(GRID * cw, 0.0f), nextafterf(GRID * ch, 0.0f)};
    E2E_CHECK(motech_pointer_hit(boxes, GRID * GRID + 2, right, &at) == MOTECH_ERR_NOT_FOUND, "right edge is out");
    E2E_CHECK(motech_pointer_hit(boxes, GRID * GRID + 2, bottom, &at) == MOTECH_ERR_NOT_FOUND, "bottom edge is out");
    E2E_CHECK(motech_pointer_hit(boxes, GRID * GRID + 2, inside, &at) == MOTECH_OK && at == GRID * GRID - 1,
              "the last pixel before the far corner is in the last cell");
    E2E_CHECK(motech_pointer_hit(boxes, 0, inside, &at) == MOTECH_ERR_NOT_FOUND, "an empty list finds nothing");
    const MoTechPointerPoint nan_point = {NAN, 0.0f};
    E2E_CHECK(motech_pointer_hit(boxes, 1, nan_point, &at) == MOTECH_ERR_INVALID, "a NaN point");
    E2E_CHECK(motech_pointer_hit(nullptr, 1, inside, &at) == MOTECH_ERR_INVALID, "a null list");
    boxes[0].kind = (MoTechPointerBoxKind)0;
    E2E_CHECK(motech_pointer_hit(boxes, 1, inside, &at) == MOTECH_ERR_INVALID, "a box of kind zero");
}

/**
 * Feeds one event with the next serial.
 * @param state Stream state.
 * @param boxes Boxes of the surface.
 * @param count Number of boxes.
 * @param serial Serial counter, advanced by one.
 * @param kind Event kind.
 * @param x Target x.
 * @param y Target y.
 * @param wheel Wheel steps of a wheel event.
 * @param gesture Receives the gesture.
 * @return The status of the step.
 */
static int feed(MoTechPointerState *state, const MoTechPointerBox *boxes, size_t count, uint64_t *serial,
                MoTechPointerEventKind kind, float x, float y, int wheel, MoTechPointerGesture *gesture)
{
    const MoTechPointerEvent event = {
        .serial = ++*serial, .kind = kind, .button = MOTECH_POINTER_PRIMARY, .point = {x, y}, .wheel = wheel};
    *gesture = (MoTechPointerGesture){.kind = MOTECH_GESTURE_NONE};
    return motech_pointer_step(state, boxes, count, &event, gesture);
}

/**
 * Checks the gesture stream: a slider drag at the display rate, a button press and release, a stepper and the serial rule.
 * @param c Target size and rate of the pair.
 */
static void check_gestures(const Context *c)
{
    const float row = floorf((float)c->target->height / 4.0f);
    const float x0 = floorf((float)c->target->width / 8.0f);
    const float w = floorf((float)c->target->width / 2.0f);
    MoTechPointerBox boxes[4] = {
        {.id = SLIDER_ID, .kind = MOTECH_POINTER_SLIDER, .rect = {x0, 0, w, row}, .track = {x0, 0, w, row}, .focusable = true},
        {.id = BUTTON_ID, .kind = MOTECH_POINTER_BUTTON, .rect = {x0, row, w, row}, .focusable = true},
        {.id = OTHER_ID, .kind = MOTECH_POINTER_BUTTON, .rect = {x0, 2 * row, w, row}, .focusable = true},
        {.id = STEPPER_ID, .kind = MOTECH_POINTER_STEPPER, .rect = {x0, 3 * row, w, row}, .focusable = true},
    };
    MoTechPointerState state;
    E2E_CHECK(motech_pointer_state_init(&state) == MOTECH_OK, "state init");
    uint64_t serial = 0;
    MoTechPointerGesture g;

    /* A slider press at the track start sets level 0 and the drag follows one move per frame at the display rate. */
    E2E_CHECK(feed(&state, boxes, 4, &serial, MOTECH_POINTER_PRESS, x0, row / 2, 0, &g) == MOTECH_OK &&
                  g.kind == MOTECH_GESTURE_SET_LEVEL && g.id == SLIDER_ID && g.fraction == 0.0f,
              "slider press at the track start at %s", c->target->label);
    float last = 0.0f;
    for (unsigned i = 1; i <= c->rate->hz; ++i) {
        const double u = (double)i / c->rate->hz;
        E2E_CHECK(feed(&state, boxes, 4, &serial, MOTECH_POINTER_MOVE, (float)(x0 + u * w), row / 2, 0, &g) == MOTECH_OK &&
                      g.kind == MOTECH_GESTURE_SET_LEVEL && g.id == SLIDER_ID,
                  "drag frame %u of %s at %s", i, c->rate->label, c->target->label);
        E2E_CHECK(g.fraction >= last && g.fraction >= 0.0f && g.fraction <= 1.0f &&
                      E2E_Near(g.fraction, u, 4e-6 * c->target->width / w + 1e-5),
                  "drag fraction %g at frame %u of %s, wanted %g", g.fraction, i, c->rate->label, u);
        last = g.fraction;
    }
    E2E_CHECK(feed(&state, boxes, 4, &serial, MOTECH_POINTER_MOVE, x0 + 3 * w, row / 2, 0, &g) == MOTECH_OK &&
                  g.fraction == 1.0f,
              "a drag past the track end holds level 1");
    E2E_CHECK(feed(&state, boxes, 4, &serial, MOTECH_POINTER_MOVE, x0 - w, row / 2, 0, &g) == MOTECH_OK &&
                  g.fraction == 0.0f,
              "a drag before the track start holds level 0");
    E2E_CHECK(feed(&state, boxes, 4, &serial, MOTECH_POINTER_RELEASE, x0, row / 2, 0, &g) == MOTECH_OK &&
                  g.kind == MOTECH_GESTURE_NONE,
              "a slider release is no gesture");
    E2E_CHECK(feed(&state, boxes, 4, &serial, MOTECH_POINTER_MOVE, x0 + w / 2, row + row / 2, 0, &g) == MOTECH_OK &&
                  g.kind == MOTECH_GESTURE_HOVER && g.id == BUTTON_ID,
              "after the release a move hovers again");

    /* A button activates only when released on the box it was pressed on. */
    const float bx = x0 + w / 2;
    const float by = row + row / 2;
    E2E_CHECK(feed(&state, boxes, 4, &serial, MOTECH_POINTER_PRESS, bx, by, 0, &g) == MOTECH_OK &&
                  g.kind == MOTECH_GESTURE_NONE,
              "a button press alone is no gesture");
    E2E_CHECK(feed(&state, boxes, 4, &serial, MOTECH_POINTER_RELEASE, bx, by, 0, &g) == MOTECH_OK &&
                  g.kind == MOTECH_GESTURE_ACTIVATE && g.id == BUTTON_ID,
              "release on the same button activates");
    (void)feed(&state, boxes, 4, &serial, MOTECH_POINTER_PRESS, bx, by, 0, &g);
    E2E_CHECK(feed(&state, boxes, 4, &serial, MOTECH_POINTER_RELEASE, bx, 2 * row + row / 2, 0, &g) == MOTECH_OK &&
                  g.kind == MOTECH_GESTURE_NONE,
              "release on another button does not activate");

    /* A stepper turns by the half that was pressed and the wheel turns by its sign. */
    const float sy = 3 * row + row / 2;
    E2E_CHECK(feed(&state, boxes, 4, &serial, MOTECH_POINTER_PRESS, x0 + w / 4, sy, 0, &g) == MOTECH_OK &&
                  g.kind == MOTECH_GESTURE_TURN && g.id == STEPPER_ID && g.turn == -1,
              "left half of a stepper turns minus one");
    E2E_CHECK(feed(&state, boxes, 4, &serial, MOTECH_POINTER_PRESS, x0 + w - w / 4, sy, 0, &g) == MOTECH_OK &&
                  g.kind == MOTECH_GESTURE_TURN && g.turn == 1,
              "right half of a stepper turns one");
    E2E_CHECK(feed(&state, boxes, 4, &serial, MOTECH_POINTER_WHEEL, bx, sy, -3, &g) == MOTECH_OK &&
                  g.kind == MOTECH_GESTURE_WHEEL_TURN && g.turn == -1,
              "a wheel down turns minus one");
    E2E_CHECK(feed(&state, boxes, 4, &serial, MOTECH_POINTER_WHEEL, bx, sy, 5, &g) == MOTECH_OK &&
                  g.kind == MOTECH_GESTURE_WHEEL_TURN && g.turn == 1,
              "a wheel up turns one");
    E2E_CHECK(feed(&state, boxes, 4, &serial, MOTECH_POINTER_BACK, 0, 0, 0, &g) == MOTECH_OK &&
                  g.kind == MOTECH_GESTURE_BACK,
              "back gives a back gesture");

    /* Every serial is consumed once. */
    const MoTechPointerEvent again = {.serial = serial, .kind = MOTECH_POINTER_MOVE, .point = {bx, by}};
    g = (MoTechPointerGesture){.kind = MOTECH_GESTURE_BACK};
    E2E_CHECK(motech_pointer_step(&state, boxes, 4, &again, &g) == MOTECH_ERR_EXISTS && g.kind == MOTECH_GESTURE_BACK,
              "a repeated serial is refused and leaves the gesture alone");
    const MoTechPointerEvent zero = {.serial = 0, .kind = MOTECH_POINTER_MOVE, .point = {bx, by}};
    E2E_CHECK(motech_pointer_step(&state, boxes, 4, &zero, &g) == MOTECH_ERR_INVALID, "serial zero is refused");
}

/**
 * Runs the checks that depend on the target and the rate.
 * @param rate Matrix rate.
 * @param target Matrix size used as the target.
 * @param user The context.
 * @return Zero.
 */
static int run_rate_target(const TestMatrixRate *rate, const TestMatrixSize *target, void *user)
{
    Context *c = user;
    c->rate = rate;
    c->target = target;
    check_gestures(c);
    return 0;
}

/**
 * Runs the checks of one window size against every target.
 * @param window Matrix size used as the window.
 * @param user The context.
 * @return Zero.
 */
static int run_window(const TestMatrixSize *window, void *user)
{
    Context *c = user;
    c->window = window;
    for (size_t i = 0; i < TEST_MATRIX_SIZE_COUNT; ++i) {
        c->target = &test_matrix_sizes[i];
        check_map(c);
    }
    return 0;
}

/**
 * Runs the sweep.
 * @return Zero when every check held.
 */
int main(void)
{
    Context c = {};
    for (size_t i = 0; i < TEST_MATRIX_SIZE_COUNT; ++i)
        check_hit(&test_matrix_sizes[i]);
    const int map = TestMatrix_EachSize(run_window, &c);
    return map ? map : TestMatrix_EachPair(run_rate_target, &c);
}
