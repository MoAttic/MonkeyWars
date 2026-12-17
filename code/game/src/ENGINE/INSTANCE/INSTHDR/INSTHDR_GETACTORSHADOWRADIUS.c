#include "include_asm.h"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/PROBE.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "SOUND/TRIPLERECAT8.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/LEGACY_COLLISION_ACTOR.H"
#include "COMMON/FIELD_VEC_B0.H"
#include "COMMON/VECTOR4F.H"
#include "SOUND/PLAYER_MOVEMENT_SCALAR_VIEW.H"
#include "COMMON/WORLD.H"
#include "INSTHDR/INSTHDR_GETACTORSHADOWRADIUS.H"
#include "COMMON/PROPGEOMETRY.H"
#include "COMMON/REC.H"
#include "COMMON/OBJ.H"

/* 8024E130_2.CPP */
/** Return the vertical offset selected by the actor's current state. */
const unsigned int k_InsthdrGetactorshadowradiusTrailingBytes[1] = {
    0x00000000,
};
f32 InstHdr_GetActorShadowRadius(Actor_u1 *actor) {
    Resource_u1 *state;

    {
#if __SIZEOF_POINTER__ > 4
        s32 state_value = GUEST_GET(actor->resource, Resource_u1 *)->kind;
#else
#line 30
        s32 state_value = actor->resource->kind;
#endif
#line 31
        s32 sw_state_value = state_value - 1;
        if ((unsigned int)sw_state_value > 10) {
            goto sw_state_default;
        }
        switch (sw_state_value) {
        case 0: goto sw_state_1;
        case 1: goto sw_state_2;
        case 2: goto sw_state_default;
        case 3: goto sw_state_default;
        case 4: goto sw_state_5;
        case 5: goto sw_state_default;
        case 6: goto sw_state_default;
        case 7: goto sw_state_8;
        case 8: goto sw_state_default;
        case 9: goto sw_state_default;
        case 10: goto sw_state_11;
        }
    }
    do {
    sw_state_11:
#if __SIZEOF_POINTER__ > 4
        return GUEST_GET(actor->resource, Resource_u1 *)->valueEC;
#else
#line 51
        return actor->resource->valueEC;
#endif
#line 52
    sw_state_1:
#if __SIZEOF_POINTER__ > 4
        return GUEST_GET(actor->resource, Resource_u1 *)->value2C;
#else
#line 53
        return actor->resource->value2C;
#endif
#line 54
    sw_state_2:
#if __SIZEOF_POINTER__ > 4
        state = GUEST_GET(actor->resource, Resource_u1 *);
#else
#line 55
        state = actor->resource;
#endif
#line 56
        if (((CollisionShapeResource *)state)->mode == 0) {
            return g_inactiveCollisionShapeShadowRadius;
        }
        return ((CollisionShapeResource *)state)->height;
    sw_state_5:
#if __SIZEOF_POINTER__ > 4
        return GUEST_GET(actor->resource, Resource_u1 *)->radius;
#else
#line 61
        return actor->resource->radius;
#endif
#line 62
    sw_state_8:
#if __SIZEOF_POINTER__ > 4
        state = GUEST_GET(actor->resource, Resource_u1 *);
#else
#line 63
        state = actor->resource;
#endif
#line 64
        if ((state->flags14 & 1) != 0) {
            return g_hiddenStaticObjectShadowRadius;
        }
        return state->radius;
    sw_state_default:
        return g_defaultActorShadowRadius;

    } while (0);
}

f32 InstHdr_GetInactiveActorHeight(Actor_u1 *actor) {
#if __SIZEOF_POINTER__ > 4
    Resource_u1 *resource = GUEST_GET(actor->resource, Resource_u1 *);
#else
#line 75
    Resource_u1 *resource = actor->resource;
#endif
#line 76
    s32 kind = resource->kind;

    switch (kind) {
    case 11:
        return resource->valueF8;
    case 4:
    case 1:
        return resource->value34;
    default:
        return 0.0f;
    }
}

f32 InstHdr_GetActorBaseOffset(void *actorStorage) {
    Resource_u1 *nested;
    if (*(u8 *)actorStorage == 1) {
        return ((LevelActor *)actorStorage)->eyeHeight;
    }
#if __SIZEOF_POINTER__ > 4
    nested = GUEST_GET(((Actor_u1 *)actorStorage)->resource, Resource_u1 *);
#else
#line 94
    nested = ((Actor_u1 *)actorStorage)->resource;
#endif
#line 95
    if (nested->kind == 0) {
        return nested->value20;
    }
    return 0.0f;
}

typedef struct MeasureObject MeasureObject;
typedef struct MeasureDefinition {
    s32 kind;
    char pad4[0x14];
    f32 value18;
    char pad1C[0x10];
    f32 value2C;
    char pad30[0xC0];
    f32 valueF0;
} MeasureDefinition;
typedef struct MeasureResource {
    char pad0[0x14];
    u16 packedValue;
} MeasureResource;
#if __SIZEOF_POINTER__ > 4
typedef struct MeasureModel {
    char pad0[0x30];
    N64cGuestPtr resource;
} MeasureModel;
#else
#line 115
typedef struct MeasureModel {
    char pad0[0x30];
    MeasureResource *resource;
} MeasureModel;
#endif
#if __SIZEOF_POINTER__ > 4
typedef struct MeasureOwner {
    char pad0[0x80C];
    N64cGuestPtr redirect;
} MeasureOwner;
#else
#line 119
typedef struct MeasureOwner {
    char pad0[0x80C];
    MeasureObject *redirect;
} MeasureOwner;
#endif
#if __SIZEOF_POINTER__ > 4
struct MeasureObject {
    u8 kind;
    char pad1[0x17];
    N64cGuestPtr definition;
    char pad1C[0xE4];
    u32 flags;
    char pad104[0x14];
    N64cGuestPtr model;
    char pad11C[0xBC];
    N64cGuestPtr owner;
};
#else
#line 123
struct MeasureObject {
    u8 kind;
    char pad1[0x17];
    MeasureDefinition *definition;
    char pad1C[0xE4];
    u32 flags;
    char pad104[0x14];
    MeasureModel *model;
    char pad11C[0xBC];
    MeasureOwner *owner;
};
#endif

f32 InstHdr_GetActorReach(MeasureObject *object) {
    MeasureDefinition *definition;
top:
#if __SIZEOF_POINTER__ > 4
    definition = GUEST_GET(object->definition, MeasureDefinition *);
#else
#line 138
    definition = object->definition;
#endif
    switch (definition->kind) {
    case 11:
        if (object->kind == 1 && (object->flags & 0x300000) != 0 &&
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(GUEST_GET(object->owner, MeasureOwner *)->redirect, MeasureObject *) != 0) {
#else
#line 142
            object->owner->redirect != 0) {
#endif
#if __SIZEOF_POINTER__ > 4
            object = GUEST_GET(GUEST_GET(object->owner, MeasureOwner *)->redirect, MeasureObject *);
#else
#line 143
            object = object->owner->redirect;
#endif
            goto top;
        }
#if __SIZEOF_POINTER__ > 4
        return GUEST_GET(object->definition, MeasureDefinition *)->valueF0;
#else
#line 146
        return object->definition->valueF0;
#endif
    case 4:
    case 1:
        return definition->value2C;
    case 5:
        return definition->value18;
    default:
        if (object->kind == 2) {
#if __SIZEOF_POINTER__ > 4
            return Menu_ExpandFloatHighWord(GUEST_GET(GUEST_GET(object->model, MeasureModel *)->resource, MeasureResource *)->packedValue);
#else
#line 154
            return Menu_ExpandFloatHighWord(object->model->resource->packedValue);
#endif
        }
        return 0.0f;
    }
}

/* 8024E130_3.CPP */
void InstHdr_CopyActorPositionAndModel(void *actor, Triple t, void *positionOut, s32 *modelOut, s32 unusedPositionMode, s32 unusedModelMode);

extern f32 Region_GetPolygonHeight(struct Node75 *node, f32 x, f32 z);

extern void Barrel_ComputeTargetOffset(void *player, void *motionState, void *result);

/** Return a nested float field when the nested record type is one, else zero. */
float InstHdr_GetTypeOneResourceValue50(void *object) {
    Actor_u1 *actor = object;
#if __SIZEOF_POINTER__ > 4
    Resource_u1 *nested = GUEST_GET(actor->resource, Resource_u1 *);
#else
#line 170
    Resource_u1 *nested = actor->resource;
#endif
#line 171
    if (nested->kind == 1) {
        return nested->value50;
    }
    return 0.0f;
}

/** Return a nested float field when the nested record type is one, else zero. */
float InstHdr_GetActorTerritoryRadius(void *object) {
    Actor_u1 *actor = object;
#if __SIZEOF_POINTER__ > 4
    Resource_u1 *nested = GUEST_GET(actor->resource, Resource_u1 *);
#else
#line 180
    Resource_u1 *nested = actor->resource;
#endif
#line 181
    if (nested->kind == 1) {
        return nested->value3C;
    }
    return 0.0f;
}

void InstHdr_ProjectPositionToActorGround(void *actor, void *position, void *positionOut) {
    CVector3 *source = position;
    CVector3 *output = positionOut;
    ActorSurfaceSampleVector t;
    s32 groundNode;

    t.a = source->x;
    t.b = 0;
    t.c = source->z;
    InstHdr_CopyActorPositionAndModel(actor, *(Triple *)&t, positionOut, &groundNode, 0, 0);
#if __SIZEOF_POINTER__ > 4
    output->y = Region_GetPolygonHeight(GUEST_PTR(groundNode, struct Node75 *), output->x, output->z);
#else
#line 197
    output->y = Region_GetPolygonHeight((struct Node75 *)groundNode, output->x, output->z);
#endif
#line 198
}

/** Return offset 0x34 only when the type byte at offset 0 is 1. */
int InstHdr_GetTypeOneItemValue(void *actorStorage) {
    struct InstanceItemValueView *item = actorStorage;
    if (item->kind == 1) {
#if __SIZEOF_POINTER__ > 4
        return ((int)GUEST_GET_WORD(item->value));
#else
#line 204
        return (int)item->value;
#endif
#line 205
    }
    return 0;
}

/** Return the low three mode bits when the record type is one. */
int InstHdr_GetActorMotionState(void *levelActor) {
    LevelActor *actor = levelActor;
    if (actor->kind == 1) {
        return actor->motionState & 7;
    }
    return 0;
}

f32 InstHdr_GetActorGroundHeight(Shared_CollisionActor *actor)
{
  if ((actor->type) != 1)
  {
    if (actor)
    {
      return actor->y;
    }
    else
    {
      return actor->y;
    }
  }
  return actor->groundY;
}

/** Select one of two float fields according to the leading byte. */
float InstHdr_GetShadowGroundHeight(Shared_CollisionActor *object, s32 mode) {
    if (object->type != 1) {
        return object->y;
    }
    return object->groundY;
}

void *InstHdr_GetEnabledItemValue(struct InstanceItemValueView *item) {
#if __SIZEOF_POINTER__ > 4
    if (item->kind == 1 && GUEST_GET_WORD(item->value)!= 0 && (item->flags & 3) != 0) {
#else
#line 243
    if (item->kind == 1 && item->value != 0 && (item->flags & 3) != 0) {
#endif
#line 244
#if __SIZEOF_POINTER__ > 4
        return GUEST_GET(item->value, void *);
#else
#line 244
        return item->value;
#endif
#line 245
    }
    return 0;
}

void InstHdr_GetActorTargetOffset(u8 *player, void *vector) {
    CAIMovementInfo offset;

    if (*player == 1) {
        Barrel_ComputeTargetOffset(player, (char *)&((Player *)player)->motion, &offset);
        *(CVector3 *)vector = offset.first;
        return;
    }
    *(s32 *)vector = 0;
    ((Triple *)vector)->y = 0;
    ((Triple *)vector)->z = 0;
}

f32 InstHdr_GetActorTargetHeight(u8 *player) {
    CAIMovementInfo offset;
    if (*player == 1) {
        Barrel_ComputeTargetOffset(player, (char *)&((Player *)player)->motion, &offset);
        return offset.height;
    }
    return 0.0f;
}

/** Return the low three mode bits when the record type is one. */
int InstHdr_GetActorMotionFlags(void *levelActor) {
    LevelActor *actor = levelActor;
    if (actor->kind == 1) {
        return actor->motionState & 7;
    }
    return 0;
}

/* 8024E130_4.CPP */
extern struct PlayerMovementScalarView *Scene_GetModelRecordByIndexPointer(Shared_World *, void *);

/* Returns the float at offset 0x20 of the entry Scene_GetModelRecordByIndexPointer finds in g_world_AchieveUpdateresultsscreen for an object's
   key at 0x14, when the key's flag halfword at 2 has bit 0 set; zero otherwise. */

void InstHdr_CopyActorPositionAndModel(void *levelActor, Triple t, void *positionOut, s32 *modelOut, s32 unused6, s32 unused7) {
    char unused[0x150];
    Triple *output = positionOut;
    *output = t;
    *modelOut = ((LevelActor *)levelActor)->model;
}

int InstHdr_FindActorModelEntry(void *actorStorage) {
    int actorModel = ((LevelActor *)actorStorage)->model;
    int result = 0;
    if (actorModel != 0) {
#if __SIZEOF_POINTER__ > 4
        result = GUEST_WORD(int, Scene_GetModelRecordByIndexPointer(&g_world, GUEST_PTR(actorModel, void *)));
#else
#line 297
        result = (int)Scene_GetModelRecordByIndexPointer(&g_world, (void *)actorModel);
#endif
#line 298
    }
    return result;
}

f32 InstHdr_GetModelRecordValue20(struct ActorSurfaceKeyView *object) {
    struct PlayerMovementScalarView *entry;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(object->key)!= 0 && (GUEST_GET(object->key, struct StateFlags *)->flags & 1)) {
#else
#line 305
    if (object->key != 0 && (object->key->flags & 1)) {
#endif
#line 306
#if __SIZEOF_POINTER__ > 4
        entry = Scene_GetModelRecordByIndexPointer(&g_world, GUEST_GET(object->key, void *));
#else
#line 306
        entry = Scene_GetModelRecordByIndexPointer(&g_world, object->key);
#endif
#line 307
        if (entry != 0) {
            return entry->scalar;
        }
    }
    return 0.0f;
}

/** Return floating-point zero to callers at VRAM 0x8024E854. */
float InstHdr_ReturnUnusedActorFloat(void) {
    return 0.0f;
}

f32 InstHdr_GetActorTriangleTopOffset(void *actor) {
    f32 previousVertexHeight;
    f32 upperPairHeight;
    f32 highestVertexHeight;
    void *groundTriangle;
#if __SIZEOF_POINTER__ > 4
    groundTriangle = GUEST_GET((((struct ActorSurfaceHeightView *) ((s8 *) actor))->groundTriangle), void *);
#else
#line 324
    groundTriangle = (((struct ActorSurfaceHeightView *) ((s8 *) actor))->groundTriangle);
#endif
#line 325
#if __SIZEOF_POINTER__ > 4
    upperPairHeight = (((struct PaddedFloatView *) (GUEST_GET(((struct Node75 *) ((s8 *) groundTriangle))->cur, s8 *)))->value);
#else
#line 325
    upperPairHeight = (((struct PaddedFloatView *) ((s8 *) ((struct Node75 *) ((s8 *) groundTriangle))->cur))->value);
#endif
#line 326
#if __SIZEOF_POINTER__ > 4
    previousVertexHeight = (((struct PaddedFloatView *) (GUEST_GET(((struct Node75 *) ((s8 *) groundTriangle))->prev, s8 *)))->value);
#else
#line 326
    previousVertexHeight = (((struct PaddedFloatView *) ((s8 *) ((struct Node75 *) ((s8 *) groundTriangle))->prev))->value);
#endif
#line 327
    if (!(previousVertexHeight <= upperPairHeight)) {
        upperPairHeight = previousVertexHeight;
    }
#if __SIZEOF_POINTER__ > 4
    highestVertexHeight = (((struct PaddedFloatView *) (GUEST_GET(((struct Node75 *) ((s8 *) groundTriangle))->next, s8 *)))->value);
#else
#line 330
    highestVertexHeight = (((struct PaddedFloatView *) ((s8 *) ((struct Node75 *) ((s8 *) groundTriangle))->next))->value);
#endif
#line 331
    if (!(upperPairHeight <= highestVertexHeight)) {
        highestVertexHeight = upperPairHeight;
    }
    return highestVertexHeight - (((struct ActorSurfaceHeightView *) ((s8 *) actor))->surfaceBaseHeight);
}

f32 InstHdr_GetActorTriangleBottomOffset(void *actor) {
    f32 previousVertexHeight;
    f32 lowerPairHeight;
    f32 lowestVertexHeight;
    void *groundTriangle;
#if __SIZEOF_POINTER__ > 4
    groundTriangle = GUEST_GET((((struct ActorSurfaceHeightView *) ((s8 *) actor))->groundTriangle), void *);
#else
#line 342
    groundTriangle = (((struct ActorSurfaceHeightView *) ((s8 *) actor))->groundTriangle);
#endif
#line 343
#if __SIZEOF_POINTER__ > 4
    lowerPairHeight = (((struct PaddedFloatView *) (GUEST_GET(((struct Node75 *) ((s8 *) groundTriangle))->cur, s8 *)))->value);
#else
#line 343
    lowerPairHeight = (((struct PaddedFloatView *) ((s8 *) ((struct Node75 *) ((s8 *) groundTriangle))->cur))->value);
#endif
#line 344
#if __SIZEOF_POINTER__ > 4
    previousVertexHeight = (((struct PaddedFloatView *) (GUEST_GET(((struct Node75 *) ((s8 *) groundTriangle))->prev, s8 *)))->value);
#else
#line 344
    previousVertexHeight = (((struct PaddedFloatView *) ((s8 *) ((struct Node75 *) ((s8 *) groundTriangle))->prev))->value);
#endif
#line 345
    if (!(lowerPairHeight <= previousVertexHeight)) {
        lowerPairHeight = previousVertexHeight;
    }
#if __SIZEOF_POINTER__ > 4
    lowestVertexHeight = (((struct PaddedFloatView *) (GUEST_GET(((struct Node75 *) ((s8 *) groundTriangle))->next, s8 *)))->value);
#else
#line 348
    lowestVertexHeight = (((struct PaddedFloatView *) ((s8 *) ((struct Node75 *) ((s8 *) groundTriangle))->next))->value);
#endif
#line 349
    if (!(lowestVertexHeight <= lowerPairHeight)) {
        lowestVertexHeight = lowerPairHeight;
    }
    return (((struct ActorSurfaceHeightView *) ((s8 *) actor))->surfaceBaseHeight) - lowestVertexHeight;
}

s32 InstHdr_HasTypeOneFlagOne(void *actorStorage)
{
    LevelActor *actor = actorStorage;
  int constantTrue;
  constantTrue = 1;
  if ((actor->kind) != 1)
  {
    if (constantTrue)
    {
      return 0;
    }
  }
  return (actor->flags) & 1;
}

/* 8024E914.CPP */
extern int Scene_GetModelIdAtIndex(void *world, int modelIndex);

int InstHdr_GetActorType(void *prop) {
    if (((LevelActor *)prop)->kind == 1) {
        return ((LevelActor *)prop)->type;
    }
    return Scene_GetModelIdAtIndex(&g_world, (u16)((LevelActor *)prop)->modelIndex);
}

/** Return the selected record field, or negative one for another type. */
int InstHdr_GetActorMotionIndex(void *record) {
    int result = -1;
    if (((LevelActor *)record)->kind == 1) {
        result = ((LevelActor *)record)->motionIndex;
    }
    return result;
}

#if defined(VERSION_US)
unsigned int k_InsthdrGetactorshadowradiusEncodedWords[3] = {
    0x46540200, 0x00009410, 0x000B0000,
};
#endif

/* 8024E130.CPP */
/** Return the zero status used by callers at VRAM 0x8024E130. */
int InstHdr_ReturnUnusedActorStatus(void) {
    return 0;
}

/** Return zero. */
int InstHdr_ReturnUnusedActorStatusAlternate(void) {
    return 0;
}

/** Return the empty result used by callers at VRAM 0x8024E140. */
int InstHdr_ReturnUnusedActorQuery(void) {
    return 0;
}

/** Return whether this object is active for its current behavior class. */
s32 InstHdr_CanActorCastShadow(void *actor) {
    if (*(u8 *)actor == 1) {
        if ((((LevelActor *)actor)->flags & 0x300000) != 0) {
            return 1;
        }
    }
#if __SIZEOF_POINTER__ > 4
    switch (GUEST_GET(((LevelActor *)actor)->definition, struct ActorDefinitionFlagsView *)->kind) {
#else
#line 418
    switch (((LevelActor *)actor)->definition->kind) {
#endif
#line 419
    case 1:
    case 2:
    case 5:
    case 8:
    case 9:
        return 1;
    default:
        return 0;
    }
}

s32 InstHdr_HasEnabledMotionHooks(void *actor) {
    if (*(u8 *)actor != 1) {
        return 0;
    }
    if (!(((LevelActor *)actor)->flags & 0x2000)) {
        return 0;
    }
#if __SIZEOF_POINTER__ > 4
    actor = GUEST_GET(((ActorMotionState *)((Player *)actor)->motion)->hooks, void *);
#else
#line 437
    actor = ((ActorMotionState *)((Player *)actor)->motion)->hooks;
#endif
#line 438
    if (actor == 0) {
        goto ret1;
    }
    if (((ActorMotionHooks *)actor)->flags & 0x10000) {
        return 0;
    }
ret1:
    return 1;
}

/* Reports whether an actor's current state counts as active: states 1 and 5 always do, and state 11 does for a live mirrored actor whose controller flag at 0x80C is set or for which Cinema_IsSequenceInWindow agrees. */

extern s32 Cinema_IsSequenceInWindow(void);

s32 InstHdr_IsActorControllerActive(char *actor)
{
#if __SIZEOF_POINTER__ > 4
    switch (GUEST_GET(((LevelActor *)actor)->definition, struct ActorDefinitionFlagsView *)->kind) {
#else
#line 454
    switch (((LevelActor *)actor)->definition->kind) {
#endif
#line 455
    case 1:
    case 5:
        return 1;
    case 11:
        if (*(u8 *)actor != 1) {
            return 0;
        }
        if (!(((LevelActor *)actor)->flags & 0x300000)) {
            return 0;
        }
#if __SIZEOF_POINTER__ > 4
        if ((GUEST_GET(((Shared_Actor *)actor)->entity, Player *))->controllerEnabled != 0 || Cinema_IsSequenceInWindow() != 0) {
#else
#line 465
        if (((Player *)((Shared_Actor *)actor)->entity)->controllerEnabled != 0 || Cinema_IsSequenceInWindow() != 0) {
#endif
#line 466
            return 1;
        }
        return 0;
    }
    return 0;
}

/** Return bit two of the nested state word. */
unsigned int InstHdr_UsesGroundRotation(char *object) {
#if __SIZEOF_POINTER__ > 4
    return ((GUEST_GET(((LevelActor *)object)->definition, struct NavigationTrack *))->flags >> 2) & 1;
#else
#line 475
    return (((struct NavigationTrack *)((LevelActor *)object)->definition)->flags >> 2) & 1;
#endif
#line 476
}

/** Report whether the object pointed to at offset 0x18 equals one. */
int InstHdr_IsDefinitionKindOne(LevelActor *actor) {
#if __SIZEOF_POINTER__ > 4
    return GUEST_GET(actor->definition, struct ActorDefinitionFlagsView *)->kind == 1;
#else
#line 480
    return actor->definition->kind == 1;
#endif
#line 481
}

int InstHdr_UsesDefaultDefinitionHandling(LevelActor *source) {
#if __SIZEOF_POINTER__ > 4
    switch (GUEST_GET(source->definition, struct ActorDefinitionFlagsView *)->kind) {
#else
#line 484
    switch (source->definition->kind) {
#endif
#line 485
        case 0: case 2: case 3: case 5: case 6: case 7: case 8: case 10: case 12: case 13: case 14:
        default:
            return 1;
        case 1: case 4: case 9: case 11:
            return 0;
    }
}

/* 800C3D3C.CPP */
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_INSTANCE_INSTHDR_INSTHDR_GETACTORSHADOWRADIUS_C.H")
#include "../../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_INSTANCE_INSTHDR_INSTHDR_GETACTORSHADOWRADIUS_C.H"
#endif
#endif
/* end of guest layout checks */
