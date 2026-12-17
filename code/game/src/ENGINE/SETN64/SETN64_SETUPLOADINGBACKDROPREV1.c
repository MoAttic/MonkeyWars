#include "PORT/STORAGE_VIEW.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "COMMON/GAME_SESSION.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "COMMON/GFX.H"
#include "abi.h"
#include "COMMON/AIPROFILE.H"
#include "COMMON/OBJRECAT20V1.H"
#include "gbi.h"
#include "TYPES.H"
#include "COMMON/VIDEO_DIMENSIONS.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "RENDER/RECORD_OUTPUT_AND_TIMED_SESSION_VIEWS.H"
#include "RENDER/VIEW_MATRICES.H"
#include "GFX/TEXT/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.H"

#if defined(VERSION_US_REV1)
/* Sets up the loading-screen scene: resets the camera globals, loads the 0xE10 resource, builds a
 * look-at matrix from the state's field at 0x26DB0 scaled by g_backdropYawRate, links it to the active view and
 * draws the backdrop through SetN64_DrawTextLines with half the video height. */
#include "RENDER/SETN64_DRAWTEXTLINES.H"
extern s32 g_lightingBufferIndex;
extern f32 g_backdropModelFillValue, g_backdropYawRate, g_backdropTextScalePair[2];
#undef g_fallbackScreenMessageEmitter
extern unsigned char g_fallbackScreenMessageEmitter[];
#define g_fallbackScreenMessageEmitter STORAGE_VIEW(g_fallbackScreenMessageEmitter, char)
extern s32 g_backdropTextLines;
extern s32 Scene_FindModelIdIndex(void *, s32);
extern s32 Scene_GetIndexedModelResource(void *, s32);
extern void Camera_SetupViewportAndFog(void *);
extern void Graphu64_BuildTranslationMatrix(void *, f32, f32, f32);
extern void YawMatrixLocal(void *, f32);
extern void SwapMatrixUpForward(void *);
extern void Graphu64_ConvertMatrixToFixed(void *, void *);
extern void Geometry_QueueDirectModel(s32, void *, void *, s32, s32);
void SetN64_SetupLoadingBackdropRev1(TimedSessionTransitionView *state) {
    s32 handle, h2;
    u8 matrix[64];

    g_geometryFogEffectEnabled = 0;
    handle = Scene_FindModelIdIndex(&g_world, 3600);
    g_menuModelFillEnabled = 0;
    g_menuModelFillColor[0] = g_backdropModelFillValue;
    g_menuModelFillColor[1] = g_backdropModelFillValue;
    g_menuModelFillColor[2] = g_backdropModelFillValue;
    g_menuModelFillColor[3] = g_backdropModelFillValue;
    if (handle != -1) {
        Camera_SetupViewportAndFog(&g_fallbackScreenMessageEmitter);
        Graphu64_BuildTranslationMatrix(matrix, 0.0f, -100.0f, -500.0f);
        YawMatrixLocal(matrix, state->transitionTimer * g_backdropYawRate);
        SwapMatrixUpForward(matrix);
        Graphu64_ConvertMatrixToFixed(matrix, VIEW_MATRICES + g_lightingBufferIndex * 64);
        h2 = Scene_GetIndexedModelResource(&g_world, handle);
        Geometry_BeginModelBatch();
        Geometry_QueueDirectModel(h2, VIEW_MATRICES + g_lightingBufferIndex * 64, &g_defaultParticleLighting, 0, -1);
        Geometry_FlushModelBatch();
#if __SIZEOF_POINTER__ > 4
        SetN64_DrawTextLines(state, 0, GUEST_PTR(g_backdropTextLines, void *), g_hudReferenceViewportWidth / 2, 190, 10, g_backdropTextScalePair[0], g_backdropTextScalePair[1]);
#else
#line 55
        SetN64_DrawTextLines(state, 0, (void *)g_backdropTextLines, g_hudReferenceViewportWidth / 2, 190, 10, g_backdropTextScalePair[0], g_backdropTextScalePair[1]);
#endif
#line 56
    }
}
#endif
