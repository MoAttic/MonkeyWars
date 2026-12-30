#ifndef RENDER_GEOMETRY_PART_LIGHT_H
#define RENDER_GEOMETRY_PART_LIGHT_H
/**
 * @module The light record that shades the vertices of one model part.
 *
 * A part with no shade term (PACK_PART_UNSHADED) reads no light. Every other part takes the ambient and directional term
 * of its draw's light record, as the RSP lit it. The vertices the game lights itself (PACK_PART_CPU_LIT) in a placed model
 * take the colours of LIGHTING/LIT_MODEL.H instead, which the draw carries beside this state.
 */
#include <math.h>
#include <stdint.h>

#include "assets/pack_model.h"
#include "renderer/r_public.h"

/**
 * Fills the light state of one part.
 * @param flags Material flag word of the part.
 * @param record Light record: ambient colour at 0, diffuse colour at 8, signed direction at 16.
 * @param out Light state to fill.
 */
static inline void Geometry_PartLightState(uint32_t flags, const uint8_t record[24], R_LightState *out) {
    *out = (R_LightState){0};
    if (flags & (uint32_t)PACK_PART_UNSHADED)
        return;
    float n[3];
    for (int k = 0; k < 3; ++k) {
        out->ambient[k] = (float)record[k] / 255.0f;
        out->diffuse_color[k] = (float)record[8 + k] / 255.0f;
        n[k] = (float)(int8_t)record[16 + k];
    }
    const float length = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    for (int k = 0; k < 3; ++k)
        out->diffuse_direction[k] = length > 0.0f ? n[k] / length : 0.0f;
    out->enabled = true;
}

/**
 * Adds the light behind a preview to the light state of one part. A part that reads no light takes none.
 * @param record Light record: the grey of the light at 19, the signed way to it at 20.
 * @param out Light state of the part.
 */
static inline void Geometry_PartRim(const uint8_t record[24], R_LightState *out) {
    const float n[3] = {(float)(int8_t)record[20], (float)(int8_t)record[21], (float)(int8_t)record[22]};
    const float length = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    if (!out->enabled || !(length > 0.0f))
        return;
    out->rim = (float)record[19] / 255.0f;
    for (int k = 0; k < 3; ++k)
        out->rim_direction[k] = n[k] / length;
}

#endif
