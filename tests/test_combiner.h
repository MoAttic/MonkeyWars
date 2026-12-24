/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The colour one draw state gives a texel and a shade, computed as code/sys/shaders/triangle.frag computes it, so a
 * test checks what a pass shows and not which selectors it holds.
 */
#ifndef TEST_COMBINER_H
#define TEST_COMBINER_H

#include <math.h>
#include <stdbool.h>
#include <stdint.h>

#include "renderer/r_public.h"
#include "test_check.h"

/**
 * Reads one combiner input of one channel.
 * @param ds Draw state.
 * @param input R_CombinerInput value.
 * @param channel 0 to 2 for a colour, 3 for the alpha.
 * @param texel Texel colour.
 * @param shade Vertex colour.
 * @param first Result of the first cycle, zeros in the first cycle.
 * @return The value.
 */
static inline float combiner_input(const R_DrawState *ds, uint32_t input, int channel, const float texel[4],
                                   const float shade[4], const float first[4]) {
    switch (input) {
    case R_CI_COMBINED: return first[channel];
    case R_CI_TEXEL: return texel[channel];
    case R_CI_PRIM: return ds->prim_color[channel];
    case R_CI_SHADE: return shade[channel];
    case R_CI_ENV: return ds->env_color[channel];
    case R_CI_ONE: return 1.0f;
    case R_CI_ZERO: return 0.0f;
    case R_CI_TEXEL_ALPHA: return texel[3];
    case R_CI_SHADE_ALPHA: return shade[3];
    case R_CI_PRIM_ALPHA: return ds->prim_color[3];
    case R_CI_ENV_ALPHA: return ds->env_color[3];
    default: return first[3];
    }
}

/**
 * Computes the colour a draw state shows.
 * @param ds Draw state of the pass.
 * @param texel Texel colour, white for a surface with no texture.
 * @param shade Vertex colour.
 * @param out Receives the colour before the blend.
 */
static inline void combiner_color(const R_DrawState *ds, const float texel[4], const float shade[4], float out[4]) {
    if (ds->combiner_mode != R_COMBINER_GUEST) {
        const bool texture_only = ds->combiner_mode == R_COMBINER_TEXTURE_ONLY;
        const bool untextured = ds->combiner_mode == R_COMBINER_UNTEXTURED;
        Test_Check(texture_only || untextured || ds->combiner_mode == R_COMBINER_MODULATE, "a combiner the test knows");
        for (int c = 0; c < 4; ++c)
            out[c] = untextured ? shade[c] : texture_only && c < 3 ? texel[c] : texel[c] * shade[c];
        return;
    }
    float first[4] = {0}, now[4];
    for (uint32_t cycle = 0; cycle < (ds->two_cycle ? 2u : 1u); ++cycle) {
        for (int c = 0; c < 4; ++c) {
            float in[4];
            for (uint32_t slot = 0; slot < 4; ++slot)
                in[slot] = combiner_input(ds, ds->combine[R_COMBINE_SLOT(cycle, c == 3 ? 1u : 0u, slot)], c, texel, shade,
                                          first);
            now[c] = fminf(fmaxf((in[0] - in[1]) * in[2] + in[3], 0.0f), 1.0f);
        }
        for (int c = 0; c < 4; ++c)
            first[c] = now[c];
    }
    for (int c = 0; c < 4; ++c)
        out[c] = first[c];
}

/**
 * Tells whether a draw state shows a colour, to half a byte step.
 * @param ds Draw state of the pass.
 * @param texel Texel colour.
 * @param shade Vertex colour.
 * @param want Wanted red, green, blue and alpha, 0 to 255.
 * @return True when every channel matches.
 */
static inline bool combiner_shows(const R_DrawState *ds, const float texel[4], const float shade[4],
                                  const float want[4]) {
    float got[4];
    combiner_color(ds, texel, shade, got);
    bool same = true;
    for (int c = 0; c < 4; ++c)
        same = same && fabsf(got[c] * 255.0f - want[c]) < 0.5f;
    return same;
}

#endif
