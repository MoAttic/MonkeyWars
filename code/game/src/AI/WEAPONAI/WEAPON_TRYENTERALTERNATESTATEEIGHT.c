#include "COMMON/RUNTIME_GLOBALS.H"
#include "PORT/GAME_AUDIO.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/LONE/WEAPON_LOCKED_NOTICE_TEXT_EU.H"
#include "COMMON/LONE/WEAPON_LOCKED_NOTICE_TEXT_EU_X.H"
#include "COMMON/NAME.H"
#include "COMMON/TRIPLE.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/PLAYER_GETPLAYERINDEX.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "AI/WEAPONAI/WEAPON_TRYENTERALTERNATESTATEEIGHT.H"

/* Starts a player's action: when the current action is not allowed the idle state is refreshed; a player
 * flagged 0x4000 with no cooldown, no lock and the ammo option enabled checks its weapon's ammo, playing sound
 * 0xD4D and reporting the empty weapon when it is out, and takes action 8 when it may fire; otherwise the
 * default action for the player's state is started unless Weaponai_TryRequestFiringState handled the request or the actor is
 * flagged 0x400. */

#if defined(VERSION_EU) || defined(VERSION_EU_X)

#else
#endif



extern int Weaponai_FindNextUsableWeapon(void *);
extern s32 Player_GetProfileAchievementFlag(void *, int);
extern void Gsky_PostTargetedScreenMessage(void *, void *, void *, intptr_t, f32);
extern s32 Weaponai_TryRequestFiringState(void *, void *);

static inline s32 can_fire(char *player) {
    s32 ammo;

    if (((SharedPlayer *)(void *)(player))->jumpCooldown > 0.0f) {
        return 0;
    }
    if (((SharedPlayer *)(void *)(player))->computerControlled != 0) {
        return 1;
    }
    if (g_gameSettings.controllerMode != 1) {
        return 1;
    }
    ammo = Player_GetProfileAchievementFlag(&g_localPlayerProfiles[((SharedPlayer *)(void *)(player))->playerIndex], ((SharedPlayer *)(void *)(player))->selectedWeapon);
    if (ammo == 0) {
        G_SoundFlat(3405);
        if (((uintptr_t)(((SharedPlayer *)(void *)(player))->view))!= 0) {
#line 51
#if defined(VERSION_EU)
            Gsky_PostTargetedScreenMessage(g_gameSession.players, ((SharedPlayer *)(player))->view, ((g_weaponLockedNoticeTextEu)[g_languageIndex]), Player_GetPlayerIndex(&g_gameSession.menu[0], player),
#elif defined(VERSION_EU_X)
            Gsky_PostTargetedScreenMessage(g_gameSession.players, ((SharedPlayer *)(player))->view, ((g_weaponLockedNoticeTextEuX)[g_languageIndex]), Player_GetPlayerIndex(&g_gameSession.menu[0], player),
#else
            Gsky_PostTargetedScreenMessage(g_gameSession.players, ((void *)(((SharedPlayer *)(void *)(player))->view)), ((void *)((g_weaponLockedNoticeText))), Player_GetPlayerIndex(&g_gameSession.menu[0], player),
#line 57
#endif
                          g_alternateStateEightMessageDuration);
        }
    }
    return ammo;
}

void Weaponai_TryEnterAlternateStateEight(LevelActor *actor, struct Dest *attack) {
    char *player;
    s32 action;

    player = ((char *)(actor->behavior.animation));
#line 69
    action = g_weaponActionRecords[((SharedPlayer *)(void *)(player))->actionState].action;
    if (Player_HasAmmoForMode(player, ((SharedPlayer *)(void *)(player))->selectedWeapon) == 0) {
        ((SharedPlayer *)(void *)(player))->requestedWeapon = (s16)Weaponai_FindNextUsableWeapon(player);
        return;
    }
    if (((u32)((SharedPlayer *)(void *)(player))->actionFlags & 0x4000u) && can_fire(player)) {
        Actor_RequestActorState(actor, attack, 8);
        return;
    }
    if (Weaponai_TryRequestFiringState(actor, attack) == 0 && !((u32)actor->flags & 0x400u)) {
        Actor_RequestActorState(actor, attack, action);
    }
}
