#ifndef WEAPONS_ALTERNATE_FIRE_H
#define WEAPONS_ALTERNATE_FIRE_H
#include "COMMON/RUNTIME_GLOBALS.H"
#include "PORT/GAME_AUDIO.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/GAME_SESSION.H"

extern s32 Player_GetProfileAchievementFlag(void *, s32);
extern s32 Player_GetPlayerIndex(void *, void *);
extern void Gsky_PostTargetedScreenMessage(void *, void *, void *, intptr_t, f32);

/**
 * Tells whether a player may use the second mode of the weapon in hand. In a trial it has to be earned first, and one that
 * is not plays a sound and shows a notice.
 * @param player The player.
 * @param noticeTime How long the notice stays.
 * @return Not 0 when the player may.
 */
static inline s32 Weapon_MayFireAlternate(SharedPlayer *player, f32 noticeTime) {
    if (player->jumpCooldown > 0.0f) {
        return 0;
    }
    if (player->computerControlled != 0 || g_gameSettings.controllerMode != 1) {
        return 1;
    }
    const s32 earned = Player_GetProfileAchievementFlag(&g_localPlayerProfiles[player->playerIndex], player->selectedWeapon);
    if (earned == 0) {
        G_SoundFlat(3405);
        if (player->view != 0) {
            Gsky_PostTargetedScreenMessage(g_gameSession.players, player->view, g_weaponLockedNoticeText,
                                           Player_GetPlayerIndex(&g_gameSession.menu[0], player), noticeTime);
        }
    }
    return earned;
}
#endif
