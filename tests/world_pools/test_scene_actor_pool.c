/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The world's pool of animated scene actors: a slot keeps its place in the lists whatever its actor holds, a release gives
 * the slot back to the same pool, and the spawners find a live actor of kind 4 through the pool's own list. */
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/OBJRECAT5F14.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WORLD.H"
#include "test_check.h"

#include <string.h>

extern void Ovlgame_InitializeSceneEffectPool(struct CAnimPool *pool);
extern s32 Animpool_ReleaseSceneEffect(SceneActor *node);
extern void Animpool_UpdateSceneEffects(struct CAnimPool *scene, void *world);
extern s32 MovingAI_CanSpawnActorKind(s32 actorKind);

enum { SLOTS = 32, ONE_OF_A_KIND = 2127, OTHER_KIND = 2128, KIND_PLAIN = 1, KIND_UNIQUE = 4 };

static struct ActorDefinitionFlagsView plain = {.kind = KIND_PLAIN}, unique = {.kind = KIND_UNIQUE};
static struct CAnimPool *const pool = &g_world.effectPool[0];
static s32 spawned;

/** Takes a slot and fills every byte of its actor, as a spawn may, then gives it a definition. */
static SceneActor *spawn(void *definition)
{
    SceneActor *slot = Animpool_AcquireSceneEffect(pool, &spawned);

    Test_Check(slot != nullptr, "the pool has a free slot");
    memset(&slot->actor, 0xA5, sizeof slot->actor);
    slot->actor.definition = definition;
    return slot;
}

static int length(const IntrusiveList *list)
{
    int count = 0;

    for (const SceneActor *slot = list->head; slot != nullptr && count <= SLOTS; slot = slot->next)
        ++count;
    return count;
}

static void check_lists(int used, const char *when)
{
    Test_Check(length(&pool->UsedList) == used && pool->UsedList.count == used, when);
    Test_Check(length(&pool->FreeList) == SLOTS - used && pool->FreeList.count == SLOTS - used, when);
    Test_Check(spawned == used, "the spawner's count follows the live actors");
}

static void reset(void)
{
    memset(&g_world, 0, sizeof g_world);
    g_world.visibilityEnabled = 1;
    spawned = 0;
    Ovlgame_InitializeSceneEffectPool(pool);
    check_lists(0, "a new pool is free");
}

static void test_release(void)
{
    SceneActor *first, *second, *third;

    reset();
    first = spawn(&plain);
    second = spawn(&plain);
    third = spawn(&plain);
    check_lists(3, "three spawns take three slots");
    Animpool_ReleaseSceneEffect(second);
    check_lists(2, "a release gives the slot back to the pool");
    Test_Check(second->actor.behavior.health == 0, "a released actor is dead");
    Test_Check(pool->UsedList.head == third && third->next == first && first->prev == third,
               "the actors beside a released one stay linked");
    Test_Check(pool->FreeList.tail == second, "the released slot is the last to be used again");
    for (int i = 0; i < 100; ++i)
        Animpool_ReleaseSceneEffect(spawn(&plain));
    check_lists(2, "spawning and releasing again and again loses no slot");
}

static void test_update(void)
{
    SceneActor *slot;

    reset();
    for (int i = 0; i < 2; ++i) {
        slot = spawn(&plain);
        memset(&slot->actor.bounds, 0, sizeof slot->actor.bounds);
    }
    memset(&g_cameraVolumeBounds, 0, sizeof g_cameraVolumeBounds);
    Animpool_UpdateSceneEffects(pool, &g_world);
    check_lists(0, "actors out of view go back to the pool");
}

static void test_unique_kind(void)
{
    SceneActor *slot;

    reset();
    Test_Check(MovingAI_CanSpawnActorKind(ONE_OF_A_KIND) == 1, "nothing blocks the first one");
    slot = spawn(&unique);
    spawn(&plain);
    Test_Check(pool->UsedList.head != slot, "the live one is not the first in the list");
    Test_Check(MovingAI_CanSpawnActorKind(ONE_OF_A_KIND) == 0, "a live one blocks a second");
    Test_Check(MovingAI_CanSpawnActorKind(OTHER_KIND) == 1, "other kinds are not blocked");
    Animpool_ReleaseSceneEffect(slot);
    Test_Check(MovingAI_CanSpawnActorKind(ONE_OF_A_KIND) == 1, "its release lets the next one spawn");
}

int main(void)
{
    test_release();
    test_update();
    test_unique_kind();
    puts("scene_actor_pool: ok");
    return 0;
}
