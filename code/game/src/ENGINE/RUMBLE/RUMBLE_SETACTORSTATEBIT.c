#include "COMMON/PACKEDMESHMATERIAL.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/WORLD.H"
#include "RENDER/POOLRECAT28V1.H"
#include "COMMON/WORLDSORTENTRY.H"
#include "TYPES.H"
#include "RENDER/GETPACKSECTION.H"
#include "PORT/GAME_FAIL.H"
#include "COMMON/ANIMATIONTRIGGERDEFINITION.H"
#include "COMMON/SCENE_CALLS.H"


extern s32 GetPackSectionSize(s32 *table, s32 index);

/* The byte of the state bits of one actor. The section holds one bit for each actor of the level. */
static u8 *actor_state_byte(void *table, s32 index) {
    const s32 bytes = GetPackSectionSize(table, 1);
    if (index / 8 >= bytes) {
        G_Fatal("actor %d has no state bit: the level holds %d bytes of them", (int)index, (int)bytes);
    }
    return (u8 *)GetPackSection(table, 1) + index / 8;
}

/* The number of a placed actor of the level, or -1 for any other one. A weapon or a fighter lives in memory of its own. */
static s32 placed_actor_number(const Shared_World *world, const LevelActor *actor) {
    const uintptr_t first = (uintptr_t)world->actors, at = (uintptr_t)actor;

    if (((u32)actor->flags & 0x80000U) != 0U || at < first) {
        return -1;
    }
    const uintptr_t number = (at - first) / sizeof(LevelActor);
    return number < (uintptr_t)world->actorCount ? (s32)number : -1;
}

void Rumble_SetActorStateBit(Shared_World *world, void *actor, s32 enabled) {
    LevelActor *entry;
    LevelActor *cond;
    void *levelStateSections;
    void *table;
    s32 levelIndex;
    s32 index;

    index = placed_actor_number(world, actor);
    if (index == -1) {
        return;
    }
    levelIndex = world->level;
    if (world->mode == 2) {
        return;
    }
    entry = &((struct LevelActor *)(world->actors))[index];
#line 50
    cond = ((LevelActor *)(entry->definition));
#line 51
    if ((u32) (cond->kind - 9) < 2) {
        if (((u32)cond->modelIndex & 0x200U) != 0U) {
            return;
        }
    }
    levelStateSections = ((void *)(world->bitSections));
#line 57
    table = GetPackSection(GetPackSection(GetPackSection(levelStateSections, 0), levelIndex), 0);
    u8 *const byte = actor_state_byte(table, index);
    const u32 mask = 1U << ((u32)index & 7U);
    if (enabled != 0) {
        *byte |= (u8)mask;
        return;
    }
    *byte &= (u8)~mask;
}

s32 Rumble_TestActorStateBit(void *worldState, void *actorPointer) {
    Shared_World *world = worldState;
    void *levelStateSections;
    void *table;
    s32 levelIndex;
    s32 index;

    index = placed_actor_number(world, actorPointer);
    if (index == -1) {
        return 0;
    }
    levelStateSections = ((void *)(world->bitSections));
#line 108
    levelIndex = world->level;
    table = GetPackSection(GetPackSection(GetPackSection(levelStateSections, 0), levelIndex), 0);
    return ((u32)*actor_state_byte(table, index) & (1U << ((u32)index & 7U))) != 0U;
}
