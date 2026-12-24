#include <stdint.h>

#include "RENDER/NATIVE_EFFECT.H"
#include "TYPES.H"

extern unsigned char g_materialIntensityMaskTexture[256];
extern unsigned char g_particleQuadVertices[4 * 16]; /* the shared particle quad (EFFECTCONTRIBUTION.H), as records */

/**
 * Draws the 16 by 16 intensity mask as one blended black quad without a depth test.
 * @param matrix Packed matrix record that places the quad.
 * @param pass Pass selector the callers hand over. The mask blends the same way in both passes.
 * @param alpha Alpha byte of the mask colour.
 */
void Geometry_DrawIntensityMask(void *matrix, s32 pass, u32 alpha) {
    (void)pass;
    Effect_Begin();
    Effect_SetIntensity(g_materialIntensityMaskTexture, 16, 16);
    Effect_SetBlend(R_BLEND_ALPHA);
    Effect_SetMix(R_MIX_MASK);
    Effect_SetPrim(255, 255, 255, alpha);
    Effect_SetUvScale(0x8000u, 0x8000u);
    Effect_SetZbuffer(false);
    Effect_SetModelview(matrix);
    Effect_Check(Effect_DrawQuad(g_particleQuadVertices));
}
