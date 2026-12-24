#ifndef PORT_HUD_VIEW_H
#define PORT_HUD_VIEW_H
/**
 * @module The view of a camera as the HUD layout of HUD_COUNTER.H reads it.
 */
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "ONSCRN/HUD_DRAW.H"
#include "PORT/HUD_COUNTER.H"

extern s32 g_hudReferenceViewportWidth;

/**
 * Reads the rectangle of a camera, the reference viewport and the square factor of the open pass.
 * @param camera The camera.
 * @return The view.
 */
static inline HudCounterView Hud_ViewOf(const GameplayCamera *camera) {
    const HudCounterView view = {camera->viewLeft,
                                 camera->viewTop,
                                 camera->viewWidth,
                                 camera->viewHeight,
                                 (float)g_hudReferenceViewportWidth,
                                 (float)g_hudReferenceViewportHeight,
                                 Hud_TextAspectScale()};
    return view;
}

#endif
