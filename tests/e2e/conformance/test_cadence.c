/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Headless conformance of the MoTech interpolation cadence over every rate and size of the test matrix: the authored
 * frames due per fixed tick against whole number arithmetic, the picture window of a display that runs at its own rate, and
 * the blend of a surface sized value across the alphas of one second of pictures. Every expected value is computed from the
 * inputs, never read from a table.
 */
#include <math.h>
#include <stdint.h>

#include "e2e_check.h"
#include "motech/interp.h"
#include "test_matrix.h"

static const double pi = 3.14159265358979323846;

/**
 * Walks two seconds of fixed ticks and checks the frames due per tick for one pair of rates.
 * The authored rate is a quarter of a hertz step, so the expected count is exact integer division.
 * @param fixed Fixed tick rate.
 * @param authored Authored rate.
 * @param user Unused.
 * @return Zero.
 */
static int run_cadence(const TestMatrixRate *fixed, const TestMatrixRate *authored, void *user)
{
    (void)user;
    uint64_t shown = 0;
    uint64_t shown_quarter = 0;
    for (uint64_t tick = 1; tick <= 2UL * fixed->hz; ++tick) {
        uint64_t due = 99;
        const uint64_t want_total = tick * authored->hz / fixed->hz;
        E2E_CHECK(motech_interp_cadence_due(fixed->hz, authored->hz, tick, shown, &due) == MOTECH_OK,
                  "fixed %s authored %s tick %lu refused", fixed->label, authored->label, (unsigned long)tick);
        E2E_CHECK(shown + due == want_total, "fixed %s authored %s tick %lu: %lu due after %lu shown, wanted a total of %lu",
                  fixed->label, authored->label, (unsigned long)tick, (unsigned long)due, (unsigned long)shown,
                  (unsigned long)want_total);
        E2E_CHECK(due <= (authored->hz + fixed->hz - 1) / fixed->hz, "more than the ceiling of frames in one tick");
        shown += due;
        uint64_t due_quarter = 99;
        const uint64_t want_quarter = tick * authored->hz / (4UL * fixed->hz);
        E2E_CHECK(motech_interp_cadence_due(fixed->hz, authored->hz / 4.0, tick, shown_quarter, &due_quarter) == MOTECH_OK &&
                      shown_quarter + due_quarter == want_quarter,
                  "quarter rate fixed %s authored %s tick %lu", fixed->label, authored->label, (unsigned long)tick);
        shown_quarter += due_quarter;
        if (tick == fixed->hz)
            E2E_CHECK(shown == authored->hz, "one second of fixed %s ticks shows exactly %u frames of %s, not %lu",
                      fixed->label, authored->hz, authored->label, (unsigned long)shown);
    }
    E2E_CHECK(shown == 2UL * authored->hz, "two seconds show twice the authored rate");
    return 0;
}

/**
 * Runs a callback for every ordered pair of rates of the matrix.
 * @param run Called once per pair. A nonzero result stops the sweep and is returned.
 * @return Zero when every call returned zero, otherwise the first nonzero result.
 */
static int each_rate_pair(int (*run)(const TestMatrixRate *a, const TestMatrixRate *b, void *user))
{
    for (size_t i = 0; i < TEST_MATRIX_RATE_COUNT; ++i)
        for (size_t j = 0; j < TEST_MATRIX_RATE_COUNT; ++j) {
            const int result = run(&test_matrix_rates[i], &test_matrix_rates[j], nullptr);
            if (result)
                return result;
        }
    return 0;
}

/**
 * Checks the cadence refusals.
 */
static void check_cadence_refusals(void)
{
    uint64_t out = 7;
    const double bad[] = {0.0, -1.0, NAN, INFINITY};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        E2E_CHECK(motech_interp_cadence_due(bad[i], 30.0, 10, 0, &out) == MOTECH_ERR_INVALID, "bad fixed rate %zu", i);
        E2E_CHECK(motech_interp_cadence_due(60.0, bad[i], 10, 0, &out) == MOTECH_ERR_INVALID, "bad authored rate %zu", i);
    }
    E2E_CHECK(motech_interp_cadence_due(60.0, 30.0, 1ULL << 60U, 0, &out) == MOTECH_ERR_INVALID, "too many ticks");
    E2E_CHECK(motech_interp_cadence_due(60.0, 30.0, 60, 31, &out) == MOTECH_ERR_INVALID, "a last frame ahead of those due");
    E2E_CHECK(motech_interp_cadence_due(60.0, 30.0, 60, 0, nullptr) == MOTECH_ERR_INVALID, "a null out");
    E2E_CHECK(out == 7, "a refused call changed the out value");
    E2E_CHECK(motech_interp_cadence_due(60.0, 30.0, 60, 30, &out) == MOTECH_OK && out == 0, "nothing more is due");
}

/**
 * Drives one second of display frames at a rate against a fixed step and checks every picture window.
 * @param display Display rate: one picture per frame.
 * @param fixed Fixed tick rate.
 * @param user Unused.
 * @return Zero.
 */
static int run_window(const TestMatrixRate *display, const TestMatrixRate *fixed, void *user)
{
    (void)user;
    const double fixed_dt = 1.0 / fixed->hz;
    const double frame = 1.0 / display->hz;
    double accumulator = 0.0;
    double previous = 0.0;
    uint64_t ticks = 0;
    for (unsigned i = 1; i <= 2U * display->hz; ++i) {
        const double now = (double)i / display->hz;
        accumulator += now - previous;
        while (accumulator >= fixed_dt) {
            accumulator -= fixed_dt;
            ++ticks;
        }
        MoTechInterpPictureWindow window = {-1.0, -1.0};
        E2E_CHECK(motech_interp_picture_window(previous, now, accumulator, fixed_dt, &window) == MOTECH_OK,
                  "display %s fixed %s frame %u refused", display->label, fixed->label, i);
        E2E_CHECK(E2E_Near(window.dt, frame, 1e-12 * i + 1e-12), "frame %u of %s has dt %g, wanted %g", i, display->label,
                  window.dt, frame);
        E2E_CHECK(window.alpha >= 0.0 && window.alpha <= 1.0 && E2E_Near(window.alpha, accumulator / fixed_dt, 1e-12),
                  "alpha %g at frame %u", window.alpha, i);
        E2E_CHECK(motech_interp_alpha_valid(window.alpha), "the picture alpha is a valid alpha");
        const double due = floor(now * fixed->hz);
        E2E_CHECK(fabs((double)ticks - due) <= 1.0, "display %s fixed %s frame %u: %lu ticks against %g due", display->label,
                  fixed->label, i, (unsigned long)ticks, due);
        previous = now;
    }
    return 0;
}

/**
 * Checks the picture window refusals.
 */
static void check_window_refusals(void)
{
    MoTechInterpPictureWindow out = {5.0, 5.0};
    E2E_CHECK(motech_interp_picture_window(1.0, 0.5, 0.0, 0.01, &out) == MOTECH_ERR_INVALID, "a clock that went backwards");
    E2E_CHECK(motech_interp_picture_window(0.0, 1.0, 0.02, 0.01, &out) == MOTECH_ERR_INVALID, "an alpha above one");
    E2E_CHECK(motech_interp_picture_window(0.0, 1.0, -0.001, 0.01, &out) == MOTECH_ERR_INVALID, "an alpha below zero");
    E2E_CHECK(motech_interp_picture_window(0.0, 1.0, 0.0, 0.0, &out) == MOTECH_ERR_INVALID, "a zero step");
    E2E_CHECK(motech_interp_picture_window(NAN, 1.0, 0.0, 0.01, &out) == MOTECH_ERR_INVALID, "a NaN clock");
    E2E_CHECK(motech_interp_picture_window(0.0, 1.0, 0.0, 0.01, nullptr) == MOTECH_ERR_INVALID, "a null out");
    E2E_CHECK(out.dt == 5.0 && out.alpha == 5.0, "a refused window changed the out value");
    E2E_CHECK(motech_interp_picture_window(0.0, 1.0, 0.01, 0.01, &out) == MOTECH_OK && out.alpha == 1.0,
              "an accumulator of one whole step is alpha one");
}

/**
 * Blends a value from the origin to the far corner of a surface across one second of pictures, and its progress back.
 * @param rate Display rate: one picture per frame.
 * @param size Surface size.
 * @param user Unused.
 * @return Zero.
 */
static int run_blend(const TestMatrixRate *rate, const TestMatrixSize *size, void *user)
{
    (void)user;
    const MoTechInterpVec2 start = {0.0f, 0.0f};
    const MoTechInterpVec2 end = {(float)size->width, (float)size->height};
    double last_x = -1.0;
    for (unsigned i = 0; i <= rate->hz; ++i) {
        const double alpha = (double)i / rate->hz;
        MoTechInterpVec2 got;
        E2E_CHECK(motech_interp_vec2(start, end, alpha, &got) == MOTECH_OK, "blend %u", i);
        E2E_CHECK(E2E_Near(got.x, alpha * size->width, 1e-6 * size->width + 1e-6) &&
                      E2E_Near(got.y, alpha * size->height, 1e-6 * size->height + 1e-6) && got.x >= last_x,
                  "%s %s frame %u blended to %g %g", rate->label, size->label, i, got.x, got.y);
        last_x = got.x;
        MoTechInterpVec2 progress;
        if (i > 0) {
            E2E_CHECK(motech_interp_progress2(start, end, got, &progress) == MOTECH_OK &&
                          E2E_Near(progress.x, alpha, 2e-6) && E2E_Near(progress.y, alpha, 2e-6),
                      "%s %s frame %u: progress %g %g, wanted %g", rate->label, size->label, i, progress.x, progress.y,
                      alpha);
        }
        float scalar;
        E2E_CHECK(motech_interp_scalar(0.0f, (float)size->width, alpha, &scalar) == MOTECH_OK &&
                      E2E_Near(scalar, got.x, 1e-6),
                  "scalar blend frame %u", i);
        /* The shortest arc across the wrap point never spins the long way round. */
        const float prev_angle = (float)(pi - 0.1);
        const float curr_angle = (float)(-pi + 0.1);
        float angle;
        E2E_CHECK(motech_interp_angle(prev_angle, curr_angle, alpha, &angle) == MOTECH_OK, "angle blend %u", i);
        const double want = (double)prev_angle + 0.2 * alpha;
        E2E_CHECK(fabs(sin(angle - want)) < 2e-5 && angle >= -pi - 1e-6 && angle <= pi + 1e-6,
                  "%s frame %u: the angle %g left the shortest arc, wanted %g", rate->label, i, angle, want);
    }
    float out = 3.0f;
    const double bad_alpha[] = {-1e-9, 1.0 + 1e-9, NAN, INFINITY};
    for (size_t i = 0; i < sizeof bad_alpha / sizeof *bad_alpha; ++i)
        E2E_CHECK(motech_interp_scalar(0.0f, 1.0f, bad_alpha[i], &out) == MOTECH_ERR_INVALID && out == 3.0f &&
                      !motech_interp_alpha_valid(bad_alpha[i]),
                  "bad alpha %zu must be refused and never clamped", i);
    MoTechInterpVec2 outside;
    E2E_CHECK(motech_interp_progress2(start, end, (MoTechInterpVec2){end.x * 2.0f, 0.0f}, &outside) == MOTECH_ERR_INVALID,
              "a value past the end has no progress");
    E2E_CHECK(motech_interp_progress2(end, end, end, &outside) == MOTECH_ERR_INVALID, "equal bounds have no progress");
    return 0;
}

/**
 * Runs the sweep.
 * @return Zero when every check held.
 */
int main(void)
{
    check_cadence_refusals();
    check_window_refusals();
    int result = each_rate_pair(run_cadence);
    if (!result)
        result = each_rate_pair(run_window);
    return result ? result : TestMatrix_EachPair(run_blend, nullptr);
}
