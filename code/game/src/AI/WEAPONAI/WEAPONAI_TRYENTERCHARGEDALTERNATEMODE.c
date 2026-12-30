#include "COMMON/RUNTIME_GLOBALS.H"
#include "PORT/GAME_AUDIO.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/LONE/WEAPON_LOCKED_NOTICE_TEXT_EU.H"
#include "COMMON/LONE/WEAPON_LOCKED_NOTICE_TEXT_EU_X.H"
#include "COMMON/LONE/WEAPON_LOCKED_NOTICE_TEXT.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "WEAPONS/PLAYERRECAT1450V1.H"
#include "TYPES.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"
#include "AI/WEAPONAI/WEAPONAI_TRYENTERCHARGEDALTERNATEMODE.H"

/* Handles a player's charged secondary action: refreshes the idle state when the action is not allowed and
 * picks the effect position (the weapon's at 0x128, else the player's); a player flagged 0x4000 that may
 * fire with a type 1 request marks it type 2 and, once charged to 50, plays sound 0xB23 at that position and
 * takes action 5, otherwise reports the empty weapon and restores type 1; any other request Weaponai_TryRequestFiringState
 * handles becomes type 1 with 0x124 cleared, else the state's default action starts unless the actor is
 * flagged 0x400. Adapted from Weaponai_TryEnterAlternateStateEight with the same static fire check. */
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#endif



#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/GAME_SESSION.H"

extern int Weaponai_FindNextUsableWeapon(void *);
extern s32 Player_GetProfileAchievementFlag(void *, int);
#line 34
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
#line 54
            Gsky_PostTargetedScreenMessage(g_gameSession.players, ((void *)(((SharedPlayer *)(void *)(player))->view)), ((void *)(RW_LOCALIZED_TEXT(g_weaponLockedNoticeText, g_weaponLockedNoticeTextEu, g_weaponLockedNoticeTextEuX, g_languageIndex))), Player_GetPlayerIndex(&g_gameSession.menu[0], player),
#line 55
                          g_chargedAlternateFirstMessageDuration);
        }
    }
    return ammo;
}

void Weaponai_TryEnterChargedAlternateMode(LevelActor *actor, struct Dest *fireState) {
    char *player;
    s32 action;
    s32 *pos;
    s32 type;

    player = ((char *)(actor->behavior.animation));
#line 68
    action = g_weaponActionRecords[((SharedPlayer *)(void *)(player))->actionState].action;
    if (Player_HasAmmoForMode(player, ((SharedPlayer *)(void *)(player))->selectedWeapon) == 0) {
        ((SharedPlayer *)(void *)(player))->requestedWeapon = (s16)Weaponai_FindNextUsableWeapon(player);
    }
    if (((uintptr_t)(((SharedPlayer *)(void *)(player))->view))!= 0) {
#line 73
        pos = (s32 *)(&((GameplayCamera *)(((SharedPlayer *)(void *)(player))->view))->position);
#line 74
    } else {
        pos = (s32 *)&((SharedPlayer *)(void *)(player))->actor.position0;
    }
    if (((u32)((SharedPlayer *)(void *)(player))->actionFlags & 0x4000u) && can_fire(player) && fireState->fireMode == 1) {
        type = fireState->fireMode;
        fireState->fireMode = 2;
        if (((SharedPlayer *)(void *)(player))->ammo[1] >= 50) {
            {
                /* the three position words are f32 bits: the callee takes them as one CVector3 in XMM registers. */
                CVector3 soundPosition;
                __builtin_memcpy(&soundPosition, pos, sizeof(soundPosition));
                G_SoundAt(2851, soundPosition, (intptr_t)player);
            }
#line 81
            Actor_RequestActorState(actor, fireState, 5);
        } else {
            G_SoundFlat(3405);
            if (((uintptr_t)(((SharedPlayer *)(void *)(player))->view))!= 0) {
#line 85
                Gsky_PostTargetedScreenMessage(g_gameSession.players, ((void *)(((SharedPlayer *)(void *)(player))->view)), ((void *)(RW_LOCALIZED_TEXT(g_weaponLockedNoticeText, g_weaponLockedNoticeTextEu, g_weaponLockedNoticeTextEuX, (u8)&g_gameSession.menu[0][6153]))),
#line 86
                              Player_GetPlayerIndex(&g_gameSession.menu[0], player), g_chargedAlternateSecondMessageDuration);
            }
            fireState->fireMode = type;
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
    fireState->pitch = 0.0f;
}
