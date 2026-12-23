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

/* GOBJINST_12.CPP */
/* Draws an actor's attached model: when the actor has one, allocates a matrix from the pool the actor matrix pool,
 * fills it with the given transform multiplied by the camera matrix (Graphu64_MultiplyMatrices, Graphu64_ClampMatrixToFixedRange,
 * GraphU64_PackFixedMatrix), loads it into the display list, draws the model through Geometry_DrawResourceModel with the
 * actor's per-frame state for the current frame, then reloads the camera's per-frame matrix. */

extern void *Map_ReserveEntries(s32);

extern void Graphu64_ClampMatrixToFixedRange(f32 *);

extern void GraphU64_PackFixedMatrix(f32 *src, PackedMatrixWords *dst);

/* Moves an actor toward a point given relative to it: the offset is turned by the actor's facing and added to its position (or, for a mirrored actor with a parent, negated in x and z and transformed by the parent's matrix at 0x160), then passed to InstHdr_CopyActorPositionAndModel with both final flags set. */

extern void Graphu64_AddVec3(CVector3 *out, CVector3 *a, CVector3 *b);

/* The definition takes the target as a struct Triple of three integer words, in general registers. */
extern void InstHdr_CopyActorPositionAndModel(void *actor, struct Triple target, void *positionOut, void **modelOut, s32 unused6, s32 unused7);
#define InstHdr_CopyActorPositionAndModel(a, target, c, d, e, f) \
    InstHdr_CopyActorPositionAndModel(a, *(struct Triple *)&(target), c, d, e, f)
#line 35

void Gobjinst_DrawModelWithProjection(void *actor, ActorRenderSettings *settings, f32 *transform, u8 layer) {
    struct LevelActor *object = actor;
    f32 mf[16];
    void *mtx;
    GameplayCamera *camera = settings->camera;

    if (((uintptr_t)(object->animationMatrices))!= 0) {
#line 46
        mtx = Map_ReserveEntries(1);
        if (mtx != 0) {
            Graphu64_MultiplyMatrices(mf, transform, camera->viewProjection);
#line 50
            Graphu64_ClampMatrixToFixedRange(mf);
            GraphU64_PackFixedMatrix(mf, ((PackedMatrixWords *)(mtx)));
            R_InterpGlobalRecord((uint64_t)(uintptr_t)actor, R_INTERP_ATTACHED,
                                 (uint32_t)((uintptr_t)camera >> 3) ^ ((uint32_t)layer << 24), (uint64_t)layer,
                                 (uintptr_t)((void *)(mtx)), mf, R_INTERP_FLAG_NONE);
#line 52
            if (Effect_ViewSet(camera->index, mf) < 0)
                abort();
            Geometry_DrawResourceModel(layer, settings->second, ((void *)(object->animationMatrices)), 1,
#line 54
                          &object->lighting[g_lightingBufferIndex], 0, object->renderPass);
            if (Effect_ViewSet(camera->index, camera->viewProjection) < 0)
                abort();
        }
    }
}

void Gobjinst_GetActorOffsetPositionAndModel(char *actor, CVector3 offset, void *positionOut, void **modelOut)
{
    CVector3 turned;
    CVector3 target;

    if (((LevelActor *)(actor))->flags & 0x300000) {
        char *parent;

        offset.x = -offset.x;
        offset.z = -offset.z;
        parent = ((char *)(((SharedPlayer *)(((LevelActor *) actor)->behavior.animation))->view));
#line 73
        if (parent != 0) {
            Graphu64_TransformPoint((char *)&((GameplayCamera *)parent)->viewOrient, &offset, &target);
        } else {
            Gobjinst_TransformVectorByActorAim(&turned, actor, offset);
            Graphu64_AddVec3(&target, &((LevelActor *)(actor))->position0, &turned);
        }
    } else {
        Gobjinst_TransformVectorByActorAim(&turned, actor, offset);
        Graphu64_AddVec3(&target, &((LevelActor *)(actor))->position0, &turned);
    }
    InstHdr_CopyActorPositionAndModel(actor, target, positionOut, modelOut, 1, 1);
}

/* GOBJINST_13.CPP */
extern CQuatern Gobjinst_BuildActorAimQuaternion(void *actor);

extern void MatrixFromQuaternion(f32 *, f32 *);

extern void Barrel_UpdateActorController(void *a, void *b);

extern void **Gobjinst_RequestAnimatedModelVariant(void *actor, s32 variantIndex);

extern void Cache_UnlockResource(void *cache, void *resource);

CVector3 *Gobjinst_TransformVectorByActorAim(CVector3 *outVector, void *actor, CVector3 localVector) {
    CQuatern aimOrientation;
    s32 aimMatrix[16];
    CVector3 transformedVector;

    aimOrientation = Gobjinst_BuildActorAimQuaternion(actor);
    MatrixFromQuaternion(&aimOrientation, aimMatrix);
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
        upperNext = ((struct MenuWidget *)(node->next))->y;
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
        lowerNext = ((struct MenuWidget *)(node->next))->y;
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

/** Thin wrapper forwarding base and an offset of it to Barrel_UpdateActorController. */
void Gobjinst_UpdateActorController(LevelActor *base) {
    Barrel_UpdateActorController(base, &base->behavior.flags);
}

/** Set or clear status bit two according to the supplied boolean. */
void Gobjinst_SetAttachmentEffectBitTwo(void *object, int enabled) {
    ActorEffectFlagsView *object_record = object;
    unsigned int *flags = &object_record->effectFlags;
    if (enabled) {
        *flags |= 2;
    } else {
        *flags &= ~2U;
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
        Cache_UnlockResource(0, modelResource);
    }
    return result;
}
