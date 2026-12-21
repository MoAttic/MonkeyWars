#include "include_asm.h"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/HUD_REFERENCE.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "ONSCRN/HUD_DRAW.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"

void ClearDepthRect(void *unused, s32 ulx, s32 lrx, s32 uly, s32 lry, s32 interlaced) {
    /* The renderer clears depth for the open HUD pass, which is the view being drawn. */
    (void)unused;
    (void)ulx;
    (void)lrx;
    (void)uly;
    (void)lry;
    (void)interlaced;
    Hud_DepthClear();
}


/* Draw a null-terminated list of scaled strings, with an optional full-screen backdrop. */
void DrawTextLines(void *state, s32 drawBackdrop, char **lines, s32 x, s32 y, s32 lineStep, f32 scaleX, f32 scaleY) {
    s32 i;
    char *text;

    y = y * g_hudReferenceViewportHeight / HUD_REF_H;
    if (drawBackdrop) {
        ClearDepthRect(state, 0, g_hudReferenceViewportWidth, 0, g_hudReferenceViewportHeight, 0);
        Hud_Fill(0.0f, 0.0f, (f32)g_hudReferenceViewportWidth, (f32)g_hudReferenceViewportHeight, 0, 0, 0, 255);
    }
    OnScreen_SetupTextRendering();
    OnScreen_SetTextColors(0xFF, 0xFF, 0xFF, 200, 200, 200);
    scaleX = scaleX * g_hudReferenceViewportWidth * HUD_PER_REF_W;
    scaleY = scaleY * g_hudReferenceViewportHeight * HUD_PER_REF_H;
    scaleX *= (g_hudReferenceViewportHeight >= 223) ? 0.8f : 0.85f;
    scaleY *= 0.5f;
    OnScreen_SetTextScale(scaleX, scaleY);
    g_tutorialStatusBars.shadowX = 1;
    g_tutorialStatusBars.shadowY = 1;
    for (i = 0; ((uintptr_t)(((void **)lines)[i])) != 0; i++) {
        text = ((char *)(((void **)lines)[i]));
        Onscrn_DrawText(text, x, y, 0xFF, 1, 1, 1.0f, 1.0f);
        y = y + lineStep * scaleY;
    }
}

