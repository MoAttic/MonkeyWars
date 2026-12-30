/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Numerical tests of the gamepad processing: dead zones, curves, ratio, invert, trigger threshold, vibration. */
#include <string.h>

#include "input/in_padproc.h"
#include "input/in_players.h"
#include "input/in_seat.h"
#include "test_check.h"

static int near(float a, float b) { return fabsf(a - b) < 1e-4f; }

/* A stick with the dead zones given in percent, as the rows state them. */
static IN_PadVec stick(float x, float y, int dead, int outer, int shape, int curve)
{
    return IN_PadprocStick(x, y, (float)dead / 100.0f, (float)outer / 100.0f, shape, curve);
}

static void defaults_match_the_old_raw_values(void)
{
    const IN_PadTuning t = IN_PadprocDefaults();
    Test_Check(IN_PadprocDeadRaw(t.move_dead_zone) == 8000, "default move dead zone is raw 8000");
    Test_Check(IN_PadprocDeadRaw(t.look_dead_zone) == 8000, "default look dead zone is raw 8000");
    Test_Check(IN_PadprocTriggerRaw(t.trigger_threshold) == 16000, "default trigger threshold is raw 16000");
    Test_Check(near(IN_PadprocDeadFraction(24), 8000.0f / 32767.0f), "default dead zone fraction is 8000 of 32767");
    Test_Check(IN_PadprocDeadRaw(0) == 0, "dead zone 0 is raw 0");
    /* Every other setting lies on the line through zero and the factory setting: 8000 / 24 and 16000 / 50 per percent. */
    Test_Check(IN_PadprocDeadRaw(12) == 4000 && IN_PadprocDeadRaw(50) == 16666, "dead zone on the factory line");
    Test_Check(IN_PadprocDeadRaw(50) < 32767, "the largest dead zone stays inside the axis");
    Test_Check(IN_PadprocTriggerRaw(5) == 1600 && IN_PadprocTriggerRaw(95) == 30400, "trigger ends");
    Test_Check(IN_PadprocDeadRaw(IN_PAD_FACTORY_DEAD_ZONE) == IN_DEADZONE_FACTORY_RAW &&
                   IN_PadprocTriggerRaw(IN_PAD_FACTORY_TRIGGER_THRESHOLD) == IN_BUTTON_THRESHOLD_FACTORY_RAW,
               "the factory rows are the factory raw values");
}

static void curves(void)
{
    Test_Check(near(IN_PadprocCurve(0.0f, 1), 0.0f) && near(IN_PadprocCurve(1.0f, 2), 1.0f), "curve ends are fixed");
    Test_Check(near(IN_PadprocCurve(0.5f, IN_PAD_CURVE_LINEAR), 0.5f), "linear");
    Test_Check(near(IN_PadprocCurve(0.25f, IN_PAD_CURVE_PRECISE), 0.125f), "precise is m to the 1.5");
    Test_Check(near(IN_PadprocCurve(0.5f, IN_PAD_CURVE_DYNAMIC), 0.25f), "dynamic is m squared below 0.6");
    Test_Check(near(IN_PadprocCurve(0.6f, IN_PAD_CURVE_DYNAMIC), 0.36f), "dynamic at the knee");
    Test_Check(near(IN_PadprocCurve(0.8f, IN_PAD_CURVE_DYNAMIC), 0.68f), "dynamic eases linearly above the knee");
    for (int c = 0; c < 3; ++c) {
        float last = 0.0f;
        for (int i = 1; i <= 100; ++i) {
            const float v = IN_PadprocCurve((float)i / 100.0f, c);
            Test_Check(v >= last, "curve never falls");
            last = v;
        }
    }
}

static void radial_dead_zones(void)
{
    IN_PadVec v = stick(0.2f, 0.0f, 24, 0, IN_PAD_SHAPE_RADIAL, 0);
    Test_Check(v.x == 0.0f && v.y == 0.0f, "inside the radial dead zone is zero");
    v = stick(0.24f, 0.0f, 24, 0, IN_PAD_SHAPE_RADIAL, 0);
    Test_Check(v.x == 0.0f, "the dead zone edge is zero");
    v = stick(1.0f, 0.0f, 24, 0, IN_PAD_SHAPE_RADIAL, 0);
    Test_Check(near(v.x, 1.0f), "full push is full");
    v = stick(0.62f, 0.0f, 24, 0, IN_PAD_SHAPE_RADIAL, 0);
    Test_Check(near(v.x, 0.5f), "midpoint of the live range");
    v = stick(0.6f, 0.8f, 0, 0, IN_PAD_SHAPE_RADIAL, 0);
    Test_Check(near(v.x, 0.6f) && near(v.y, 0.8f), "radial keeps the direction");
    v = stick(1.0f, 1.0f, 0, 0, IN_PAD_SHAPE_RADIAL, 0);
    Test_Check(near(sqrtf(v.x * v.x + v.y * v.y), 1.0f), "a corner is clamped to the unit circle");
    v = stick(-0.62f, 0.0f, 24, 0, IN_PAD_SHAPE_RADIAL, 0);
    Test_Check(near(v.x, -0.5f), "negative side");
}

static void axial_dead_zones(void)
{
    IN_PadVec v = stick(0.2f, 0.9f, 24, 0, IN_PAD_SHAPE_AXIAL, 0);
    Test_Check(v.x == 0.0f && near(v.y, (0.9f - 0.24f) / 0.76f), "axial kills one axis and keeps the other");
    v = stick(-0.3f, -0.62f, 24, 0, IN_PAD_SHAPE_AXIAL, 0);
    Test_Check(near(v.x, -(0.3f - 0.24f) / 0.76f) && near(v.y, -0.5f), "axial signs");
    v = stick(0.2f, 0.2f, 24, 0, IN_PAD_SHAPE_AXIAL, 0);
    Test_Check(v.x == 0.0f && v.y == 0.0f, "the axial diagonal 0.2 on both is dead");
    v = stick(0.2f, 0.2f, 24, 0, IN_PAD_SHAPE_RADIAL, 0);
    Test_Check(v.x > 0.0f && near(v.x, v.y), "the radial diagonal has length 0.28 and is live");
}

static void outer_dead_zone(void)
{
    IN_PadVec v = stick(0.9f, 0.0f, 0, 10, IN_PAD_SHAPE_RADIAL, 0);
    Test_Check(near(v.x, 1.0f), "above 1 minus outer is full");
    v = stick(0.45f, 0.0f, 0, 10, IN_PAD_SHAPE_RADIAL, 0);
    Test_Check(near(v.x, 0.5f), "the live range ends at 1 minus outer");
    v = stick(0.5f, 0.0f, 20, 20, IN_PAD_SHAPE_AXIAL, 0);
    Test_Check(near(v.x, 0.5f), "both dead zones together");
    v = stick(0.5f, 0.0f, 50, 20, IN_PAD_SHAPE_RADIAL, 0);
    Test_Check(v.x >= 0.0f && v.x <= 1.0f, "dead zones that nearly meet stay in range");
}

static void look(void)
{
    IN_PadTuning t = IN_PadprocDefaults();
    t.look_dead_zone = 0;
    t.move_dead_zone = 0;
    IN_PadVec v = IN_PadprocLook(&t, 0.0f, 1.0f);
    Test_Check(near(v.x, 0.0f) && near(v.y, 1.0f), "defaults leave full push alone");
    t.look_vertical_ratio = 50;
    v = IN_PadprocLook(&t, 0.0f, 1.0f);
    Test_Check(near(v.y, 0.5f), "vertical ratio scales y");
    v = IN_PadprocLook(&t, 1.0f, 0.0f);
    Test_Check(near(v.x, 1.0f), "vertical ratio leaves x");
    t.look_vertical_ratio = 200;
    v = IN_PadprocLook(&t, 0.0f, 1.0f);
    Test_Check(near(v.y, 2.0f), "vertical ratio 200 doubles y");
    t.look_vertical_ratio = 100;
    t.invert_y = 1;
    v = IN_PadprocLook(&t, 0.3f, 1.0f);
    Test_Check(v.y < 0.0f && v.x > 0.0f, "invert flips y only");
    t.invert_y = 0;
    t.look_invert_x = 1;
    v = IN_PadprocLook(&t, 0.5f, 0.5f);
    Test_Check(v.x < 0.0f && v.y > 0.0f, "look_invert_x flips x only");
    t.look_invert_x = 0;
    t.move_sensitivity = 32;
    v = IN_PadprocMove(&t, 0.25f, 0.0f);
    Test_Check(near(v.x, 0.5f), "move sensitivity 32 doubles move magnitude");
    v = IN_PadprocMove(&t, 0.8f, 0.0f);
    Test_Check(near(v.x, 1.0f), "move sensitivity clamps to unit circle");
    t.move_sensitivity = 8;
    v = IN_PadprocMove(&t, 0.5f, 0.0f);
    Test_Check(near(v.x, 0.25f), "move sensitivity 8 halves move magnitude");
    t.move_sensitivity = 16;
    t.move_invert_x = 1;
    t.move_invert_y = 1;
    v = IN_PadprocMove(&t, 0.4f, 0.6f);
    Test_Check(near(v.x, -0.4f) && near(v.y, -0.6f), "move invert flips x and y");
    t.move_invert_x = t.move_invert_y = 0;
    t.look_curve = IN_PAD_CURVE_PRECISE;
    v = IN_PadprocLook(&t, 0.25f, 0.0f);
    Test_Check(near(v.x, 0.125f), "look uses the curve");
    Test_Check(near(IN_PadprocMove(&t, 0.25f, 0.0f).x, 0.25f), "move ignores the look curve");
    t.look_curve = IN_PAD_CURVE_LINEAR;
    t.look_dead_zone = 40;
    Test_Check(IN_PadprocLook(&t, 0.3f, 0.0f).x == 0.0f && near(IN_PadprocMove(&t, 0.3f, 0.0f).x, 0.3f),
               "look and move dead zones are separate");
    t.look_dead_zone = 24;
    Test_Check(IN_PadprocLook(&t, 0.24f, 0.0f).x == 0.0f && IN_PadprocLook(&t, 0.25f, 0.0f).x > 0.0f,
               "the default look dead zone ends at raw 8000");
    Test_Check(near(IN_PadprocLookGain(&t), 16.0f), "look gain is the sensitivity");
}

static void vibration(void)
{
    IN_PadTuning t = IN_PadprocDefaults();
    Test_Check(near(IN_PadprocRumble(&t), 1.0f), "default is full strength");
    t.vibration_strength = 40;
    Test_Check(near(IN_PadprocRumble(&t), 0.4f), "strength is a fraction");
    t.vibration = 0;
    Test_Check(IN_PadprocRumble(&t) == 0.0f, "off is zero");
    t.vibration = 1;
    t.vibration_strength = 0;
    Test_Check(IN_PadprocRumble(&t) == 0.0f, "strength zero is zero");
}

/* Each seat rumbles by its own switch and strength: two tunings never share a level. */
static void seat_rumble(void)
{
    MoTechSeatTuning a = motech_seat_defaults();
    MoTechSeatTuning b = motech_seat_defaults();
    MoTechSeatTuning c = motech_seat_defaults();
    a.vibration_strength = 40;
    b.vibration = 0;
    c.vibration_strength = 75;
    Test_Check(near(IN_SeatRumbleLevel(&a, 1.0f), 0.4f) && near(IN_SeatRumbleLevel(&a, 0.5f), 0.2f), "seat strength scales the request");
    Test_Check(IN_SeatRumbleLevel(&b, 1.0f) == 0.0f, "a seat with vibration off is silent");
    Test_Check(near(IN_SeatRumbleLevel(&c, 1.0f), 0.75f), "another seat keeps its own strength");
    Test_Check(near(IN_SeatRumbleLevel(&a, 1.0f), 0.4f), "a seat is not changed by another seat");
    uint16_t motor = 7;
    Test_Check(IN_SeatMotor(IN_PLAYERS, 1.0f, &motor) == MOTECH_ERR_INVALID && IN_SeatMotor(-1, 1.0f, &motor) == MOTECH_ERR_INVALID &&
                   IN_SeatMotor(0, 1.5f, &motor) == MOTECH_ERR_INVALID && motor == 7,
               "a bad seat or strength is refused and leaves the motor alone");
}

/* Sticks and triggers read the tuning of one seat. Stick invert is its own field and the mouse has none. */
static void seat_sticks(void)
{
    MoTechSeatTuning a = motech_seat_defaults();
    MoTechSeatTuning b = motech_seat_defaults();
    a.look_dead_zone = 0;
    b.look_dead_zone = 0;
    a.stick_invert_y = 1;
    a.move_invert_x = 1;
    MoTechSeatVec va = motech_seat_look_scale(&a, motech_seat_look_shape(&a, 0.3f, 1.0f));
    MoTechSeatVec vb = motech_seat_look_scale(&b, motech_seat_look_shape(&b, 0.3f, 1.0f));
    Test_Check(va.y < 0.0f && vb.y > 0.0f && near(va.x, vb.x), "stick invert y of one seat leaves the other seat alone");
    Test_Check(motech_seat_move(&a, 0.5f, 0.0f).x < 0.0f && motech_seat_move(&b, 0.5f, 0.0f).x > 0.0f, "move invert is per seat");
    a.trigger_threshold = 50;
    b.trigger_threshold = 80;
    Test_Check(motech_seat_trigger_down(&a, 0.6f, false) && !motech_seat_trigger_down(&b, 0.6f, false), "the trigger threshold is per seat");
    Test_Check(motech_seat_trigger_down(&a, 0.45f, true) && !motech_seat_trigger_down(&a, 0.3f, true) &&
                   !motech_seat_trigger_down(&a, 0.0f, true),
               "the trigger keeps its state inside the hysteresis band and drops below it");
}

/* The confirm layout moves the menu confirm bind to the east button and the family of a seat is its own. */
static void seat_layout_and_family(void)
{
    Test_Check(IN_SeatMenuIndex(MOTECH_SEAT_SOUTH_CONFIRM, 0) == 0 && IN_SeatMenuIndex(MOTECH_SEAT_SOUTH_CONFIRM, 1) == 1,
               "the south layout leaves the faces alone");
    Test_Check(IN_SeatMenuIndex(MOTECH_SEAT_EAST_CONFIRM, 1) == 0 && IN_SeatMenuIndex(MOTECH_SEAT_EAST_CONFIRM, 0) == 1,
               "the east layout presses menu confirm with the east button");
    Test_Check(IN_SeatMenuIndex(MOTECH_SEAT_EAST_CONFIRM, 2) == 2 && IN_SeatMenuIndex(MOTECH_SEAT_EAST_CONFIRM, 3) == 3 &&
                   IN_SeatMenuIndex(MOTECH_SEAT_EAST_CONFIRM, 9) == 9 && IN_SeatMenuIndex(MOTECH_SEAT_EAST_CONFIRM, -1) == -1,
               "west, north and the other keys keep their number");
    Test_Check(IN_SeatLayout(0) == MOTECH_SEAT_SOUTH_CONFIRM && IN_SeatLayoutSet(2, MOTECH_SEAT_EAST_CONFIRM) == MOTECH_OK &&
                   IN_SeatLayout(2) == MOTECH_SEAT_EAST_CONFIRM && IN_SeatLayout(0) == MOTECH_SEAT_SOUTH_CONFIRM,
               "a layout belongs to one seat");
    const unsigned char bad_raw[sizeof(MoTechSeatLayout)] = {5};
    MoTechSeatLayout bad_layout;
    memcpy(&bad_layout, bad_raw, sizeof bad_layout);
    Test_Check(IN_SeatLayoutSet(IN_PLAYERS, MOTECH_SEAT_EAST_CONFIRM) == MOTECH_ERR_INVALID &&
                   IN_SeatLayoutSet(1, bad_layout) == MOTECH_ERR_INVALID,
               "a seat or a layout out of range is refused");
    static const MoTechPromptFamily want[4] = {MOTECH_PROMPT_XBOX, MOTECH_PROMPT_PLAYSTATION, MOTECH_PROMPT_NINTENDO, MOTECH_PROMPT_CLASSIC};
    for (int seat = 0; seat < 4; ++seat)
        Test_Check(IN_SeatFamilySet(seat, want[seat]) == MOTECH_OK, "a seat takes a family");
    for (int seat = 0; seat < 4; ++seat)
        Test_Check(IN_SeatFamily(seat) == want[seat], "each seat keeps its own family");
    Test_Check(IN_SeatFamily(IN_PLAYERS) == MOTECH_PROMPT_FAMILY_COUNT && IN_SeatFamilySet(0, MOTECH_PROMPT_FAMILY_COUNT) == MOTECH_ERR_INVALID,
               "a seat or a family out of range is refused");
    IN_SeatUnbind(2);
    Test_Check(IN_SeatFamily(2) == MOTECH_PROMPT_KEYBOARD && IN_SeatLayout(2) == MOTECH_SEAT_SOUTH_CONFIRM, "an unbound seat is the keyboard");
}

/* Values past the axis ends clamp, and a request that is not a number never reaches a motor. */
static void hostile_values(void)
{
    IN_PadVec v = stick(1000.0f, 0.0f, 24, 0, IN_PAD_SHAPE_RADIAL, 0);
    Test_Check(near(v.x, 1.0f) && v.y == 0.0f, "a radial push past the end is full");
    v = stick(-1000.0f, 1000.0f, 24, 0, IN_PAD_SHAPE_AXIAL, 0);
    Test_Check(near(v.x, -1.0f) && near(v.y, 1.0f), "an axial push past both ends is full");
    Test_Check(IN_PadprocCurve(-5.0f, IN_PAD_CURVE_PRECISE) == 0.0f && IN_PadprocCurve(5.0f, IN_PAD_CURVE_DYNAMIC) == 1.0f,
               "the curve clamps magnitudes outside 0 to 1");
    const MoTechSeatTuning seat = motech_seat_defaults();
    static const float bad[] = {NAN, INFINITY, -INFINITY, -0.1f, 1.1f};
    uint16_t motor = 7;
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        Test_Check(IN_SeatRumbleLevel(&seat, bad[i]) == 0.0f && IN_SeatMotor(0, bad[i], &motor) == MOTECH_ERR_INVALID &&
                       motor == 7,
                   "a strength outside 0 to 1 is silent and refused");
    Test_Check(IN_SeatRumbleLevel(nullptr, 1.0f) == 0.0f && IN_SeatMotor(0, 1.0f, nullptr) == MOTECH_ERR_INVALID,
               "a missing tuning or motor is refused");
}

/* A trigger pulled and let go over one second presses once and releases once, however often the pad is sampled. */
static void trigger_sweep_at_any_rate(void)
{
    MoTechSeatTuning seat = motech_seat_defaults();
    seat.trigger_threshold = 50;
    static const int rates[] = {37, 984};
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
        bool down = false;
        int presses = 0, releases = 0;
        for (int tick = 0; tick <= rates[r]; ++tick) {
            const float value = 1.0f - fabsf(1.0f - 2.0f * (float)tick / (float)rates[r]);
            const bool now = motech_seat_trigger_down(&seat, value, down);
            presses += now && !down;
            releases += down && !now;
            down = now;
        }
        Test_Check(presses == 1 && releases == 1 && !down, "one pull is one press and one release");
    }
}

int main(void)
{
    hostile_values();
    trigger_sweep_at_any_rate();
    defaults_match_the_old_raw_values();
    curves();
    radial_dead_zones();
    axial_dead_zones();
    outer_dead_zone();
    look();
    vibration();
    seat_rumble();
    seat_sticks();
    seat_layout_and_family();
    puts("padproc ok");
    return 0;
}
