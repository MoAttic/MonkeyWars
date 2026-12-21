#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/GAME_SESSION.H"
#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"

#include "COMMON/BALLISTICPARAMS.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/TRIPLE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "TYPES.H"
#include "stddef.h"
s32 Scaled_SetBehaviourState(void *, s32);
s32 Scaled_MatchesBehaviorStateFilter(void *);
s32 Scaled_IsBehaviorStateEight(void *);
f32 Scaled_GetScaledAggression(void *);
s32 Nav_ShouldSeekUnclaimedTeamMarker(void *);
s32 Nav_GetWeaponPickupGoalClass(void *);
short Playerai_GetWeaponClassId(void *, int);
short Playerai_GetWeaponAmmo(void *, int);
s32 Player_GetMaxHealth(void *);
s32 Player_GetAmmoCapacity(void *, s32);
extern CGameStatus g_matchRoundCounters;

/* Choose the next AI state from game objectives, supplies and the current target. */
s32 Nav_SelectPlayerState(AiController *controller) {
    s32 nextState;
    s32 health;
    s32 maxHealth;
    s32 ammoCount;
    s32 capacity;
    s32 ammoType;
    s32 healthThreshold;
    s32 state;
    f32 healthPercent;
    f32 ammoPercent;
    s32 ammo0;
    s32 ammo1;
    s32 ammo2;
    Player *carrier;
    CGameStatus *gameStatus;

    health = ((Shared_ActorView *)controller->player)->health >> 8;
#line 41
    maxHealth = Player_GetMaxHealth(((void *)(controller->player))) >> 8;
#line 42
    healthPercent = (f32)health / (f32)maxHealth * 100.0f;
    ammoCount = Playerai_GetWeaponAmmo(((void *)(controller->player)), ((Shared_ActorView *)controller->player)->selectedAction);
#line 44
    ammoType = Playerai_GetWeaponClassId(((void *)(controller->player)), ((Shared_ActorView *)controller->player)->selectedAction);
#line 45
    capacity = Player_GetAmmoCapacity(((void *)(controller->player)), ammoType);
#line 46
    if (capacity != 0 && ammoCount != -1) {
        ammoPercent = (f32)ammoCount / (f32)capacity * 100.0f;
    } else {
        ammoPercent = 100.0f;
    }
    ammo0 = ((Shared_ActorView *)controller->player)->ammo[0];
#line 52
    ammo1 = ((Shared_ActorView *)controller->player)->ammo[1];
#line 53
    ammo2 = ((Shared_ActorView *)controller->player)->ammo[2];
#line 54
    carrier = Playerai_FindPlayerWithMarker((char *)g_gameSession.menu);
    if (carrier != 0 && g_gameSettings.counters.m_bCTFOn != 0) {
        if (carrier == ((Player *)(controller->player))) {
#line 57
            nextState = 10;
            Scaled_SetBehaviourState(controller, nextState);
            return 1;
        }
        if (((uintptr_t)(controller->target))!= 0) {
#line 62
            nextState = 1;
            Scaled_SetBehaviourState(controller, nextState);
            return 1;
        }
    }
    gameStatus = &g_gameSettings.counters;
    if (gameStatus->m_bFragTagOn != 0 && ((struct AiProfile *)(((Shared_ActorView *)controller->player)->controls))->bonus != 0) {
#line 69
        if (gameStatus->m_FragTagFlipTimer > 0) {
            if (controller->state != 2) {
                Scaled_SetBehaviourState(controller, 2);
                return controller->behaviorStateWordB = controller->behaviorStateWordA = 1;
            }
            return 1;
        }
        nextState = 11;
        Scaled_SetBehaviourState(controller, nextState);
        return 1;
    }
    healthThreshold = (s32)((1.0f - Scaled_GetScaledAggression(controller)) * 80.0f);
    if (g_gameSettings.counters.enabled != 0 && ((struct AiProfile *)(((Shared_ActorView *)controller->player)->controls))->enabled != 0) {
#line 82
        healthThreshold = 0;
    }
    if (Scaled_IsBehaviorStateEight(controller) == 0 && healthPercent < (f32)healthThreshold) {
        controller->routeState = 1;
        nextState = 8;
        Scaled_SetBehaviourState(controller, nextState);
        return 1;
    }
    if (Scaled_IsBehaviorStateEight(controller) == 0 && ammoPercent < 10.0f) {
        controller->routeState = Nav_GetWeaponPickupGoalClass(controller);
        nextState = 8;
        Scaled_SetBehaviourState(controller, nextState);
        return 1;
    }
    state = controller->state;
    if ((state == 3 || state == 4 || state == 13) && ammo0 < 10 && ammo1 < 10 && ammo2 <= 0) {
        controller->routeState = 4;
        nextState = 8;
        Scaled_SetBehaviourState(controller, nextState);
        return 1;
    }
    if (Scaled_MatchesBehaviorStateFilter(controller) != 0 && ((uintptr_t)(controller->target))== 0) {
#line 104
        nextState = 2;
        Scaled_SetBehaviourState(controller, nextState);
        return 1;
    }
    if (Nav_ShouldSeekUnclaimedTeamMarker(controller) != 0 && (state = controller->state) != 9) {
        if (state == 1 || state == 2) {
            nextState = 9;
            Scaled_SetBehaviourState(controller, nextState);
            return 1;
        }
    } else if (Scaled_IsBehaviorStateEight(controller) != 0 && (f32)healthThreshold < healthPercent && 10.0f < ammoPercent) {
        nextState = 2;
        Scaled_SetBehaviourState(controller, nextState);
        return 1;
    } else if (Scaled_MatchesBehaviorStateFilter(controller) == 0 && Scaled_IsBehaviorStateEight(controller) == 0 && ((uintptr_t)(controller->target))!= 0) {
#line 119
        if (((struct AiProfile *)(((Shared_ActorView *)controller->player)->controls))->enabled != 0) {
#line 120
            if (((struct AiProfile *)(((Shared_ActorView *)controller->player)->controls))->character == 12) {
#line 121
                Scaled_SetBehaviourState(controller, 13);
                return 1;
            }
        }
        Scaled_SetBehaviourState(controller, 1);
        return 1;
    }
    return 1;

}
