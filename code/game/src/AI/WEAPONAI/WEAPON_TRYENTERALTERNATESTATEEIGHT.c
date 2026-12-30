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
#include "WEAPONS/ALTERNATE_FIRE.H"

/* Starts a player's action: when the current action is not allowed the idle state is refreshed; a player
 * flagged 0x4000 with no cooldown, no lock and the ammo option enabled checks its weapon's ammo, playing sound
 * 0xD4D and reporting the empty weapon when it is out, and takes action 8 when it may fire; otherwise the
 * default action for the player's state is started unless Weaponai_TryRequestFiringState handled the request or the actor is
 * flagged 0x400. */

#if defined(VERSION_EU) || defined(VERSION_EU_X)

#else
#endif



extern int Weaponai_FindNextUsableWeapon(void *);
extern s32 Weaponai_TryRequestFiringState(void *, void *);

void Weaponai_TryEnterAlternateStateEight(LevelActor *actor, struct Dest *attack) {
    SharedPlayer *player;
    s32 action;

    player = (SharedPlayer *)(actor->behavior.animation);
#line 69
    action = g_weaponActionRecords[player->actionState].action;
    if (Player_HasAmmoForMode(player, player->selectedWeapon) == 0) {
        player->requestedWeapon = (s16)Weaponai_FindNextUsableWeapon(player);
        return;
    }
    if (((u32)player->actionFlags & 0x4000u) && Weapon_MayFireAlternate(player, g_alternateStateEightMessageDuration)) {
        Actor_RequestActorState(actor, attack, 8);
        return;
    }
    if (Weaponai_TryRequestFiringState(actor, attack) == 0 && !((u32)actor->flags & 0x400u)) {
        Actor_RequestActorState(actor, attack, action);
    }
}
