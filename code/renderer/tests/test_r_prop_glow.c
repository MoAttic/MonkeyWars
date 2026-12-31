/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The sunbeam glow of level features. The defects this guards against are a glow under Original lighting or with the prop
 * lights off, one in a hue that is not its feature's, one bright enough to turn white, one with an edge, one that pops at
 * the end of its sight and one drawn for a place that is not a number. */
#include "renderer/r_lights.h"
#include "renderer/r_prop_glow.h"

#include "test_check.h"

#include <math.h>
#include <stdlib.h>

static const float k_eye[3] = {0.0f, 80.0f, 0.0f};

static void lighting(int mode, int prop)
{
    R_LightsReset();
    R_LightsSetMode(mode);
    R_LightsSetPropLighting(prop);
}

static R_PropPlace place_at(R_PropKind kind, float x)
{
    return (R_PropPlace){.kind = kind, .base = {x, 0.0f, 0.0f}, .source = 1u, .color = {0.9f, 0.3f, 1.0f}};
}

static void test_gate(void)
{
    const R_PropPlace place = place_at(R_PROP_FLAG, 300.0f);
    R_GlowShape shapes[R_GLOW_SHAPES_PER_PROP];
    for (unsigned bits = 0u; bits < 4u; ++bits) {
        const int dynamic = (bits & 1u) != 0u, prop = (bits & 2u) != 0u;
        lighting(dynamic ? R_LIGHT_MODE_DYNAMIC : R_LIGHT_MODE_AUTHENTIC, prop);
        const size_t want = dynamic && prop ? R_GLOW_SHAPES_PER_PROP : 0u;
        Test_Check(R_PropGlow_Shapes(k_eye, &place, 1, shapes, R_GLOW_SHAPES_PER_PROP) == want,
                   "it shows under Dynamic with the prop lights alone");
    }
    /* What a view kept goes with the mode. */
    lighting(R_LIGHT_MODE_DYNAMIC, 1);
    R_PropGlow_Keep(k_eye, &place, 1);
    Test_Check(R_PropGlow_Kept(shapes, R_GLOW_SHAPES_PER_PROP) == R_GLOW_SHAPES_PER_PROP, "a kept place glows");
    R_LightsSetMode(R_LIGHT_MODE_AUTHENTIC);
    Test_Check(R_PropGlow_Kept(shapes, R_GLOW_SHAPES_PER_PROP) == 0, "and not under Original lighting");
    R_LightsSetMode(R_LIGHT_MODE_DYNAMIC);
    R_PropGlow_Keep(k_eye, NULL, 0);
    Test_Check(R_PropGlow_Kept(shapes, R_GLOW_SHAPES_PER_PROP) == 0, "the next view keeps its own");
}

static void test_shapes(void)
{
    lighting(R_LIGHT_MODE_DYNAMIC, 1);
    for (int kind = 0; kind < R_PROP_KINDS; ++kind) {
        const R_PropPlace place = place_at((R_PropKind)kind, 300.0f);
        const R_Shot *row = R_PropLightFor(place.kind);
        const float *hue = row ? row->color : place.color;
        R_GlowShape shapes[R_GLOW_SHAPES_PER_PROP];
        Test_Check(R_PropGlow_Shapes(k_eye, &place, 1, shapes, R_GLOW_SHAPES_PER_PROP) == R_GLOW_SHAPES_PER_PROP,
                   "each kind glows");
        Test_Check(shapes[0].kind == R_GLOW_HALO && shapes[1].kind == R_GLOW_RAY && shapes[2].kind == R_GLOW_RAY,
                   "with a halo and two rays");
        float sum = 0.0f;
        for (int i = 0; i < R_GLOW_SHAPES_PER_PROP; ++i) {
            sum += shapes[i].alpha;
            for (int k = 0; k < 3; ++k)
                Test_Check(shapes[i].color[k] == hue[k], "in the hue of its feature");
            for (int c = 0; c < 4; ++c)
                Test_Check(shapes[i].corners[c][1] > -0.001f, "none of it sinks into the floor");
        }
        Test_Check(sum > 0.0f && sum < 0.25f, "nothing turns white");
        for (int ray = 1; ray <= 2; ++ray)
            Test_Check(shapes[ray].corners[0][1] == shapes[ray].corners[1][1] &&
                           shapes[ray].corners[0][0] == shapes[ray].corners[3][0] &&
                           shapes[ray].corners[0][2] == shapes[ray].corners[3][2],
                       "a ray stands upright");
    }
}

static void test_flag_hue(void)
{
    lighting(R_LIGHT_MODE_DYNAMIC, 1);
    const R_PropPlace place = place_at(R_PROP_FLAG, 300.0f);
    R_GlowShape shapes[R_GLOW_SHAPES_PER_PROP];
    Test_Check(R_PropGlow_Shapes(k_eye, &place, 1, shapes, R_GLOW_SHAPES_PER_PROP) == R_GLOW_SHAPES_PER_PROP,
               "a flag glows");
    Test_Check(shapes[0].color[1] > 2.0f * shapes[0].color[0] && shapes[0].color[1] > 2.0f * shapes[0].color[2],
               "green as its light, whatever hue the place names");
}

static void test_distance(void)
{
    lighting(R_LIGHT_MODE_DYNAMIC, 1);
    R_GlowShape shapes[R_GLOW_SHAPES_PER_PROP];
    float last = INFINITY;
    for (int distance = 200; distance < (int)R_PROP_SIGHT; distance += 25) {
        const R_PropPlace place = place_at(R_PROP_FLAG, (float)distance);
        if (R_PropGlow_Shapes(k_eye, &place, 1, shapes, R_GLOW_SHAPES_PER_PROP) == 0)
            continue;
        Test_Check(shapes[0].alpha <= last, "it never brightens with distance");
        last = shapes[0].alpha;
    }
    Test_Check(last < 0.01f, "it is all but gone at the end of its sight");
    const R_PropPlace far = place_at(R_PROP_FLAG, R_PROP_SIGHT);
    Test_Check(R_PropGlow_Shapes(k_eye, &far, 1, shapes, R_GLOW_SHAPES_PER_PROP) == 0, "and gone there");
    const R_PropPlace under = place_at(R_PROP_FLAG, 0.0f);
    const float inside[3] = {0.0f, 40.0f, 0.0f};
    Test_Check(R_PropGlow_Shapes(inside, &under, 1, shapes, R_GLOW_SHAPES_PER_PROP) == R_GLOW_SHAPES_PER_PROP &&
                   shapes[0].alpha == 0.0f && shapes[1].alpha == 0.0f,
               "a camera inside it sees none of it");
}

static void test_bad_and_many(void)
{
    lighting(R_LIGHT_MODE_DYNAMIC, 1);
    R_PropPlace bad[] = {place_at(R_PROP_FLAG, NAN), place_at(R_PROP_LAVA, 100.0f), place_at(R_PROP_KINDS, 100.0f),
                         place_at(R_PROP_FLAG, 100.0f)};
    bad[1].color[1] = INFINITY;
    R_GlowShape shapes[R_GLOW_MAX_SHAPES];
    Test_Check(R_PropGlow_Shapes(k_eye, bad, 4, shapes, R_GLOW_MAX_SHAPES) == R_GLOW_SHAPES_PER_PROP,
               "a place that is not a number is skipped");
    Test_Check(R_PropGlow_Shapes(k_eye, bad, 4, shapes, R_GLOW_SHAPES_PER_PROP - 1) == 0, "no room for a feature");
    Test_Check(R_PropGlow_Shapes(NULL, bad, 4, shapes, R_GLOW_MAX_SHAPES) == 0 &&
                   R_PropGlow_Shapes(k_eye, bad, 4, NULL, R_GLOW_MAX_SHAPES) == 0,
               "no camera or no room");

    R_PropPlace many[R_GLOW_MAX_PROPS + 4];
    for (int i = 0; i < R_GLOW_MAX_PROPS + 4; ++i)
        many[i] = place_at(R_PROP_LAVA, 100.0f + (float)(R_GLOW_MAX_PROPS + 3 - i) * 20.0f);
    Test_Check(R_PropGlow_Shapes(k_eye, many, R_GLOW_MAX_PROPS + 4, shapes, R_GLOW_MAX_SHAPES) == R_GLOW_MAX_SHAPES,
               "a view keeps a bounded number");
    Test_Check(shapes[0].center[0] == 100.0f, "the nearest first");
}

static void test_masks(void)
{
    const ptrdiff_t side = R_GLOW_MASK_SIZE;
    for (int kind = 0; kind < R_GLOW_KINDS; ++kind) {
        const uint8_t *mask = R_PropGlow_Mask((R_GlowKind)kind);
        Test_Check(mask != NULL && mask == R_PropGlow_Mask((R_GlowKind)kind), "made once");
        for (int i = 0; i < side; ++i)
            Test_Check(!mask[i] && !mask[(side - 1) * side + i] && !mask[i * side] && !mask[i * side + side - 1],
                       "the outer texels show nothing");
        int peak = 0, step = 0;
        for (int row = 1; row < side; ++row)
            for (int column = 1; column < side; ++column) {
                const int here = mask[row * side + column];
                const int left = abs(here - mask[row * side + column - 1]);
                const int above = abs(here - mask[(row - 1) * side + column]);
                peak = here > peak ? here : peak;
                step = left > step ? left : step;
                step = above > step ? above : step;
            }
        Test_Check(peak > 180 && step < 48, "it has a soft middle and no hard step");
    }
    Test_Check(R_PropGlow_Mask(R_GLOW_KINDS) == NULL, "no other kind");
}

int main(void)
{
    test_gate();
    test_shapes();
    test_flag_hue();
    test_distance();
    test_bad_and_many();
    test_masks();
    R_LightsReset();
    return 0;
}
