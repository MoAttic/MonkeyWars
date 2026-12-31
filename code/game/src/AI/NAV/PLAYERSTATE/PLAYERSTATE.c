#include <math.h>
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "PORT/MATCH_ROLES.H"
#include "COMMON/GAME_SESSION.H"
#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"

#include "COMMON/BALLISTICPARAMS.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/TRIPLE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "TYPES.H"
#include "stddef.h"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "AI/NAV/PLAYERSTATE/PLAYERSTATE.H"
s32 Scaled_SetBehaviourState(void *, s32);
s32 Scaled_MatchesBehaviorStateFilter(void *);
s32 Scaled_IsBehaviorStateEight(void *);
f32 Scaled_GetScaledAggression(void *);
s32 Nav_ShouldSeekUnclaimedTeamMarker(void *);
s32 Nav_GetWeaponPickupGoalClass(void *);
short Playerai_GetWeaponClassId(void *, int);
short Playerai_GetWeaponAmmo(void *, int);
s32 Player_GetMaxHealth(void *);

/* How full the held weapon is. A weapon that counts no ammo is always full. */
static f32 Nav_HeldAmmoPercent(AiController *controller) {
    SharedPlayer *player = controller->player;
    const s32 ammoCount = Playerai_GetWeaponAmmo(player, player->selectedWeapon);
    const s32 ammoType = Playerai_GetWeaponClassId(player, player->selectedWeapon);
    const s32 capacity = Player_GetAmmoCapacity(player, ammoType);

    if (capacity != 0 && ammoCount != -1) {
        return (f32)ammoCount / (f32)capacity * 100.0f;
    }
    return 100.0f;
}

/* The state a running capture asks for, or -1. */
static s32 Nav_CaptureState(const AiController *controller) {
    const SharedPlayer *carrier = Playerai_FindPlayerWithMarker((char *)g_gameSession.menu);

    if (carrier == 0 || !G_CaptureRuns()) {
        return -1;
    }
    if (carrier == ((const SharedPlayer *)(controller->player))) {
        return 10;
    }
    return ((uintptr_t)(controller->target)) != 0 ? 1 : -1;
}

/* A monkey of Frag Tag flees while the flip timer runs and hunts otherwise. */
static void Nav_SelectMonkeyState(AiController *controller) {
    if (g_gameSettings.counters.m_FragTagFlipTimer <= 0) {
        Scaled_SetBehaviourState(controller, 11);
        return;
    }
    if (controller->state != 2) {
        Scaled_SetBehaviourState(controller, 2);
        controller->behaviorStateWordB = controller->behaviorStateWordA = 1;
    }
}

/* The heavy weapon states with no rounds left of any kind. */
static bool Nav_IsStarved(const AiController *controller) {
    const SharedPlayer *player = controller->player;
    const s32 state = controller->state;
    const bool heavy = state == 3 || state == 4 || state == 13;
    const bool dry = player->ammo[0] < 10 && player->ammo[1] < 10;

    return heavy && dry && player->ammo[2] <= 0;
}

/* The pickup goal that short supplies ask for, or -1. */
static s32 Nav_SupplyGoal(AiController *controller, f32 healthPercent, s32 healthThreshold, f32 ammoPercent) {
    if (Scaled_IsBehaviorStateEight(controller) == 0 && healthPercent < (f32)healthThreshold) {
        return 1;
    }
    if (Scaled_IsBehaviorStateEight(controller) == 0 && ammoPercent < 10.0f) {
        return Nav_GetWeaponPickupGoalClass(controller);
    }
    return Nav_IsStarved(controller) ? 4 : -1;
}

static void Nav_EngageTarget(AiController *controller) {
    const SharedPlayer *player = controller->player;
    const bool specialist = player->record->controlMode != 0 && player->record->character == 12;

    Scaled_SetBehaviourState(controller, specialist ? 13 : 1);
}

/* With supplies in hand: take a team marker, stop restocking or engage the target. */
static void Nav_SelectFightState(AiController *controller, f32 healthPercent, s32 healthThreshold, f32 ammoPercent) {
    if (Scaled_MatchesBehaviorStateFilter(controller) != 0 && ((uintptr_t)(controller->target)) == 0) {
        Scaled_SetBehaviourState(controller, 2);
        return;
    }
    if (Nav_ShouldSeekUnclaimedTeamMarker(controller) != 0 && controller->state != 9) {
        if (controller->state == 1 || controller->state == 2) {
            Scaled_SetBehaviourState(controller, 9);
        }
    } else if (Scaled_IsBehaviorStateEight(controller) != 0 && (f32)healthThreshold < healthPercent && 10.0f < ammoPercent) {
        Scaled_SetBehaviourState(controller, 2);
    } else if (Scaled_MatchesBehaviorStateFilter(controller) == 0 && Scaled_IsBehaviorStateEight(controller) == 0 && ((uintptr_t)(controller->target)) != 0) {
        Nav_EngageTarget(controller);
    }
}

/* Choose the next AI state from game objectives, supplies and the current target. */
s32 Nav_SelectPlayerState(AiController *controller) {
    const s32 health = (s32)(floorf((f32)((SharedPlayer *)controller->player)->health / 256.0f)); /* health is 24.8 fixed point */
    const s32 maxHealth = Player_GetMaxHealth(((void *)(controller->player))) / 256;
    const f32 healthPercent = (f32)health / (f32)maxHealth * 100.0f;
    const f32 ammoPercent = Nav_HeldAmmoPercent(controller);
    const s32 captureState = Nav_CaptureState(controller);

    if (captureState != -1) {
        Scaled_SetBehaviourState(controller, captureState);
        return 1;
    }
    if (G_IsMonkey(((SharedPlayer *)controller->player)->record)) {
        Nav_SelectMonkeyState(controller);
        return 1;
    }
    s32 healthThreshold = (s32)((1.0f - Scaled_GetScaledAggression(controller)) * 80.0f);
    if (g_gameSettings.counters.enabled != 0 && ((SharedPlayer *)controller->player)->record->controlMode != 0) {
        healthThreshold = 0;
    }
    const s32 goal = Nav_SupplyGoal(controller, healthPercent, healthThreshold, ammoPercent);
    if (goal != -1) {
        controller->routeState = goal;
        Scaled_SetBehaviourState(controller, 8);
        return 1;
    }
    Nav_SelectFightState(controller, healthPercent, healthThreshold, ammoPercent);
    return 1;
}
