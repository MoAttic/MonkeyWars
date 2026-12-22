#include <math.h>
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
#include "RENDER/GETPACKSECTION.H"
#include "COMMON/GAME_SESSION.H"
#include "renderer/r_plugin.h"

/* SCENE_12.CPP */
/* Draws each selected entry in the object range with shared position and scale. */

extern void * Rumble_AllocatePoolNode(void *, void *, CVector3, f32, f32, void *);
#line 25

/**
 * Draws one full surface color fade through the renderer plugin, inside the open frame.
 *
 * @param color Red, green, blue and alpha of the fade.
 * @param width Design width of the surface in pixels.
 * @param height Design height of the surface in pixels.
 */
static void Scene_DrawFade(const u8 color[4], s32 width, s32 height) {
    const MoTechRendererApi *api = R_RendererApi();
    const MoTechQuad quad = {
        .dst = {0.0f, 0.0f, (float)width, (float)height},
        .color = {color[0], color[1], color[2], color[3]},
    };
    (void)api->draw_quad(api->self, &quad); /* the plugin logs a refusal through the host */
}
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
            entry = (void *)(((char *)(object->actors)) + offset);
#line 47
            field = (((struct Def *)(entry->definition)))->type;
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
            entry = (void *)(((char *)(object->actors)) + offset);
#line 77
            field = (((struct Def *)(entry->definition)))->type;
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
    StridedTable *table = ((StridedTable *)(world->stridedRecords));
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
 clipGroups=((StridedTable *)(scene->clipGroupKeys));
#line 102
 firstValue=scaleFirst;secondValue=scaleSecond;
#line 103
 data=clipGroups->data;count=clipGroups->count;
 if(Defs_FindSortedGroupRange(data,count,group,&groupFirstIndex,&groupLastIndex)) {
  for(i=groupFirstIndex;i<=groupLastIndex;i++) {
   clipRecords=((StridedTable *)(scene->clipDefinitions));
#line 107
   Rumble_AllocatePoolNode(((void *)(resource)),(char *)clipRecords+(i*clipRecords->stride+8),pos,firstValue,secondValue,0);
  }
 }
}

void *Scene_GetActorDefinition(void *world, s32 index) {
    Shared_World *scene = world;
    if (index == -1) return 0;
    return GetPackSection(scene->actorDefinitions, index);
}

void *Scene_FindActorDefinition(Shared_World *world, s32 selection, s32 modelKind) {
    s32 *descriptor;
    s32 count;
    s32 i;
    ActorDefinitionHeader *entry;

    descriptor = ((s32 *)(world->actorDefinitions));
#line 133
    count = *descriptor;
    for (i = 0; i < count; i++) {
        entry = GetPackSection(((void *)(world->actorDefinitions)), i);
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
    SceneActorMatchRecord *base = ((SceneActorMatchRecord *)(container->actors));
#line 155
    s32 count = 0;
    SceneActorMatchRecord *rec;

    for (; i < end; i++) {
        rec = &base[i];
        if (count >= max) {
            return count;
        }
        if ((key0 == -1 || rec->modelId == key0) && (key1 == -1 || ((struct SceneActorMatchDescriptor *)(rec->kindDescriptor))->kindId == key1)
#line 164
            && (key2 == -1 || ((struct SceneActorMatchDescriptor *)(rec->kindDescriptor))->teamId == key2)) {
#line 165
            *out++ = rec;
            count++;
        }
    }
    return count;
}

/** Converts a float to a 32 bit word, truncating toward zero and saturating at the word limits. */
static u32 R_F32ToU32(f32 value) {
    if (isnan(value)) return 0x7FFFFFFFu;
    if (value >= 4294967296.0f) return 0xFFFFFFFFu;
    if (value <= -2147483648.0f) return 0x80000000u;
    return value < 0.0f ? (u32)(s32)value : (u32)value;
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
        entry = &((ColorEntry *)&g_emacText)[world->selectionState];
        if (entry->value != 0.0f) {
            color[0] = entry->red;
            color[1] = entry->green;
            color[2] = entry->blue;
            alpha = (world->selectionTimer * g_transitionAlphaScaleTable[1]) /
                    entry->value;
            {
                converted = (s32)R_F32ToU32(alpha);
            }
            color[3] = converted;
            {
                const u8 fade[4] = {(u8)color[0], (u8)color[1], (u8)color[2], (u8)color[3]};
                Scene_DrawFade(fade, g_hudReferenceViewportWidth, g_hudReferenceViewportHeight);
            }
#line 206
        }
    }
}

/* SCENE_13.CPP */
char *Scene_GetPlatformRoute(void *world, s32 index) {
    return GetPackSection(GetPackSection((((void *)(((struct SceneNestedPackSectionTableView *) ((s8 *) world))->nestedSectionTable))), index), 0);
#line 213
}
