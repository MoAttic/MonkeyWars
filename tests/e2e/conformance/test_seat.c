/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Headless conformance of the MoTech per seat gamepad tuning over every rate of the test matrix. Four seats own four
 * different tunings, a stick ramp of one second of frames runs through every shape and curve, and the trigger crosses every
 * threshold up and down. The expected values come from the dead zone line, the ratio and the threshold, never from a table.
 */
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

#include "e2e_check.h"
#include "motech/seat.h"
#include "test_matrix.h"

enum { SEATS = 4, FIELDS = 16 };
static_assert(sizeof(MoTechSeatTuning) == FIELDS * sizeof(int), "the tuning is sixteen integers");

/**
 * Builds the tuning of one seat from its index: every seat differs in every row family.
 * @param seat Seat index 0 to 3.
 * @param shape Dead zone shape.
 * @param curve Look curve.
 * @return The tuning.
 */
static MoTechSeatTuning seat_tuning(int seat, int shape, int curve)
{
    MoTechSeatTuning t = motech_seat_defaults();
    t.move_dead_zone = 5 + 10 * seat;
    t.look_dead_zone = 45 - 10 * seat;
    t.outer_dead_zone = 5 * seat;
    t.shape = shape;
    t.curve = curve;
    t.move_sensitivity = MOTECH_SEAT_MIN_SENSITIVITY + 9 * seat;
    t.look_sensitivity = MOTECH_SEAT_MAX_SENSITIVITY - 9 * seat;
    t.look_vertical_ratio = MOTECH_SEAT_MIN_VERTICAL_RATIO + 58 * seat;
    t.stick_invert_x = seat % 2;
    t.stick_invert_y = (seat / 2) % 2;
    t.move_invert_x = (seat / 2) % 2;
    t.move_invert_y = seat % 2;
    t.trigger_threshold = MOTECH_SEAT_MIN_TRIGGER + 30 * seat;
    t.vibration = seat != 2;
    t.vibration_strength = 25 * seat + 10;
    return t;
}

/**
 * Gives the dead zone of a percent as a fraction of full travel, from the documented line: the factory percent is 8000 raw
 * units of 32767.
 * @param percent The dead zone percent.
 * @return The fraction.
 */
static double dead_fraction(int percent)
{
    const int raw = percent * 8000 / MOTECH_SEAT_FACTORY_DEAD_ZONE; /* whole raw units, as the device reports them */
    return (double)raw / 32767.0;
}

/**
 * Checks the factory tuning and every range of the validation.
 */
static void check_validate(void)
{
    const MoTechSeatTuning defaults = motech_seat_defaults();
    E2E_CHECK(motech_seat_validate(&defaults) == MOTECH_OK, "the factory tuning is valid");
    E2E_CHECK(defaults.move_dead_zone == MOTECH_SEAT_FACTORY_DEAD_ZONE && defaults.look_dead_zone == MOTECH_SEAT_FACTORY_DEAD_ZONE &&
                  defaults.trigger_threshold == MOTECH_SEAT_FACTORY_TRIGGER &&
                  defaults.move_sensitivity == MOTECH_SEAT_FACTORY_SENSITIVITY &&
                  defaults.look_sensitivity == MOTECH_SEAT_FACTORY_SENSITIVITY && defaults.vibration == 1 &&
                  defaults.vibration_strength == MOTECH_SEAT_MAX_VIBRATION,
              "the factory rows");
    E2E_CHECK(motech_seat_validate(nullptr) == MOTECH_ERR_INVALID, "a null tuning");
    const int bad[] = {INT_MIN, -1, INT_MAX};
    for (int field = 0; field < FIELDS; ++field)
        for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
            int raw[FIELDS];
            memcpy(raw, &defaults, sizeof raw);
            raw[field] = bad[i];
            MoTechSeatTuning t;
            memcpy(&t, raw, sizeof t);
            E2E_CHECK(motech_seat_validate(&t) == MOTECH_ERR_INVALID, "field %d at %d must be refused", field, bad[i]);
        }
    for (int seat = 0; seat < SEATS; ++seat)
        for (int shape = 0; shape <= MOTECH_SEAT_SHAPE_AXIAL; ++shape)
            for (int curve = 0; curve <= MOTECH_SEAT_CURVE_DYNAMIC; ++curve) {
                const MoTechSeatTuning t = seat_tuning(seat, shape, curve);
                E2E_CHECK(motech_seat_validate(&t) == MOTECH_OK, "seat %d shape %d curve %d is valid", seat, shape, curve);
            }
    MoTechSeatTuning edge = defaults;
    edge.move_dead_zone = MOTECH_SEAT_MAX_DEAD_ZONE;
    edge.outer_dead_zone = MOTECH_SEAT_MAX_OUTER_DEAD_ZONE;
    edge.trigger_threshold = MOTECH_SEAT_MAX_TRIGGER;
    edge.look_vertical_ratio = MOTECH_SEAT_MAX_VERTICAL_RATIO;
    E2E_CHECK(motech_seat_validate(&edge) == MOTECH_OK, "every top of a range is inclusive");
    edge.move_dead_zone = MOTECH_SEAT_MAX_DEAD_ZONE + 1;
    E2E_CHECK(motech_seat_validate(&edge) == MOTECH_ERR_INVALID, "one past a dead zone");
    edge.move_dead_zone = 0;
    edge.trigger_threshold = MOTECH_SEAT_MIN_TRIGGER - 1;
    E2E_CHECK(motech_seat_validate(&edge) == MOTECH_ERR_INVALID, "one below a trigger");
}

/**
 * Ramps a stick through one second of frames and checks the dead zone, the curve and the shape of the result.
 * @param rate Display rate: one stick sample per frame.
 * @param t The tuning of the seat.
 * @param seat The seat index, named in a failure.
 */
static void check_ramp(const TestMatrixRate *rate, const MoTechSeatTuning *t, int seat)
{
    const double angle = 0.4 + 0.3 * seat;
    const double dx = cos(angle);
    const double dy = sin(angle);
    const double look_dead = dead_fraction(t->look_dead_zone);
    const double move_dead = dead_fraction(t->move_dead_zone);
    double last_look = -1.0;
    double last_move = -1.0;
    for (unsigned i = 0; i <= rate->hz; ++i) {
        const double m = (double)i / rate->hz;
        const MoTechSeatVec look = motech_seat_look_shape(t, (float)(m * dx), (float)(m * dy));
        const MoTechSeatVec again = motech_seat_look_shape(t, (float)(m * dx), (float)(m * dy));
        E2E_CHECK(look.x == again.x && look.y == again.y, "the same input gives the same look");
        const double look_length = hypot(look.x, look.y);
        /* A radial zone keeps the look in the unit circle. An axial zone clears each axis alone, so it keeps the unit square. */
        const bool look_inside = t->shape == MOTECH_SEAT_SHAPE_RADIAL ? look_length <= 1.0 + 1e-5
                                                                      : look.x <= 1.0f + 1e-5f && look.y <= 1.0f + 1e-5f;
        E2E_CHECK(look_inside && look.x >= 0.0f && look.y >= 0.0f,
                  "%s seat %d shape %d curve %d: look %g %g leaves its unit bound or its quadrant", rate->label, seat,
                  t->shape, t->curve, look.x, look.y);
        if (t->shape == MOTECH_SEAT_SHAPE_RADIAL) {
            E2E_CHECK(look_length >= last_look - 1e-6, "%s seat %d: the look magnitude fell from %g to %g", rate->label, seat,
                      last_look, look_length);
            E2E_CHECK(look_length == 0.0 || fabs(look.x * dy - look.y * dx) <= 1e-5 * look_length,
                      "a radial dead zone keeps the direction of the stick");
            if (m <= look_dead * 0.999)
                E2E_CHECK(look_length == 0.0, "%s seat %d: look %g inside the dead zone %g", rate->label, seat, m, look_dead);
            if (i == rate->hz)
                E2E_CHECK(E2E_Near(look_length, 1.0, 1e-5), "full travel is full look");
            last_look = look_length;
        }
        const MoTechSeatVec move = motech_seat_move(t, (float)(m * dx), (float)(m * dy));
        const double move_length = hypot(move.x, move.y);
        E2E_CHECK(t->shape == MOTECH_SEAT_SHAPE_RADIAL ? move_length <= 1.0 + 1e-5
                                                       : fabs(move.x) <= 1.0 + 1e-5 && fabs(move.y) <= 1.0 + 1e-5,
                  "%s seat %d: move %g %g outside its unit bound", rate->label, seat, move.x, move.y);
        if (t->shape == MOTECH_SEAT_SHAPE_RADIAL && m <= move_dead * 0.999)
            E2E_CHECK(move_length == 0.0, "%s seat %d: move %g inside the dead zone %g", rate->label, seat, m, move_dead);
        /* The move sign follows the invert rows and the stick quadrant. */
        E2E_CHECK(move.x * (t->move_invert_x ? -1.0 : 1.0) >= 0.0 && move.y * (t->move_invert_y ? -1.0 : 1.0) >= 0.0,
                  "move signs follow the invert rows");
        /* Odd symmetry: a stick pushed the opposite way gives the opposite vector. */
        const MoTechSeatVec flip = motech_seat_move(t, (float)(-m * dx), (float)(-m * dy));
        E2E_CHECK(E2E_Near(flip.x, -move.x, 1e-6) && E2E_Near(flip.y, -move.y, 1e-6), "the move response is odd");
        last_move = move_length;
    }
    E2E_CHECK(last_move >= 0.0, "the ramp ran");
}

/**
 * Checks the second look step: the vertical ratio and the stick invert rows by their formula.
 * @param t The tuning of the seat.
 */
static void check_look_scale(const MoTechSeatTuning *t)
{
    for (int i = -4; i <= 4; ++i)
        for (int j = -4; j <= 4; ++j) {
            const MoTechSeatVec in = {(float)i / 4.0f, (float)j / 4.0f};
            const MoTechSeatVec out = motech_seat_look_scale(t, in);
            const double want_x = in.x * (t->stick_invert_x ? -1.0 : 1.0);
            const double want_y = (double)in.y * t->look_vertical_ratio / 100.0 * (t->stick_invert_y ? -1.0 : 1.0);
            E2E_CHECK(E2E_Near(out.x, want_x, 1e-6) && E2E_Near(out.y, want_y, 1e-6),
                      "look scale of %g %g at ratio %d gave %g %g, wanted %g %g", in.x, in.y, t->look_vertical_ratio,
                      out.x, out.y, want_x, want_y);
        }
}

/**
 * Crosses every trigger threshold up and down at the display rate: one press, one release, and no chatter between.
 * @param rate Display rate.
 */
static void check_trigger(const TestMatrixRate *rate)
{
    for (int percent = MOTECH_SEAT_MIN_TRIGGER; percent <= MOTECH_SEAT_MAX_TRIGGER; ++percent) {
        MoTechSeatTuning t = motech_seat_defaults();
        t.trigger_threshold = percent;
        const double press = percent / 100.0;
        const double release = press - 0.1 > 0.0 ? press - 0.1 : 0.0;
        bool down = false;
        int presses = 0;
        int releases = 0;
        const unsigned frames = 2 * rate->hz;
        for (unsigned i = 0; i <= frames; ++i) {
            const double travel = i <= rate->hz ? (double)i / rate->hz : (double)(frames - i) / rate->hz;
            const bool now = motech_seat_trigger_down(&t, (float)travel, down);
            if (now && !down) {
                ++presses;
                E2E_CHECK(travel >= press - 1e-6, "%s threshold %d pressed early at %g", rate->label, percent, travel);
            }
            if (!now && down) {
                ++releases;
                E2E_CHECK(travel < release + 1e-6, "%s threshold %d released late at %g", rate->label, percent, travel);
            }
            if (fabs(travel - press) > 1e-4 && fabs(travel - release) > 1e-4) {
                if (!down && travel > press + 1e-4)
                    E2E_CHECK(now, "%s threshold %d stayed up above the press line at %g", rate->label, percent, travel);
                if (!down && travel < press - 1e-4)
                    E2E_CHECK(!now, "%s threshold %d is down below the press line at %g", rate->label, percent, travel);
                if (down && travel > release + 1e-4 && travel > 0.0)
                    E2E_CHECK(now, "%s threshold %d lost the hold above the release line at %g", rate->label, percent,
                              travel);
            }
            down = now;
        }
        E2E_CHECK(presses == 1 && releases == 1 && !down, "%s threshold %d: %d presses and %d releases", rate->label, percent,
                  presses, releases);
        E2E_CHECK(!motech_seat_trigger_down(&t, 0.0f, true) && !motech_seat_trigger_down(&t, -0.5f, true),
                  "a trigger at rest is always up");
        if (percent >= 10) {
            const float between = (float)(press - 0.05);
            E2E_CHECK(motech_seat_trigger_down(&t, between, true) && !motech_seat_trigger_down(&t, between, false),
                      "threshold %d keeps its state between the two lines", percent);
        }
    }
}

/**
 * Checks the rumble level of every seat and every strength.
 */
static void check_rumble(void)
{
    for (int seat = 0; seat < SEATS; ++seat) {
        MoTechSeatTuning t = seat_tuning(seat, 0, 0);
        for (int strength = 0; strength <= MOTECH_SEAT_MAX_VIBRATION; ++strength) {
            t.vibration_strength = strength;
            t.vibration = 1;
            E2E_CHECK(E2E_Near(motech_seat_rumble(&t), strength / 100.0, 1e-6), "strength %d", strength);
            t.vibration = 0;
            E2E_CHECK(motech_seat_rumble(&t) == 0.0f, "vibration off is zero at strength %d", strength);
        }
    }
}

/**
 * Checks the face buttons of both layouts: confirm and cancel swap, west and north stay.
 */
static void check_semantic(void)
{
    for (int layout = MOTECH_SEAT_SOUTH_CONFIRM; layout <= MOTECH_SEAT_EAST_CONFIRM; ++layout) {
        const int confirm_face = layout == MOTECH_SEAT_SOUTH_CONFIRM ? MOTECH_SEAT_FACE_SOUTH : MOTECH_SEAT_FACE_EAST;
        const int cancel_face = layout == MOTECH_SEAT_SOUTH_CONFIRM ? MOTECH_SEAT_FACE_EAST : MOTECH_SEAT_FACE_SOUTH;
        unsigned seen = 0;
        for (int face = MOTECH_SEAT_FACE_SOUTH; face <= MOTECH_SEAT_FACE_NORTH; ++face) {
            const MoTechSeatSemantic want = face == confirm_face  ? MOTECH_SEAT_CONFIRM
                                            : face == cancel_face ? MOTECH_SEAT_CANCEL
                                            : face == MOTECH_SEAT_FACE_WEST ? MOTECH_SEAT_ACTION
                                                                            : MOTECH_SEAT_OPTION;
            /* starts as a meaning other than the wanted one, so a call that writes nothing fails */
            MoTechSeatSemantic meaning = want == MOTECH_SEAT_CONFIRM ? MOTECH_SEAT_CANCEL : MOTECH_SEAT_CONFIRM;
            E2E_CHECK(motech_seat_semantic((MoTechSeatLayout)layout, (MoTechSeatFace)face, &meaning) == MOTECH_OK,
                      "layout %d face %d", layout, face);
            E2E_CHECK(meaning == want, "layout %d face %d means %d, wanted %d", layout, face, (int)meaning, (int)want);
            seen |= 1U << meaning;
        }
        E2E_CHECK(seen == 0xfU, "layout %d maps the four faces onto the four meanings one to one", layout);
    }
    /* values no enumerator names, copied in as bytes since a cast to them is undefined */
    MoTechSeatLayout no_layout;
    MoTechSeatFace no_face;
    static_assert(sizeof no_layout == sizeof(int) && sizeof no_face == sizeof(int), "the enums are int sized");
    memcpy(&no_layout, &(int){7}, sizeof no_layout);
    memcpy(&no_face, &(int){9}, sizeof no_face);
    MoTechSeatSemantic meaning = MOTECH_SEAT_OPTION;
    E2E_CHECK(motech_seat_semantic(no_layout, MOTECH_SEAT_FACE_SOUTH, &meaning) == MOTECH_ERR_INVALID &&
                  motech_seat_semantic(MOTECH_SEAT_SOUTH_CONFIRM, no_face, &meaning) == MOTECH_ERR_INVALID &&
                  motech_seat_semantic(MOTECH_SEAT_SOUTH_CONFIRM, MOTECH_SEAT_FACE_SOUTH, nullptr) == MOTECH_ERR_INVALID &&
                  meaning == MOTECH_SEAT_OPTION,
              "unknown layout, face or a null out is refused and writes nothing");
}

/**
 * Runs every seat check for one rate.
 * @param rate Matrix rate.
 * @param user Unused.
 * @return Zero.
 */
static int run_rate(const TestMatrixRate *rate, void *user)
{
    (void)user;
    for (int seat = 0; seat < SEATS; ++seat)
        for (int shape = 0; shape <= MOTECH_SEAT_SHAPE_AXIAL; ++shape)
            for (int curve = 0; curve <= MOTECH_SEAT_CURVE_DYNAMIC; ++curve) {
                const MoTechSeatTuning t = seat_tuning(seat, shape, curve);
                check_ramp(rate, &t, seat);
                check_look_scale(&t);
            }
    check_trigger(rate);
    return 0;
}

/**
 * Runs the sweep.
 * @return Zero when every check held.
 */
int main(void)
{
    check_validate();
    check_rumble();
    check_semantic();
    return TestMatrix_EachRate(run_rate, nullptr);
}
