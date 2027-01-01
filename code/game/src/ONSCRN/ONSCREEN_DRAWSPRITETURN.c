/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The turning icons of the match HUD.
 */
#include <stdbool.h>

#include "COMMON/FIXED_STEP.H"
#include "COMMON/WORLD.H"
#include "ONSCRN/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.H"
#include "ONSCRN/ONSCREEN_DRAWSPRITETURN.H"
#include "PORT/IMAGE_PLAY.H"
#include "renderer/r_model.h"

extern void *Scene_StartWorldEffect(void *world, s32 id, s32 flags, s32 extra);
extern void Cache_UnlockResource(void *cacheContext, void *resource);

/**
 * Draws an icon that turns, up to the picture it rests on.
 * @param resourceId Resource id of the set.
 * @param turned Thirtieths of the turn with the step of this tick, 0 on the tick that ends it.
 * @param images Pictures of the set, 1 or more.
 * @param mover The mover whose timer turns it.
 * @param place Where the picture goes and its scale.
 * @param rgba Tint, red in the top byte and alpha in the low byte.
 */
void OnScreen_DrawSpriteTurn(s32 resourceId, s32 turned, s32 images, const COverlay *mover, HudSpritePlace place, u32 rgba) {
    const s32 end = images * HUD_TURN_ROUNDS;
    const bool ended = turned == 0 && mover->stepped;
    R_ImagePlay play = {0};
    s32 first = 0;

    if (R_ModelTextureInterp()) {
        play = Image_PlayCounted(ended ? end : turned, 1, Game_TimerShare(mover->seconds), &first);
    }
    if (play.rate <= 0.0f) {
        (void)OnScreen_DrawSpriteResource(resourceId, turned % images, place.x, place.y, place.scaleX, place.scaleY, 1, rgba);
        return;
    }
    for (s32 i = 0; i < 3; ++i) {
        play.images[i] = (u32)((first + i < end ? first + i : end) % images);
    }
    void *const handle = Scene_StartWorldEffect(&g_world, resourceId, 0, 1);
    if (handle == NULL) {
        return;
    }
    Text_DrawTileGridPlay(handle, turned % images, &play, place.x, place.y, place.scaleX, place.scaleY, rgba);
    Cache_UnlockResource(NULL, handle);
}
