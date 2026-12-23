#ifndef RENDER_GEOMETRY_PART_LIGHT_H
#define RENDER_GEOMETRY_PART_LIGHT_H
/**
 * @module The light that shades the vertices of one model part, as the cartridge chose it per material.
 *
 * Geometry_SetupMaterial turns G_LIGHTING on only for a part whose material flags hold neither GEOMETRY_PART_UNSHADED
 * nor GEOMETRY_PART_CPU_LIT. Such a part is lit by the RSP from the draw's light record. A GEOMETRY_PART_CPU_LIT part
 * is lit by the game itself before the draw (Lighting_BuildLitModel and Lighting_AccumulateDirectionalLighting): a grey
 * ambient of 56 plus a white light along the level's light direction, blended toward white by the brightness setting
 * (Lighting_ApplyVertexColors). An unshaded part reads no shade at all.
 */
#include <math.h>
#include <stdint.h>

#include "renderer/r_public.h"

/** Part material flag bits that choose the shading. */
enum {
    GEOMETRY_PART_UNSHADED = 0x02, /* the combiner has no shade term */
    GEOMETRY_PART_CPU_LIT = 0x40   /* the game lights the vertices, G_LIGHTING is off */
};

/** The ambient term the game's CPU vertex lighting adds to every vertex, 0.2196 of full scale. */
enum { GEOMETRY_CPU_LIGHT_AMBIENT = 56 };

/**
 * Fills the light state of one part.
 * @param flags Material flag word of the part.
 * @param record RSP light record (ambient colour at 0, diffuse colour at 8, signed direction at 16) for a G_LIGHTING part.
 * @param direction Signed light direction of the level, which the CPU lighting follows.
 * @param brightness The brightness setting, 0 to 255 and above: the share of white the CPU lit colours are blended to.
 * @param out Light state to fill.
 */
static inline void Geometry_PartLightState(uint32_t flags, const uint8_t record[24], const int8_t direction[3],
                                           uint32_t brightness, R_LightState *out) {
    *out = (R_LightState){0};
    if (flags & GEOMETRY_PART_UNSHADED)
        return;
    float n[3];
    if (flags & GEOMETRY_PART_CPU_LIT) {
        /* (ambient + facing) * (1 - white) + white, which is the ambient and diffuse terms below */
        const float white = brightness >= 255u ? 1.0f : (float)brightness / 255.0f;
        for (int k = 0; k < 3; ++k) {
            out->ambient[k] = (float)GEOMETRY_CPU_LIGHT_AMBIENT / 255.0f * (1.0f - white) + white;
            out->diffuse_color[k] = 1.0f - white;
            n[k] = (float)direction[k];
        }
    } else {
        for (int k = 0; k < 3; ++k) {
            out->ambient[k] = (float)record[k] / 255.0f;
            out->diffuse_color[k] = (float)record[8 + k] / 255.0f;
            n[k] = (float)(int8_t)record[16 + k];
        }
    }
    const float length = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    for (int k = 0; k < 3; ++k)
        out->diffuse_direction[k] = length > 0.0f ? n[k] / length : 0.0f;
    out->enabled = true;
}

#endif
