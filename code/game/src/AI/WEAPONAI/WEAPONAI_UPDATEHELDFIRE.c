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
extern s32 Player_GetProfileAchievementFlag(void *, s32);
extern s32 Player_GetPlayerIndex(void *, void *);
extern CCameraText *Gsky_PostTargetedScreenMessage(void *, void *, u8 *, intptr_t, f32);
extern s32 Weaponai_TryRequestFiringState(void *, void *);

#if defined(VERSION_EU_X)
extern void Playerai_ToggleForceMarkerEuropean(void *, s32);

#else
#endif
static inline s32 can_fire(char *player, f32 *scale) {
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
#line 60
#if defined(VERSION_EU)
            Gsky_PostTargetedScreenMessage(g_gameSession.players, ((SharedPlayer *)(player))->view, ((g_weaponLockedNoticeTextEu)[g_languageIndex]), Player_GetPlayerIndex(&g_gameSession.menu[0], player),
#elif defined(VERSION_EU_X)
            Gsky_PostTargetedScreenMessage(g_gameSession.players, ((SharedPlayer *)(player))->view, ((g_weaponLockedNoticeTextEuX)[g_languageIndex]), Player_GetPlayerIndex(&g_gameSession.menu[0], player),
#else
            Gsky_PostTargetedScreenMessage(g_gameSession.players, ((void *)(((SharedPlayer *)(void *)(player))->view)), ((u8 *)(g_weaponLockedNoticeText)), Player_GetPlayerIndex(&g_gameSession.menu[0], player),
#line 66
#endif
                          *scale);
        }
    }
    return ammo;
}

void Weaponai_UpdateForceMarkerTrigger(LevelActor *actor, struct Dest *attack) {
    char *player;
    s32 action;

    player = ((char *)(actor->behavior.animation));
#line 78
    action = g_weaponActionRecords[((SharedPlayer *)(void *)(player))->actionState].action;
    if (Player_HasAmmoForMode(player, ((SharedPlayer *)(void *)(player))->selectedWeapon) == 0) {
        ((SharedPlayer *)(void *)(player))->requestedWeapon = (s16)Weaponai_FindNextUsableWeapon(player);
    }
    if (((u32)((SharedPlayer *)(void *)(player))->inputFlags & 0x4000u) && can_fire(player, &k_forceMarkerLockedNoticeScale)) {
        attack->triggered = 1;
        if ((u32)((SharedPlayer *)(void *)(player))->actionFlags & 0x2000u) {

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
                G_SoundAt(1120, state->actor.position0, -1);
            }
            if (state->selectedWeapon == 3 && can_fire((char *)state, &k_heldFireLockedNoticeScale) != 0 && state->weapon.behavior.fireMode == 2) {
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
