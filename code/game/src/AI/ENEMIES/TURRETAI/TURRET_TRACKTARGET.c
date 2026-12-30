#include "COMMON/LIBSN_AND_RESIDENT_CALLBACKS.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/APPROACHLOCATION.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/BALLISTICPARAMS.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/WORLD.H"
#include "COMMON/OBJ.H"
#include "COMMON/REC.H"
#include "COMMON/GRAPHICS_MATRIX_AND_VECTOR_MATH.H"
#include "COMMON/TRIPLE.H"
#include <math.h>
#include "stddef.h"
#include "TYPES.H"
#include "AI/ENEMIES/TURRETAI.H"
#include "WEAPONS/BARREL_APPLYCLAMPEDTURN.H"
#include "WEAPONS/BARREL_UPDATETRACKGOALS.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"
#include "AI/ENEMIES/TURRETAI/TURRET_TRACKTARGET.H"

void AI_DynTurretGetTargetInfo(SharedPlayer *player, Dest *rider, CTargetInfo *result);

void Graphu64_TransformDirectionTranspose(void *matrix, void *inputVector, void *outputVector);

void Turret_Move(LevelActor *owner, Dest *rider, s32 mode, SharedPlayer *target);

void Barrel_SetLoopingSound(void *actor, void *stateController, s32 sixth);

void Barrel_StopActorLoopingSound(void *actor, void *soundState);

f32 Graphu64_ApproachValue(f32 current, f32 target, f32 rate, f32 frameStep);

/* Wrapping an infinite or huge angle never ends, so an angle far past any turn is put back to zero. */
static inline void navResetAngle(f32 *angle) {
    if (!(fabsf(*angle) <= 10000.0f)) *angle = 0.0f; }
static inline s32 navIsPlace(CVector3 *p) { return isfinite(p->x) && isfinite(p->y) && isfinite(p->z); }
static inline f32 navHeight(f32 height) { return isfinite(height) ? height : 0.0f; }

/* The result workspace shared by both target searches. */
static inline void navRotation(CQuatern *q,CVector3 *aim) {
    *q = CVector3_GetDirectionRotation2(aim); }
static inline void navProject(f32 *matrix,CVector3 *local,CVector3 *out,CVector3 *to,CVector3 *from) { Graphu64_SubtractVectors(local,to,from); Graphu64_TransformDirectionTranspose(matrix,local,out); }


typedef struct NavWork {
    CTargetInfo goals[2]; /* anchor goal, tracked goal */
    NavVec origin,destination,relative;
    f32 matrix[16];
    NavVec local;
    CQuatern rotation;
    NavVec aim;
    f32 heading;
} NavWork;

/* Installs a weapon record's handler table and routine pointers and, when its owner's id is 0x40C,
   clears its counters and sets its rate to 200 and its range and speed from k_turretInitialRange and k_turretInitialSpeeds. */










extern s32 Rumble_TestActorStateBit(void *, void *);

/** Run the object's update hook, then advance its timer and fire the expiry action when due. */



s32 Turret_TrackTarget(NavActor *actor,Dest *riderState) {
    NavWork work;
    SharedPlayer *target;
    f32 heightScale;
    f32 maxTurn;
    f32 minTurn;
    f32 fireCone;
    f32 turnLimit;
    f32 turnedAimError;
    f32 aimError;
    f32 desiredSpeed;
    s32 inFireCone;
    u16 actorKind;
    CTurretIntelligence *turret;

    inFireCone = 0;
    turret = &((struct NavigationTrack *)(actor->player.actor.definition))->segment;
    navResetAngle(&actor->player.actor.yaw);
    navResetAngle(&riderState->height9C);
#line 92
    work.heading = actor->player.actor.yaw - riderState->height9C;
    Graphu64_WrapPeriodicValue(&work.heading);
    actorKind = actor->player.actor.type;
    switch (actorKind) {                              /* irregular */
    case 1035:
        Barrel_UpdateTrackGoals(&actor->owner, riderState, work.goals, 0, 1);
        break;
    case 1036:
        AI_DynTurretGetTargetInfo(&actor->player, riderState, &work.goals[0]);
        break;
    }
    target = ((SharedPlayer *)(riderState->anchorTarget));
    /* A target or turret at no place gives no aim: the turret treats the target as lost. */
    if (target != NULL && !(navIsPlace(&actor->player.actor.position0) && navIsPlace(&target->actor.position0))) {
        target = NULL;
    }
#line 104
    if ((target != NULL) && (work.goals[0].m_XZDistFrom <= turret->m_SightRadius)) {
        heightScale = k_turretAimHeightScale;
        work.origin.v=actor->player.actor.position0;
        desiredSpeed=navHeight(Gobjinst_GetActorHeight(&actor->player));
        work.origin.v.y+=desiredSpeed*heightScale;
        work.destination.v=target->actor.position0;
        desiredSpeed=navHeight(Gobjinst_GetActorHeight(target));
        work.destination.v.y+=desiredSpeed*heightScale;
        work.aim.v.x = riderState->tilt.x;
        work.aim.v.y = riderState->tilt.y;
        work.aim.v.z = riderState->tilt.z;
        /* SN Systems struct-return ABI writes directly to the caller-supplied CQuatern. */
        navRotation(&work.rotation,&work.aim.v);
        MatrixFromQuaternion(&work.rotation.x,work.matrix);
        navProject(work.matrix,&work.local.v,&work.destination.v,&work.destination.v,&work.origin.v);
        Graphu64_AddVec3(&work.destination.v, &work.destination.v, &work.origin.v);
        Graphu64_SubtractVectors(&work.relative.v, &work.destination.v, &work.origin.v);
        desiredSpeed = Graphu64_GetVerticalAngle(&work.relative.v.x);
        aimError = Barrel_GetSignedAngleToPoint(&actor->owner,work.destination.v);
        if (work.goals[0].m_XZDistFrom <= turret->range) {
            fireCone = turret->m_FireAngle * heightScale;
            if (aimError < 0.0f) {
                if (!(-aimError < fireCone)) {

                } else {
                    goto block_12;
                }
            } else if (aimError < fireCone) {
block_12:
                inFireCone = 1;
            }
        }
        turnLimit = turret->limit;
        if (turnLimit < k_turretTurnLimitThreshold) {
            maxTurn = turnLimit * k_turretMaximumTurnScale;
            turnedAimError = work.heading + aimError;
            if (maxTurn < turnedAimError) {
                aimError = maxTurn - work.heading;
            } else {
                minTurn = -maxTurn;
                if (turnedAimError < minTurn) {
                    aimError = minTurn - work.heading;
                }
            }
        }
        Turret_Move(&actor->owner,riderState,turret->m_TargetVisibleMotionType,target);
    } else {
        desiredSpeed = 0.0f;

        aimError = -work.heading;
        Turret_Move(&actor->owner,riderState,turret->m_TargetNotVisibleMotionType,target);
    }

    if(aimError<0.0f) {
        if(k_turretNegativeAimTolerance < -aimError) goto changed;
    } else if(k_turretPositiveAimTolerance < aimError) goto changed;
    if(riderState->pitch != desiredSpeed) {
changed:
        Barrel_SetLoopingSound(actor,riderState,3135);
    } else Barrel_StopActorLoopingSound(actor,riderState);
    Barrel_ApplyClampedTurn(actor, riderState, turret->rate, aimError);
    riderState->pitch = Graphu64_ApproachValue(riderState->pitch, desiredSpeed, turret->rate, g_frameElapsedTime);
    return inFireCone;
}

void *Turret_BuildPlaneRot(void *out, void *actor, Dest *rotation) {
    (void)actor;
    CVector3 angles;
    angles.x = rotation->tilt.x;
    angles.y = rotation->tilt.y;
    angles.z = rotation->tilt.z;
    *((CQuatern *)(out)) = CVector3_GetDirectionRotation2(&angles);
    return out;
}
void Turret_Construct(LevelActor *owner, Dest *record)
{
    ((record->table) = (g_turretDispatchTable));
    ((record->enter) = (Turret_Advance));
    ((record->hit) = (Turret_DecreaseHealth));
    ((record->callback11C) = (Turret_CalcOrientMtx));
    ((record->updateAngle) = (Turret_SpecialEffects));
    if (owner->type == 1036) {
        record->charge = 0;
        record->chargeReserve = 0;
        ((record->updateAngle) = (Turret_SpecialEffects));
        record->actionDuration = 200;
        record->restPitch = 0;
        record->initialCharge = k_turretInitialRange;
        record->pitch = k_turretInitialSpeeds[0];
    }
}

void Turret_Setup(LevelActor *actor, Dest *turret) {
    s32 flags;
    ActorMotionDefinition *record;

    record = &(((ActorMotionResource *)(actor->definition)))->motion;
    if (actor->type == 1036) {
        turret->pitch = k_turretInitialSpeeds[1];
    } else {
        turret->pitch = 0.0f;
    }
    turret->actionTimer = 0;
    turret->cueTimer = record->eventThreshold;

    if (Rumble_TestActorStateBit(&g_world, actor) == 0) {
        if (record->flags & 0x1000) {
            flags = actor->flags & ~0x2000;
            flags = flags & ~0x100;
            actor->flags = flags;
        }
        if (record->flags & 0x800) {
            actor->flags =
                actor->flags & ~0x100;
            Actor_RequestActorState(actor, turret, 0);
        } else {
            Actor_RequestActorState(actor, turret, 1);
        }
    } else {
        Actor_RequestActorState(actor, turret, 64);
    }
    turret->requestedState = 0;
}

void Turret_Advance(struct LevelActor *levelActor, Dest *state) {
    char *actor = (char *)levelActor;
    if (state->entry != 0 && ((StateEntry *)(state->entry))->update != 0) {
        ((StateEntry *)(state->entry))->update((LevelActor *)(void *)actor, state);
    }
    if (((LevelActor *)(void *)(actor))->type == 1036) {
        state->restPitch += g_frameElapsedTime;
        if (k_turretStateTimeout < state->restPitch || state->actionDuration <= 0) {
            Actor_RequestActorState(actor, state, 64);
        }
    }
}

/** Return the nested record's field, or a fallback constant when zero. */
int Turret_Anim_ACTIVATE(LevelActor *owner, struct Dest *unusedBehavior) {
    (void)unusedBehavior;
    int activationAnimation = (((struct MenuRules *)(owner->definition)))->locked;
#line 244
    if (activationAnimation != 0) {
        return activationAnimation;
    }
    return 12100;
}

void Turret_Code_ACTIVATE(struct LevelActor *a, struct Dest *b) {
    if (b->busy != 0) {
        Actor_RequestActorState(a, b, 62);
    }
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
