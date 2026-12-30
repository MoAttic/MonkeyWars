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

void OnScreen_DrawSpriteTurn(s32 resourceId, s32 turned, s32 images, HudSpritePlace place, u32 rgba) {
    const s32 end = images * HUD_TURN_ROUNDS;
    const bool ended = turned == 0 && Game_AuthoredFrameDue();
    R_ImagePlay play = {0};
    s32 first = 0;

    if (R_ModelTextureInterp()) {
        play = Image_PlayCounted(ended ? end : turned, 1, &first);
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
