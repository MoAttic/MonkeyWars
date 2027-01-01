#include <math.h>
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/WORLD.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "stddef.h"
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/BALLISTICPARAMS.H"
#include "COMMON/OBJ.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/TRIPLE.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "WEAPONS/WEAPON_RACK.H"
#include "AI/PLAYER/PLAYERAI_COMPUTEAIMROTATION.H"

s32 Cbarrel_TestTargetEyeObstruction(void *, void *, void *);
/* Whether the target is a player whose view reports an active shield. A definition of a player's body does not make a
 * player: a chicken wears one and is a bare actor with no view behind it. */
static inline s32 Weapons_TargetShielded(const LevelActor *target) {
    if (target->kind != 1 || !((u32)target->flags & 0x300000u)) {
        return 0;
    }
    const GameplayCamera *view = ((const SharedPlayer *)target)->view;
    return view != NULL && view->messageList.list.count != 0;
}
/* Whether a unit that is a player can be locked by weapon eighteen. */
static s32 can_lock_marked_player(SharedPlayer *attacker, LevelActor *target) {
    if (!((u32)((struct ActorDefinitionFlagsView *)(target->definition))->flags & 0x20u)) {
        return 0;
    }
    switch (target->behavior.state) {
    case 18:
    case 38:
        return 0;
    default:
        break;
    }
    if (target->behavior.health == 0 || Weapons_TargetShielded(target)) {
        return 0;
    }
    return Cbarrel_TestTargetEyeObstruction(attacker, &attacker->actor.behavior, target) == 0;
}

/* Whether a living target of kind one can be locked by weapon eighteen. */
static s32 can_lock_marked_enemy(SharedPlayer *attacker, LevelActor *target) {
    if (!((u32)((struct ActorDefinitionFlagsView *)(target->definition))->flags & 0x2400u)) {
        return 0;
    }
    switch (target->behavior.state) {
    case 33:
    case 52:
    case 60:
    case 61:
        return 0;
    default:
        break;
    }
    if (target->behavior.health == 0) {
        return 0;
    }
    return Cbarrel_TestTargetEyeObstruction(attacker, &attacker->actor.behavior, target) == 0;
}

/* Whether any weapon can lock the target, by the kind of its definition. */
static s32 can_lock_kind(SharedPlayer *attacker, LevelActor *target) {
    switch (((struct ActorDefinitionFlagsView *)(target->definition))->kind) {
    case 4:
        if (target->behavior.health == 0) {
            return 0;
        }
        return Cbarrel_TestTargetEyeObstruction(attacker, &attacker->actor.behavior, target) == 0;
    case 11:
        if (target->behavior.state == 38 || target->behavior.state == 18) {
            return 0;
        }
        return target->behavior.health != 0 && !Weapons_TargetShielded(target);
    default:
        return 0;
    }
}

/* Checks whether the player's current weapon can lock onto the target. Kind 0 and 7 targets never lock. */
s32 Playerai_CanLockTarget(SharedPlayer *attacker, LevelActor *target) {
    if (attacker->selectedWeapon == 18) {
        if ((u32)target->flags & 0x300000u) {
            return can_lock_marked_player(attacker, target);
        }
        if (((struct ActorDefinitionFlagsView *)(target->definition))->kind == 1) {
            return can_lock_marked_enemy(attacker, target);
        }
    }
    return can_lock_kind(attacker, target);
}

#include "ENGINE/INSTANCE/GOBJINST_GETACTOROFFSETPOSITIONANDMODEL.H"
extern void Graphu64_CrossVectors(CVector3 *, CVector3 *, CVector3 *);
extern CQuatern Gobjinst_BuildActorAimQuaternion(char *);
extern void MultiplyQuaternions(void *, void *, void *);

/* The nearest target to the line of fire found so far. */
struct AimSearch {
    CVector3 origin;
    CVector3 forward;
    CVector3 position;
    CVector3 direction;
    SharedPlayer *best;
    f32 threshold;
};

/* Keeps a lockable target that lies closer to the line of fire than the best so far. */
static void consider_target(const SharedPlayer *player, SharedPlayer *other, f32 scale, struct AimSearch *search) {
    CVector3 candidate;
    CVector3 direction;

    if (player->selectedWeapon == 18) {
        candidate = other->actor.behavior.attachmentPosition;
    } else {
        candidate = other->actor.position0;
        candidate.y += other->actor.eyeHeight;
        candidate.y += Gobjinst_GetActorHeight(other) * scale;
    }
    Graphu64_SubtractVectors(&direction, &candidate, &search->origin);
    Graphu64_NormalizeVec3(&direction.x);
    const f32 dot =
        search->forward.x * direction.x + search->forward.y * direction.y + search->forward.z * direction.z;
    if (search->threshold < dot) {
        search->threshold = dot;
        search->position = candidate;
        search->direction = direction;
        search->best = other;
    }
}

/* Looks over the other players of a shared match, then over the registered targets of the level. */
static void search_targets(SharedPlayer *player, struct AimSearch *search) {
    if (g_gameSettings.local) {
        for (SharedPlayer *other = (SharedPlayer *)g_transientPlayerList; other; other = (SharedPlayer *)other->next) {
            if (Playerai_CanLockTarget(player, &other->actor) && other != player) {
                consider_target(player, other, g_playerAimPrimaryTurnScale, search);
            }
        }
    }
    const s32 count = g_world.registeredCount;
    for (s32 i = 0; i < count; i++) {
        SharedPlayer *const other = (SharedPlayer *)(g_world.registered[i]);
        if (Playerai_CanLockTarget(player, &other->actor)) {
            consider_target(player, other, g_playerAimSecondaryTurnScale, search);
        }
    }
}

/* The turn from the facing of the player part of the way to its target. */
static CQuatern turn_toward(SharedPlayer *player, const struct AimSearch *search, f32 angle) {
    CVector3 axis;
    CVector3 forward = search->forward;
    CVector3 direction = search->direction;
    CQuatern correction;
    CQuatern result;

    Graphu64_CrossVectors(&axis, &forward, &direction);
    Graphu64_NormalizeVec3(&axis.x);
    const f32 scale = g_playerAimFallbackTurnScale;
    f32 turn = Graphu64_ArcCos(search->threshold);
    const f32 amount = sqrtf(sqrtf(fmaxf(g_playerAimTurnRootBase - turn / (angle * scale), 0.0f)));
    turn *= amount;
    turn *= scale;
    const f32 sine = sinf(turn);
    correction.x = axis.x * sine;
    correction.y = axis.y * sine;
    correction.z = axis.z * sine;
    g_turretAimSine = sine;
    correction.w = cosf(turn);
    CQuatern facing = Gobjinst_BuildActorAimQuaternion((char *)player);
    MultiplyQuaternions(&result, &facing, &correction);
    return result;
}

CQuatern Playerai_ComputeAimRotation(SharedPlayer *player, SharedPlayer **target,
                            CVector3 *targetPosition)
{
    struct AimSearch search = {0};
    CQuatern result = {0};
    f32 angle = 0.0f;

    result.w = g_playerAimDefaultRotationW;
    if (player->selectedWeapon != -1) {
        angle = Weapon_Info(player, player->selectedWeapon)->angle;
    }
    search.threshold = cosf(angle * g_playerAimConeAngleScale);
    if (angle != 0.0f) {
        const CVector3 unit = {.x = 0.0f, .y = 0.0f, .z = g_playerAimForwardDistance};
        Gobjinst_TransformVectorByActorAim(&search.forward, player, unit);
        search.origin = player->actor.position0;
        search.origin.y += Playerai_GetObjectOwnerHeight(player);
        search_targets(player, &search);
    }
    *target = search.best;
    *targetPosition = search.position;
    if (search.best) {
        result = turn_toward(player, &search, angle);
    }
    return result;
}
