/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The lights of the arena props. The defects this guards against are a prop light under Original lighting or with the prop
 * lights off, one that outshines a gun, more of them than a camera may take, one that pops at the end of its sight and one
 * that holds a slot which a light of combat needs. */
#include "renderer/r_lights.h"
#include "renderer/r_prop_lights.h"

#include "test_check.h"

#include <math.h>

static const float k_eye[3] = {0.0f, 0.0f, 0.0f};
static const float k_white[3] = {1.0f, 1.0f, 1.0f};
enum { SIDEARM = 1009 };

static R_LightFrame frame_of(int mode, int prop, const R_PropPlace *places, int count, int guns)
{
    R_LightFrame frame;
    R_LightsReset();
    R_LightsSetMode(mode);
    R_LightsSetPropLighting(prop);
    R_LightsBeginFrame();
    R_LightsSetCamera(k_eye, (const float[3]){0.0f, 0.0f, -1.0f});
    (void)R_PropLightsEmit(k_eye, places, count);
    for (int i = 0; i < guns; ++i)
        R_LightsAddShot((uintptr_t)1000 + (uintptr_t)i, 0u, (const float[3]){(float)i * 60.0f, 0.0f, 600.0f}, R_ShotFor(SIDEARM),
                        k_white, 1.0f);
    R_LightsCommitFrame();
    R_LightsSnapshot(&frame);
    return frame;
}

static int props_in(const R_LightFrame *frame)
{
    int n = 0;
    for (int i = 0; i < frame->count; ++i)
        n += (frame->lights[i].flags & R_LIGHT_PROP) != 0;
    return n;
}

static void test_rows(void)
{
    const R_Shot *gun = R_ShotFor(SIDEARM);
    for (int kind = 0; kind < R_PROP_KINDS; ++kind) {
        const R_Shot *row = R_PropLightFor((R_PropKind)kind);
        if (kind == R_PROP_LAVA) {
            Test_Check(row == NULL, "the lava takes no prop light");
            continue;
        }
        Test_Check(row != NULL && row->own_color, "each kind has a light in its own colour");
        const unsigned casts = kind == R_PROP_FLAG ? R_LIGHT_SHADOW : 0u;
        Test_Check(row->flags == (R_LIGHT_PROP | casts), "only the flag casts a shadow and none is a weapon light");
        Test_Check(row->strength > 0.3f && row->strength < 0.5f * gun->strength, "it is weaker than half a sidearm");
        Test_Check(row->range <= 4.0f && row->size >= 0.5f, "it is small in reach and wide in source");
        Test_Check(row->life == 0.0f && !row->burst && row->lead >= 1.0f, "it is steady and clear of its floor");
    }
    const R_Shot *platform = R_PropLightFor(R_PROP_TAG_PLATFORM);
    const R_Shot *teleporter = R_PropLightFor(R_PROP_TELEPORTER);
    Test_Check(platform->color[0] > 2.0f * platform->color[2], "the platform is warm");
    Test_Check(teleporter->color[2] > 2.0f * teleporter->color[0], "the teleporter is cold");
    const R_Shot *flag = R_PropLightFor(R_PROP_FLAG);
    Test_Check(flag->color[1] > 2.0f * flag->color[0] && flag->color[1] > 2.0f * flag->color[2], "the flag is green");
    Test_Check(flag->strength < platform->strength && flag->strength < teleporter->strength, "the flag is the faintest");
    Test_Check(R_PropLightFor(R_PROP_KINDS) == NULL, "no other kind shines");
}

static void test_gate(void)
{
    const R_PropPlace places[] = {{.kind = R_PROP_TAG_PLATFORM, .base = {100.0f, 0.0f, 0.0f}, .source = 1u},
                                  {.kind = R_PROP_TELEPORTER, .base = {-100.0f, 0.0f, 0.0f}, .source = 2u}};
    R_LightFrame frame = frame_of(R_LIGHT_MODE_DYNAMIC, 1, places, 2, 0);
    Test_Check(frame.count == 2 && props_in(&frame) == 2, "Dynamic lighting shows both");
    /* A mode or a switch that changes after the frame was built takes them out at once. */
    R_LightsSetMode(R_LIGHT_MODE_AUTHENTIC);
    R_LightsSnapshot(&frame);
    Test_Check(frame.count == 0, "a change to Original lighting shows none");
    R_LightsSetMode(R_LIGHT_MODE_DYNAMIC);
    R_LightsSetPropLighting(0);
    R_LightsSnapshot(&frame);
    Test_Check(frame.count == 0, "prop lights turned off show none");

    frame = frame_of(R_LIGHT_MODE_AUTHENTIC, 1, places, 2, 0);
    Test_Check(frame.count == 0, "Original lighting builds none");
    R_LightsSetMode(R_LIGHT_MODE_DYNAMIC);
    R_LightsSnapshot(&frame);
    Test_Check(frame.count == 0, "and holds none back for Dynamic");
    frame = frame_of(R_LIGHT_MODE_AUTHENTIC, 0, places, 2, 0);
    Test_Check(frame.count == 0, "both switches off build none");
    frame = frame_of(R_LIGHT_MODE_DYNAMIC, 0, places, 2, 0);
    Test_Check(frame.count == 0, "prop lights off build none");

    /* The frame store refuses the kind by itself. */
    R_LightsReset();
    R_LightsBeginFrame();
    R_LightsAddShot(9u, 0u, k_eye, R_PropLightFor(R_PROP_TELEPORTER), k_white, 1.0f);
    R_LightsCommitFrame();
    R_LightsSetMode(R_LIGHT_MODE_DYNAMIC);
    R_LightsSnapshot(&frame);
    Test_Check(frame.count == 0, "the store takes no prop light under Original lighting");
}

static void test_flag(void)
{
    const R_PropPlace place = {.kind = R_PROP_FLAG, .base = {100.0f, 20.0f, 0.0f}, .source = 7u};
    const R_Shot *row = R_PropLightFor(R_PROP_FLAG);
    R_LightFrame frame = frame_of(R_LIGHT_MODE_DYNAMIC, 1, &place, 1, 0);
    Test_Check(frame.count == 1, "a flag shines");
    const R_DynamicLight *light = &frame.lights[0];
    Test_Check((light->flags & (R_LIGHT_PROP | R_LIGHT_SHADOW)) == (R_LIGHT_PROP | R_LIGHT_SHADOW),
               "its shadow request reaches the frame");
    Test_Check(light->pos[1] == 20.0f + row->lead * R_SHOT_METRE, "over the flag, wherever it lies");
    Test_Check(light->color[1] == row->color[1] && light->intensity == row->strength, "at its own hue and strength");
    frame = frame_of(R_LIGHT_MODE_AUTHENTIC, 1, &place, 1, 0);
    Test_Check(frame.count == 0, "Original lighting has no flag light");
}

static void test_bounds(void)
{
    enum { PROPS = 26 };
    R_PropPlace places[PROPS];
    for (int i = 0; i < PROPS; ++i)
        places[i] = (R_PropPlace){.kind = R_PROP_TELEPORTER, .base = {(float)(PROPS - i) * 50.0f, 0.0f, 0.0f},
                                  .source = (uintptr_t)(i + 1)};
    R_LightFrame frame = frame_of(R_LIGHT_MODE_DYNAMIC, 1, places, PROPS, 0);
    Test_Check(frame.count == R_PROP_MAX_LIGHTS, "a camera takes no more than its bound");
    for (int i = 0; i < frame.count; ++i)
        Test_Check(frame.lights[i].pos[0] == 50.0f * (float)(i + 1), "and takes the nearest first");
    Test_Check(frame.lights[0].pos[1] == R_PropLightFor(R_PROP_TELEPORTER)->lead * R_SHOT_METRE, "over the base");

    frame = frame_of(R_LIGHT_MODE_DYNAMIC, 1, places, PROPS, R_MAX_DYNAMIC_LIGHTS);
    Test_Check(frame.count == R_MAX_DYNAMIC_LIGHTS && props_in(&frame) == 0, "a frame full of shots gives up every prop");

    const R_PropPlace broken[] = {{.kind = R_PROP_TELEPORTER, .base = {NAN, 0.0f, 0.0f}, .source = 1u},
                                  {.kind = R_PROP_TELEPORTER, .base = {0.0f, INFINITY, 0.0f}, .source = 2u},
                                  {.kind = R_PROP_KINDS, .source = 3u},
                                  {.kind = R_PROP_TELEPORTER, .base = {R_PROP_SIGHT, 0.0f, 0.0f}, .source = 4u}};
    frame = frame_of(R_LIGHT_MODE_DYNAMIC, 1, broken, 4, 0);
    Test_Check(frame.count == 0, "a broken or far prop shines nothing");
    Test_Check(R_PropLightsEmit(NULL, places, PROPS) == 0 && R_PropLightsEmit(k_eye, NULL, PROPS) == 0,
               "no camera or no props");
}

static void test_fade(void)
{
    float last = INFINITY;
    for (int distance = 0; distance < (int)R_PROP_SIGHT; distance += 50) {
        const R_PropPlace place = {.kind = R_PROP_TAG_PLATFORM, .base = {(float)distance, 0.0f, 0.0f}, .source = 1u};
        const R_LightFrame frame = frame_of(R_LIGHT_MODE_DYNAMIC, 1, &place, 1, 0);
        Test_Check(frame.count == 1, "a prop in sight shines");
        const float now = frame.lights[0].intensity;
        Test_Check(now <= last && (distance == 0 || last - now < 0.1f), "it fades without a jump");
        Test_Check((float)distance > R_PROP_FADE || now == R_PropLightFor(R_PROP_TAG_PLATFORM)->strength,
                   "it is full while near");
        last = now;
    }
    Test_Check(last < 0.1f, "it is all but gone at the end of its sight");
}

int main(void)
{
    test_rows();
    test_gate();
    test_flag();
    test_bounds();
    test_fade();
    R_LightsReset();
    return 0;
}
