#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "COMMON/GAME_SESSION.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "abi.h"
#include "COMMON/AIPROFILE.H"
#include "COMMON/OBJRECAT20V1.H"
#include "TYPES.H"
#include "PORT/PREVIEW_STAGE.H"
#include "RENDER/GEOMETRY_DRAWPARTS.H"
#include <math.h>
#include "WORLD/SPINNING_ITEM.H"
#include "COMMON/VIDEO_DIMENSIONS.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "RENDER/RECORD_OUTPUT_AND_TIMED_SESSION_VIEWS.H"
#include "RENDER/VIEW_MATRICES.H"
#include "GFX/TEXT/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.H"
#include "ENGINE/GAMEFLOW/SETUPLOADINGBACKDROPREV1.H"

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
extern void Geometry_QueueDirectModel(s32, void *, void *, s32, s32);
/** The sizes of the notice in radii of the model: the floor pool, the shadow and the gap under the model. */
static constexpr f32 POOL_RADII = 3.8f, SHADOW_RADII = 1.0f, FLOOR_GAP = 0.55f;
/** How far the shadow lies to the right of the picture and behind the model, in the same radii. The light stands high at the left
 * front, so the shadow is short and leaves the model to the right and the back. */
static constexpr f32 SHADOW_RIGHT = 0.22f, SHADOW_BACK = 0.18f;
/** The row of the 222 of the screen that the floor pool ends above. The text of the notice draws after the model batch, from
 * row 190, so the soft dark feather of the pool may pass cleanly behind it. */
static constexpr f32 POOL_LAST_ROW = 218.0f;

/**
 * Draws the floor under the model queued last: a pool of light and the shadow of the model on it.
 * @param place Where the model stands before the camera, which looks along -z from the origin.
 * @param lens What the lens multiplies a height by, before it is divided by the depth.
 */
static void draw_floor(CVector3 place, f32 lens) {
    float low[3], high[3];
    if (!Geometry_QueuedExtent(low, high))
        return;
    /* The model is stored lying: its z is up and it turns in its x and y. */
    const f32 radius = fmaxf(fmaxf(-low[0], high[0]), fmaxf(-low[1], high[1]));
    const f32 gap = radius * FLOOR_GAP;
    CVector3 floor = {place.x, place.y + low[2] - gap, place.z};
    /* The front of the pool stands at this depth or behind it, so it ends above POOL_LAST_ROW. */
    const f32 nearest = -floor.y * lens / (POOL_LAST_ROW / 111.0f - 1.0f);
    Item_DrawFloorPool(floor, fminf(radius * POOL_RADII, -floor.z - nearest));
    floor.x -= radius * SHADOW_RIGHT; /* the game mirrors the picture, so its right is -x */
    floor.z -= radius * SHADOW_BACK;
    Item_DrawShadow(floor, radius * SHADOW_RADII, gap);
}

void Session_SetupLoadingBackdropRev1(GameSession *state) {
    s32 handle, h2;

    g_geometryFogEffectEnabled = 0;
    handle = Scene_FindModelIdIndex(&g_world, 3600);
    g_menuModelFillEnabled = 0;
    g_menuModelFillColor[0] = g_backdropModelFillValue;
    g_menuModelFillColor[1] = g_backdropModelFillValue;
    g_menuModelFillColor[2] = g_backdropModelFillValue;
    g_menuModelFillColor[3] = g_backdropModelFillValue;
    if (handle != -1) {
        Camera_SetupViewportAndFog(&g_gameSession.players->rendering);
        CVector3 place = {0.0f, -100.0f, -500.0f};
        Item_Place(VIEW_MATRICES + (size_t)g_lightingBufferIndex * 64U, &place, 0.0f,
                   Preview_StageSpin((PreviewSpinRate){.turn = (double)g_backdropYawRate}, (double)state->transitionTime).turn, 1.0f);
        h2 = Scene_GetIndexedModelResource(&g_world, handle);
        Geometry_PreviewOwner(state);
        Geometry_BeginModelBatch();
        Geometry_QueueDirectModel(h2, VIEW_MATRICES + (size_t)g_lightingBufferIndex * 64U, Preview_StageLight(), 0, -1);
        draw_floor(place, g_gameSession.players->rendering.viewProjection[5]);
        Geometry_FlushModelBatch();
        Geometry_PreviewOwner(NULL);
        DrawTextLines(state, 0, g_backdropTextLines, g_hudReferenceViewportWidth / 2, 190, 10, g_backdropTextScalePair[0], g_backdropTextScalePair[1]);
#line 56
    }
}
#endif
