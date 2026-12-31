#include "COMMON/RUNTIME_GLOBALS.H"
#include "PORT/GAME_AUDIO.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/NAME.H"
#include "COMMON/TRIPLE.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/AIPROFILE.H"
#include "WEAPONS/PLAYERRECAT1450V1.H"
#include "RENDER/PLAYERAI_TOGGLEFORCEMARKER.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "AI/WEAPONAI/WEAPONAI_UPDATEHELDFIRE.H"
#include "WEAPONS/ALTERNATE_FIRE.H"

extern void Playerai_BeginHeldAlternateFire(void *);
/* Runs a player's aiming action: refreshes the idle state when the action is not allowed; while the aim
 * flag 0x4000 is held and the weapon may fire (as in Weaponai_TryEnterAlternateStateEight) the attack enters aiming and, for scoped
 * weapons, zooms in through Playerai_ToggleForceMarker_WeaponaiUpdateheldfire; when aiming stops it zooms back out unless the zoom was already
 * cancelled; then the default action for the player's state starts unless Weaponai_TryRequestFiringState handled the
 * request or the actor is flagged 0x400. Adapted from Weaponai_TryEnterAlternateStateEight with the aiming state.
 */

#if defined(VERSION_EU) || defined(VERSION_EU_X)
extern void *g_weaponLockedNoticeTextEu[];
extern void *g_weaponLockedNoticeTextEuX[];

#else
#endif



extern s32 Weaponai_FindNextUsableWeapon(void *);
extern s32 Weaponai_TryRequestFiringState(void *, void *);

#if defined(VERSION_EU_X)
extern void Playerai_ToggleForceMarkerEuropean(void *, s32);

#else
#endif
void Weaponai_UpdateForceMarkerTrigger(LevelActor *actor, struct Dest *attack) {
    SharedPlayer *player;
    s32 action;

    player = (SharedPlayer *)(actor->behavior.animation);
#line 78
    action = g_weaponActionRecords[player->actionState].action;
    if (Player_HasAmmoForMode(player, player->selectedWeapon) == 0) {
        player->requestedWeapon = (s16)Weaponai_FindNextUsableWeapon(player);
    }
    if (((u32)player->inputFlags & 0x4000u) && Weapon_MayFireAlternate(player, k_forceMarkerLockedNoticeScale)) {
        attack->triggered = 1;
        if ((u32)player->actionFlags & 0x2000u) {

#if defined(VERSION_EU_X)
            Playerai_ToggleForceMarkerEuropean(player, 0);
#else
            Playerai_ToggleForceMarker(player, 0);
#endif

            attack->alternate = 1;
        }
    } else if (attack->triggered != 0) {
        if (attack->alternate == 0) {

#if defined(VERSION_EU_X)
            Playerai_ToggleForceMarkerEuropean(player, 1);
#else
            Playerai_ToggleForceMarker(player, 1);
#endif

        } else {
            attack->alternate = 0;
        }
        attack->triggered = 0;
    }
    if (Weaponai_TryRequestFiringState(actor, attack) == 0 && !((u32)actor->flags & 0x400u)) {
        Actor_RequestActorState(actor, attack, action);
    }
}
/* k_forceMarkerLockedNoticeScale and k_heldFireLockedNoticeScale are the two message-duration floats of this unit's literal pool. */

void Weaponai_UpdateHeldFire(LevelActor *actor, struct Dest *attack) {
    SharedPlayer *state;
    s32 finished;
    state = ((SharedPlayer *)(actor->behavior.animation));
#line 135
    if (attack->busy != 0) {
        if (state->selectedWeapon == 4 || state->selectedWeapon == 14 || state->selectedWeapon == 15) {
            goto no;
        }
        if (state->selectedWeapon == 10) {
            if (!((u32)state->inputFlags & 0x4000u)) goto no;
            if (state->ammo[2] == 0) goto no;
            goto yes;
        } else if (state->selectedWeapon == 3) {
            if (((u32)state->inputFlags & 0x6000u) != 0x6000u) goto no;
            if (state->ammo[0] == 0) goto no;
            if (state->ammo[1] != 0) goto yes;
        no:
            finished = 0;
            goto done;
        yes:
            finished = 1;
        done:;
        } else {
            finished = Weaponai_TryRequestFiringState(actor, attack);
        }
        if (finished != 0) {
            attack->busy = 0;
            attack->old_state = -1;
        } else {
            if (state->selectedWeapon == 5) {
                Playerai_StopSecondaryAttachedSound(state);
                G_SoundShot(1120, state->actor.position0, -1, state);
            }
            if (state->selectedWeapon == 3 && Weapon_MayFireAlternate(state, k_heldFireLockedNoticeScale) != 0 && state->weapon.behavior.fireMode == 2) {
                Actor_RequestActorState(actor, attack, 11);
                Playerai_BeginHeldAlternateFire(state);
            } else {
                Actor_RequestActorState(actor, attack, 2);
            }
        }
        state->icons = 1;
        state->controllerTimer = 0;
    }
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
