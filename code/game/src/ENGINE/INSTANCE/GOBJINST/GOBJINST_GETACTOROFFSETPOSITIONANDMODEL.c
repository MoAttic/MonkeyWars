#include "ENGINE/BITS.H"
#include <math.h>
#include "COMMON/OBJECT_INSTANCE_TRANSFORM_AND_RENDER_VIEWS.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/ACTORRESOURCEHEADER.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include <stdlib.h>
#include "RENDER/NATIVE_EFFECT.H"
#include "TYPES.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "ENGINE/INSTANCE/GOBJINST_GETACTOROFFSETPOSITIONANDMODEL.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEGACY_COLLISION_ACTOR.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "RENDER/GETPACKSECTION.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "renderer/r_interp.h"
#include "ENGINE/INSTANCE/GOBJINST/GOBJINST_GETACTOROFFSETPOSITIONANDMODEL.H"

/* GOBJINST_12.CPP */
/* Moves an actor toward a point given relative to it: the offset is turned by the actor's facing and added to its position (or, for a mirrored actor with a parent, negated in x and z and transformed by the parent's matrix at 0x160), then passed to InstHdr_CopyActorPositionAndModel with both final flags set. */

extern void Graphu64_AddVec3(CVector3 *out, CVector3 *a, CVector3 *b);

/* The definition takes the target as a struct Triple of three integer words, in general registers. */
extern void InstHdr_CopyActorPositionAndModel(void *actor, struct Triple target, void *positionOut, void **modelOut, s32 unused6, s32 unused7);
#define InstHdr_CopyActorPositionAndModel(a, target, c, d, e, f) \
    InstHdr_CopyActorPositionAndModel(a, *(struct Triple *)&(target), c, d, e, f)
#line 35

void Gobjinst_GetActorOffsetPositionAndModel(char *actor, CVector3 offset, void *positionOut, void **modelOut)
{
    CVector3 turned;
    CVector3 target;

    if ((u32)((LevelActor *)(void *)(actor))->flags & 0x300000U) {
        char *parent;

        offset.x = -offset.x;
        offset.z = -offset.z;
        parent = ((char *)(((SharedPlayer *)(((LevelActor *) (void *)actor)->behavior.animation))->view));
#line 73
        if (parent != 0) {
            Graphu64_TransformPoint((char *)&((GameplayCamera *)(void *)parent)->viewOrient, &offset, &target);
        } else {
            Gobjinst_TransformVectorByActorAim(&turned, actor, offset);
            Graphu64_AddVec3(&target, &((LevelActor *)(void *)(actor))->position0, &turned);
        }
    } else {
        Gobjinst_TransformVectorByActorAim(&turned, actor, offset);
        Graphu64_AddVec3(&target, &((LevelActor *)(void *)(actor))->position0, &turned);
    }
    InstHdr_CopyActorPositionAndModel(actor, target, positionOut, modelOut, 1, 1);
}

/* GOBJINST_13.CPP */
extern CQuatern Gobjinst_BuildActorAimQuaternion(void *actor);

extern void MatrixFromQuaternion(f32 *, f32 *);

extern f32 Barrel_UpdateActorController(void *a, void *b, f32 frameStep);

extern void **Gobjinst_RequestAnimatedModelVariant(void *actor, s32 variantIndex);

extern void Cache_UnlockResource(void *cache, void *resource);

CVector3 *Gobjinst_TransformVectorByActorAim(CVector3 *outVector, void *actor, CVector3 localVector) {
    CQuatern aimOrientation;
    s32 aimMatrix[16];
    CVector3 transformedVector;

    aimOrientation = Gobjinst_BuildActorAimQuaternion(actor);
    MatrixFromQuaternion(&aimOrientation.x, (f32 *)aimMatrix);
    Graphu64_TransformPoint(aimMatrix, &localVector, &transformedVector);
    *outVector = transformedVector;
    return outVector;
}

s32 Gobjinst_TestActorTriangleVerticalClearance(LevelActor *actor) {
    CVector3 direction;
    Node75 *node;
    f32 upper;
    f32 upperNext;
    f32 lower;
    f32 lowerNext;
    f32 sine;
    f32 cosine;

    node = ((void *)(actor->model));
#line 120
    if (node != 0) {
        upper = ((CVector3 *)(node->cur))->y;
#line 122
        if (((struct CCameraText_t *)(node->prev))->y <= upper) {
#line 123
        } else {
            upper = ((struct CCameraText_t *)(node->prev))->y;
#line 125
        }
        upperNext = ((CVector3 *)(node->next))->y;
#line 127
        if (upper <= upperNext) {
        } else {
            upperNext = upper;
        }
        lower = ((CVector3 *)(node->cur))->y;
#line 132
        if (lower <= ((struct CCameraText_t *)(node->prev))->y) {
#line 133
        } else {
            lower = ((struct CCameraText_t *)(node->prev))->y;
#line 135
        }
        lowerNext = ((CVector3 *)(node->next))->y;
#line 137
        if (lowerNext <= lower) {
        } else {
            lowerNext = lower;
        }
        if (upperNext < actor->position0.y) {
            return 0;
        }
        if (actor->position0.y < lowerNext) {
            return 0;
        }
        sine = sinf(actor->yaw);
        cosine = cosf(actor->yaw);
        Region_GetNodeEdgeCross(&direction, node);
        if (direction.x * -sine + direction.z * -cosine < 0.0f) {
            return 1;
        }
    }
    return 0;
}

/** Return the global float at g_actorDefaultOffsetValue. */

float Gobjinst_GetActorOffsetDefault(void) {
    return g_actorDefaultOffsetValue;
}

/** Runs the state of an actor and returns the step its animation takes. */
f32 Gobjinst_UpdateActorController(LevelActor *base, f32 frameStep) {
    return Barrel_UpdateActorController(base, &base->behavior.flags, frameStep);
}

/** Set or clear status bit two according to the supplied boolean. */
void Gobjinst_SetAttachmentEffectBitTwo(void *object, int enabled) {
    LevelActor *actor = object;
    if (enabled) {
        BITS_SET(actor->renderFlags, 2U);
    } else {
        BITS_CLEAR(actor->renderFlags, 2U);
    }
}

s32 Gobjinst_GetModelRenderMode(void *typedActor) {
    void **modelResource;
    char *modelMetadata;
    s32 result;

    result = -1;
    modelResource = Gobjinst_RequestAnimatedModelVariant(typedActor, ((LevelActor *)typedActor)->team);
    if (modelResource != 0) {
        modelMetadata = Geometry_ModelHitboxes(Geometry_ModelBlockKey(*(void **)modelResource));
        if (modelMetadata != 0) {
            result = ((struct ActorFrameMetadata *)modelMetadata)->renderMode;
        }
        Cache_UnlockResource(0, (void *)modelResource);
    }
    return result;
}
