/* SPDX-License-Identifier: GPL-3.0-or-later */
/* SpawnAI_DispatchSpawnChoice offers the one of a kind spawn 2127 only while no actor of kind 4 lives in the world's pool
 * and no local player is active, for a fixed spawn and for a weighted choice. The real unit runs, its calls are recorded. */
#include "COMMON/CALLBACK_TYPES.H"
#include "COMMON/ANIMATIONTRIGGERDEFINITION.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/LISTHEADER.H"
#include "COMMON/LONE/g_currentStagePreset.H"
#include "COMMON/OBJRECAT30.H"
#include "COMMON/OBJRECAT5F14.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "LISTS/LISTS.H"
#include "test_check.h"

#include <string.h>

extern void SpawnAI_DispatchSpawnChoice(struct LevelActor *levelActor, struct Dest *behavior);

enum { ONE_OF_A_KIND = 2127, OTHER = 2128, KIND_PLAIN = 1, KIND_UNIQUE = 4, KIND_MODEL = 8, FIXED = 0, CHOICE = 2, FROM_SIX = 0x80 };

Shared_World g_world;
Shared_Game g_gameSettings;
GameSession g_gameSession;
struct Preset *g_currentStagePreset;
SpawnChoice g_spawnChoiceTableZero[2], g_spawnChoiceTableTwo[1], g_spawnChoiceTableThree[1], g_spawnChoiceTableFour[1],
    g_spawnChoiceTableFive[1];
SpawnChoice g_spawnChoiceTableSix[] = {{ONE_OF_A_KIND, 10}, {OTHER, 10}, {-1, 0}};

static struct ActorDefinitionFlagsView plain = {.kind = KIND_PLAIN}, unique = {.kind = KIND_UNIQUE};
static s32 model_kind = KIND_MODEL;
static int players, spawns, offered_unique, offered_other;
static LevelActor object = {.position1 = {1.0f, 2.0f, 3.0f}};
static struct Dest owner;

void *Scene_GetActorDefinition(void *world, s32 index) { (void)world; (void)index; return &model_kind; }
int Scene_GetModelIdAtIndex(void *world, int index) { (void)world; (void)index; return ONE_OF_A_KIND; }
s32 Playerai_CountLocalActivePlayers(CPlayerPool *pool)
{
    Test_Check(pool == &g_gameSession.menu[0], "the players are those of the session");
    return players;
}
void *SpawnModelEffect(char *container, s32 *counter, s32 kind, CVector3 rotation, CVector3 position, intptr_t world,
                       f32 lifetime)
{
    (void)container; (void)position; (void)world; (void)lifetime;
    Test_Check(kind == ONE_OF_A_KIND, "the fixed spawn is the one asked for");
    Test_Check(counter == &owner.actionTimer, "the spawn counts on the behavior of its actor");
    Test_Check(memcmp(&rotation, &object.position1, sizeof rotation) == 0, "the spawn turns as its actor");
    ++spawns;
    return nullptr;
}
void Lists_ClearWeightedTable(WeightedTable *table) { memset(table, 0, sizeof *table); }
s32 Lists_AppendWeightedEntry(WeightedTable *table, s16 value, s16 weight)
{
    (void)table; (void)weight;
    offered_unique += value == ONE_OF_A_KIND;
    offered_other += value == OTHER;
    return 0;
}
s16 Lists_ChooseWeightedTableEntry(WeightedTable *table) { (void)table; return -1; }

/* What the function calls for the other spawn kinds, which no case here is. */
static void unexpected(void) { Test_Check(false, "no other kind of spawn runs"); }
f32 Region_GetPolygonHeight(Node75 *node, f32 x, f32 z) { (void)node; (void)x; (void)z; unexpected(); return 0.0f; }
void *Playerai_GetFirstPlayer(void *world) { (void)world; unexpected(); return nullptr; }
s16 Lists_ChooseWeightedEntry(s16 *entries) { (void)entries; unexpected(); return -1; }
s32 Player_IsAmmoPickupBelowCapacity(void *context, s32 type) { (void)context; (void)type; unexpected(); return 0; }
int Playerai_IsHealthBelowThreshold(struct SharedPlayer *player, s32 type) { (void)player; (void)type; unexpected(); return 0; }
void Barrel_SpawnActorEffect(void *actor, s32 kind, Triple position, s32 mode)
{
    (void)actor; (void)kind; (void)position; (void)mode;
    unexpected();
}
SceneActor *Animpool_SpawnSceneEffect(void *scene, s32 id, s32 variant, void *count, void *owner, CVector3 position,
                                      f32 scale, CVector3 direction, CVector3 color, s32 *ref)
{
    (void)scene; (void)id; (void)variant; (void)count; (void)owner; (void)position; (void)scale; (void)direction;
    (void)color; (void)ref;
    unexpected();
    return nullptr;
}
s32 Particle_SpawnEffectGroup(EffectSystem *sys, LevelActor *source, LevelActor *owner, s32 *count, void *target, s32 kind,
                              CVector3 velocity, CQuatern rotation, CVector3 position, CVector3 *aim, s32 mode, s32 flags)
{
    (void)sys; (void)source; (void)owner; (void)count; (void)target; (void)kind; (void)velocity; (void)rotation;
    (void)position; (void)aim; (void)mode; (void)flags;
    unexpected();
    return 0;
}

static void dispatch(int kind)
{
    static SpawnDispatchDefinition definition;

    definition.spawn.kind = kind;
    definition.spawn.flags = kind == CHOICE ? FROM_SIX : 0;
    object.definition = &definition;
    spawns = offered_unique = offered_other = 0;
    SpawnAI_DispatchSpawnChoice(&object, &owner);
}

static void check(bool open, const char *when)
{
    dispatch(FIXED);
    Test_Check(spawns == open, when);
    dispatch(CHOICE);
    Test_Check(offered_unique == open, when);
    Test_Check(offered_other == 1, "the other choices are always offered");
}

int main(void)
{
    SceneActor *slots = g_world.effectPool[0].DynAnims;

    ((SpawnDispatchConfig *)&g_gameSettings)->enabled = 1;
    check(true, "an empty pool leaves the spawn open");

    slots[0].actor.definition = &plain;
    slots[0].next = &slots[1];
    slots[1].actor.definition = &plain;
    g_world.effectPool[0].UsedList.head = &slots[0];
    check(true, "actors of other kinds leave the spawn open");

    slots[1].actor.definition = &unique;
    check(false, "a live actor of kind 4 closes the spawn, wherever it is in the list");

    g_world.effectPool[0].UsedList.head = nullptr;
    players = 1;
    check(false, "an active local player closes the spawn");
    puts("spawn_choice: ok");
    return 0;
}
