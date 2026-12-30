#include "COMMON/WORLD.H"
#include "COMMON/LONE/SCREEN_IMAGE_RESOURCES_ENABLED.H"
#include "COMMON/LONE/g_defaultCameraSurfaceType.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/OBJRECAT5F14.H"
#include "COMMON/VERSION_CALLS.H"

/* Spawns the effect of an item variant: resolves the variant's effect id, loads its descriptor and first record, takes the effect count from the record's model and turns the colour vector by the record's angle, then spawns the effect through the inline spawner of Animpool_SpawnDescribedSceneEffect with the given owner, position, scale, direction and counted reference, releasing both resources. Adapted from Animpool_SpawnDescribedSceneEffect with the descriptor loading added. */
#include "TYPES.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "SCENE/CACHE_ALLOCATERESOURCEAT.H"
#include "SYSTEM/LIST.H"
#include "SYSTEM/LIST.H"
#include "RENDER/GETPACKSECTION.H"
#include "RENDER/RANGENODE.H"
extern s32 GetDirectoryEntry(void *, s32, s32);
extern s32 LocatePackSection(void *, s32, s32, s32 *);
extern void *Scene_GetActorDefinition(void *, s32);
#include "COMMON.H"
extern void Graphu64_ScaleVector(CVector3 *, CVector3 *, f32);
struct Shared_World;
extern s32 Scene_FindModelIdIndex(struct Shared_World *, s32);
extern s32 Scene_GetModelIdAtIndex(void *, s32);
extern void Gobjinst_InitializeActor(LevelActor *, s32, s32, s32, void *, s32, void *, f32, CVector3, s32, CVector3, CVector3);
extern void Gobjinst_DispatchActorTypeUpdate(LevelActor *);
static inline SceneActor *take_effect(struct CAnimPool *scene, s32 *ref) {
    SceneActor *effect;
    if (g_world.visibilityEnabled == 0 && (unsigned int)scene->UsedList.count >= 3) {
        return 0;
    }
    effect = scene->FreeList.head;
    if (effect != 0) {
        List_RemoveIntrusive(&scene->FreeList, effect);
        List_PrependIntrusive(&scene->UsedList, effect);
        effect->ref = ref;
        if (ref != 0) {
            *ref += 1;
        }
    }
    return effect;
}
static inline SceneActor *spawn_effect(struct CAnimPool *scene, s32 id, s32 variant, void *count, void *owner, CVector3 position,
                                   f32 scale, CVector3 direction, CVector3 color, s32 *ref) {
    SceneActor *effect;
    if (g_screenImageResourcesEnabled == 0) {
        return 0;
    }
    if (count == 0) {
        return 0;
    }
    if (id == -1) {
        id = Scene_FindModelIdIndex(&g_world, variant);
        if (id == -1) {
            return 0;
        }
    }
    if ((unsigned int)(variant + 1) < 2) {
        variant = Scene_GetModelIdAtIndex(&g_world, id);
    }
    effect = take_effect(scene, ref);
    if (effect == 0) {
        return 0;
    }
    Gobjinst_InitializeActor(&effect->actor, id, variant, g_defaultCameraSurfaceType, count, -1, owner, scale, position, 0x80000, color, direction);
    Gobjinst_DispatchActorTypeUpdate(&effect->actor);
    return effect;
}
#include "PORT/ANIM_CLIP.H"

/* The two reads of the animation object's resources go through bounded decoders (code/assets/anim_clip.h): the
 * descriptor's section table, then the effect record of the clip pack. A descriptor or record that is cut short, or whose
 * offsets do not ascend, spawns nothing instead of being walked past its end. */
SceneActor *Animpool_SpawnAnimationObject(struct CAnimPool *scene, s32 variant, void *owner, CVector3 position, f32 scale, CVector3 direction,
                      CVector3 color, s32 *ref) {
    SceneActor *effect;
    s32 id;
    s32 key;
    void **descriptor;
    void **resource;
    unsigned short info[2];
    void *count;
    s32 size;
    s32 clipKey;
    effect = 0;
    id = Scene_FindModelIdIndex(&g_world, variant);
    if (id != -1) {
        key = GetDirectoryEntry(((void *)(((uintptr_t)((uintptr_t)(g_world.indexedDirectory))))), g_world.indexedBank, id);
        descriptor = (void **)Cache_RequestResource(0, (u32)key, (u32)key, 24,0, 0, 0, s_animObjectIndexText, 1);
        if (descriptor != 0) {
            if (Anim_LocateSection(*descriptor, key, 0, &clipKey, &size) != 0) {
                resource = (void **)Cache_RequestResource(0, (u32)clipKey, (u32)clipKey, (u32)size, 0, 0, 0, s_animObjectInfoText, 1);
                if (resource != 0) {
                    if (Anim_ObjectInfoForResource(*resource, info) != 0) {
                        count = Scene_GetActorDefinition(&g_world, info[0]);
                        Graphu64_ScaleVector(&color, &color, Menu_ExpandFloatHighWord(info[1]));
                        effect = spawn_effect(scene, id, variant, count, owner, position, scale, direction, color, ref);
                    }
                    Cache_UnlockResource(0, (struct CacheResourceNode *)resource);
                }
            }
            Cache_UnlockResource(0, (struct CacheResourceNode *)descriptor);
        }
    }
    return effect;
}
