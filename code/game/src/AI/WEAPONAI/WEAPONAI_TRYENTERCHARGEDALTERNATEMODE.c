#include "PORT/GAME_AUDIO.H"
#include "PORT/STORAGE_VIEW.H"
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

/* Handles a player's charged secondary action: refreshes the idle state when the action is not allowed and
 * picks the effect position (the weapon's at 0x128, else the player's); a player flagged 0x4000 that may
 * fire with a type 1 request marks it type 2 and, once charged to 50, plays sound 0xB23 at that position and
 * takes action 5, otherwise reports the empty weapon and restores type 1; any other request Weaponai_TryRequestFiringState
 * handles becomes type 1 with 0x124 cleared, else the state's default action starts unless the actor is
 * flagged 0x400. Adapted from Weaponai_TryEnterAlternateStateEight with the same static fire check. */
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#endif



#undef g_playerViewRenderContext
extern unsigned char g_playerViewRenderContext[];
#define g_playerViewRenderContext STORAGE_VIEW(g_playerViewRenderContext, char[])
#include "COMMON/MENU_MATCH_GLOBALS.H"

extern int Weaponai_FindNextUsableWeapon(void *);
extern s32 Player_GetProfileAchievementFlag(void *, int);
#line 34
extern s32 Player_GetPlayerIndex(void *, void *);
extern void Gsky_PostTargetedScreenMessage(void *, void *, void *, s32, f32);
extern s32 Weaponai_TryRequestFiringState(void *, void *);

static inline s32 can_fire(char *player) {
    s32 ammo;

    if (((SharedPlayer *)(player))->jumpCooldown > 0.0f) {
        return 0;
    }
    if (((SharedPlayer *)(player))->computerControlled != 0) {
        return 1;
    }
    if (g_gameSettings.controllerMode != 1) {
        return 1;
    }
    ammo = Player_GetProfileAchievementFlag(&g_localPlayerProfiles[((SharedPlayer *)(player))->playerIndex * 400], ((SharedPlayer *)(player))->selectedWeapon);
    if (ammo == 0) {
        G_SoundFlat(3405);
        if (((uintptr_t)(((SharedPlayer *)(player))->view))!= 0) {
#line 54
            Gsky_PostTargetedScreenMessage(&g_frontendScreenStatus, ((void *)(((SharedPlayer *)(player))->view)), ((void *)(RW_LOCALIZED_TEXT(g_weaponLockedNoticeText[0], g_weaponLockedNoticeTextEu, g_weaponLockedNoticeTextEuX, g_languageIndex))), Player_GetPlayerIndex(g_playerViewRenderContext, player),
#line 55
                          g_chargedAlternateFirstMessageDuration);
        }
    }
    return ammo;
}

void Weaponai_TryEnterChargedAlternateMode(LevelActor *actor, WeaponFireState *fireState) {
    char *player;
    s32 action;
    s32 *pos;
    s32 type;

    player = ((char *)(actor->behavior.animation));
#line 68
    action = g_weaponActionRecords[((SharedPlayer *)(player))->actionState].action;
    if (Player_HasAmmoForMode(player, ((SharedPlayer *)(player))->selectedWeapon) == 0) {
        ((SharedPlayer *)(player))->requestedWeapon = Weaponai_FindNextUsableWeapon(player);
    }
    if (((uintptr_t)(((SharedPlayer *)(player))->view))!= 0) {
#line 73
        pos = (s32 *)(&((GameplayCamera *)(((SharedPlayer *)(player))->view))->position);
#line 74
    } else {
        pos = (s32 *)&((SharedPlayer *)(player))->actor.position0;
    }
    if ((((SharedPlayer *)(player))->actionFlags & 0x4000) && can_fire(player) && (type = fireState->mode) == 1) {
        fireState->mode = 2;
        if (((SharedPlayer *)(player))->ammo[1] >= 50) {
            {
                /* the three position words are f32 bits: the callee takes them as one CVector3 in XMM registers. */
                CVector3 soundPosition;
                __builtin_memcpy(&soundPosition, pos, sizeof(soundPosition));
                G_SoundAt(2851, soundPosition, ((s32)(player)));
            }
#line 81
            Actor_RequestActorState(actor, fireState, 5);
        } else {
            G_SoundFlat(3405);
            if (((uintptr_t)(((SharedPlayer *)(player))->view))!= 0) {
#line 85
                Gsky_PostTargetedScreenMessage(&((Shared_MenuData *)g_playerViewRenderContext)->object, ((void *)(((SharedPlayer *)(player))->view)), ((void *)(RW_LOCALIZED_TEXT(g_weaponLockedNoticeText[0], g_weaponLockedNoticeTextEu, g_weaponLockedNoticeTextEuX, (u8)g_playerViewRenderContext[6153]))),
#line 86
                              Player_GetPlayerIndex(g_playerViewRenderContext, player), g_chargedAlternateSecondMessageDuration);
            }
            fireState->mode = type;
        }
        return;
    }
    if (Weaponai_TryRequestFiringState(actor, fireState) == 0) {
        if (!(actor->flags & 0x400)) {
            Actor_RequestActorState(actor, fireState, action);
        }
        return;
    }
    fireState->mode = 1;
    fireState->spinStep = 0.0f;
}
