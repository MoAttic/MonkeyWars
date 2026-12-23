/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The light of one model part (code/game/include/RENDER/GEOMETRY_PART_LIGHT.H): a CPU lit part follows the game's own
 * vertex lighting, a G_LIGHTING part its light record, an unshaded part nothing. */
#include "game/include/RENDER/GEOMETRY_PART_LIGHT.H"

#include <math.h>

#include "test_check.h"

static bool near(float a, float b) {
    return fabsf(a - b) < 1e-4f;
}

/** The shade R_LightShadeVertex leaves on a white vertex. */
static float shade(const R_LightState *light, float x, float y, float z, int channel) {
    const float normal[3] = {x, y, z};
    float color[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    R_LightShadeVertex(light, normal, color);
    return color[channel];
}

int main(void)
{
    /* a coloured record: a part the game lights on the CPU must never take its tint */
    const uint8_t record[24] = {0, 0, 120, 0, 0, 0, 0, 0, 0, 200, 0, 0, 0, 0, 0, 0, 0, 0, 127, 0, 0, 0, 0, 0};
    const int8_t up[3] = {0, 127, 0};
    R_LightState light;

    Geometry_PartLightState(GEOMETRY_PART_CPU_LIT | 0x08u, record, up, 0, &light);
    Test_Check(light.enabled && R_ValidateLight(&light), "a CPU lit part is lit with a valid light");
    for (int k = 0; k < 3; ++k)
        Test_Check(near(light.ambient[k], 56.0f / 255.0f) && near(light.diffuse_color[k], 1.0f),
                   "a CPU lit part takes the grey ambient 56 and a white diffuse, not the record's colours");
    Test_Check(near(light.diffuse_direction[0], 0.0f) && near(light.diffuse_direction[1], 1.0f) &&
                   near(light.diffuse_direction[2], 0.0f),
               "a CPU lit part follows the level's direction, not the record's");
    /* Lighting_AccumulateDirectionalLighting: (max(dot, 0) + 0.2196) * 255, clamped, in every channel alike */
    Test_Check(near(shade(&light, 0.0f, 1.0f, 0.0f, 0), 1.0f) && near(shade(&light, 0.0f, 1.0f, 0.0f, 2), 1.0f),
               "a floor facing the light is full white");
    Test_Check(near(shade(&light, 1.0f, 0.0f, 0.0f, 0), 56.0f / 255.0f) &&
                   near(shade(&light, 1.0f, 0.0f, 0.0f, 1), 56.0f / 255.0f) &&
                   near(shade(&light, 1.0f, 0.0f, 0.0f, 2), 56.0f / 255.0f),
               "a wall across the light is the grey ambient, the same in red, green and blue");
    Test_Check(near(shade(&light, 0.0f, 0.0f, -1.0f, 1), shade(&light, -1.0f, 0.0f, 0.0f, 1)),
               "walls facing different ways are the same grey: no normal turns into a hue");

    /* Lighting_ApplyVertexColors blends the lit colour toward white by the brightness setting */
    Geometry_PartLightState(GEOMETRY_PART_CPU_LIT, record, up, 255, &light);
    Test_Check(near(light.ambient[0], 1.0f) && near(light.diffuse_color[1], 0.0f) && R_ValidateLight(&light),
               "full brightness makes every CPU lit vertex white");
    Geometry_PartLightState(GEOMETRY_PART_CPU_LIT, record, up, 1000, &light);
    Test_Check(near(light.ambient[2], 1.0f) && near(light.diffuse_color[2], 0.0f), "a brightness past 255 stays white");
    Geometry_PartLightState(GEOMETRY_PART_CPU_LIT, record, up, 51, &light);
    Test_Check(near(shade(&light, 1.0f, 0.0f, 0.0f, 0), 56.0f / 255.0f * 0.8f + 0.2f) &&
                   near(shade(&light, 0.0f, 1.0f, 0.0f, 0), 1.0f),
               "a fifth of brightness lifts the ambient a fifth of the way to white");

    /* a G_LIGHTING part is lit by the RSP from the record */
    Geometry_PartLightState(0x08u, record, up, 0, &light);
    Test_Check(light.enabled && near(light.ambient[2], 120.0f / 255.0f) && near(light.ambient[0], 0.0f) &&
                   near(light.diffuse_color[1], 200.0f / 255.0f) && near(light.diffuse_direction[2], 1.0f),
               "an RSP lit part takes the record's colours and direction");

    Geometry_PartLightState(GEOMETRY_PART_UNSHADED | GEOMETRY_PART_CPU_LIT, record, up, 0, &light);
    Test_Check(!light.enabled, "an unshaded part is not lit");

    const int8_t none[3] = {0, 0, 0};
    Geometry_PartLightState(GEOMETRY_PART_CPU_LIT, record, none, 0, &light);
    Test_Check(R_ValidateLight(&light) && near(shade(&light, 0.0f, 1.0f, 0.0f, 0), 56.0f / 255.0f),
               "a level with no direction leaves only the ambient");
    return 0;
}
