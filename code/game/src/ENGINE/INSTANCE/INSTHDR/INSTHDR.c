#include "PORT/STORAGE_VIEW.H"
#include "COMMON/PROBE.H"
#include "COMMON/OBJ.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/MATH_HELPERS.H"
#include "COMMON/ACTOR_HEADER.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "TYPES.H"
#include "particle/INSTHDR.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"

/* Returns a player's body lean on the ground: a controlled player on an accepted floor (Region_TestPolygonSlopeFlag) that
 * is not held (flag 1) nor in states 1 or 2 computes a tilt toward the floor normal from Region_GetNodeNormal_Insthdr by
 * three eighths of its slope (at most 25 degrees), which the body tilt from Gobjinst_BuildActorDirectionTilt then replaces,
 * and leans along its heading by three quarters of the ground slope ahead from CPlane_GetSlopeAngle (at most 25),
 * blending lean and tilt halfway through Graphu64_InterpolateQuaternionWithLinearFallback; other players take Gobjinst_BuildActorDirectionTilt's tilt, and
 * objects without a floor or held players get the identity. The sine is kept in g_turretAimSine. */


extern s32 Region_TestPolygonSlopeFlag(Triangle *polygon);

extern CVector3 *Region_GetNodeNormal(CVector3 *out, Node75 *node);

extern void Graphu64_CrossVectors(CVector3 *, CVector3 *, CVector3 *);


extern CQuatern Gobjinst_BuildActorDirectionTilt(char *);

extern f32 CPlane_GetSlopeAngle(Probe *, f32, f32, f32, f32);

extern void Graphu64_InterpolateQuaternionWithLinearFallback(CQuatern *, f32, CQuatern *, CQuatern *);

static inline s32 is_held(char *obj) {
    return (*(u8 *)obj != 1) ? 0 : (((LevelActor *)(obj))->flags & 1);
}

/* Plays a sound effect for an actor at a position: snaps the position to the nearest registered emitter
 * in g_navigationGraph when there is one, draws a random direction and (except for sound 0xBD7) scales it to a
 * velocity of 409.6, then starts the sound through SetN64_SpawnModelEffect on g_modelEffectPool with the actor's id and
 * the given volume. */








extern struct CNavData_t g_navigationGraph;
#define g_navigationGraph STORAGE_VIEW(g_navigationGraph, char)


extern s32 Portal_FindNearestPointIndex(void *, void *);

extern CVector3 *Portal_GetGraphPoint(void *, s32);

extern void Graphu64_ScaleVector(void *, void *, f32);

extern void *SetN64_SpawnModelEffect(void *, void *, s32, CVector3, CVector3, s32, f32);


/* Callers write the lean through a pointer (the MIPS hidden result pointer); a native host cannot call a
 * struct-returning function that way, so the host entry takes the pointer and the body stays by value. */
CQuatern Insthdr_BuildActorGroundRotation(char *obj) {
    CVector3 normal;
    CVector3 up;
    CVector3 axis;
    CQuatern tilt;
    CQuatern lean;
    CQuatern result;
    Probe probe;
    f32 slope;
    f32 sine;
    f32 cosine;
    f32 angle;
    f32 half;
    char *self;

    if (((LevelActor *)(obj))->model != 0 && is_held(obj) == 0) {
        if (*(u8 *)obj == 1) {
            self = obj;
            if (((LevelActor *)(obj))->motionState & 3) {
                goto identity;
            }
            if (((LevelActor *)(obj))->flags & 0x300000) {
#if __SIZEOF_POINTER__ > 4
                if (Region_TestPolygonSlopeFlag(GUEST_PTR(((LevelActor *)(obj))->model, Triangle *)) != 0) {
                    goto identity;
                }
                Region_GetNodeNormal(&normal, GUEST_PTR(((LevelActor *)(obj))->model, Node75 *));
#else
#line 89
                if (Region_TestPolygonSlopeFlag(GUEST_PTR(((LevelActor *)(obj))->model, void *)) != 0) {
                    goto identity;
                }
                Region_GetNodeNormal(&normal, GUEST_PTR(((LevelActor *)(obj))->model, void *));
#endif
#line 93
                up.x = 0.0f;
                up.y = 1.0f;
                up.z = 0.0f;
                Graphu64_CrossVectors(&axis, &up, &normal);
                Graphu64_NormalizeVec3(&axis);
                slope = Graphu64_ArcCos(up.x * normal.x + up.y * normal.y + up.z * normal.z);
                g_turretAimSine = Gu_Sinf(RW_MIN(slope, 0.43633235f) * 0.375f);
                tilt.x = axis.x * g_turretAimSine;
                tilt.y = axis.y * g_turretAimSine;
                tilt.z = axis.z * g_turretAimSine;
                tilt.w = Math_Cosf(RW_MIN(slope, 0.43633235f) * 0.375f);
                tilt = Gobjinst_BuildActorDirectionTilt(obj);
                sine = Gu_Sinf(((LevelActor *)(self))->yaw);
                cosine = Math_Cosf(((LevelActor *)(self))->yaw);
                probe.dir = ((LevelActor *)(self))->floorDirection;
                probe.start.x = ((LevelActor *)(self))->position0.x;
                probe.start.y = ((LevelActor *)(self))->floorHeight;
                probe.start.z = ((LevelActor *)(self))->position0.z;
                slope = CPlane_GetSlopeAngle(&probe, ((LevelActor *)(obj))->position0.x, ((LevelActor *)(obj))->position0.z, ((LevelActor *)(obj))->position0.x - sine,
                                      ((LevelActor *)(obj))->position0.z - cosine);
                slope = RW_MIN(slope, 25.0f) * 0.75f;
                half = 0.5f;
                angle = slope * half;
                g_turretAimSine = Gu_Sinf(angle);
                lean.y = 0.0f;
                lean.x = cosine * g_turretAimSine;
                lean.z = -sine * g_turretAimSine;
                lean.w = Math_Cosf(angle);
                Graphu64_InterpolateQuaternionWithLinearFallback(&result, half, &lean, &tilt);
                return result;
            }
        }
        return Gobjinst_BuildActorDirectionTilt(obj);
    }
identity:
    tilt.x = tilt.y = tilt.z = 0.0f;
    tilt.w = 1.0f;
    return tilt;
}

void Insthdr_PlayActorGraphSound(void *actor, CVector3 pos, s32 sound, f32 volume) {
    CVector3 up;
    CVector3 dir;
    CVector3 velocity;
    CVector3 at;
    SoundRequest request;
    CVector3 *emitter;

    emitter = Portal_GetGraphPoint(&g_navigationGraph, Portal_FindNearestPointIndex(&g_navigationGraph, &pos));
    request.position = pos;
    at = request.position;
    request.owner = ((struct BarrelAnchorActorView *)actor)->room;
    if (emitter != 0) {
        at = *emitter;
    }
    up.x = 0.0f;
    up.y = g_actorAimBasisConstants[1];
    up.z = 0.0f;
    dir.x = dir.y = dir.z = up.x;
    Graphu64_NormalizeVec3(&dir);
    velocity.x = 0.0f;
    velocity.y = 0.0f;
    velocity.z = 0.0f;
    if (sound != 3031) {
        Graphu64_ScaleVector(&velocity, &dir, 409.59998f);
    }
#if __SIZEOF_POINTER__ > 4
    SetN64_SpawnModelEffect(&g_modelEffectPool, 0, sound, velocity, at, request.owner, volume);
#else
#line 156
    SetN64_SpawnModelEffect(&g_modelEffectPool, 0, sound, velocity, at, request.owner, volume);
#endif
#line 157
}

/** Reset three byte-sized fields. */
void Insthdr_ResetInstanceRenderIndices(signed char *prop) {
    prop[3] = -1;
    prop[1] = 0;
    prop[2] = 0;
}

s32 Insthdr_GetSharedModelFlag20(void *actorStorage)
{
    struct EffectOwnerObject *object = actorStorage;
    struct Model *model;
    s32 kind;

#if __SIZEOF_POINTER__ > 4
    model = GUEST_GET(object->owner, struct Model *);
#else
#line 172
    model = (struct Model *)object->owner;
#endif
#line 173
    kind = model->kind;
    if ((kind == 1) || (kind == 4)) {
        do { return model->flags & 0x20; } while (0);
    }
    return 0;
}

s32 Insthdr_GetSharedModelFlag40(void *actorStorage)
{
    struct EffectOwnerObject *object = actorStorage;
    struct Model *model;
    s32 kind;

#if __SIZEOF_POINTER__ > 4
    model = GUEST_GET(object->owner, struct Model *);
#else
#line 186
    model = (struct Model *)object->owner;
#endif
#line 187
    kind = model->kind;
    if ((kind == 1) || (kind == 4)) {
        if (model) {
            return model->flags & 0x40;
        } else {
            return model->flags & 0x40;
        }
    }
    return 0;
}

int Insthdr_GetModelPropertyFlag1(void *other) {
    Actor_u1 *actor = other;
#if __SIZEOF_POINTER__ > 4
    Resource_u1 *resource = GUEST_GET(actor->resource, Resource_u1 *);
#else
#line 200
    Resource_u1 *resource = actor->resource;
#endif
#line 201
    unsigned int defaultResult = 0;
    if (resource->kind != 1) {
        return defaultResult;
    }
    if (defaultResult) {
        return resource->flags14 & 1;
    } else {
        return resource->flags14 & 1;
    }
}

int Insthdr_GetModelPropertyFlag2(void *actorStorage) {
    Actor_u1 *actor = actorStorage;
#if __SIZEOF_POINTER__ > 4
    Resource_u1 *resource = GUEST_GET(actor->resource, Resource_u1 *);
#else
#line 214
    Resource_u1 *resource = actor->resource;
#endif
#line 215
    unsigned int defaultResult = 0;
    if (resource->kind != 1) {
        return defaultResult;
    }
    if (defaultResult) {
        return resource->flags14 & 2;
    } else {
        return resource->flags14 & 2;
    }
}

s32 Insthdr_GetSharedModelFlag80(void *actorStorage)
{
    struct EffectOwnerObject *object = actorStorage;
    struct Model *model;
    s32 kind;

#if __SIZEOF_POINTER__ > 4
    model = GUEST_GET(object->owner, struct Model *);
#else
#line 232
    model = (struct Model *)object->owner;
#endif
#line 233
    kind = model->kind;
    if ((kind == 1) || (kind == 4)) {
        if (model) {
            return model->flags & 0x80;
        } else {
            return model->flags & 0x80;
        }
    }
    return 0;
}

s32 Insthdr_GetSharedModelFlag100(void *actorStorage)
{
    struct EffectOwnerObject *object = actorStorage;
    struct Model *model;
    s32 kind;

#if __SIZEOF_POINTER__ > 4
    model = GUEST_GET(object->owner, struct Model *);
#else
#line 250
    model = (struct Model *)object->owner;
#endif
#line 251
    kind = model->kind;
    if ((kind == 1) || (kind == 4)) {
        do { return model->flags & 0x100; } while (0);
    }
    return 0;
}

int Insthdr_GetModelPropertyFlag200(void *actorStorage) {
    Actor_u1 *actor = actorStorage;
#if __SIZEOF_POINTER__ > 4
    Resource_u1 *resource = GUEST_GET(actor->resource, Resource_u1 *);
#else
#line 260
    Resource_u1 *resource = actor->resource;
#endif
#line 261
    unsigned int defaultResult = 0;
    if (resource->kind != 1) {
        return defaultResult;
    }
    if (defaultResult) {
        return resource->flags14 & 0x200;
    } else {
        return resource->flags14 & 0x200;
    }
}

s32 Insthdr_HasActorTerritory(void *actorStorage)
{
    struct EffectOwnerObject *object = actorStorage;
    struct Model *model;
    s32 kind;

#if __SIZEOF_POINTER__ > 4
    model = GUEST_GET(object->owner, struct Model *);
#else
#line 278
    model = (struct Model *)object->owner;
#endif
#line 279
    kind = model->kind;
    if ((kind == 1) || (kind == 4)) {
        if (model) {
            return model->flags & 0x10;
        } else {
            return model->flags & 0x10;
        }
    }
    return 0;
}

s32 Insthdr_IsKindElevenEnabledForLocalMode(void *actorStorage) {
    void *actorDefinition;
#if __SIZEOF_POINTER__ > 4
    actorDefinition = GUEST_GET((((struct ActorDefinitionPointerView *) ((s8 *) actorStorage))->definition), void *);
#else
#line 292
    actorDefinition = (((struct ActorDefinitionPointerView *) ((s8 *) actorStorage))->definition);
#endif
#line 293
    if ((((struct ActorDefinitionFlagsView *) ((s8 *) actorDefinition))->kind) == 11) {
        if (g_gameSettings.local != 0) {
            return (((struct ActorDefinitionFlagsView *) ((s8 *) actorDefinition))->flags) & 1;
        }
        return 1;
    }
    return 0;
}

int Insthdr_GetModelCollisionFlag1(void *actorStorage) {
    Actor_u1 *actor = actorStorage;
#if __SIZEOF_POINTER__ > 4
    Resource_u1 *resource = GUEST_GET(actor->resource, Resource_u1 *);
#else
#line 304
    Resource_u1 *resource = actor->resource;
#endif
#line 305
    unsigned int defaultResult = 0;
    if (resource->kind != 1) {
        return defaultResult;
    }
    if (defaultResult) {
        return resource->flags4C & 1;
    } else {
        return resource->flags4C & 1;
    }
}

s32 Insthdr_IsInactiveOrCollisionOption2(LevelActor *actor) {
#if __SIZEOF_POINTER__ > 4
    void *definition = GUEST_GET(actor->definition, void *);
#else
#line 317
    void *definition = actor->definition;
#endif
#line 318
    s32 actorKind = ((ModelBlend *)definition)->kind;

    if (actorKind != 1) {
        if (actorKind != 11) {
            goto ret0;
        }
        return 1;
    }
    {
        s32 result = 0;
        if (actor->active <= 0 || (((ModelBlend *)definition)->collisionOptions & 2)) {
            result = 1;
        }
        return result;
    }
ret0:
    return 0;
}

s32 Insthdr_IsInactiveOrCollisionOption4(void *actor) {
    ModelBlend *modelBlend;
    s32 result;

#if __SIZEOF_POINTER__ > 4
    modelBlend = GUEST_GET(((LevelActor *)actor)->definition, ModelBlend *);
#else
#line 341
    modelBlend = ((LevelActor *)actor)->definition;
#endif
#line 342
    if (modelBlend->kind == 1) {
        result = 0;
        if (((LevelActor *)actor)->active <= 0 || (modelBlend->collisionOptions & 4)) {
            result = 1;
        }
        return result;
    }
    return 0;
}

int Insthdr_GetModelCollisionFlag8(void *actorStorage) {
    Actor_u1 *actor = actorStorage;
#if __SIZEOF_POINTER__ > 4
    Resource_u1 *resource = GUEST_GET(actor->resource, Resource_u1 *);
#else
#line 354
    Resource_u1 *resource = actor->resource;
#endif
#line 355
    unsigned int defaultResult = 0;
    if (resource->kind != 1) {
        return defaultResult;
    }
    if (defaultResult) {
        return resource->flags4C & 8;
    } else {
        return resource->flags4C & 8;
    }
}

s32 Insthdr_IsInactiveOrCollisionOption800(LevelActor *actor) {
    ModelBlend *definition;
    s32 result;

#if __SIZEOF_POINTER__ > 4
    definition = GUEST_GET(actor->definition, ModelBlend *);
#else
#line 370
    definition = actor->definition;
#endif
#line 371
    if (definition->kind == 1) {
        result = 0;
        if (actor->active <= 0 || (definition->collisionOptions & 0x800)) {
            result = 1;
        }
        return result;
    }
    return 0;
}

s32 Insthdr_GetModelCollisionFlag1000(void *actorStorage)
{
    Actor_u1 *actor = actorStorage;
  unsigned int defaultResult;
  Resource_u1 *actorDefinition;
#if __SIZEOF_POINTER__ > 4
  actorDefinition = GUEST_GET(actor->resource, Resource_u1 *);
#else
#line 386
  actorDefinition = actor->resource;
#endif
#line 387
  defaultResult = 0;
  if ((actorDefinition->kind) != 1)
  {
    return defaultResult;
  }
  if (defaultResult)
  {
    return (actorDefinition->flags4C) & 0x1000;
  }
  else
  {
    return (actorDefinition->flags4C) & 0x1000;
  }
}

s32 Insthdr_IsInactiveOrCollisionOption10(LevelActor *actor) {
    ModelBlend *definition;
    s32 result;

#if __SIZEOF_POINTER__ > 4
    definition = GUEST_GET(actor->definition, ModelBlend *);
#else
#line 406
    definition = actor->definition;
#endif
#line 407
    if (definition->kind == 1) {
        result = 0;
        if (actor->active <= 0 || (definition->collisionOptions & 0x10)) {
            result = 1;
        }
        return result;
    }
    return 0;
}

int Insthdr_GetModelCollisionFlag20(void *actorStorage) {
    Actor_u1 *actor = actorStorage;
#if __SIZEOF_POINTER__ > 4
    Resource_u1 *resource = GUEST_GET(actor->resource, Resource_u1 *);
#else
#line 419
    Resource_u1 *resource = actor->resource;
#endif
#line 420
    unsigned int defaultResult = 0;
    if (resource->kind != 1) {
        return defaultResult;
    }
    if (defaultResult) {
        return resource->flags4C & 0x20;
    } else {
        return resource->flags4C & 0x20;
    }
}

s32 Insthdr_GetModelCollisionFlag200(void *actorStorage)
{
    Actor_u1 *actor = actorStorage;
  Resource_u1 *actorDefinition;
  int typeOne;
#if __SIZEOF_POINTER__ > 4
  actorDefinition = GUEST_GET(actor->resource, Resource_u1 *);
#else
#line 436
  actorDefinition = actor->resource;
#endif
#line 437
  typeOne = 1;
  if ((actorDefinition->kind) != typeOne)
  {
    return 0;
  }
  if (typeOne)
  {
    return (actorDefinition->flags4C) & 0x200;
  }
  return 0;
}

int Insthdr_GetModelCollisionFlag400(void *actorStorage) {
    Actor_u1 *actor = actorStorage;
#if __SIZEOF_POINTER__ > 4
    Resource_u1 *resource = GUEST_GET(actor->resource, Resource_u1 *);
#else
#line 450
    Resource_u1 *resource = actor->resource;
#endif
#line 451
    unsigned int defaultResult = 0;
    if (resource->kind != 1) {
        return defaultResult;
    }
    if (defaultResult) {
        return resource->flags4C & 0x400;
    } else {
        return resource->flags4C & 0x400;
    }
}

s32 Insthdr_GetModelCollisionFlag2000(void *actorStorage)
{
    Actor_u1 *actor = actorStorage;
  Resource_u1 *modelDefinition;
  int propertyByteOffset;
  Resource_u1 *actorDefinition;
#if __SIZEOF_POINTER__ > 4
  actorDefinition = GUEST_GET(actor->resource, Resource_u1 *);
#else
#line 468
  actorDefinition = actor->resource;
#endif
#line 469
  modelDefinition = actorDefinition;
  if ((modelDefinition->kind) != 1)
  {
    return 0;
  }
  propertyByteOffset = 76;
  return (actorDefinition->flags4C) & 0x2000;
}

int Insthdr_GetModelCollisionFlag4000(void *actorStorage) {
    Actor_u1 *actor = actorStorage;
#if __SIZEOF_POINTER__ > 4
    Resource_u1 *resource = GUEST_GET(actor->resource, Resource_u1 *);
#else
#line 487
    Resource_u1 *resource = actor->resource;
#endif
#line 488
    unsigned int defaultResult = 0;
    if (resource->kind != 1) {
        return defaultResult;
    }
    if (defaultResult) {
        return resource->flags4C & 0x4000;
    } else {
        return resource->flags4C & 0x4000;
    }
}
