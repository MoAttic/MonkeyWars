#include "COMMON/RUNTIME_GLOBALS.H"
#include "PORT/GAME_AUDIO.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/LONE/WEAPON_LOCKED_NOTICE_TEXT_EU.H"
#include "COMMON/LONE/WEAPON_LOCKED_NOTICE_TEXT_EU_X.H"
#include "COMMON/LONE/WEAPON_LOCKED_NOTICE_TEXT.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "TYPES.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"
#include "AI/WEAPONAI/WEAPONAI_TRYENTERALTERNATEAMMOMODE.H"

/* Continues a player's secondary action: refreshes the idle state when the current action is not allowed;
 * a player flagged 0x4000 that may fire with a type 1 request takes action 5 and marks the request type 2,
 * unless it is in state 4 with a charge under 48, which reports the empty weapon; otherwise a request
 * Weaponai_TryRequestFiringState handles is marked type 1 and the default action for the player's state is started unless
 * the actor is flagged 0x400. Adapted from Weaponai_TryEnterAlternateStateEight with the same static fire check. */
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#endif



#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/GAME_SESSION.H"

extern int Weaponai_FindNextUsableWeapon(void *);
extern s32 Player_GetProfileAchievementFlag(void *, int);
extern s32 Player_GetPlayerIndex(void *, void *);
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
            Gsky_PostTargetedScreenMessage(g_gameSession.players, ((void *)(((SharedPlayer *)(void *)(player))->view)), ((void *)(RW_LOCALIZED_TEXT(g_weaponLockedNoticeText, g_weaponLockedNoticeTextEu, g_weaponLockedNoticeTextEuX, g_languageIndex))), Player_GetPlayerIndex(&g_gameSession.menu[0], player),
#line 52
                          g_alternateAmmoFirstMessageDuration);
        }
    }
    return ammo;
}

void Weaponai_TryEnterAlternateAmmoMode(LevelActor *actor, struct Dest *fireState) {
    char *player;
    s32 action;

    player = ((char *)(actor->behavior.animation));
#line 63
    action = g_weaponActionRecords[((SharedPlayer *)(void *)(player))->actionState].action;
    if (Player_HasAmmoForMode(player, ((SharedPlayer *)(void *)(player))->selectedWeapon) == 0) {
        ((SharedPlayer *)(void *)(player))->requestedWeapon = (s16)Weaponai_FindNextUsableWeapon(player);
    }
    if (((u32)((SharedPlayer *)(void *)(player))->actionFlags & 0x4000u) && can_fire(player) && fireState->fireMode == 1) {
        if (((SharedPlayer *)(void *)(player))->ammo[0] >= 48 || ((SharedPlayer *)(void *)(player))->selectedWeapon != 4) {
            Actor_RequestActorState(actor, fireState, 5);
            fireState->fireMode = 2;
            return;
        } else {
            G_SoundFlat(3405);
            if (((uintptr_t)(((SharedPlayer *)(void *)(player))->view))!= 0) {
#line 75
                Gsky_PostTargetedScreenMessage(g_gameSession.players, ((void *)(((SharedPlayer *)(void *)(player))->view)), ((void *)(RW_LOCALIZED_TEXT(g_weaponLockedNoticeText, g_weaponLockedNoticeTextEu, g_weaponLockedNoticeTextEuX, (u8)&g_gameSession.menu[0][6153]))),
#line 76
                              Player_GetPlayerIndex(&g_gameSession.menu[0], player), g_alternateAmmoSecondMessageDuration);
            }
        }
        return;
    }
    if (Weaponai_TryRequestFiringState(actor, fireState) == 0) {
        if (!((u32)actor->flags & 0x400u)) {
            Actor_RequestActorState(actor, fireState, action);
        }
        return;
    }
    fireState->fireMode = 1;
}
