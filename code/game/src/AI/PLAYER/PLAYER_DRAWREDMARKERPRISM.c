#include "COMMON/ITEMRECAT20V1.H"
#include "RENDER/PLAYER_CONTROLLER_RESET_VIEWS.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "gbi.h"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "renderer/r_interp.h"
#if __SIZEOF_POINTER__ > 4
/* The vertex triangles drawn natively (renderer/r_model_capture.h, renderer/r_queue.h). */
extern void R_CaptureMaterialUntextured(void);
extern unsigned long long R_CaptureModelSubmitVertices(const void *records, unsigned int count,
                                                       const unsigned short *indices, unsigned int index_count);
extern void R_QueueDraw(const void *at, unsigned long long id);
#endif

/* Draws a player's marker when it is enabled at 0x1214: loads the player's matrix for the current view
   g_lightingBufferIndex from its table at 0x1500, sets the render and geometry modes, fills the eight vertices of
   a red prism in g_playerDeathEffectVertices (alpha 150 on the upper and 100 on the lower corners), emits them with the
   eight triangles joining them, and passes the same colour and alphas to Fx_DrawRedParticleQuad with the
   matrix from the table at 0x1580 when 0x147C is set. */








extern s32 g_lightingBufferIndex;

extern s32 Geometry_SetModePreset(s32);
extern void Geometry_SetCombineMode(u32);
extern void Fx_DrawRedParticleQuad(u32);

void Player_DrawRedMarkerPrism(PlayerMarkerPrismView *player) {
    s32 red;
    s32 low;
    s32 high;

    if (player->marker != 0) {
        R_InterpGlobalRecordPackedFixed((uint64_t)(uintptr_t)player, R_INTERP_MARKER, 0, 0,
                                        (uintptr_t)&player->views[g_lightingBufferIndex],
                                        &player->views[g_lightingBufferIndex], R_INTERP_FLAG_NONE);
#if __SIZEOF_POINTER__ > 4
        gSPMatrix(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), &player->views[g_lightingBufferIndex], G_MTX_LOAD);
#else
#line 34
        gSPMatrix(g_displayListCursor++, &player->views[g_lightingBufferIndex], G_MTX_LOAD);
#endif
#if __SIZEOF_POINTER__ > 4
        gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 35
        gDPPipeSync(g_displayListCursor++);
#endif
        Geometry_InvalidateMaterialKeys();
        Geometry_SetModePreset(14);
        Geometry_SetCombineMode(28);
        red = 200;
        low = 100;
        high = 150;
#if __SIZEOF_POINTER__ > 4
        gSPGeometryMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_CULL_BACK | G_FOG | G_LIGHTING | G_TEXTURE_GEN | 0x80, 0);
#else
#line 42
        gSPGeometryMode(g_displayListCursor++, G_CULL_BACK | G_FOG | G_LIGHTING | G_TEXTURE_GEN | 0x80, 0);
#endif
#if __SIZEOF_POINTER__ > 4
        gSPGeometryMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, G_SHADE | G_SHADING_SMOOTH);
#else
#line 43
        gSPGeometryMode(g_displayListCursor++, 0, G_SHADE | G_SHADING_SMOOTH);
#endif
        g_playerDeathEffectVertices[0].x = 0;
        g_playerDeathEffectVertices[0].y = 1;
        g_playerDeathEffectVertices[0].z = 0;
        g_playerDeathEffectVertices[0].flag = 0;
        g_playerDeathEffectVertices[0].s = 0;
        g_playerDeathEffectVertices[0].t = 0;
        g_playerDeathEffectVertices[0].r = red;
        g_playerDeathEffectVertices[0].g = 0;
        g_playerDeathEffectVertices[0].b = 0;
        g_playerDeathEffectVertices[0].a = high;
        g_playerDeathEffectVertices[1].x = 1;
        g_playerDeathEffectVertices[1].y = 0;
        g_playerDeathEffectVertices[1].z = 0;
        g_playerDeathEffectVertices[1].flag = 0;
        g_playerDeathEffectVertices[1].s = 0;
        g_playerDeathEffectVertices[1].t = 0;
        g_playerDeathEffectVertices[1].r = red;
        g_playerDeathEffectVertices[1].g = 0;
        g_playerDeathEffectVertices[1].b = 0;
        g_playerDeathEffectVertices[1].a = high;
        g_playerDeathEffectVertices[2].x = 0;
        g_playerDeathEffectVertices[2].y = -1;
        g_playerDeathEffectVertices[2].z = 0;
        g_playerDeathEffectVertices[2].flag = 0;
        g_playerDeathEffectVertices[2].s = 0;
        g_playerDeathEffectVertices[2].t = 0;
        g_playerDeathEffectVertices[2].r = red;
        g_playerDeathEffectVertices[2].g = 0;
        g_playerDeathEffectVertices[2].b = 0;
        g_playerDeathEffectVertices[2].a = low;
        g_playerDeathEffectVertices[3].x = -1;
        g_playerDeathEffectVertices[3].y = -1;
        g_playerDeathEffectVertices[3].z = 0;
        g_playerDeathEffectVertices[3].flag = 0;
        g_playerDeathEffectVertices[3].s = 0;
        g_playerDeathEffectVertices[3].t = 0;
        g_playerDeathEffectVertices[3].r = red;
        g_playerDeathEffectVertices[3].g = 0;
        g_playerDeathEffectVertices[3].b = 0;
        g_playerDeathEffectVertices[3].a = low;
        g_playerDeathEffectVertices[4].x = 0;
        g_playerDeathEffectVertices[4].y = 1;
        g_playerDeathEffectVertices[4].z = -1;
        g_playerDeathEffectVertices[4].flag = 0;
        g_playerDeathEffectVertices[4].s = 0;
        g_playerDeathEffectVertices[4].t = 0;
        g_playerDeathEffectVertices[4].r = red;
        g_playerDeathEffectVertices[4].g = 0;
        g_playerDeathEffectVertices[4].b = 0;
        g_playerDeathEffectVertices[4].a = high;
        g_playerDeathEffectVertices[5].x = 1;
        g_playerDeathEffectVertices[5].y = 0;
        g_playerDeathEffectVertices[5].z = -1;
        g_playerDeathEffectVertices[5].flag = 0;
        g_playerDeathEffectVertices[5].s = 0;
        g_playerDeathEffectVertices[5].t = 0;
        g_playerDeathEffectVertices[5].r = red;
        g_playerDeathEffectVertices[5].g = 0;
        g_playerDeathEffectVertices[5].b = 0;
        g_playerDeathEffectVertices[5].a = high;
        g_playerDeathEffectVertices[6].x = 0;
        g_playerDeathEffectVertices[6].y = -1;
        g_playerDeathEffectVertices[6].z = -1;
        g_playerDeathEffectVertices[6].flag = 0;
        g_playerDeathEffectVertices[6].s = 0;
        g_playerDeathEffectVertices[6].t = 0;
        g_playerDeathEffectVertices[6].r = red;
        g_playerDeathEffectVertices[6].g = 0;
        g_playerDeathEffectVertices[6].b = 0;
        g_playerDeathEffectVertices[6].a = low;
        g_playerDeathEffectVertices[7].x = -1;
        g_playerDeathEffectVertices[7].y = -1;
        g_playerDeathEffectVertices[7].z = -1;
        g_playerDeathEffectVertices[7].flag = 0;
        g_playerDeathEffectVertices[7].s = 0;
        g_playerDeathEffectVertices[7].t = 0;
        g_playerDeathEffectVertices[7].r = red;
        g_playerDeathEffectVertices[7].g = 0;
        g_playerDeathEffectVertices[7].b = 0;
        g_playerDeathEffectVertices[7].a = low;
#if __SIZEOF_POINTER__ > 4
        gSPVertex(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), GUEST_WORD(u32, g_playerDeathEffectVertices), 8, 0);
#else
#line 124
        gSPVertex(g_displayListCursor++, (u32) g_playerDeathEffectVertices, 8, 0);
#endif
#line 125
#if __SIZEOF_POINTER__ > 4
        { static const unsigned short tris_[24] = {0, 1, 4, 1, 4, 5, 1, 2, 5, 2, 5, 6, 2, 3, 6, 3, 6, 7, 3, 0, 7, 0, 7, 4}; unsigned long long drawId_; R_CaptureMaterialUntextured(); drawId_ = R_CaptureModelSubmitVertices(GUEST_PTR(GUEST_WORD(u32, g_playerDeathEffectVertices), const void *), 8, tris_, 24); if (drawId_ != 0) { R_QueueDraw(GUEST_GET(g_displayListCursor, Gfx *), drawId_); } else { gSP1Triangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 1, 4, 0); gSP1Triangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 1, 4, 5, 0); gSP1Triangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 1, 2, 5, 0); gSP1Triangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 2, 5, 6, 0); gSP1Triangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 2, 3, 6, 0); gSP1Triangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 3, 6, 7, 0); gSP1Triangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 3, 0, 7, 0); gSP1Triangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 7, 4, 0); } }
#else
#line 125
        gSP1Triangle(g_displayListCursor++, 0, 1, 4, 0);
#endif
#if __SIZEOF_POINTER__ > 4
#else
#line 126
        gSP1Triangle(g_displayListCursor++, 1, 4, 5, 0);
#endif
#if __SIZEOF_POINTER__ > 4
#else
#line 127
        gSP1Triangle(g_displayListCursor++, 1, 2, 5, 0);
#endif
#if __SIZEOF_POINTER__ > 4
#else
#line 128
        gSP1Triangle(g_displayListCursor++, 2, 5, 6, 0);
#endif
#if __SIZEOF_POINTER__ > 4
#else
#line 129
        gSP1Triangle(g_displayListCursor++, 2, 3, 6, 0);
#endif
#if __SIZEOF_POINTER__ > 4
#else
#line 130
        gSP1Triangle(g_displayListCursor++, 3, 6, 7, 0);
#endif
#if __SIZEOF_POINTER__ > 4
#else
#line 131
        gSP1Triangle(g_displayListCursor++, 3, 0, 7, 0);
#endif
#if __SIZEOF_POINTER__ > 4
#else
#line 132
        gSP1Triangle(g_displayListCursor++, 0, 7, 4, 0);
#endif
        if (player->second != 0) {
            R_InterpGlobalRecordPackedFixed((uint64_t)(uintptr_t)player, R_INTERP_MARKER, 1, 0,
                                            (uintptr_t)&player->markers[g_lightingBufferIndex],
                                            &player->markers[g_lightingBufferIndex], R_INTERP_FLAG_NONE);
            Fx_DrawRedParticleQuad(GUEST_WORD(u32, &player->markers[g_lightingBufferIndex]));
        }
    }
}
