#include "include_asm.h"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "TYPES.H"
#include "COMMON/GFX.H"
#include "gbi.h"
#include "COMMON/TRIPLE.H"

/* Draw the inset viewport border with black bands and a one-pixel outline. */
void Geometry_InvalidateMaterialKeys(void);
#if __SIZEOF_POINTER__ > 4
#include <stdbool.h>
extern bool SetN64_DrawNativeOutline(f32 x, f32 y, f32 width, f32 height, const void *borderRoot);
extern bool n64c_native_render_fill_in_list_exact(s32 left, s32 top, s32 right, s32 bottom);
extern void SetN64_EmitNativeFill(u8 red, u8 green, u8 blue, u8 alpha, s32 left, s32 top, s32 right, s32 bottom);
extern N64cGuestPtr g_displayListCursor;
#else
#line 11
extern Gfx *g_displayListCursor;
#endif

void Track_DrawLetterboxBorder(s32 inset) {
    f32 left;
    f32 top;
    f32 width;
    f32 height;
    Geometry_InvalidateMaterialKeys();
    left = 0.0f;
    top = (f32)inset;
#if __SIZEOF_POINTER__ > 4
    gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 21
    gDPPipeSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPSetCycleType(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_CYC_1CYCLE);
#else
#line 22
    gDPSetCycleType(g_displayListCursor++, G_CYC_1CYCLE);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0, PRIMITIVE, 0, 0, 0, PRIMITIVE, 0, 0, 0, PRIMITIVE, 0, 0, 0, PRIMITIVE);
#else
#line 23
    gDPSetCombineLERP(g_displayListCursor++, 0, 0, 0, PRIMITIVE, 0, 0, 0, PRIMITIVE, 0, 0, 0, PRIMITIVE, 0, 0, 0, PRIMITIVE);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPSetRenderMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_RM_XLU_SURF, G_RM_XLU_SURF2);
#else
#line 24
    gDPSetRenderMode(g_displayListCursor++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
#endif
    width = (f32)g_hudReferenceViewportWidth;
#if __SIZEOF_POINTER__ > 4
    gDPSetPrimColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0, 0, 0, 0);
#else
#line 26
    gDPSetPrimColor(g_displayListCursor++, 0, 0, 0, 0, 0, 0);
#endif
    height = (f32)(g_hudReferenceViewportHeight - inset * 2);
#if __SIZEOF_POINTER__ > 4
    gDPFillRectangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), left, top, (width - 1.0f), (top + (2.0f)));
#else
#line 28
    gDPFillRectangle(g_displayListCursor++, left, top, (width - 1.0f), (top + (2.0f)));
#endif
#if __SIZEOF_POINTER__ > 4
    gDPFillRectangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), left, ((top + height) - (2.0f)), ((left + width) - (1.0f)), ((top + height) - (1.0f)));
#else
#line 29
    gDPFillRectangle(g_displayListCursor++, left, ((top + height) - (2.0f)), ((left + width) - (1.0f)), ((top + height) - (1.0f)));
#endif
#if __SIZEOF_POINTER__ > 4
    gDPFillRectangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), left, top, (left + (2.0f)), ((top + height) - 1.0f));
#else
#line 30
    gDPFillRectangle(g_displayListCursor++, left, top, (left + (2.0f)), ((top + height) - 1.0f));
#endif
#if __SIZEOF_POINTER__ > 4
    gDPFillRectangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), ((left + width) - (2.0f)), top, ((left + width) - (1.0f)), ((top + height) - (1.0f)));
#else
#line 31
    gDPFillRectangle(g_displayListCursor++, ((left + width) - (2.0f)), top, ((left + width) - (1.0f)), ((top + height) - (1.0f)));
#endif
#if __SIZEOF_POINTER__ > 4
    gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 32
    gDPPipeSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPSetCycleType(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_CYC_FILL);
#else
#line 33
    gDPSetCycleType(g_displayListCursor++, G_CYC_FILL);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0, SHADE, 0, 0, 0, SHADE, 0, 0, 0, SHADE, 0, 0, 0, SHADE);
#else
#line 34
    gDPSetCombineLERP(g_displayListCursor++, 0, 0, 0, SHADE, 0, 0, 0, SHADE, 0, 0, 0, SHADE, 0, 0, 0, SHADE);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPSetRenderMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0);
#else
#line 35
    gDPSetRenderMode(g_displayListCursor++, 0, 0);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPSetFillColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0x10001);
#else
#line 36
    gDPSetFillColor(g_displayListCursor++, 0x10001);
#endif
#if __SIZEOF_POINTER__ > 4
    /* The first pass stays the guest's, and so do the state commands of this one: the renderer draws the first pass's
     * rectangles when this pass changes the state. Only the four rectangles of the one pixel black outline are drawn
     * natively at this place in the list, when their edges land alike. */
    if (SetN64_DrawNativeOutline(left, top, (f32)g_hudReferenceViewportWidth,
                                 (f32)(g_hudReferenceViewportHeight - inset * 2), 0)) {
        return;
    }
#endif
#if __SIZEOF_POINTER__ > 4
    gDPFillRectangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), left, top, ((left + width) - 1.0f), top);
#else
#line 37
    gDPFillRectangle(g_displayListCursor++, left, top, ((left + width) - 1.0f), top);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPFillRectangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), left, ((top + height) - (1.0f)), ((left + width) - (1.0f)), ((top + height) - (1.0f)));
#else
#line 38
    gDPFillRectangle(g_displayListCursor++, left, ((top + height) - (1.0f)), ((left + width) - (1.0f)), ((top + height) - (1.0f)));
#endif
#if __SIZEOF_POINTER__ > 4
    gDPFillRectangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), left, top, left, ((top + height) - (1.0f)));
#else
#line 39
    gDPFillRectangle(g_displayListCursor++, left, top, left, ((top + height) - (1.0f)));
#endif
#if __SIZEOF_POINTER__ > 4
    gDPFillRectangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), ((left + width) - (1.0f)), top, (left + width), ((top + height) - (1.0f)));
#else
#line 40
    gDPFillRectangle(g_displayListCursor++, ((left + width) - (1.0f)), top, (left + width), ((top + height) - (1.0f)));
#endif
}

#include "COMMON/GFX.H"
#include "gbi.h"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/TRIPLE.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"

#define MENU_CLAMP_PIXEL(value) \
    ({ s32 edge = (value); if (edge < 0) edge = 0; edge; })
#define MENU_CLAMP_HEIGHT(value) \
    ({ f32 edge = (value); if (!(edge >= 0.0f)) edge = 0.0f; edge; })

/* Fade letterbox bands around the active track and draw the viewport border. */
void Track_DrawLetterboxBands(void) {
    f32 fade = 1.0f;
    f32 height, span;
#if __SIZEOF_POINTER__ > 4
    height = ((f32)g_hudReferenceViewportHeight - (f32)g_hudReferenceViewportWidth / GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->spec.aspectRatio) * 0.5f;
#else
#line 58
    height = ((f32)g_hudReferenceViewportHeight - (f32)g_hudReferenceViewportWidth / g_cinemaSequenceState->spec.aspectRatio) * 0.5f;
#endif
    span = 0.3f;
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->time < GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->start) {
#else
#line 60
    if (g_cinemaSequenceState->time < g_cinemaSequenceState->start) {
#endif
#if __SIZEOF_POINTER__ > 4
        fade = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->start - GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->time;
#else
#line 61
        fade = g_cinemaSequenceState->start - g_cinemaSequenceState->time;
#endif
        fade /= span;
        if (1.0f < fade) fade = 1.0f;
        fade = 1.0f - fade;
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->time > GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->end) {
#else
#line 66
    if (g_cinemaSequenceState->time > g_cinemaSequenceState->end) {
#endif
#if __SIZEOF_POINTER__ > 4
        fade = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->time - GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->end;
#else
#line 67
        fade = g_cinemaSequenceState->time - g_cinemaSequenceState->end;
#endif
        fade /= span;
        if (1.0f < fade) fade = 1.0f;
        fade = 1.0f - fade;
    }
    height = height * fade;
#if __SIZEOF_POINTER__ > 4
    {
        /* The renderer draws the two black bands natively at this place in the list when their edges land alike. */
        const s32 bandWidth = MENU_CLAMP_PIXEL(g_hudReferenceViewportWidth);
        const s32 topEnd = MENU_CLAMP_PIXEL((s32)height);
        const s32 bottomStart = (s32)(u32)MENU_CLAMP_HEIGHT((f32)g_hudReferenceViewportHeight - height);
        const s32 bottomEnd = MENU_CLAMP_PIXEL(g_hudReferenceViewportHeight);
        if (n64c_native_render_fill_in_list_exact(0, 0, bandWidth, topEnd) &&
            n64c_native_render_fill_in_list_exact(0, bottomStart, bandWidth, bottomEnd)) {
            SetN64_EmitNativeFill(0, 0, 0, 255, 0, 0, bandWidth, topEnd);
            SetN64_EmitNativeFill(0, 0, 0, 255, 0, bottomStart, bandWidth, bottomEnd);
            Track_DrawLetterboxBorder((s32)height);
            return;
        }
    }
#endif
#if __SIZEOF_POINTER__ > 4
    gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 73
    gDPPipeSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPSetCycleType(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_CYC_1CYCLE);
#else
#line 74
    gDPSetCycleType(g_displayListCursor++, G_CYC_1CYCLE);
#endif
    Geometry_SetModePreset(19);
    Geometry_SetCombineMode(25);
#if __SIZEOF_POINTER__ > 4
    gDPSetPrimColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 255, 255, 0, 0, 0, 255);
#else
#line 77
    gDPSetPrimColor(g_displayListCursor++, 255, 255, 0, 0, 0, 255);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPFillRectangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, MENU_CLAMP_PIXEL(g_hudReferenceViewportWidth), MENU_CLAMP_PIXEL((s32)height));
#else
#line 78
    gDPFillRectangle(g_displayListCursor++, 0, 0, MENU_CLAMP_PIXEL(g_hudReferenceViewportWidth), MENU_CLAMP_PIXEL((s32)height));
#endif
#if __SIZEOF_POINTER__ > 4
    gDPFillRectangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, (u32)MENU_CLAMP_HEIGHT((f32)g_hudReferenceViewportHeight - height), MENU_CLAMP_PIXEL(g_hudReferenceViewportWidth), MENU_CLAMP_PIXEL(g_hudReferenceViewportHeight));
#else
#line 79
    gDPFillRectangle(g_displayListCursor++, 0, (u32)MENU_CLAMP_HEIGHT((f32)g_hudReferenceViewportHeight - height), MENU_CLAMP_PIXEL(g_hudReferenceViewportWidth), MENU_CLAMP_PIXEL(g_hudReferenceViewportHeight));
#endif
    Track_DrawLetterboxBorder((s32)height);
}

#undef MENU_CLAMP_PIXEL
#undef MENU_CLAMP_HEIGHT
