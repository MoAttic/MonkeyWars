/* SPDX-License-Identifier: GPL-3.0-or-later */
/* An arena of Frag Tag in every match type, tick by tick. Its two props are the Retaliation pickup, a banana in a box, and the
 * pad that frees the monkey. Both answer a monkey alone, so a match without one has neither. The real spawner runs here. */
#include "AI/DEVICES/SPAWNAI/SPAWNAI.H"
#include "COMMON/ANIMATIONTRIGGERDEFINITION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LISTHEADER.H"
#include "COMMON/OBJRECAT30.H"
#include "COMMON/OBJRECAT5F14.H"
#include "COMMON/RESULTS.H"
#include "LISTS/LISTS.H"
#include "test_world.h"
#include "tick_clock.h"

extern void MovingAI_UpdateTriggerDelay(LevelActor *actor, struct Dest *motionState);

enum { RETALIATION = 3030, TAG_PAD = 1614, LEVEL_MODEL = 8, CLOCK_UNITS = 15, MATCH_SECONDS = 5, SPAWN_SECONDS = 2 };

SpawnChoice g_spawnChoiceTableZero[2], g_spawnChoiceTableTwo[1], g_spawnChoiceTableThree[1], g_spawnChoiceTableFour[1],
    g_spawnChoiceTableFive[1], g_spawnChoiceTableSix[1];

static s32 s_item;

/* A spawner of this world names one item. */
void *Scene_GetActorDefinition(void *world, s32 index) {
    static s32 kind = LEVEL_MODEL;
    (void)world;
    (void)index;
    return &kind;
}
int Scene_GetModelIdAtIndex(void *world, int index) {
    (void)world;
    (void)index;
    return s_item;
}

/* What the other kinds of spawner call. */
static void unexpected(void) {
    Test_Check(false, "a spawner that names its item draws nothing");
}
f32 Region_GetPolygonHeight(Node75 *node, f32 x, f32 z) {
    (void)node;
    (void)x;
    (void)z;
    unexpected();
    return 0.0f;
}
void Lists_ClearWeightedTable(WeightedTable *table) {
    (void)table;
    unexpected();
}
s32 Lists_AppendWeightedEntry(WeightedTable *table, s16 value, s16 weight) {
    (void)table;
    (void)value;
    (void)weight;
    unexpected();
    return 0;
}
s16 Lists_ChooseWeightedTableEntry(WeightedTable *table) {
    (void)table;
    unexpected();
    return -1;
}
s16 Lists_ChooseWeightedEntry(s16 *entries) {
    (void)entries;
    unexpected();
    return -1;
}
s32 Player_IsAmmoPickupBelowCapacity(void *context, s32 type) {
    (void)context;
    (void)type;
    unexpected();
    return 0;
}
SceneActor *Animpool_SpawnSceneEffect(void *scene, s32 id, s32 variant, void *count, void *region, CVector3 position, f32 scale,
                                      CVector3 direction, CVector3 color, s32 *ref) {
    (void)scene;
    (void)id;
    (void)variant;
    (void)count;
    (void)region;
    (void)position;
    (void)scale;
    (void)direction;
    (void)color;
    (void)ref;
    unexpected();
    return NULL;
}

void World_OfferItem(s32 item) {
    SpawnDispatchDefinition definition = {0};
    LevelActor spawner = {0};
    struct Dest owner = {0};
    spawner.definition = &definition;
    s_item = item;
    SpawnAI_DispatchSpawnChoice(&spawner, &owner);
}

/* The flags a spawner keeps once the level starts it. */
static u32 start_spawner(s32 item, s32 kind) {
    SpawnDispatchDefinition definition = {.spawn.kind = kind};
    LevelActor spawner = {.flags = OBJECT_SHOWN};
    struct Dest owner = {0};
    spawner.definition = &definition;
    s_item = item;
    SpawnAI_InitializeActionDelay(&spawner, &owner);
    return (u32)spawner.flags;
}

/* What offers the banana or the flag stands in its own match type alone. */
static void check_spawners(MatchMode mode) {
    enum { NAMES_ITEM = 0, DRAWS_ITEM = 2, HEALTH = 1722 };
    World_Boot(0x5A, mode, 1);
    Test_Check(start_spawner(RETALIATION, NAMES_ITEM) == (mode == MODE_TAG ? OBJECT_SHOWN : 0U), "the box of the banana stands in Frag Tag alone");
    Test_Check(start_spawner(3031, NAMES_ITEM) == (mode == MODE_FLAG ? OBJECT_SHOWN : 0U), "the stand of the flag is there in Capture the Flag alone");
    Test_Check(start_spawner(HEALTH, NAMES_ITEM) == OBJECT_SHOWN && start_spawner(RETALIATION, DRAWS_ITEM) == OBJECT_SHOWN,
               "any other spawner works in every match");
}

/* Runs the timer of a spawner for one tick, and the spawner when it is due. */
static void tick_spawner(LevelActor *spawner, float frame_time) {
    const int asked = World_Events(EVENT_ACTOR_STATE);
    spawner->behavior.stateTimer += frame_time;
    MovingAI_UpdateTriggerDelay(spawner, &spawner->behavior);
    if (World_Events(EVENT_ACTOR_STATE) != asked) {
        spawner->behavior.stateTimer = 0.0f;
        World_OfferItem(RETALIATION);
    }
}

/* Plays one match type on the arena at a tick rate. */
static void check_match(MatchMode mode, int hz) {
    AnimationTriggerResource timing = {.trigger = {.flags = 1, .enabled = 1, .animation = 1}};
    LevelActor spawner = {0};
    const float frame_time = (float)CLOCK_UNITS / (float)hz;
    const bool tag = mode == MODE_TAG;

    World_Boot(0x5A, mode, 1);
    World_ForgetEvents();
    Tick_Start();
    spawner.definition = &timing;
    spawner.behavior.cueTimer = (float)(SPAWN_SECONDS * CLOCK_UNITS);
    for (int tick = 0; tick < MATCH_SECONDS * hz; ++tick) {
        Tick_Next(hz);
        World_Tick(frame_time);
        tick_spawner(&spawner, frame_time);
    }
    Test_Check(World_Rules()->elapsed == 0, "the match still runs");
    Test_Check((World_OnlyIt() >= 0) == tag, "Frag Tag alone has a monkey");
    Test_Check((World_Events(EVENT_SPAWN) > 0) == tag, "the banana lies in the arena in Frag Tag alone");
    Test_Check(!tag || World_Last(EVENT_SPAWN) == RETALIATION, "the spawner offers the banana it names");
    Test_Check(World_StartObject(TAG_PAD) == (tag ? OBJECT_SHOWN : 0U), "the pad stands in Frag Tag alone");
    Test_Check(World_LinkObject(TAG_PAD) == (tag ? 2 : 0), "a link of the arena wakes the pad in Frag Tag alone");
    Test_Check(World_ObjectTakesTouch(TAG_PAD) == tag, "a fighter who walks past wakes the pad in Frag Tag alone");
    for (int seat = 0; seat < SEATS; ++seat) {
        if (!G_IsMonkey(World_Record(seat))) {
            World_Retaliate(seat, 0);
        }
    }
    if (tag) {
        World_Retaliate(World_OnlyIt(), 1);
    }
}

void Test_TagArena(void) {
    static const MatchMode modes[] = {MODE_TAG, MODE_TEAM, MODE_SOLO, MODE_FLAG};
    for (size_t mode = 0; mode < sizeof modes / sizeof modes[0]; ++mode) {
        check_spawners(modes[mode]);
        for (int rate = 0; rate < TICK_RATES; ++rate) {
            check_match(modes[mode], k_tickRates[rate]);
        }
    }
    World_Boot(0x5A, MODE_TEAM, 1);
    World_OfferItem(2128);
    Test_Check(World_Last(EVENT_SPAWN) == 2128, "any other item is offered in every match");
}
