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
/* Whether the target's view reports an active shield. */
static inline s32 Weapons_TargetShielded(LevelActor *target) {
    GameplayCamera *view = ((GameplayCamera *)(((SharedPlayer *)target)->view));
#line 22
    if (view == NULL) {
        return 0;
    }
    return view->messageList.list.count != 0;
}
/* Checks whether the player's current weapon can lock onto the target. Kind 0 and 7 targets never lock. */
s32 Playerai_CanLockTarget(SharedPlayer *attacker, LevelActor *target) {
    s16 weapon;
    s8 mode;
    s32 canLock;

    weapon = attacker->selectedWeapon;
    if (weapon == 18) {
        if ((u32)target->flags & 0x300000u) {
            if (!((u32)((struct ActorDefinitionFlagsView *)(target->definition))->flags & 0x20u)) {
#line 37
                return 0;
            }
            mode = target->behavior.state;
            if (mode == 38 || mode == weapon || target->behavior.health == 0) {
                return 0;
            }
            if (!Weapons_TargetShielded(target)) {
                return Cbarrel_TestTargetEyeObstruction(attacker, &attacker->actor.behavior, target) == 0;
            }
            return 0;
        }
        if (((struct ActorDefinitionFlagsView *)(target->definition))->kind == 1) {
#line 49
            if (!((u32)((struct ActorDefinitionFlagsView *)(target->definition))->flags & 0x2400u)) {
#line 50
                return 0;
            }
            mode = target->behavior.state;
            if (mode == 33 || mode == 52 || mode == 60 || mode == 61) {
                return 0;
            }
            if (target->behavior.health != 0) {
                return Cbarrel_TestTargetEyeObstruction(attacker, &attacker->actor.behavior, target) == 0;
            }
            return 0;
        }
    }
    switch (((struct ActorDefinitionFlagsView *)(target->definition))->kind) {
#line 63
    case 4:
        if (target->behavior.health != 0) {
            return Cbarrel_TestTargetEyeObstruction(attacker, &attacker->actor.behavior, target) == 0;
        }
        return 0;
    case 0:
    case 7:
        return 0;
    case 11:
        canLock = 0;
        mode = target->behavior.state;
        if (mode != 38 && mode != 18 && target->behavior.health != 0 && !Weapons_TargetShielded(target)) {
            canLock = 1;
        }
        return canLock;
    default:
        break;
    }
    return 0;
}

#include "ENGINE/INSTANCE/GOBJINST_GETACTOROFFSETPOSITIONANDMODEL.H"
extern s32 Playerai_CanLockTarget(SharedPlayer *, LevelActor *);
extern void Graphu64_CrossVectors(CVector3 *, CVector3 *, CVector3 *);
extern CQuatern Gobjinst_BuildActorAimQuaternion(char *);
extern void MultiplyQuaternions(void *, void *, void *);

CQuatern Playerai_ComputeAimRotation(SharedPlayer *player, SharedPlayer **target,
                            CVector3 *targetPosition)
{
    CVector3 candidate, direction, origin;
    CVector3 bestPosition;
    CVector3 forward, unit;
    CVector3 bestDirection;
    CVector3 axis;
    CQuatern correction, facing, result;
    SharedPlayer *other, *best;
    f32 angle, dot, threshold, amount, scale;
    s32 count, i, firstSpecial, secondSpecial;

    bestPosition.x = 0.0f;
    bestPosition.y = 0.0f;
    bestPosition.z = 0.0f;
    bestDirection.x = 0.0f;
    bestDirection.y = 0.0f;
    bestDirection.z = 0.0f;
    result.x = result.y = result.z = bestPosition.x;
    result.w = g_playerAimDefaultRotationW;
    best = 0;
    if (player->selectedWeapon != -1) angle = Weapon_Info(player, player->selectedWeapon)->angle;
    else angle = bestPosition.x;
    threshold = cosf(angle * g_playerAimConeAngleScale);
    if (angle != 0.0f) {
        unit.x = 0.0f;
        unit.y = 0.0f;
        unit.z = g_playerAimForwardDistance;
        Gobjinst_TransformVectorByActorAim(&forward, player, unit);
        origin = player->actor.position0;
        origin.y += Playerai_GetObjectOwnerHeight(player);
        if (g_gameSettings.local) {
            other = (SharedPlayer *)g_transientPlayerList;
            if (other) {
                firstSpecial = 18;
                scale = g_playerAimPrimaryTurnScale;
                do {
                if (Playerai_CanLockTarget(player, &other->actor) && other != player) {
                    if (player->selectedWeapon == firstSpecial) candidate = other->actor.behavior.attachmentPosition;
                    else {
                        candidate = other->actor.position0;
                        candidate.y += other->actor.eyeHeight;
                        candidate.y += Gobjinst_GetActorHeight(other) * scale;
                    }
                    Graphu64_SubtractVectors(&direction, &candidate, &origin);
                    Graphu64_NormalizeVec3(&direction.x);
                    dot = forward.x * direction.x + forward.y * direction.y +
                          forward.z * direction.z;
                    if (threshold < dot) {
                        threshold = dot;
                        bestPosition = candidate;
                        bestDirection = direction;
                        best = other;
                    }
                }
                            } while ((other = ((SharedPlayer *)(other->next))) != 0);
#line 150
            }
        }
        count = g_world.registeredCount;
        i = 0;
        if (i < count) {
            secondSpecial = 18;
            scale = g_playerAimSecondaryTurnScale;
            do {
            other = (SharedPlayer *)(g_world.registered[i]);
            if (Playerai_CanLockTarget(player, &other->actor)) {
                if (player->selectedWeapon == secondSpecial) candidate = other->actor.behavior.attachmentPosition;
                else {
                    candidate = other->actor.position0;
                    candidate.y += other->actor.eyeHeight;
                    candidate.y += Gobjinst_GetActorHeight(other) * scale;
                }
                Graphu64_SubtractVectors(&direction, &candidate, &origin);
                Graphu64_NormalizeVec3(&direction.x);
                dot = forward.x * direction.x + forward.y * direction.y +
                      forward.z * direction.z;
                if (threshold < dot) {
                    threshold = dot;
                    best = other;
                    bestPosition = candidate;
                    bestDirection = direction;
                }
            }
                        i++;
            } while (i < count);
        }
    }
    *target = best;
    *targetPosition = bestPosition;
    if (best) {
        Graphu64_CrossVectors(&axis, &forward, &bestDirection);
        Graphu64_NormalizeVec3(&axis.x);
        scale = g_playerAimFallbackTurnScale;
        threshold = Graphu64_ArcCos(threshold);
        amount = sqrtf(fmaxf(g_playerAimTurnRootBase - threshold / (angle * scale), 0.0f));
        amount = sqrtf(amount);
        threshold *= amount;
        threshold *= scale;
        amount = sinf(threshold);
        correction.x = axis.x * amount;
        correction.y = axis.y * amount;
        correction.z = axis.z * amount;
        g_turretAimSine = amount;
        correction.w = cosf(threshold);
        facing = Gobjinst_BuildActorAimQuaternion((char *)player);
        MultiplyQuaternions(&result, &facing, &correction);
    }
    return result;
}
