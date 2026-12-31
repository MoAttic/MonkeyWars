#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "SCENE/SCENE_STEP.H"
#include "COMMON/OBJRECAT5F14.H"
#include "COMMON/LONE/SCREEN_IMAGE_RESOURCES_ENABLED.H"
#include "COMMON/LONE/g_defaultCameraSurfaceType.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/WORLD.H"
#include "COMMON/S1.H"
#include "TYPES.H"
#include "SYSTEM/LIST.H"
#include "SYSTEM/LIST.H"
#include "COMMON/GAME_SYSTEM_CALLS.H"
#include "ENGINE/ANIMPOOL/ANIMPOOL_SPAWNSCENEEFFECT.H"

/* Spawns an effect in a scene when effects are enabled and a count is given: resolves a missing effect id
 * from the variant (Scene_FindModelIdIndex, giving up when unknown) and a default variant from the id
 * (Scene_GetModelIdAtIndex), takes a node from the scene's free list when allowed (see may_take_slot),
 * moves it to the active list and attaches the counted reference, then
 * initialises it through Gobjinst_InitializeActor with the position, scale, direction and colour vectors and starts it
 * with Gobjinst_DispatchActorTypeUpdate. Returns the effect or 0. */








extern s32 Scene_FindModelIdIndex(struct Shared_World *, s32);

extern s32 Scene_GetModelIdAtIndex(void *, s32);

extern void Gobjinst_InitializeActor(LevelActor *, s32, s32, s32, void *, s32, void *, f32, CVector3, s32, CVector3, CVector3);

extern void Gobjinst_DispatchActorTypeUpdate(LevelActor *);

/* Culls a scene's active effects against the step volume: effects whose bounds overlap it are passed to Scene_RegisterActorInSceneLists and, when idle, drop their counted reference; the others are
 * reset, release their reference, and are unlinked from the active list (List_RemoveIntrusive) and returned to
 * the free list (List_AppendIntrusive). */




extern void Scene_RegisterActorInSceneLists(void *, LevelActor *);

/* Whether two ranges share more than an end point. */
static inline s32 ranges_overlap(f32 min, f32 max, f32 other_min, f32 other_max) {
    return max > other_min && min < other_max;
}

static inline s32 overlaps(LevelActor *effect) {
    if (!ranges_overlap(g_stepVolumeBounds.min.x, g_stepVolumeBounds.max.x, effect->bounds.min.x, effect->bounds.max.x)) {
        return 0;
    }
    if (!ranges_overlap(g_stepVolumeBounds.min.z, g_stepVolumeBounds.max.z, effect->bounds.min.z, effect->bounds.max.z)) {
        return 0;
    }
    return ranges_overlap(g_stepVolumeBounds.min.y, g_stepVolumeBounds.max.y, effect->bounds.min.y, effect->bounds.max.y);
}

SceneActor *Animpool_SpawnSceneEffect(struct CAnimPool *scene, s32 id, s32 variant, void *count, void *owner, CVector3 position, f32 scale,
                      CVector3 direction, CVector3 color, s32 *ref) {
    SceneActor *effect;

    if (g_screenImageResourcesEnabled == 0 || count == 0) {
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
    effect = Animpool_AcquireSceneEffect(scene, ref);
    if (effect == 0) {
        return 0;
    }
    Gobjinst_InitializeActor(&effect->actor, id, variant, g_defaultCameraSurfaceType, count, -1, owner, scale, position, 0x80000, color, direction);
    Gobjinst_DispatchActorTypeUpdate(&effect->actor);
    return effect;
}

void Animpool_UpdateSceneEffects(struct CAnimPool *scene, void *world) {
    SceneActor *effect;
    SceneActor *next;
    LevelActor *actor;

    effect = scene->UsedList.head;
    if (effect == 0) {
        return;
    }
    do {
    next_effect:
        next = effect->next;
        actor = &effect->actor;
        if (overlaps(actor)) {
            Scene_RegisterActorInSceneLists(world, actor);
            if (effect->ref != 0 && actor->behavior.health == 0) {
                *effect->ref -= 1;
                effect->ref = 0;
            }
        } else {
            actor->behavior.health = 0;
            actor->flags = (s32)((u32)actor->flags & ~0x200U);
            if (effect->ref != 0) {
                *effect->ref -= 1;
            }
            List_RemoveIntrusive(&scene->UsedList, effect);
            List_AppendIntrusive(&scene->FreeList, effect);
        }
        effect = next;
    } while (0);
    if (effect != 0) {
        goto next_effect;
    }
}

/* The actors the spawners of a small stage may have in it at once. */
enum { SPAWNED_ACTORS_MAX = 3 };

/* Whether an actor may take a slot. Only the actors that a spawner of the level counts have a limit, and only they fill
 * it. What a fighter throws or wears has no count: it takes any free slot. */
static bool may_take_slot(const struct CAnimPool *effectPool, const s32 *referenceCount) {
    if (g_world.visibilityEnabled != 0 || referenceCount == 0) {
        return true;
    }
    s32 spawned = 0;
    for (const SceneActor *actor = effectPool->UsedList.head; actor != 0; actor = actor->next) {
        spawned += actor->ref != 0 ? 1 : 0;
    }
    return spawned < SPAWNED_ACTORS_MAX;
}

void *Animpool_AcquireSceneEffect(struct CAnimPool *effectPool, s32 *referenceCount) {
    SceneActor *acquiredEffect;

    if (may_take_slot(effectPool, referenceCount)) {
        acquiredEffect = effectPool->FreeList.head;
        if (acquiredEffect != 0) {
            List_RemoveIntrusive(&effectPool->FreeList, acquiredEffect);
            List_PrependIntrusive(&effectPool->UsedList, acquiredEffect);
            acquiredEffect->ref = referenceCount;
            if (referenceCount != 0) {
                *referenceCount += 1;
            }
        }
        return acquiredEffect;
    }
    return 0;
}
