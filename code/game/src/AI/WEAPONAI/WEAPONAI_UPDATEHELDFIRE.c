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
extern CCameraText *Gsky_PostTargetedScreenMessage(void *, void *, u8 *, s32, f32);
extern s32 Weaponai_TryRequestFiringState(void *, void *);

#if defined(VERSION_EU_X)
extern void Playerai_ToggleForceMarkerEuropean(void *, s32);

#else
#endif
static inline s32 can_fire(char *player, f32 *scale) {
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
    ammo = Player_GetProfileAchievementFlag(&g_localPlayerProfiles[((SharedPlayer *)(player))->playerIndex], ((SharedPlayer *)(player))->selectedWeapon);
    if (ammo == 0) {
        G_SoundFlat(3405);
        if (((uintptr_t)(((SharedPlayer *)(player))->view))!= 0) {
#line 60
#if defined(VERSION_EU)
            Gsky_PostTargetedScreenMessage(&g_frontendScreenStatus, ((SharedPlayer *)(player))->view, ((g_weaponLockedNoticeTextEu)[g_languageIndex]), Player_GetPlayerIndex(&g_gameSession.menu[0], player),
#elif defined(VERSION_EU_X)
            Gsky_PostTargetedScreenMessage(&g_frontendScreenStatus, ((SharedPlayer *)(player))->view, ((g_weaponLockedNoticeTextEuX)[g_languageIndex]), Player_GetPlayerIndex(&g_gameSession.menu[0], player),
#else
            Gsky_PostTargetedScreenMessage(&g_frontendScreenStatus, ((void *)(((SharedPlayer *)(player))->view)), ((u8 *)(g_weaponLockedNoticeText)), Player_GetPlayerIndex(&g_gameSession.menu[0], player),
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
    action = g_weaponActionRecords[((SharedPlayer *)(player))->actionState].action;
    if (Player_HasAmmoForMode(player, ((SharedPlayer *)(player))->selectedWeapon) == 0) {
        ((SharedPlayer *)(player))->requestedWeapon = Weaponai_FindNextUsableWeapon(player);
    }
    if ((((SharedPlayer *)(player))->inputFlags & 0x4000) && can_fire(player, &k_forceMarkerLockedNoticeScale)) {
        attack->triggered = 1;
        if (((SharedPlayer *)(player))->actionFlags & 0x2000) {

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
    if (Weaponai_TryRequestFiringState(actor, attack) == 0 && !(actor->flags & 0x400)) {
        Actor_RequestActorState(actor, attack, action);
    }
}
/* k_forceMarkerLockedNoticeScale and k_heldFireLockedNoticeScale are the two message-duration floats of this unit's literal pool. */
typedef struct HeldPlayerState {
    u8 pad0[8];
    CVector3 position;
    u8 pad14[0x594 - 0x14];
    s32 mode594;
    u8 pad598[0x5F4 - 0x598];
    s16 window5F4;
    s16 window5F6;
    s16 charge5F8;
    u8 pad5FA[0x62E - 0x5FA];
    s16 mode;
    u8 pad630[0x6AC - 0x630];
    s32 buttons;
    u8 pad6B0[0x788 - 0x6B0];
    s32 handled788;
    s32 handled78C;
} HeldPlayerState;

void Weaponai_UpdateHeldFire(LevelActor *actor, struct Dest *attack) {
    HeldPlayerState *state;
    s32 finished;
    state = ((HeldPlayerState *)(actor->behavior.animation));
#line 135
    if (attack->busy != 0) {
        if (state->mode == 4 || state->mode == 14 || state->mode == 15) {
            goto no;
        }
        if (state->mode == 10) {
            if (!(state->buttons & 0x4000)) goto no;
            if (state->charge5F8 == 0) goto no;
            goto yes;
        } else if (state->mode == 3) {
            if ((state->buttons & 0x6000) != 0x6000) goto no;
            if (state->window5F4 == 0) goto no;
            if (state->window5F6 != 0) goto yes;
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
            if (state->mode == 5) {
                Playerai_StopSecondaryAttachedSound(state);
                G_SoundAt(1120, state->position, -1);
            }
            if (state->mode == 3 && can_fire((char *)state, &k_heldFireLockedNoticeScale) != 0 && state->mode594 == 2) {
                Actor_RequestActorState(actor, attack, 11);
                Playerai_BeginHeldAlternateFire(state);
            } else {
                Actor_RequestActorState(actor, attack, 2);
            }
        }
        state->handled788 = 1;
        state->handled78C = 0;
    }
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
