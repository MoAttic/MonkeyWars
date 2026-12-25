#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "COMMON/GAME_SESSION.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "abi.h"
#include "COMMON/AIPROFILE.H"
#include "COMMON/OBJRECAT20V1.H"
#include "TYPES.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "COMMON/VIDEO_DIMENSIONS.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "RENDER/RECORD_OUTPUT_AND_TIMED_SESSION_VIEWS.H"
#include "RENDER/VIEW_MATRICES.H"
#include "GFX/TEXT/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.H"

#if defined(VERSION_US_REV1)
/* Sets up the loading-screen scene: resets the camera globals, loads the 0xE10 resource, builds a
 * look-at matrix from the state's field at 0x26DB0 scaled by g_backdropYawRate, links it to the active view and
 * draws the backdrop through DrawTextLines with half the video height. */
#include "RENDER/DRAWTEXTLINES.H"
extern s32 g_lightingBufferIndex;
extern f32 g_backdropModelFillValue, g_backdropYawRate, g_backdropTextScalePair[2];
extern char *g_backdropTextLines[];
extern s32 Scene_FindModelIdIndex(void *, s32);
extern s32 Scene_GetIndexedModelResource(void *, s32);
extern void Camera_SetupViewportAndFog(void *);
extern void Graphu64_BuildTranslationMatrix(void *, f32, f32, f32);
extern void YawMatrixLocal(void *, f32);
extern void SwapMatrixUpForward(void *);
extern void Graphu64_ConvertMatrixToFixed(void *, void *);
extern void Geometry_QueueDirectModel(s32, void *, void *, s32, s32);
/* The notice model turns on the spot, so the default ambient of 56 leaves it dark whenever its lit side faces away.
 * It is lit by a high ambient and the default directional light instead. */
static Shared_ParticleLighting s_noticeLighting = {{168, 168, 168}, 0, {168, 168, 168}, 0, {255, 255, 255}, 0, {255, 255, 255}, 0, {-42, 30, -36}};
void Session_SetupLoadingBackdropRev1(GameSession *state) {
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
        Camera_SetupViewportAndFog(&g_gameSession.players->rendering);
        Graphu64_BuildTranslationMatrix(matrix, 0.0f, -100.0f, -500.0f);
        YawMatrixLocal(matrix, state->transitionTime * g_backdropYawRate);
        SwapMatrixUpForward(matrix);
        Graphu64_ConvertMatrixToFixed(matrix, VIEW_MATRICES + (size_t)g_lightingBufferIndex * 64U);
        h2 = Scene_GetIndexedModelResource(&g_world, handle);
        Geometry_BeginModelBatch();
        Geometry_QueueDirectModel(h2, VIEW_MATRICES + (size_t)g_lightingBufferIndex * 64U, &s_noticeLighting, 0, -1);
        Geometry_FlushModelBatch();
        DrawTextLines(state, 0, g_backdropTextLines, g_hudReferenceViewportWidth / 2, 190, 10, g_backdropTextScalePair[0], g_backdropTextScalePair[1]);
#line 56
    }
}
#endif
