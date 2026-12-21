#include "include_asm.h"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "renderer/r_queue.h"
#include "TYPES.H"
#include "COMMON/TRIPLE.H"

/* Draw the inset viewport border with black bands and a one-pixel outline. */
void Geometry_InvalidateMaterialKeys(void);
extern void * g_displayListCursor;

void Track_DrawLetterboxBorder(s32 inset) {
    const s32 w = g_hudReferenceViewportWidth;
    const s32 bottom = g_hudReferenceViewportHeight - inset;
    const void *at = ((const void *)(g_displayListCursor));
    if (w <= 0 || inset < 0 || bottom <= inset)
        return;
    R_QueueFill(at, 0, 0, 0, 255, 0, inset, w, inset + 1);
    R_QueueFill(at, 0, 0, 0, 255, 0, bottom - 1, w, bottom);
    R_QueueFill(at, 0, 0, 0, 255, 0, inset, 1, bottom);
    R_QueueFill(at, 0, 0, 0, 255, w - 1, inset, w, bottom);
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
    const s32 inset = height > 0 ? (s32)height : 0;
    if (inset > 0) {
        const void *at = ((const void *)(g_displayListCursor));
        R_QueueFill(at, 0, 0, 0, 255, 0, 0, w, inset);
        R_QueueFill(at, 0, 0, 0, 255, 0, h - inset, w, h);
    }
    Track_DrawLetterboxBorder(inset);
}
