#include "include_asm.h"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "ONSCRN/HUD_DRAW.H"
#include "TYPES.H"
#include "COMMON/TRIPLE.H"
#include "MENU/TRACK_DRAWLETTERBOXBANDS.H"
#include "MENU/TRACK/TRACK_DRAWLETTERBOXBORDER.H"

/* Draw the inset viewport border with black bands and a one-pixel outline. */
void Geometry_InvalidateMaterialKeys(void);

/* Fills a black rectangle of the menu grid. */
static void fill_black(s32 left, s32 top, s32 right, s32 bottom) {
    Hud_Fill((float)left, (float)top, (float)right, (float)bottom, 0, 0, 0, 255);
}

void Track_DrawLetterboxBorder(s32 inset) {
    const s32 w = g_hudReferenceViewportWidth;
    const s32 bottom = g_hudReferenceViewportHeight - inset;
    if (w <= 0 || inset < 0 || bottom <= inset)
        return;
    fill_black(0, inset, w, inset + 1);
    fill_black(0, bottom - 1, w, bottom);
    fill_black(0, inset, 1, bottom);
    fill_black(w - 1, inset, w, bottom);
}

#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
/* Fade letterbox bands around the active track and draw the viewport border. */
void Track_DrawLetterboxBands(void) {
    f32 fade = 1.0f;
    f32 height, span;
    height = ((f32)g_hudReferenceViewportHeight - (f32)g_hudReferenceViewportWidth / ((Shared_MenuContext *)(g_cinemaSequenceState))->spec.aspectRatio) * 0.5f;
    span = 0.3f;
    if (((Shared_MenuContext *)(g_cinemaSequenceState))->time < ((Shared_MenuContext *)(g_cinemaSequenceState))->start) {
        fade = ((Shared_MenuContext *)(g_cinemaSequenceState))->start - ((Shared_MenuContext *)(g_cinemaSequenceState))->time;
        fade /= span;
        if (1.0f < fade) fade = 1.0f;
        fade = 1.0f - fade;
    }
    if (((Shared_MenuContext *)(g_cinemaSequenceState))->time > ((Shared_MenuContext *)(g_cinemaSequenceState))->end) {
        fade = ((Shared_MenuContext *)(g_cinemaSequenceState))->time - ((Shared_MenuContext *)(g_cinemaSequenceState))->end;
        fade /= span;
        if (1.0f < fade) fade = 1.0f;
        fade = 1.0f - fade;
    }
    height = height * fade;
    const s32 w = g_hudReferenceViewportWidth;
    const s32 h = g_hudReferenceViewportHeight;
    /* A broken aspect ratio gives bands of any height: they never pass the middle of the screen. */
    const s32 half = h / 2;
    s32 inset = 0;
    if (height > 0)
        inset = height < (f32)half ? (s32)height : half;
    if (inset > 0) {
        fill_black(0, 0, w, inset);
        fill_black(0, h - inset, w, h);
    }
    Track_DrawLetterboxBorder(inset);
}
