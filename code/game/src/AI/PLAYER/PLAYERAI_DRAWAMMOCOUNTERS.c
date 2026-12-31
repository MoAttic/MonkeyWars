#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "TYPES.H"
#include "PORT/HUD_VIEW.H"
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
#include "WEAPONS/WEAPON_RACK.H"
#include "AI/PLAYER/PLAYERAI_DRAWAMMOCOUNTERS.H"

/** Words of one mover script. The tables hold the script of the small screen, then the script of the match grid. */
enum { AMMO_SCRIPT_WORDS = 12 };
/** Sprite of the icon of the first ammo counter. The next two follow it. */
enum { AMMO_FIRST_ICON = 3050 };
/** Weapons at or above this number show no ammo. */
enum { AMMO_WEAPON_END = 18 };

/** The mode of a pack weapon whose rounds the counters show, 1 or 2. */
static s32 counted_mode(const SharedPlayer *player) {
    return player->weapon.behavior.fireMode == 2 ? 2 : 1;
}

/**
 * Gives the rounds an ammo counter shows. A pack weapon on an ammunition pool shows it in the first counter.
 * @param player The player.
 * @param slot The counter, 0 to 2.
 * @return The rounds.
 */
static s32 ammo_rounds(const SharedPlayer *player, int slot) {
    const WeaponRecord *record = Weapon_Info(player, player->selectedWeapon);
    const s32 mode = counted_mode(player);
    const bool own = record != NULL && record->operations != NULL && record->operations->store(record, mode) < 0;
    return own && slot == 0 ? record->operations->rounds(player, record, mode) : player->ammo[slot];
}

/**
 * Slides an ammo counter in when its count changed or its weapon was just taken.
 * @param player The player.
 * @param slot The counter, 0 to 2.
 * @param changed Set while the counter must show again, cleared here.
 * @param script Mover script of the counter on the match grid.
 */
static void ammo_restart(SharedPlayer *player, int slot, s32 *changed, s32 *script) {
    const s32 rounds = ammo_rounds(player, slot);
    if (rounds == player->hudMovers[slot].handle && !*changed) {
        return;
    }
    OnScreen_StartMoverScript(&player->hudMovers[slot], script);
    *changed = 0;
    player->hudMovers[slot].handle = rounds;
    DBG_AMMO_PROBE(slot, rounds);
}

/**
 * Draws the icon and the number of an ammo counter while its mover shows it.
 * @param player The player.
 * @param slot The counter, 0 to 2.
 * @param view The view of the player.
 * @param metrics The parts of the counter.
 */
static void ammo_draw(const SharedPlayer *player, int slot, const HudCounterView *view, const HudAmmoMetrics *metrics) {
    const WeaponOperations *const operations = Weapon_Operations(player, player->selectedWeapon);
    const bool shows = player->hudMovers[slot].active && player->hudMovers[slot].state;
    const bool unknown = operations == NULL && player->selectedWeapon >= AMMO_WEAPON_END;
    if (!shows || unknown) {
        return;
    }
    /* The counter a pack weapon draws on wears the picture of its rounds. */
    const WeaponRecord *const record = Weapon_Info(player, player->selectedWeapon);
    const s32 mode = counted_mode(player);
    const s32 store = operations == NULL ? -1 : operations->store(record, mode);
    const bool used = operations != NULL && slot == (store < 0 ? 0 : store);
    const HudAmmoPlace place = Hud_AmmoPlace(view, metrics, player->hudMovers[slot].x, player->hudMovers[slot].y);
    OnScreen_DrawSpriteResource(used ? operations->ammoIcons[mode - 1] : AMMO_FIRST_ICON + slot, 0, place.iconX, place.iconY, place.scale,
                                place.scale, 1, 0xffffffffu);
    OnScreen_DrawSpriteNumber(ammo_rounds(player, slot), place.numberX, place.numberY,
                              place.scale * g_playerAmmoNumberScaleAlternate, place.scale, 1, 0, 0, 0xffffffffu);
}

void Playerai_DrawAmmoCounters(SharedPlayer *player, GameplayCamera *view) {
    const HudCounterView area = Hud_ViewOf(view);
    const HudAmmoMetrics metrics[3] = {
        {g_playerAmmoNumberOffsetAlternate, g_playerAmmoIconHalfWidth, g_playerAmmoFirstIconYOffset,
         g_playerAmmoFirstNumberXOffset, g_playerAmmoFirstNumberYOffset},
        {g_playerAmmoNumberOffsetAlternate, g_playerAmmoIconHalfWidth, g_playerAmmoSecondIconYOffset,
         g_playerAmmoSecondNumberXOffset, g_playerAmmoSecondNumberYOffset},
        {g_playerAmmoNumberOffsetAlternate, g_playerAmmoIconHalfWidth, g_playerAmmoThirdIconYOffset,
         g_playerAmmoThirdNumberXOffset, g_playerAmmoThirdNumberYOffset},
    };
    /* The counters are placed from the view's left and bottom edges. */
    HUD_ANCHOR_BEGIN(HUD_ANCHOR_LEFT, HUD_ANCHOR_BOTTOM);
    ammo_restart(player, 0, &player->weaponChanged, g_playerAmmoFirstMoverScript + AMMO_SCRIPT_WORDS);
    ammo_restart(player, 1, &player->secondaryChanged, g_playerAmmoSecondMoverScript + AMMO_SCRIPT_WORDS);
    ammo_restart(player, 2, &player->specialChanged, g_playerAmmoThirdMoverScriptAlternate);
    /* The icon lookup reads the weapon table by this index, so the range check comes first. */
    const WeaponRecord *const record = Weapon_Info(player, player->selectedWeapon);
    const bool pack = record != NULL && record->operations != NULL && record->operations->rounds(player, record, counted_mode(player)) >= 0;
    const bool cartridge = (unsigned)player->selectedWeapon < AMMO_WEAPON_END && Playerai_GetSelectedAmmoIcon(player) != -1;
    if (pack || cartridge) {
        for (int slot = 0; slot < 3; slot++) {
            ammo_draw(player, slot, &area, &metrics[slot]);
        }
    }
    HUD_ANCHOR_END();
}
