#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "COMMON/GAME_SESSION.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "abi.h"
#include "COMMON/AIPROFILE.H"
#include "COMMON/OBJRECAT20V1.H"
#include "ONSCRN/HUD_DRAW.H"
#include "TYPES.H"
#include "COMMON/VIDEO_DIMENSIONS.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "RENDER/RECORD_OUTPUT_AND_TIMED_SESSION_VIEWS.H"
#include "RENDER/VIEW_MATRICES.H"
#include "GFX/TEXT/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.H"
#include "ENGINE/GAMEFLOW/DRAWFULLSCREENBACKDROP.H"

extern void ClearDepthRect(void *unused, s32 ulx, s32 lrx, s32 uly, s32 lry, s32 interlaced);

void Session_DrawFullscreenBackdrop(struct GameSession *unused) {
    s32 width;
    s32 height;
    ClearDepthRect(unused, 0, SCREEN_WD, 0, SCREEN_HT, 0);
    width = 0;
    height = 0;
    Hud_Fill(0.0f, 0.0f, (f32)SCREEN_WD, (f32)SCREEN_HT, 0, 0, 0, 255);
    OnScreen_GetImageDimensions(902, 0, &width, &height);
    if (width != 0 && height != 0) {
        OnScreen_DrawSpriteResource(902, 0, 0, 0, (f32)SCREEN_WD / (f32)width / Hud_TextAspectScale(), (f32)SCREEN_HT / (f32)height, 1, 0xffffffffu);
    }
}
