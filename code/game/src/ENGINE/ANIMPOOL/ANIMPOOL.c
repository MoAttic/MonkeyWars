#include "COMMON/WORLD.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/OBJRECAT5F14.H"
#include "COMMON/VERSION_CALLS.H"
#include "COMMON/GAME_SYSTEM_CALLS.H"

/* Spawns the effect of an item variant: resolves the variant's effect id, loads its descriptor and first record, takes the effect count from the record's model and turns the colour vector by the record's angle, then spawns the effect through Animpool_SpawnSceneEffect with the given owner, position, scale, direction and counted reference, releasing both resources. */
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
                        effect = Animpool_SpawnSceneEffect(scene, id, variant, count, owner, position, scale, direction, color, ref);
                    }
                    Cache_UnlockResource(0, (struct CacheResourceNode *)resource);
                }
            }
            Cache_UnlockResource(0, (struct CacheResourceNode *)descriptor);
        }
    }
    return effect;
}
