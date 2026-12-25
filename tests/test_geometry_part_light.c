/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The light record of one model part (code/game/include/RENDER/GEOMETRY_PART_LIGHT.H): a shaded part keeps the colours of
 * its record, an unshaded part takes nothing. */
#include "game/include/RENDER/GEOMETRY_PART_LIGHT.H"

#include <math.h>

#include "test_check.h"

static bool near(float a, float b) {
    return fabsf(a - b) < 1e-4f;
}

int main(void)
{
    const uint8_t record[24] = {0, 0, 120, 0, 0, 0, 0, 0, 0, 200, 0, 0, 0, 0, 0, 0, 0, 0, 0x81, 0, 0, 0, 0, 0};
    R_LightState light;
    static const uint32_t shaded[] = {0x08u, PACK_PART_CPU_LIT, (uint32_t)PACK_PART_CPU_LIT | 0x08u};
    for (size_t i = 0; i < sizeof shaded / sizeof shaded[0]; ++i) {
        Geometry_PartLightState(shaded[i], record, &light);
        Test_Check(light.enabled && R_ValidateLight(&light), "a shaded part is lit with a valid light");
        Test_Check(near(light.ambient[0], 0.0f) && near(light.ambient[2], 120.0f / 255.0f) &&
                       near(light.diffuse_color[1], 200.0f / 255.0f) && near(light.diffuse_color[0], 0.0f),
                   "a shaded part keeps the colours of its record, never a grey of its own");
        Test_Check(near(light.diffuse_direction[2], -1.0f) && near(light.diffuse_direction[0], 0.0f),
                   "the direction of the record is signed and unit length");
    }
    Geometry_PartLightState((uint32_t)PACK_PART_UNSHADED | (uint32_t)PACK_PART_CPU_LIT, record, &light);
    Test_Check(!light.enabled, "an unshaded part is not lit");
    const uint8_t still[24] = {10, 20, 30};
    Geometry_PartLightState(0, still, &light);
    Test_Check(R_ValidateLight(&light) && near(light.diffuse_direction[0], 0.0f) && near(light.ambient[1], 20.0f / 255.0f),
               "a record with no direction leaves the ambient");
    return 0;
}
