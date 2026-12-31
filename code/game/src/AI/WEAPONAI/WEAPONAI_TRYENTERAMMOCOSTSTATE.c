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
#include "AI/WEAPONAI/WEAPONAI_TRYENTERAMMOCOSTSTATE.H"

/* Starts a player's secondary action: sets the request type to 1, refreshes the idle state when the current
 * action is not allowed, and when the player is flagged 0x4000, may fire and holds a charge either releases
 * a charged shot (sound 0x42E at the player, action 0xB) once charged past 24 or reports the empty weapon;
 * otherwise the default action for the player's state is started unless Weaponai_TryRequestFiringState handled the request
 * or the actor is flagged 0x400. Adapted from Weaponai_TryEnterAlternateStateEight with the same static fire check. */
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#endif



#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/GAME_SESSION.H"
#include "WEAPONS/ALTERNATE_FIRE.H"

extern int Weaponai_FindNextUsableWeapon(void *);
#line 32
extern s32 Weaponai_TryRequestFiringState(void *, void *);

void Weaponai_TryEnterAmmoCostState(LevelActor *actor, struct Dest *fireState) {
    SharedPlayer *player;
    s32 action;

    player = (SharedPlayer *)(actor->behavior.animation);
#line 64
    action = g_weaponActionRecords[player->actionState].action;
    fireState->fireMode = 1;
    if (Player_HasAmmoForMode(player, player->selectedWeapon) == 0) {
        player->requestedWeapon = (s16)Weaponai_FindNextUsableWeapon(player);
        return;
    }
    if (((u32)player->inputFlags & 0x4000u) &&Weapon_MayFireAlternate(player, g_ammoCostFirstMessageDuration) && player->health != 0) {
        if (player->ammo[0] >= 25) {
            {
                /* the three position words are f32 bits: the callee takes them as one CVector3 in XMM registers. */
                CVector3 soundPosition;
                __builtin_memcpy(&soundPosition, &player->actor.position0, sizeof(soundPosition));
                G_SoundShot(1070, soundPosition, -1, player);
            }
#line 74
            Actor_RequestActorState(actor, fireState, 11);
        } else if ((u32)player->actionFlags & 0x4000u) {
            G_SoundFlat(3405);
            if (((uintptr_t)(player->view))!= 0) {
#line 78
                Gsky_PostTargetedScreenMessage(g_gameSession.players, ((void *)(player->view)), ((void *)(RW_LOCALIZED_TEXT(g_weaponLockedNoticeText, g_weaponLockedNoticeTextEu, g_weaponLockedNoticeTextEuX, (u8)&g_gameSession.menu[0][6153]))),
#line 79
                              Player_GetPlayerIndex(&g_gameSession.menu[0], player), g_ammoCostSecondMessageDuration);
            }
        }
        return;
    }
    if (Weaponai_TryRequestFiringState(actor, fireState) == 0 && !((u32)actor->flags & 0x400u)) {
        Actor_RequestActorState(actor, fireState, action);
    }
}
