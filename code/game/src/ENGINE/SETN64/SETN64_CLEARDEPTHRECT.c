#include "include_asm.h"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/GFX.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "gbi.h"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"

/* Clears the depth buffer over a rectangle: switches the colour image to the depth buffer g_depthImageBuffer in fill mode after setting render mode 0x14 through Geometry_SetModePreset, fills the rectangle with the far depth value (or, for interlaced output, alternate lines with the far value and the remaining lines with 0, by single lines or by line pairs as g_frontendCurrentVideoModeIndex selects), then restores the frame's colour image and one-cycle mode. Written with libultra-style display-list macros. */




extern s32 Geometry_SetModePreset(s32 mode);










#if __SIZEOF_POINTER__ > 4
extern void native_queue_depth_clear(const void *at); /* render/native_queue.h */
#endif
void SetN64_ClearDepthRect(void *unused, s32 ulx, s32 lrx, s32 uly, s32 lry, s32 interlaced) {
    s32 y;

#if __SIZEOF_POINTER__ > 4
    /* The depth clear as a native item at this place in the list (render/native_queue.h): the walker treats any
     * fill of the depth image as a clear of the whole depth buffer, so the rectangle and the interlace rows of the
     * cartridge's fills draw the same. */
    Geometry_SetModePreset(20);
    native_queue_depth_clear(GUEST_GET(g_displayListCursor, Gfx *));
    goto restore_cycle;
#endif
#if __SIZEOF_POINTER__ > 4
    gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 31
    gDPPipeSync(g_displayListCursor++);
#endif
    Geometry_SetModePreset(20);
#if __SIZEOF_POINTER__ > 4
    gDPSetColorImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_RGBA, G_IM_SIZ_16b, g_hudReferenceViewportWidth, GUEST_WORD(u32, ((GUEST_GET(g_depthImageBuffer, void *)))));
#else
#line 33
    gDPSetColorImage(g_displayListCursor++, G_IM_FMT_RGBA, G_IM_SIZ_16b, g_hudReferenceViewportWidth, (u32)((g_depthImageBuffer)));
#endif
#line 34
#if __SIZEOF_POINTER__ > 4
    gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 34
    gDPPipeSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPSetCycleType(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_CYC_FILL);
#else
#line 35
    gDPSetCycleType(g_displayListCursor++, G_CYC_FILL);
#endif
    if (!interlaced) {
#if __SIZEOF_POINTER__ > 4
        gDPSetFillColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), ((0xFFFCFFFC)));
#else
#line 37
        gDPSetFillColor(g_displayListCursor++, ((0xFFFCFFFC)));
#endif
#if __SIZEOF_POINTER__ > 4
        gDPFillRectangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), (ulx), (uly), (lrx), (lry));
#else
#line 38
        gDPFillRectangle(g_displayListCursor++, (ulx), (uly), (lrx), (lry));
#endif
    } else if (g_frontendCurrentVideoModeIndex == 0) {
#if __SIZEOF_POINTER__ > 4
        gDPSetFillColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), ((0xFFFCFFFC)));
#else
#line 40
        gDPSetFillColor(g_displayListCursor++, ((0xFFFCFFFC)));
#endif
        for (y = uly; y < lry; y += 2) {
#if __SIZEOF_POINTER__ > 4
            gDPFillRectangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), (ulx), (y), (lrx), (y));
#else
#line 42
            gDPFillRectangle(g_displayListCursor++, (ulx), (y), (lrx), (y));
#endif
        }
#if __SIZEOF_POINTER__ > 4
        gDPSetFillColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), ((0)));
#else
#line 44
        gDPSetFillColor(g_displayListCursor++, ((0)));
#endif
        for (y = uly + 1; y < lry; y += 2) {
#if __SIZEOF_POINTER__ > 4
            gDPFillRectangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), (ulx), (y), (lrx), (y));
#else
#line 46
            gDPFillRectangle(g_displayListCursor++, (ulx), (y), (lrx), (y));
#endif
        }
    } else {
#if __SIZEOF_POINTER__ > 4
        gDPSetFillColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), ((0xFFFCFFFC)));
#else
#line 49
        gDPSetFillColor(g_displayListCursor++, ((0xFFFCFFFC)));
#endif
        for (y = uly; y < lry; y++) {
            if ((y & 3) < 2) {
#if __SIZEOF_POINTER__ > 4
                gDPFillRectangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), (ulx), (y), (lrx), (y));
#else
#line 52
                gDPFillRectangle(g_displayListCursor++, (ulx), (y), (lrx), (y));
#endif
            }
        }
#if __SIZEOF_POINTER__ > 4
        gDPSetFillColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), ((0)));
#else
#line 55
        gDPSetFillColor(g_displayListCursor++, ((0)));
#endif
        for (y = uly; y < lry; y++) {
            if ((y & 3) >= 2) {
#if __SIZEOF_POINTER__ > 4
                gDPFillRectangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), (ulx), (y), (lrx), (y));
#else
#line 58
                gDPFillRectangle(g_displayListCursor++, (ulx), (y), (lrx), (y));
#endif
            }
        }
    }
#if __SIZEOF_POINTER__ > 4
    gDPSetColorImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_RGBA, G_IM_SIZ_16b, g_hudReferenceViewportWidth, (u32)((GUEST_GET(g_gameSession.ring.current, Frame *)->colorImage)));
#else
#line 62
    gDPSetColorImage(g_displayListCursor++, G_IM_FMT_RGBA, G_IM_SIZ_16b, g_hudReferenceViewportWidth, (u32)((g_gameSession.ring.current->colorImage)));
#endif
#line 63
#if __SIZEOF_POINTER__ > 4
    gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 63
    gDPPipeSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
restore_cycle:
    gDPSetCycleType(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_CYC_2CYCLE);
#else
#line 64
    gDPSetCycleType(g_displayListCursor++, G_CYC_2CYCLE);
#endif
}


/* Draw a null-terminated list of scaled strings, with an optional full-screen backdrop. */
void SetN64_DrawTextLines(void *state, s32 drawBackdrop, char **lines, s32 x, s32 y, s32 lineStep, f32 scaleX, f32 scaleY) {
#if __SIZEOF_POINTER__ > 4
    Frame *frame = GUEST_GET(g_gameSession.ring.current, Frame *);
#else
#line 70
    Frame *frame = g_gameSession.ring.current;
#endif
#line 71
    s32 i;
    char *text;

    y = y * g_hudReferenceViewportHeight / 222;
    if (drawBackdrop) {
        SetN64_ClearDepthRect(state, 0, g_hudReferenceViewportWidth, 0, g_hudReferenceViewportHeight, 0);
#if __SIZEOF_POINTER__ > 4
        gDPSetScissor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_SC_NON_INTERLACE, 0, 0, g_hudReferenceViewportWidth - 1, g_hudReferenceViewportHeight - 1);
#else
#line 77
        gDPSetScissor(g_displayListCursor++, G_SC_NON_INTERLACE, 0, 0, g_hudReferenceViewportWidth - 1, g_hudReferenceViewportHeight - 1);
#endif
#if __SIZEOF_POINTER__ > 4
        gDPSetColorImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_RGBA, G_IM_SIZ_16b, g_hudReferenceViewportWidth, (u32)frame->colorImage);
#else
#line 78
        gDPSetColorImage(g_displayListCursor++, G_IM_FMT_RGBA, G_IM_SIZ_16b, g_hudReferenceViewportWidth, (u32)frame->colorImage);
#endif
#if __SIZEOF_POINTER__ > 4
        gDPSetCycleType(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_CYC_FILL);
#else
#line 79
        gDPSetCycleType(g_displayListCursor++, G_CYC_FILL);
#endif
#if __SIZEOF_POINTER__ > 4
        gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0, SHADE, 0, 0, 0, SHADE, 0, 0, 0, SHADE, 0, 0, 0, SHADE);
#else
#line 80
        gDPSetCombineLERP(g_displayListCursor++, 0, 0, 0, SHADE, 0, 0, 0, SHADE, 0, 0, 0, SHADE, 0, 0, 0, SHADE);
#endif
#if __SIZEOF_POINTER__ > 4
        gDPSetRenderMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0);
#else
#line 81
        gDPSetRenderMode(g_displayListCursor++, 0, 0);
#endif
#if __SIZEOF_POINTER__ > 4
        gDPSetFillColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0x00010001);
#else
#line 82
        gDPSetFillColor(g_displayListCursor++, 0x00010001);
#endif
#if __SIZEOF_POINTER__ > 4
        gDPFillRectangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, g_hudReferenceViewportWidth, g_hudReferenceViewportHeight);
#else
#line 83
        gDPFillRectangle(g_displayListCursor++, 0, 0, g_hudReferenceViewportWidth, g_hudReferenceViewportHeight);
#endif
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

