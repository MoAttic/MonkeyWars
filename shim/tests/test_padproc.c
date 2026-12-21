/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Numerical tests of the gamepad processing: dead zones, curves, ratio, invert, trigger threshold, vibration. */
#include "../../code/input/native_padproc.h"
#include "test_check.h"

static int near(float a, float b) { return fabsf(a - b) < 1e-4f; }

/* A stick with the dead zones given in percent, as the rows state them. */
static NativePadVec stick(float x, float y, int dead, int outer, int shape, int curve)
{
    return native_padproc_stick(x, y, (float)dead / 100.0f, (float)outer / 100.0f, shape, curve);
}

static void defaults_match_the_old_raw_values(void)
{
    const NativePadTuning t = native_padproc_defaults();
    Test_Check(native_padproc_dead_raw(t.move_dead_zone) == 8000, "default move dead zone is raw 8000");
    Test_Check(native_padproc_dead_raw(t.look_dead_zone) == 8000, "default look dead zone is raw 8000");
    Test_Check(native_padproc_trigger_raw(t.trigger_threshold) == 16000, "default trigger threshold is raw 16000");
    Test_Check(near(native_padproc_dead_fraction(24), 8000.0f / 32767.0f), "default dead zone fraction is 8000 of 32767");
    Test_Check(native_padproc_dead_raw(0) == 0, "dead zone 0 is raw 0");
    /* Every other setting lies on the line through zero and the factory setting: 8000 / 24 and 16000 / 50 per percent. */
    Test_Check(native_padproc_dead_raw(12) == 4000 && native_padproc_dead_raw(50) == 16666, "dead zone on the factory line");
    Test_Check(native_padproc_dead_raw(50) < 32767, "the largest dead zone stays inside the axis");
    Test_Check(native_padproc_trigger_raw(5) == 1600 && native_padproc_trigger_raw(95) == 30400, "trigger ends");
    Test_Check(native_padproc_dead_raw(NATIVE_PAD_FACTORY_DEAD_ZONE) == NATIVE_DEADZONE_FACTORY_RAW &&
                   native_padproc_trigger_raw(NATIVE_PAD_FACTORY_TRIGGER_THRESHOLD) == NATIVE_BUTTON_THRESHOLD_FACTORY_RAW,
               "the factory rows are the factory raw values");
}

static void curves(void)
{
    Test_Check(near(native_padproc_curve(0.0f, 1), 0.0f) && near(native_padproc_curve(1.0f, 2), 1.0f), "curve ends are fixed");
    Test_Check(near(native_padproc_curve(0.5f, NATIVE_PAD_CURVE_LINEAR), 0.5f), "linear");
    Test_Check(near(native_padproc_curve(0.25f, NATIVE_PAD_CURVE_PRECISE), 0.125f), "precise is m to the 1.5");
    Test_Check(near(native_padproc_curve(0.5f, NATIVE_PAD_CURVE_DYNAMIC), 0.25f), "dynamic is m squared below 0.6");
    Test_Check(near(native_padproc_curve(0.6f, NATIVE_PAD_CURVE_DYNAMIC), 0.36f), "dynamic at the knee");
    Test_Check(near(native_padproc_curve(0.8f, NATIVE_PAD_CURVE_DYNAMIC), 0.68f), "dynamic eases linearly above the knee");
    for (int c = 0; c < 3; ++c) {
        float last = 0.0f;
        for (int i = 1; i <= 100; ++i) {
            const float v = native_padproc_curve((float)i / 100.0f, c);
            Test_Check(v >= last, "curve never falls");
            last = v;
        }
    }
}

static void radial_dead_zones(void)
{
    NativePadVec v = stick(0.2f, 0.0f, 24, 0, NATIVE_PAD_SHAPE_RADIAL, 0);
    Test_Check(v.x == 0.0f && v.y == 0.0f, "inside the radial dead zone is zero");
    v = stick(0.24f, 0.0f, 24, 0, NATIVE_PAD_SHAPE_RADIAL, 0);
    Test_Check(v.x == 0.0f, "the dead zone edge is zero");
    v = stick(1.0f, 0.0f, 24, 0, NATIVE_PAD_SHAPE_RADIAL, 0);
    Test_Check(near(v.x, 1.0f), "full push is full");
    v = stick(0.62f, 0.0f, 24, 0, NATIVE_PAD_SHAPE_RADIAL, 0);
    Test_Check(near(v.x, 0.5f), "midpoint of the live range");
    v = stick(0.6f, 0.8f, 0, 0, NATIVE_PAD_SHAPE_RADIAL, 0);
    Test_Check(near(v.x, 0.6f) && near(v.y, 0.8f), "radial keeps the direction");
    v = stick(1.0f, 1.0f, 0, 0, NATIVE_PAD_SHAPE_RADIAL, 0);
    Test_Check(near(sqrtf(v.x * v.x + v.y * v.y), 1.0f), "a corner is clamped to the unit circle");
    v = stick(-0.62f, 0.0f, 24, 0, NATIVE_PAD_SHAPE_RADIAL, 0);
    Test_Check(near(v.x, -0.5f), "negative side");
}

static void axial_dead_zones(void)
{
    NativePadVec v = stick(0.2f, 0.9f, 24, 0, NATIVE_PAD_SHAPE_AXIAL, 0);
    Test_Check(v.x == 0.0f && near(v.y, (0.9f - 0.24f) / 0.76f), "axial kills one axis and keeps the other");
    v = stick(-0.3f, -0.62f, 24, 0, NATIVE_PAD_SHAPE_AXIAL, 0);
    Test_Check(near(v.x, -(0.3f - 0.24f) / 0.76f) && near(v.y, -0.5f), "axial signs");
    v = stick(0.2f, 0.2f, 24, 0, NATIVE_PAD_SHAPE_AXIAL, 0);
    Test_Check(v.x == 0.0f && v.y == 0.0f, "the axial diagonal 0.2 on both is dead");
    v = stick(0.2f, 0.2f, 24, 0, NATIVE_PAD_SHAPE_RADIAL, 0);
    Test_Check(v.x > 0.0f && near(v.x, v.y), "the radial diagonal has length 0.28 and is live");
}

static void outer_dead_zone(void)
{
    NativePadVec v = stick(0.9f, 0.0f, 0, 10, NATIVE_PAD_SHAPE_RADIAL, 0);
    Test_Check(near(v.x, 1.0f), "above 1 minus outer is full");
    v = stick(0.45f, 0.0f, 0, 10, NATIVE_PAD_SHAPE_RADIAL, 0);
    Test_Check(near(v.x, 0.5f), "the live range ends at 1 minus outer");
    v = stick(0.5f, 0.0f, 20, 20, NATIVE_PAD_SHAPE_AXIAL, 0);
    Test_Check(near(v.x, 0.5f), "both dead zones together");
    v = stick(0.5f, 0.0f, 50, 20, NATIVE_PAD_SHAPE_RADIAL, 0);
    Test_Check(v.x >= 0.0f && v.x <= 1.0f, "dead zones that nearly meet stay in range");
}

static void look(void)
{
    NativePadTuning t = native_padproc_defaults();
    t.look_dead_zone = 0;
    t.move_dead_zone = 0;
    NativePadVec v = native_padproc_look(&t, 0.0f, 1.0f);
    Test_Check(near(v.x, 0.0f) && near(v.y, 1.0f), "defaults leave full push alone");
    t.look_vertical_ratio = 50;
    v = native_padproc_look(&t, 0.0f, 1.0f);
    Test_Check(near(v.y, 0.5f), "vertical ratio scales y");
    v = native_padproc_look(&t, 1.0f, 0.0f);
    Test_Check(near(v.x, 1.0f), "vertical ratio leaves x");
    t.look_vertical_ratio = 200;
    v = native_padproc_look(&t, 0.0f, 1.0f);
    Test_Check(near(v.y, 2.0f), "vertical ratio 200 doubles y");
    t.look_vertical_ratio = 100;
    t.invert_y = 1;
    v = native_padproc_look(&t, 0.3f, 1.0f);
    Test_Check(v.y < 0.0f && v.x > 0.0f, "invert flips y only");
    t.invert_y = 0;
    t.look_invert_x = 1;
    v = native_padproc_look(&t, 0.5f, 0.5f);
    Test_Check(v.x < 0.0f && v.y > 0.0f, "look_invert_x flips x only");
    t.look_invert_x = 0;
    t.move_sensitivity = 32;
    v = native_padproc_move(&t, 0.25f, 0.0f);
    Test_Check(near(v.x, 0.5f), "move sensitivity 32 doubles move magnitude");
    v = native_padproc_move(&t, 0.8f, 0.0f);
    Test_Check(near(v.x, 1.0f), "move sensitivity clamps to unit circle");
    t.move_sensitivity = 8;
    v = native_padproc_move(&t, 0.5f, 0.0f);
    Test_Check(near(v.x, 0.25f), "move sensitivity 8 halves move magnitude");
    t.move_sensitivity = 16;
    t.move_invert_x = 1;
    t.move_invert_y = 1;
    v = native_padproc_move(&t, 0.4f, 0.6f);
    Test_Check(near(v.x, -0.4f) && near(v.y, -0.6f), "move invert flips x and y");
    t.move_invert_x = t.move_invert_y = 0;
    t.look_curve = NATIVE_PAD_CURVE_PRECISE;
    v = native_padproc_look(&t, 0.25f, 0.0f);
    Test_Check(near(v.x, 0.125f), "look uses the curve");
    Test_Check(near(native_padproc_move(&t, 0.25f, 0.0f).x, 0.25f), "move ignores the look curve");
    t.look_curve = NATIVE_PAD_CURVE_LINEAR;
    t.look_dead_zone = 40;
    Test_Check(native_padproc_look(&t, 0.3f, 0.0f).x == 0.0f && near(native_padproc_move(&t, 0.3f, 0.0f).x, 0.3f),
               "look and move dead zones are separate");
    t.look_dead_zone = 24;
    Test_Check(native_padproc_look(&t, 0.24f, 0.0f).x == 0.0f && native_padproc_look(&t, 0.25f, 0.0f).x > 0.0f,
               "the default look dead zone ends at raw 8000");
    Test_Check(near(native_padproc_look_gain(&t), 16.0f), "look gain is the sensitivity");
}

static void vibration(void)
{
    NativePadTuning t = native_padproc_defaults();
    Test_Check(near(native_padproc_rumble(&t), 1.0f), "default is full strength");
    t.vibration_strength = 40;
    Test_Check(near(native_padproc_rumble(&t), 0.4f), "strength is a fraction");
    t.vibration = 0;
    Test_Check(native_padproc_rumble(&t) == 0.0f, "off is zero");
    t.vibration = 1;
    t.vibration_strength = 0;
    Test_Check(native_padproc_rumble(&t) == 0.0f, "strength zero is zero");
}

int main(void)
{
    defaults_match_the_old_raw_values();
    curves();
    radial_dead_zones();
    axial_dead_zones();
    outer_dead_zone();
    look();
    vibration();
    puts("padproc ok");
    return 0;
}
