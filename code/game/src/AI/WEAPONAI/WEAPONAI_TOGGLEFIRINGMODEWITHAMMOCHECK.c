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
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/GAME_SESSION.H"
#include "AI/WEAPONAI/WEAPONAI_TOGGLEFIRINGMODEWITHAMMOCHECK.H"
#include "WEAPONS/ALTERNATE_FIRE.H"

extern int Weaponai_FindNextUsableWeapon(void *);
extern s32 Weaponai_TryRequestFiringState(void *, void *);
#if defined(VERSION_DE) || defined(VERSION_US) || defined(VERSION_US_REV1)
#elif defined(VERSION_EU)
#elif defined(VERSION_EU_X)
#endif
void Weaponai_ToggleFiringModeWithAmmoCheck(LevelActor *actor, struct Dest *fireState) {
    SharedPlayer *player;
    s32 action;
    player = (SharedPlayer *)(actor->behavior.animation);
#line 64
    action = g_weaponActionRecords[player->actionState].action;
    if (Player_HasAmmoForMode(player, player->selectedWeapon) == 0) {
        if (fireState->fireMode != 2) {
            player->requestedWeapon = (s16)Weaponai_FindNextUsableWeapon(player);
            return;
        }
        fireState->fireMode = 1;
        if (Player_HasAmmoForMode(player, player->selectedWeapon) == 0) {
            player->requestedWeapon = (s16)Weaponai_FindNextUsableWeapon(player);
            return;
        }
    }
    if (((u32)player->actionFlags & 0x4000u) && Weapon_MayFireAlternate(player, 1.0f)) {
        if (fireState->fireMode == 1 && Weapon_MayFireAlternate(player, 1.0f)) {
            fireState->fireMode = 2;
            if (Player_HasAmmoForMode(player, player->selectedWeapon) == 0) {
                G_SoundFlat(3405);
                if (((uintptr_t)(player->view))!= 0) {
#line 82
                    Gsky_PostTargetedScreenMessage((g_gameSession.players), ((void *)(player->view)), ((void *)(RW_LOCALIZED_TEXT(g_weaponLockedNoticeText, g_weaponLockedNoticeTextEu, g_weaponLockedNoticeTextEuX, (u8)&g_gameSession.menu[0][6153]))),
#line 83
                                  Player_GetPlayerIndex(&g_gameSession.menu[0], player), 1.0f);
                }
                fireState->fireMode = 1;
            }
        } else {
            fireState->fireMode = 1;
        }
    }
    if (Weaponai_TryRequestFiringState(actor, fireState) == 0 && !((u32)actor->flags & 0x400u)) {
        Actor_RequestActorState(actor, fireState, action);
    }
}
