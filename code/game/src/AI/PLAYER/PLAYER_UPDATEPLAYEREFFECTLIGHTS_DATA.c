#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "TYPES.H"
#include "GFX/TEXT/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.H"
#include "ONSCRN/HUD_DRAW.H"
#include "ONSCRN/PACK_PICTURE.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"

/* Draws an icon sprite for a view: icons 0x2DA, 0x2E4, 0x2BC and 0x2EF to 0x2F2 sit at the centre of
   the view's viewport, any other icon is placed at a world point projected through Gsky_ProjectToScreen_PlayerUpdateplayereffectlightsData when
   the point lies in front of the view's plane and within 64 pixels of the screen g_hudReferenceViewportWidth, remapped
   into the viewport when g_gameSettings.local is set; the sprite is drawn back by its scaled size less one. */





extern void Gsky_ProjectToScreen(GameplayCamera *, CVector3 *, f32 *, f32 *);

static bool isCentredIcon(s32 icon) {
    switch (icon) {
    case 700:
    case 730:
    case 740:
    case 751:
    case 752:
    case 753:
    case 754:
        return true;
    default:
        return icon >= PACK_PICTURE_FIRST;
    }
}

/* Whether a projected point lies more than 64 pixels off the screen. */
static bool isOffScreen(f32 x, f32 y) {
    const bool beside = x < -64.0f || (f32) (g_hudReferenceViewportWidth + 64) < x;
    const bool beyond = y < -64.0f || (f32) (g_hudReferenceViewportHeight + 64) < y;

    return beside || beyond;
}

void Playerai_DrawProjectedAimIcon(GameplayCamera *view, CVector3 *point, s32 icon, f32 frame, f32 scale, f32 size) {
    f32 x;
    f32 y;
    f32 offset;

    if (isCentredIcon(icon)) {
        x = view->viewLeft + view->viewWidth * 0.5f;
        y = view->viewTop + view->viewHeight * 0.5f;
    } else {
        if (!(view->clipPlanes[5].x * point->x + view->clipPlanes[5].y * point->y + view->clipPlanes[5].z * point->z
              <= view->clipPlanes[5].w)) {
            return;
        }
        Gsky_ProjectToScreen(view, point, &x, &y);
        if (isOffScreen(x, y)) {
            return;
        }
        if (g_gameSettings.local != 0) {
            x = view->viewLeft + x / (f32)g_hudReferenceViewportWidth * view->viewWidth;
            y = view->viewTop + y / (f32)g_hudReferenceViewportHeight * view->viewHeight;
        }
        y = Hud_SceneRow(y);
    }
    offset = scale * size - 1.0f;
    OnScreen_DrawSpriteResource(icon, (s32)frame, x - offset * Hud_TextAspectScale(), y - offset, size, size, 1, 0xffffffffu);
}
