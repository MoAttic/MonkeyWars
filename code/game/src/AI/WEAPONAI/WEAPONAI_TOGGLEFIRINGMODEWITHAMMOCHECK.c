#include "PORT/GAME_AUDIO.H"
#include "PORT/STORAGE_VIEW.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/LONE/WEAPON_LOCKED_NOTICE_TEXT_EU.H"
#include "COMMON/LONE/WEAPON_LOCKED_NOTICE_TEXT_EU_X.H"
#include "COMMON/LONE/WEAPON_LOCKED_NOTICE_TEXT.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "TYPES.H"
#include "COMMON/MENU_TEXT.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"

/* Runs a weapon's two-shot alternate fire for its holder at 0x1D8: when the holder cannot use the
   alternate mode of its weapon (Player_HasAmmoForMode) a pending switch at 0x13C is cancelled and, if still
   unusable, the holder picks its next weapon at 0x770 through Weaponai_FindNextUsableWeapon; otherwise, while the
   alternate input 0x4000 is held and the weapon can fire (not stunned, and with ammunition in a single
   player game, clicking and showing the empty message when out), mode 1 with a second shot available
   arms mode 2, clicking and showing the unavailable message and falling back to mode 1 when mode 2
   cannot be used, and any other state resets to mode 1; finally, unless Weaponai_TryRequestFiringState handled the
   weapon or the actor has flag 0x400, it fires through Actor_RequestActorState_Damageai with the holder's state's fire
   mode from g_weaponActionRecords. */
#undef g_playerViewRenderContext
extern unsigned char g_playerViewRenderContext[];
#define g_playerViewRenderContext STORAGE_VIEW(g_playerViewRenderContext, char[])
#include "COMMON/MENU_MATCH_GLOBALS.H"

extern int Weaponai_FindNextUsableWeapon(void *);
extern s32 Player_GetProfileAchievementFlag(void *, int);
extern s32 Player_GetPlayerIndex(void *, void *);
extern void Gsky_PostTargetedScreenMessage(void *, void *, void *, s32, f32);
extern s32 Weaponai_TryRequestFiringState(void *, void *);
#if defined(VERSION_DE) || defined(VERSION_US) || defined(VERSION_US_REV1)
#elif defined(VERSION_EU)
#elif defined(VERSION_EU_X)
#endif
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
                          1.0f);
        }
    }
    return ammo;
}
void Weaponai_ToggleFiringModeWithAmmoCheck(LevelActor *actor, WeaponFireState *fireState) {
    char *player;
    s32 action;
    player = ((char *)(actor->behavior.animation));
#line 64
    action = g_weaponActionRecords[((SharedPlayer *)(player))->actionState].action;
    if (Player_HasAmmoForMode(player, ((SharedPlayer *)(player))->selectedWeapon) == 0) {
        if (fireState->mode != 2) {
            ((SharedPlayer *)(player))->requestedWeapon = Weaponai_FindNextUsableWeapon(player);
            return;
        }
        fireState->mode = 1;
        if (Player_HasAmmoForMode(player, ((SharedPlayer *)(player))->selectedWeapon) == 0) {
            ((SharedPlayer *)(player))->requestedWeapon = Weaponai_FindNextUsableWeapon(player);
            return;
        }
    }
    if ((((SharedPlayer *)(player))->actionFlags & 0x4000) && can_fire(player)) {
        if (fireState->mode == 1 && can_fire(player)) {
            fireState->mode = 2;
            if (Player_HasAmmoForMode(player, ((SharedPlayer *)(player))->selectedWeapon) == 0) {
                G_SoundFlat(3405);
                if (((uintptr_t)(((SharedPlayer *)(player))->view))!= 0) {
#line 82
                    Gsky_PostTargetedScreenMessage((&((Shared_MenuData *)g_playerViewRenderContext)->object), ((void *)(((SharedPlayer *)(player))->view)), ((void *)(RW_LOCALIZED_TEXT(g_weaponLockedNoticeText[0], g_weaponLockedNoticeTextEu, g_weaponLockedNoticeTextEuX, (u8)g_playerViewRenderContext[6153]))),
#line 83
                                  Player_GetPlayerIndex(g_playerViewRenderContext, player), 1.0f);
                }
                fireState->mode = 1;
            }
        } else {
            fireState->mode = 1;
        }
    }
    if (Weaponai_TryRequestFiringState(actor, fireState) == 0 && !(actor->flags & 0x400)) {
        Actor_RequestActorState(actor, fireState, action);
    }
}
