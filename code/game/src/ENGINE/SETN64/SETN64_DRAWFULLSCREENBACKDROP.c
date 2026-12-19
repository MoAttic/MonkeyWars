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

/* Clears the screen: clears the depth buffer over the whole screen through SetN64_ClearDepthRect, emits a full-screen scissor, the frame's colour image, fill cycle, combiner, no-op render mode, fill colour 0x10001 and a full-screen fill rectangle, then, when image 0x386 has a size, draws it stretched across the screen through OnScreen_DrawSpriteResource after Onscrn_SetupSpriteMode_Setn64Drawfullscreenbackdrop(255). Written with libultra-style display-list macros and the screen size read from g_hudReferenceViewportWidth and g_hudReferenceViewportHeight. */
#include "COMMON/DISPLAY.H"
#include "PORT/NATIVE_SPAN.H"
extern void SetN64_ClearDepthRect(void *unused, s32 ulx, s32 lrx, s32 uly, s32 lry, s32 interlaced);

extern void Onscrn_SetupSpriteMode(s32 alpha);
void SetN64_DrawFullscreenBackdrop(void *unused) {
#if __SIZEOF_POINTER__ > 4
    Frame *frame = GUEST_GET(g_gameSession.ring.current, Frame *);
#else
#line 23
    Frame *frame = g_gameSession.ring.current;
#endif
#line 24
    s32 width;
    s32 height;
    SetN64_ClearDepthRect(unused, 0, SCREEN_WD, 0, SCREEN_HT, 0);
    width = 0;
    height = 0;
#if __SIZEOF_POINTER__ > 4
    gDPSetScissor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_SC_NON_INTERLACE, 0, 0, SCREEN_WD - 1, SCREEN_HT - 1);
#else
#line 29
    gDPSetScissor(g_displayListCursor++, G_SC_NON_INTERLACE, 0, 0, SCREEN_WD - 1, SCREEN_HT - 1);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPSetColorImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_RGBA, G_IM_SIZ_16b, SCREEN_WD, (u32)((frame->colorImage)));
#else
#line 30
    gDPSetColorImage(g_displayListCursor++, G_IM_FMT_RGBA, G_IM_SIZ_16b, SCREEN_WD, (u32)((frame->colorImage)));
#endif
#if __SIZEOF_POINTER__ > 4
    gDPSetCycleType(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_CYC_FILL);
#else
#line 31
    gDPSetCycleType(g_displayListCursor++, G_CYC_FILL);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0, SHADE, 0, 0, 0, SHADE, 0, 0, 0, SHADE, 0, 0, 0, SHADE);
#else
#line 32
    gDPSetCombineLERP(g_displayListCursor++, 0, 0, 0, SHADE, 0, 0, 0, SHADE, 0, 0, 0, SHADE, 0, 0, 0, SHADE);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPSetRenderMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), ((0)), 0);
#else
#line 33
    gDPSetRenderMode(g_displayListCursor++, ((0)), 0);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPSetFillColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), ((0x10001)));
#else
#line 34
    gDPSetFillColor(g_displayListCursor++, ((0x10001)));
#endif
#if __SIZEOF_POINTER__ > 4
    /* The black clear of the whole picture (the fill word above is 0x10001) as a native fill in the list. */
    if (n64c_native_fill_wanted(0, 0, SCREEN_WD, SCREEN_HT)) {
        NATIVE_FILL_RECT(0, 0, 0, 255, 0, 0, SCREEN_WD, SCREEN_HT);
    } else
    gDPFillRectangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, (SCREEN_WD), (SCREEN_HT));
#else
#line 35
    gDPFillRectangle(g_displayListCursor++, 0, 0, (SCREEN_WD), (SCREEN_HT));
#endif
    OnScreen_GetImageDimensions(902, 0, &width, &height);
    if (width != 0 && height != 0) {
        Onscrn_SetupSpriteMode(0xFF);
        OnScreen_DrawSpriteResource(902, 0, 0, 0, (f32)SCREEN_WD / (f32)width, (f32)SCREEN_HT / (f32)height, 1);
    }
}
