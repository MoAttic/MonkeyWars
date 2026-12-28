/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module A round patch on the ground that fades from its middle to nothing, for the floor of a menu
 * item and under a body of a level.
 */
#include <math.h>
#include <stdint.h>

#include "RENDER/EFFECT_MATERIAL.H"
#include "RENDER/GEOMETRY_DRAWPARTS.H"
#include "RENDER/NATIVE_EFFECT.H"
#include "SCENE/MATCH_TEXTURES.H"

/** Texels along one side of the soft disc. */
enum { DISC_SIDE = 64 };
/** The part of the radius at which the disc has faded out. */
static constexpr float DISC_FADE = 0.9f;
static uint8_t s_disc[DISC_SIDE * DISC_SIDE];

/** Fills the soft disc once: full in the middle, level there and at its end, and 0 before the rim. */
static void disc_fill(void) {
    if (s_disc[DISC_SIDE * DISC_SIDE / 2 + DISC_SIDE / 2] != 0)
        return;
    for (int row = 0; row < DISC_SIDE; ++row)
        for (int column = 0; column < DISC_SIDE; ++column) {
            const float x = ((float)column + 0.5f) * 2.0f / (float)DISC_SIDE - 1.0f;
            const float y = ((float)row + 0.5f) * 2.0f / (float)DISC_SIDE - 1.0f;
            const float left = 1.0f - (x * x + y * y) / (DISC_FADE * DISC_FADE);
            s_disc[row * DISC_SIDE + column] = left > 0.0f ? (uint8_t)lroundf(left * left * 255.0f) : 0;
        }
}

void Geometry_RegisterSoftDisc(void) {
    disc_fill();
    Effect_MaterialIntensity(s_disc, DISC_SIDE, DISC_SIDE);
}

void Geometry_DrawSoftDisc(const void *matrix, const uint8_t color[4], bool depth_tested) {
    /* x, y, z, flag, s and t in s10.5, then the colour of the vertex as two halves. */
    static const int16_t corners[4][8] = {{-1, 0, 1, 0, 0, 0, -1, -1},
                                          {1, 0, 1, 0, DISC_SIDE * 32, 0, -1, -1},
                                          {1, 0, -1, 0, DISC_SIDE * 32, DISC_SIDE * 32, -1, -1},
                                          {-1, 0, -1, 0, 0, DISC_SIDE * 32, -1, -1}};
    static_assert(sizeof corners == (size_t)4 * EFFECT_VERTEX_BYTES, "four vertex records");
    disc_fill();
    Effect_Begin();
    Effect_SetIntensity(s_disc, DISC_SIDE, DISC_SIDE);
    Effect_SetBlend(R_BLEND_ALPHA);
    /* Both ends of the duotone are the one colour, so the texel is the alpha alone. */
    Effect_SetMix(R_MIX_DUOTONE);
    Effect_SetPrim(color[0], color[1], color[2], color[3]);
    Effect_SetEnv(color[0], color[1], color[2], color[3]);
    Effect_SetZbuffer(depth_tested);
    Effect_SetModelview(matrix);
    Effect_Check(Effect_DrawQuad(corners));
}
