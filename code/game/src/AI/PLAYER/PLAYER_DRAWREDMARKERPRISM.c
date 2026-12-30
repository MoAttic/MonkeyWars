#include "COMMON/ITEMRECAT20V1.H"
#include "RENDER/PLAYER_CONTROLLER_RESET_VIEWS.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "RENDER/NATIVE_EFFECT.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "renderer/r_interp.h"
#include "AI/PLAYER/PLAYER_DRAWREDMARKERPRISM.H"

/* Draws a player's marker when it is enabled at 0x1214: loads the player's matrix for the current view
   g_lightingBufferIndex from its table at 0x1500, sets the render and geometry modes, fills the eight vertices of
   a red prism in g_playerDeathEffectVertices (alpha 150 on the upper and 100 on the lower corners), emits them with the
   eight triangles joining them, and passes the same colour and alphas to Fx_DrawRedParticleQuad with the
   matrix from the table at 0x1580 when 0x147C is set. */








extern s32 g_lightingBufferIndex;

extern void Fx_DrawRedParticleQuad(const void *);

void Player_DrawRedMarkerPrism(SharedPlayer *player) {
    s32 red;
    s32 low;
    s32 high;

    if (player->markerState != 0) {
        R_InterpGlobalRecordPackedFixed((uint64_t)(uintptr_t)player, R_INTERP_MARKER, 0, 0,
                                        (uintptr_t)&player->lasers[g_lightingBufferIndex],
                                        &player->lasers[g_lightingBufferIndex], R_INTERP_FLAG_NONE);
        Effect_Begin();
        Effect_SetOwner((uint64_t)(uintptr_t)player);
        Effect_SetModelview(&player->lasers[g_lightingBufferIndex]);
        Effect_SetBlend(R_BLEND_ALPHA);
        Effect_SetZbuffer(true);
        Effect_SetVertexColor(true);
        Effect_SetUntextured();
        red = 200;
        low = 100;
        high = 150;
        g_playerDeathEffectVertices[0].x = 0;
        g_playerDeathEffectVertices[0].y = 1;
        g_playerDeathEffectVertices[0].z = 0;
        g_playerDeathEffectVertices[0].flag = 0;
        g_playerDeathEffectVertices[0].s = 0;
        g_playerDeathEffectVertices[0].t = 0;
        g_playerDeathEffectVertices[0].r = (u8)red;
        g_playerDeathEffectVertices[0].g = 0;
        g_playerDeathEffectVertices[0].b = 0;
        g_playerDeathEffectVertices[0].a = (u8)high;
        g_playerDeathEffectVertices[1].x = 1;
        g_playerDeathEffectVertices[1].y = 0;
        g_playerDeathEffectVertices[1].z = 0;
        g_playerDeathEffectVertices[1].flag = 0;
        g_playerDeathEffectVertices[1].s = 0;
        g_playerDeathEffectVertices[1].t = 0;
        g_playerDeathEffectVertices[1].r = (u8)red;
        g_playerDeathEffectVertices[1].g = 0;
        g_playerDeathEffectVertices[1].b = 0;
        g_playerDeathEffectVertices[1].a = (u8)high;
        g_playerDeathEffectVertices[2].x = 0;
        g_playerDeathEffectVertices[2].y = -1;
        g_playerDeathEffectVertices[2].z = 0;
        g_playerDeathEffectVertices[2].flag = 0;
        g_playerDeathEffectVertices[2].s = 0;
        g_playerDeathEffectVertices[2].t = 0;
        g_playerDeathEffectVertices[2].r = (u8)red;
        g_playerDeathEffectVertices[2].g = 0;
        g_playerDeathEffectVertices[2].b = 0;
        g_playerDeathEffectVertices[2].a = (u8)low;
        g_playerDeathEffectVertices[3].x = -1;
        g_playerDeathEffectVertices[3].y = -1;
        g_playerDeathEffectVertices[3].z = 0;
        g_playerDeathEffectVertices[3].flag = 0;
        g_playerDeathEffectVertices[3].s = 0;
        g_playerDeathEffectVertices[3].t = 0;
        g_playerDeathEffectVertices[3].r = (u8)red;
        g_playerDeathEffectVertices[3].g = 0;
        g_playerDeathEffectVertices[3].b = 0;
        g_playerDeathEffectVertices[3].a = (u8)low;
        g_playerDeathEffectVertices[4].x = 0;
        g_playerDeathEffectVertices[4].y = 1;
        g_playerDeathEffectVertices[4].z = -1;
        g_playerDeathEffectVertices[4].flag = 0;
        g_playerDeathEffectVertices[4].s = 0;
        g_playerDeathEffectVertices[4].t = 0;
        g_playerDeathEffectVertices[4].r = (u8)red;
        g_playerDeathEffectVertices[4].g = 0;
        g_playerDeathEffectVertices[4].b = 0;
        g_playerDeathEffectVertices[4].a = (u8)high;
        g_playerDeathEffectVertices[5].x = 1;
        g_playerDeathEffectVertices[5].y = 0;
        g_playerDeathEffectVertices[5].z = -1;
        g_playerDeathEffectVertices[5].flag = 0;
        g_playerDeathEffectVertices[5].s = 0;
        g_playerDeathEffectVertices[5].t = 0;
        g_playerDeathEffectVertices[5].r = (u8)red;
        g_playerDeathEffectVertices[5].g = 0;
        g_playerDeathEffectVertices[5].b = 0;
        g_playerDeathEffectVertices[5].a = (u8)high;
        g_playerDeathEffectVertices[6].x = 0;
        g_playerDeathEffectVertices[6].y = -1;
        g_playerDeathEffectVertices[6].z = -1;
        g_playerDeathEffectVertices[6].flag = 0;
        g_playerDeathEffectVertices[6].s = 0;
        g_playerDeathEffectVertices[6].t = 0;
        g_playerDeathEffectVertices[6].r = (u8)red;
        g_playerDeathEffectVertices[6].g = 0;
        g_playerDeathEffectVertices[6].b = 0;
        g_playerDeathEffectVertices[6].a = (u8)low;
        g_playerDeathEffectVertices[7].x = -1;
        g_playerDeathEffectVertices[7].y = -1;
        g_playerDeathEffectVertices[7].z = -1;
        g_playerDeathEffectVertices[7].flag = 0;
        g_playerDeathEffectVertices[7].s = 0;
        g_playerDeathEffectVertices[7].t = 0;
        g_playerDeathEffectVertices[7].r = (u8)red;
        g_playerDeathEffectVertices[7].g = 0;
        g_playerDeathEffectVertices[7].b = 0;
        g_playerDeathEffectVertices[7].a = (u8)low;
        static const uint16_t indices[] = {0, 1, 4, 1, 4, 5, 1, 2, 5, 2, 5, 6, 2, 3, 6, 3, 6, 7, 3, 0, 7, 0, 7, 4};
        Effect_Check(Effect_DrawTriangles(g_playerDeathEffectVertices, 8, indices, 24));
        if (player->aimTarget != 0) {
            R_InterpGlobalRecordPackedFixed((uint64_t)(uintptr_t)player, R_INTERP_MARKER, 1, 0,
                                            (uintptr_t)&player->dots[g_lightingBufferIndex],
                                            &player->dots[g_lightingBufferIndex], R_INTERP_FLAG_NONE);
            Fx_DrawRedParticleQuad(((const void *)(&player->dots[g_lightingBufferIndex])));
        }
    }
}
