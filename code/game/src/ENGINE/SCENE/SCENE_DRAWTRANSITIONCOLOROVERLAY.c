#include "COMMON/WORLDRECAT1B6A4.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/WORLD.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/LIGHT_VOLUME_AND_TRIGGER_VIEWS.H"
#include "COMMON/COLORENTRY.H"
#include "ENGINE/SCENE_SETLEVELACTORSTATEBIT.H"
#include "COMMON/WORLDSORTENTRY.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/ANIMATIONTRIGGERDEFINITION.H"
#include "ENGINE/SCENE_DRAWTRANSITIONCOLOROVERLAY.H"
#include "SYSTEM/DEFS.H"
#include "RENDER/SETN64_GETPACKSECTION.H"
#include "COMMON/GAME_SESSION.H"

/* SCENE_12.CPP */
/* Draws each selected entry in the object range with shared position and scale. */

extern void * Rumble_AllocatePoolNode(void *, void *, CVector3, f32, f32, void *);
#line 25

#if __SIZEOF_POINTER__ > 4
extern void n64c_native_render_submit_transition_overlay(u8 r, u8 g, u8 b, u8 a,
                                                         s32 ref_width, s32 ref_height);
#else
#line 26
extern void SetN64_DrawColorRectangle(void *unused, s8 *color, s32 left, s32 top,
                          s32 right, s32 bottom);
#endif
#line 28

void Scene_SetTypeThreeActorStateBits(void *world) {
    Shared_World *object;
    s32 count;
    s32 i;
    s32 offset;
    LevelActor *entry;
    s32 field;
    s32 three;

    object = world;
    count = object->actorCount;
    i = 0;
    if (count > 0) {
        three = 3;
        offset = 0;
        do {
            object = world;
#if __SIZEOF_POINTER__ > 4
            entry = (void *)(GUEST_GET(object->actors, char *) + offset);
#else
#line 46
            entry = (void *)((char *)object->actors + offset);
#endif
#line 47
#if __SIZEOF_POINTER__ > 4
            field = (GUEST_GET(entry->definition, struct Def *))->type;
#else
#line 47
            field = ((struct Def *)entry->definition)->type;
#endif
#line 48
            if (field != three) {
                i += 1;
            } else {
                Rumble_SetActorStateBit(world, entry, 1);
                i += 1;
            }
            offset += 744;
        } while (i < count);
    }
}

void Scene_ClearTypeThreeActorStateBits(void *world) {
    Shared_World *object;
    s32 count;
    s32 i;
    s32 offset;
    LevelActor *entry;
    s32 field;
    s32 three;

    object = world;
    count = object->actorCount;
    i = 0;
    if (count > 0) {
        three = 3;
        offset = 0;
        do {
            object = world;
#if __SIZEOF_POINTER__ > 4
            entry = (void *)(GUEST_GET(object->actors, char *) + offset);
#else
#line 76
            entry = (void *)((char *)object->actors + offset);
#endif
#line 77
#if __SIZEOF_POINTER__ > 4
            field = (GUEST_GET(entry->definition, struct Def *))->type;
#else
#line 77
            field = ((struct Def *)entry->definition)->type;
#endif
#line 78
            if (field != three) {
                i += 1;
            } else {
                Rumble_SetActorStateBit(world, entry, 0);
                i += 1;
            }
            offset += 744;
        } while (i < count);
    }
}

/** Return an indexed record from the world's strided table. */
void *Scene_GetEffectCurveRecord(Shared_World *world, s32 index) {
#if __SIZEOF_POINTER__ > 4
    StridedTable *table = GUEST_GET(world->stridedRecords, StridedTable *);
#else
#line 91
    StridedTable *table = world->stridedRecords;
#endif
#line 92
    void *base = table;
    char *bytes = base;
    s32 stride = table->stride;
    return bytes + (index * stride + 8);
}

/* The position goes in XMM registers as a CVector3 and the resource is the rumble pool pointer, as the callee takes them. */
void CScene_StartEventClips(ObjectCSceneStartEventClips *scene,void *resource,s32 group,CVector3 pos,f32 scaleFirst,f32 scaleSecond) {
#line 99
 s32 groupFirstIndex,groupLastIndex; void *data; s32 count; StridedTable *clipRecords; s32 i; StridedTable *clipGroups;
 f32 firstValue,secondValue;
#if __SIZEOF_POINTER__ > 4
 clipGroups=GUEST_GET(scene->clipGroupKeys, StridedTable *);
#else
#line 101
 clipGroups=scene->clipGroupKeys;
#endif
#line 102
 firstValue=scaleFirst;secondValue=scaleSecond;
#line 103
 data=clipGroups->data;count=clipGroups->count;
 if(Defs_FindSortedGroupRange(data,count,group,&groupFirstIndex,&groupLastIndex)) {
  for(i=groupFirstIndex;i<=groupLastIndex;i++) {
#if __SIZEOF_POINTER__ > 4
   clipRecords=GUEST_GET(scene->clipDefinitions, StridedTable *);
#else
#line 106
   clipRecords=scene->clipDefinitions;
#endif
#line 107
   Rumble_AllocatePoolNode(GUEST_PTR(resource, void *),(char *)clipRecords+(i*clipRecords->stride+8),pos,firstValue,secondValue,0);
  }
 }
}

void *Scene_GetActorDefinition(void *world, s32 index) {
    void *result;

    if (index == -1) {
        goto ret_null;
    }
#if __SIZEOF_POINTER__ > 4
    result = SetN64_GetPackSection(GUEST_GET(((struct ScenePackSectionTableView *) ((s8 *) world))->sectionTable, void *), index);
#else
#line 118
    result = SetN64_GetPackSection(((struct ScenePackSectionTableView *) ((s8 *) world))->sectionTable, index);
#endif
#line 119
    goto end;
ret_null:
    result = 0;
end:
    return result;
}

void *Scene_FindActorDefinition(Shared_World *world, s32 selection, s32 modelKind) {
    s32 *descriptor;
    s32 count;
    s32 i;
    ActorDefinitionHeader *entry;

#if __SIZEOF_POINTER__ > 4
    descriptor = GUEST_GET(world->actorDefinitions, s32 *);
#else
#line 132
    descriptor = world->actorDefinitions;
#endif
#line 133
    count = *descriptor;
    for (i = 0; i < count; i++) {
#if __SIZEOF_POINTER__ > 4
        entry = SetN64_GetPackSection(GUEST_GET(world->actorDefinitions, void *), i);
#else
#line 135
        entry = SetN64_GetPackSection(world->actorDefinitions, i);
#endif
#line 136
        if (selection != -1 && entry->kind != selection) {
            continue;
        }
        if (modelKind == -1) {
            return entry;
        }
        if (entry->character != modelKind) {
            continue;
        }
        return entry;
    }
    return 0;
}

/* Collects up to max records of container (indices actorCursor to actorCount) whose modelId, kindDescriptor->kindId and kindDescriptor->teamId match key0, key1 and key2 (each skipped when -1) into out, returning the count. */
s32 Scene_CollectMatchingLevelActors(Container *container, s32 key0, s32 key1, s32 key2, SceneActorMatchRecord **out, s32 max) {
    s32 i = container->actorCursor;
    s32 end = container->actorCount;
#if __SIZEOF_POINTER__ > 4
    SceneActorMatchRecord *base = GUEST_GET(container->actors, SceneActorMatchRecord *);
#else
#line 154
    SceneActorMatchRecord *base = container->actors;
#endif
#line 155
    s32 count = 0;
    SceneActorMatchRecord *rec;

    for (; i < end; i++) {
        rec = &base[i];
        if (count >= max) {
            return count;
        }
#if __SIZEOF_POINTER__ > 4
        if ((key0 == -1 || rec->modelId == key0) && (key1 == -1 || GUEST_GET(rec->kindDescriptor, struct SceneActorMatchDescriptor *)->kindId == key1)
#else
#line 163
        if ((key0 == -1 || rec->modelId == key0) && (key1 == -1 || rec->kindDescriptor->kindId == key1)
#endif
#line 164
#if __SIZEOF_POINTER__ > 4
            && (key2 == -1 || GUEST_GET(rec->kindDescriptor, struct SceneActorMatchDescriptor *)->teamId == key2)) {
#else
#line 164
            && (key2 == -1 || rec->kindDescriptor->teamId == key2)) {
#endif
#line 165
            *out++ = rec;
            count++;
        }
    }
    return count;
}

void Scene_DrawTransitionColorOverlay(Shared_World *world) {
    s8 color[4];
    s32 state;
    ColorEntry *entry;
    f32 alpha;
    s32 converted;

    state = world->frozen;
    if (state == 0) {
        return;
    }
    if (state < 0) {
        return;
    }
    if (state >= 3) {
        return;
    }
    {
        entry = &g_emacText[world->selectionState];
        if (entry->value != 0.0f) {
            color[0] = entry->red;
            color[1] = entry->green;
            color[2] = entry->blue;
            alpha = (world->selectionTimer * g_transitionAlphaScaleTable[1]) /
                    entry->value;
#if RAGE_NATIVE_SETTINGS
            {
                extern u32 n64c_f32_to_u32(f32);
                converted = (s32)n64c_f32_to_u32(alpha);
            }
#else
            if (!(g_transitionAlphaUnsignedConversionBase <= alpha)) {
                converted = (s32)alpha;
            } else {
                converted = (s32)(alpha - g_transitionAlphaUnsignedConversionBase);
                converted |= 0x80000000;
            }
#endif
            color[3] = converted;
#if __SIZEOF_POINTER__ > 4
            n64c_native_render_submit_transition_overlay((u8)color[0], (u8)color[1], (u8)color[2],
                                                         (u8)color[3], g_hudReferenceViewportWidth,
                                                         g_hudReferenceViewportHeight);
#else
#line 204
            SetN64_DrawColorRectangle(&g_gameSession, color, 0, 0, g_hudReferenceViewportWidth,
                          g_hudReferenceViewportHeight);
#endif
#line 206
        }
    }
}

/* SCENE_13.CPP */
char *Scene_GetPlatformRoute(void *world, s32 index) {
#if __SIZEOF_POINTER__ > 4
    return SetN64_GetPackSection(SetN64_GetPackSection((GUEST_GET(((struct SceneNestedPackSectionTableView *) ((s8 *) world))->nestedSectionTable, void *)), index), 0);
#else
#line 212
    return SetN64_GetPackSection(SetN64_GetPackSection((((struct SceneNestedPackSectionTableView *) ((s8 *) world))->nestedSectionTable), index), 0);
#endif
#line 213
}
