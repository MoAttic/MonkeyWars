#include "include_asm.h"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "renderer/r_queue.h"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"

void SetN64_ClearDepthRect(void *unused, s32 ulx, s32 lrx, s32 uly, s32 lry, s32 interlaced) {
    /* The renderer clears depth for the current pass. Interlace rows belong to the original framebuffer. */
    R_QueueDepthClear(GUEST_GET(g_displayListCursor, const void *));
}


/* Draw a null-terminated list of scaled strings, with an optional full-screen backdrop. */
void SetN64_DrawTextLines(void *state, s32 drawBackdrop, char **lines, s32 x, s32 y, s32 lineStep, f32 scaleX, f32 scaleY) {
    s32 i;
    char *text;

    y = y * g_hudReferenceViewportHeight / 222;
    if (drawBackdrop) {
        SetN64_ClearDepthRect(state, 0, g_hudReferenceViewportWidth, 0, g_hudReferenceViewportHeight, 0);
        R_QueueFill(GUEST_GET(g_displayListCursor, const void *), 0, 0, 0, 255, 0, 0,
                    g_hudReferenceViewportWidth, g_hudReferenceViewportHeight);
    }
    OnScreen_SetupTextRendering();
    OnScreen_SetTextColors(0xFF, 0xFF, 0xFF, 200, 200, 200);
    scaleX = scaleX * g_hudReferenceViewportWidth * (1.0f / 284.0f);
    scaleY = scaleY * g_hudReferenceViewportHeight * (1.0f / 222.0f);
    scaleX *= (g_hudReferenceViewportHeight >= 223) ? 0.8f : 0.85f;
    scaleY *= 0.5f;
    OnScreen_SetTextScale(scaleX, scaleY);
    g_tutorialStatusBars.shadowX = 1;
    g_tutorialStatusBars.shadowY = 1;
#if __SIZEOF_POINTER__ > 4
    for (i = 0; GUEST_GET_WORD(((N64cGuestPtr *)lines)[i]) != 0; i++) {
        text = GUEST_GET(((N64cGuestPtr *)lines)[i], char *);
        Onscrn_DrawText(text, x, y, 0xFF, 1, 1, 1.0f, 1.0f);
        y = y + lineStep * scaleY;
    }
#else
#line 93
    for (i = 0; lines[i] != 0; i++) {
        text = lines[i];
        Onscrn_DrawText(text, x, y, 0xFF, 1, 1, 1.0f, 1.0f);
        y = y + lineStep * scaleY;
    }
#endif
}

