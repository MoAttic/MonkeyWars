#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "TYPES.H"
#include "PORT/HUD_COUNTER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/TRIPLE.H"
#include "GFX/TEXT/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "PORT/HUD_ANCHOR.H"
#include "debug/dbg_probe.h"

/** Words of one mover script. The tables hold the script of the small screen, then the script of the match grid. */
enum { AMMO_SCRIPT_WORDS = 12 };
/** Sprite of the icon of the first ammo counter. The next two follow it. */
enum { AMMO_FIRST_ICON = 3050 };
/** Weapons at or above this number show no ammo. */
enum { AMMO_WEAPON_END = 18 };

/**
 * Slides an ammo counter in when its count changed or its weapon was just taken.
 * @param player The player.
 * @param slot The counter, 0 to 2.
 * @param changed Set while the counter must show again, cleared here.
 * @param script Mover script of the counter on the match grid.
 */
static void ammo_restart(SharedPlayer *player, int slot, s32 *changed, s32 *script) {
    if (player->ammo[slot] == player->hudMovers[slot].handle && !*changed) {
        return;
    }
    OnScreen_StartMoverScript(&player->hudMovers[slot], script);
    *changed = 0;
    player->hudMovers[slot].handle = player->ammo[slot];
    DBG_AMMO_PROBE(slot, player->ammo[slot]);
}

/**
 * Draws the icon and the number of an ammo counter while its mover shows it.
 * @param player The player.
 * @param slot The counter, 0 to 2.
 * @param view The view of the player.
 * @param metrics The parts of the counter.
 */
static void ammo_draw(const SharedPlayer *player, int slot, const HudCounterView *view, const HudAmmoMetrics *metrics) {
    if (!player->hudMovers[slot].active || !player->hudMovers[slot].state || player->selectedWeapon >= AMMO_WEAPON_END) {
        return;
    }
    const HudAmmoPlace place = Hud_AmmoPlace(view, metrics, player->hudMovers[slot].x, player->hudMovers[slot].y);
    OnScreen_DrawSpriteResource(AMMO_FIRST_ICON + slot, 0, place.iconX, place.iconY, place.scale, place.scale, 1,
                                0xffffffffu);
    OnScreen_DrawSpriteNumber(player->ammo[slot], place.numberX, place.numberY,
                              place.scale * g_playerAmmoNumberScaleAlternate, place.scale, 1, 0, 0, 0xffffffffu);
}

void Playerai_DrawAmmoCounters(SharedPlayer *player, GameplayCamera *view) {
    const HudCounterView area = {view->viewLeft,
                                 view->viewTop,
                                 view->viewWidth,
                                 view->viewHeight,
                                 (f32)g_hudReferenceViewportWidth,
                                 (f32)g_hudReferenceViewportHeight,
                                 Hud_TextAspectScale()};
    const HudAmmoMetrics metrics[3] = {
        {g_playerAmmoNumberOffsetAlternate, g_playerAmmoIconHalfWidth, g_playerAmmoFirstIconYOffset,
         g_playerAmmoFirstNumberXOffset, g_playerAmmoFirstNumberYOffset},
        {g_playerAmmoNumberOffsetAlternate, g_playerAmmoIconHalfWidth, g_playerAmmoSecondIconYOffset,
         g_playerAmmoSecondNumberXOffset, g_playerAmmoSecondNumberYOffset},
        {g_playerAmmoNumberOffsetAlternate, g_playerAmmoIconHalfWidth, g_playerAmmoThirdIconYOffset,
         g_playerAmmoThirdNumberXOffset, g_playerAmmoThirdNumberYOffset},
    };
    /* The counters are placed from the view's left edge. */
    HUD_ANCHOR_BEGIN(HUD_ANCHOR_LEFT);
    ammo_restart(player, 0, &player->weaponChanged, g_playerAmmoFirstMoverScript + AMMO_SCRIPT_WORDS);
    ammo_restart(player, 1, &player->secondaryChanged, g_playerAmmoSecondMoverScript + AMMO_SCRIPT_WORDS);
    ammo_restart(player, 2, &player->specialChanged, g_playerAmmoThirdMoverScriptAlternate);
    if (Playerai_GetSelectedAmmoIcon(player) != -1) {
        for (int slot = 0; slot < 3; slot++) {
            ammo_draw(player, slot, &area, &metrics[slot]);
        }
    }
    HUD_ANCHOR_END();
}
