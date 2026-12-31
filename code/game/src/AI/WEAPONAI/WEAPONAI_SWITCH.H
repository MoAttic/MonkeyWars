#ifndef WEAPONAI_SWITCH_H
#define WEAPONAI_SWITCH_H

/* The weapon change shared by every state that brings out the requested weapon. A unit includes this after the game
 * declarations it needs. */

#include "COMMON/CHANNEL.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/WORLD.H"
#include "WEAPONS/PLAYERRECAT1450V1.H"
#include "WEAPONS/WEAPON_RACK.H"

extern s32 g_gameLoopFrameCount;

static inline void Weaponai_MarkSwitchGroup(SharedPlayer *player, s16 weapon) {
    if (Weapon_IsPrimarySwitchGroup(weapon) != 0) {
        player->weaponChanged = 1;
    } else if (Weapon_IsSecondarySwitchGroup(weapon) != 0) {
        player->secondaryChanged = 1;
    } else if (Weapon_IsSpecialSwitchGroup(weapon) != 0) {
        player->specialChanged = 1;
    }
}

/* Binds the requested weapon, names it on the player's screen and clears the charge of the state it replaces. Outside
 * the match mode a request for the weapon already held changes nothing. */
static inline void Weaponai_SwitchToRequestedWeapon(LevelActor *actor, SharedPlayer *player, struct Dest *fireState) {
    const s16 next = player->requestedWeapon;

    if (player->selectedWeapon == next && g_world.mode == 4) {
        return;
    }
    Weaponai_MarkSwitchGroup(player, next);
    player->selectedWeapon = next;
    Weapon_Bind(player, fireState);
    void *owner = player->view;
    if (owner != 0 && (u32)g_gameLoopFrameCount >= 5U) {
        Camera_PostScreenMessage(g_gameSession.players, owner, Weapon_Title(player));
    }
    fireState->pitch = 0;
    fireState->charge = 0;
    actor->team = 0;
    fireState->chargeReserve = 0;
}

#endif
