/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Level triggers. The real link dispatch, range search, persisted bits, group counters and timers
 * run over trigger records laid out as the level's are. The pack sections are arrays of pointers
 * here. */
#include "COMMON/CALLBACK_TYPES.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/LIGHT_VOLUME_AND_TRIGGER_VIEWS.H"
#include "COMMON/LISTHEADER.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SCENE_RESOURCE_STATE.H"
#include "RENDER/GETPACKSECTION.H"
#include "SYSTEM/LIST.H"
#include "harness.h"

#include <stddef.h>

extern void Link_DispatchActorLinks(struct LevelActor *actor, s32 event, void *context);
extern void Link_DispatchObjectLinks(void *floor, s32 event, void *actor);
extern void Link_ActivateTrigger(void *trigger);
extern void Scene_UpdateTriggerTimers(void *world);

enum {
    ACTORS = 4,
    RECORDS = 6,
    FLOOR_RECORDS = 2,
    LEVEL = 1,
    TABLE = 7,
    EMPTY_TABLE = 6,
    ENTER = 0x10,
    OTHER_EVENT = 0x20,
    FLOOR_ENTER = 0x40,
    REPEATS = 0x01,
    TIMED = 0x02,
    GROUP = 3,
    LOG = 64,
    TWO_SECONDS = 0x4000, /* the high half of 2.0f */
};

void *GetPackSection(void *table, s32 index) {
    return ((void **)table)[index];
}

typedef struct Level {
    LevelActor actors[ACTORS + 1];
    struct Trigger records[RECORDS];
    struct Trigger floors[FLOOR_RECORDS];
    u32 recordKeys[RECORDS];
    u32 floorKeys[FLOOR_RECORDS];
    u8 persisted[32];
    u8 counters[8];
    void *triggerTable[2];
    void *levelSections[3];
    void *levels[2];
    void *counterSections[2];
    void *bitSections[2];
} Level;

static Level *s_level;

/* The two tables whose bounds the game checks: the kept bits of the triggers and the group counters. */
s32 GetPackSectionSize(s32 *table, s32 index) {
    if (index != 1) {
        return 0;
    }
    if ((void *)table == (void *)s_level->triggerTable) {
        return (s32)sizeof s_level->persisted;
    }
    return (void *)table == (void *)s_level->counterSections ? (s32)sizeof s_level->counters : 0;
}
static int s_log[LOG];
static int s_logged;

static int trigger_number(const struct Trigger *trigger) {
    if (trigger >= s_level->records && trigger < s_level->records + RECORDS) {
        return (int)(trigger - s_level->records);
    }
    Test_Check(trigger >= s_level->floors && trigger < s_level->floors + FLOOR_RECORDS,
               "the trigger is a level record");
    return RECORDS + (int)(trigger - s_level->floors);
}

static void note(int entry) {
    Test_Check(s_logged < LOG, "the log has room");
    s_log[s_logged++] = entry;
}

static void on_actor(struct LevelActor *actor, struct Dest *behavior, struct Trigger *trigger) {
    Test_Check(behavior == &actor->behavior, "the callback gets the behavior of its actor");
    note(100 * (int)(actor - s_level->actors) + trigger_number(trigger));
}

static void on_level(struct Trigger *trigger) {
    note(1000 + trigger_number(trigger));
}

static struct ActorTriggerOperations s_operations[3] = {
    {on_actor, on_level}, {on_actor, on_level}, {NULL, NULL}};

typedef struct TriggerSpec {
    u16 actor;
    u8 state, group, bit;
} TriggerSpec;

static void set_trigger(struct Trigger *trigger, TriggerSpec spec) {
    memset(trigger, 0, sizeof *trigger);
    trigger->mask = ENTER;
    trigger->actor = spec.actor;
    trigger->owner = LEVEL;
    trigger->flags.bytes.messageArgument = TWO_SECONDS;
    trigger->flags.bytes.state = spec.state;
    trigger->flags.bytes.id = spec.group;
    trigger->table = TABLE;
    trigger->pad13 = spec.bit;
}

static void build_level(unsigned char poison, int mode) {
    Harness_FreshWorld(poison);
    s_level = Harness_Poisoned(sizeof *s_level, poison);
    s_logged = 0;
    g_gameSettings.local = 1;
    g_actorTriggerDispatchTables[TABLE] = s_operations;
    g_actorTriggerDispatchTables[EMPTY_TABLE] = NULL;

    for (int i = 0; i <= ACTORS; i++) {
        s_level->actors[i].flags = 0;
    }
    /* Fires once, fires every time, belongs to another level, names no table, names a row with no
     * callback, and is the target of the group. */
    static const TriggerSpec specs[RECORDS] = {
        {.actor = 0, .bit = 0},
        {.actor = 0, .state = REPEATS, .bit = 1},
        {.actor = 1, .state = REPEATS, .bit = 2},
        {.actor = 2, .state = REPEATS, .bit = 3},
        {.actor = 2, .state = REPEATS, .bit = 4},
        {.actor = 3, .group = GROUP, .bit = 5},
    };
    for (int i = 0; i < RECORDS; i++) {
        set_trigger(&s_level->records[i], specs[i]);
    }
    s_level->records[2].owner = LEVEL + 1;
    s_level->records[2].entry = 1;
    s_level->records[3].table = EMPTY_TABLE;
    s_level->records[4].entry = 2;
    s_level->records[5].mask = 0;
    static const u32 keys[RECORDS] = {0, 0, 1, 2, 2, 3};
    memcpy(s_level->recordKeys, keys, sizeof keys);
    for (int i = 0; i < FLOOR_RECORDS; i++) {
        set_trigger(&s_level->floors[i], (TriggerSpec){.group = GROUP, .bit = (u8)(6 + i)});
        s_level->floors[i].mask = FLOOR_ENTER;
    }
    s_level->floorKeys[0] = 5;
    s_level->floorKeys[1] = 9;

    memset(s_level->persisted, 0, sizeof s_level->persisted);
    memset(s_level->counters, 0, sizeof s_level->counters);
    s_level->counters[GROUP] = FLOOR_RECORDS;
    s_level->triggerTable[0] = NULL;
    s_level->triggerTable[1] = s_level->persisted;
    s_level->levelSections[0] = s_level->levelSections[1] = NULL;
    s_level->levelSections[2] = (void *)s_level->triggerTable;
    s_level->levels[0] = s_level->levels[1] = (void *)s_level->levelSections;
    s_level->counterSections[0] = NULL;
    s_level->counterSections[1] = s_level->counters;
    s_level->bitSections[0] = (void *)s_level->levels;
    s_level->bitSections[1] = (void *)s_level->counterSections;

    g_world.mode = mode;
    g_world.level = LEVEL;
    g_world.bitSections = (void *)s_level->bitSections;
    g_world.actors = s_level->actors;
    g_world.actorCount = ACTORS;
    g_world.recordArray = s_level->records;
    g_world.recordIndex = s_level->recordKeys;
    g_world.recordCount = RECORDS;
    g_world.alternateRecordArray = s_level->floors;
    g_world.alternateRecordIndex = s_level->floorKeys;
    g_world.alternateRecordCount = FLOOR_RECORDS;
}

static uint64_t finish_level(void) {
    Digest digest;
    Digest_Start(&digest);
    for (int i = 0; i < s_logged; i++) {
        Digest_Int(&digest, s_log[i]);
    }
    for (int i = 0; i < RECORDS; i++) {
        Digest_Int(&digest, s_level->records[i].flags.bytes.state);
    }
    for (int i = 0; i < FLOOR_RECORDS; i++) {
        Digest_Int(&digest, s_level->floors[i].flags.bytes.state);
    }
    for (size_t i = 0; i < sizeof s_level->persisted; i++) {
        Digest_Int(&digest, s_level->persisted[i]);
    }
    Digest_Int(&digest, s_level->counters[GROUP]);
    free(s_level);
    s_level = NULL;
    return digest.value;
}

static void enter_actor(int actor) {
    Link_DispatchActorLinks(&s_level->actors[actor], ENTER, NULL);
}

static int logged_since(int start, const int *expected, int count) {
    return s_logged - start == count &&
           memcmp(&s_log[start], expected, (size_t)count * sizeof *expected) == 0;
}

/* The argument is how often the first actor is entered. */
static uint64_t run_links(int visits, unsigned char poison) {
    build_level(poison, 4);
    enter_actor(0);
    Test_Check(logged_since(0, (const int[]){0, 1}, 2),
               "both triggers of an actor fire in record order");
    for (int visit = 1; visit < visits; visit++) {
        const int start = s_logged;
        enter_actor(0);
        Test_Check(logged_since(start, (const int[]){1}, 1),
                   "only the repeating trigger fires again");
    }
    int start = s_logged;
    enter_actor(1);
    Test_Check(logged_since(start, (const int[]){1002}, 1),
               "a trigger of another level goes to the level callback");

    start = s_logged;
    Link_DispatchActorLinks(&s_level->actors[0], OTHER_EVENT, NULL);
    enter_actor(2);
    enter_actor(ACTORS); /* one past the last actor */
    s_level->actors[0].flags = 0x80000;
    enter_actor(0);
    s_level->actors[0].flags = 0;
    Link_DispatchObjectLinks(NULL, FLOOR_ENTER, &s_level->actors[0]);
    u16 unknownFloor = 7;
    Link_DispatchObjectLinks(&unknownFloor, FLOOR_ENTER, &s_level->actors[0]);
    Test_Check(s_logged == start, "another event, an empty target or an unknown one fires nothing");

    u16 first = 5, second = 9;
    Link_DispatchObjectLinks(&first, FLOOR_ENTER, &s_level->actors[0]);
    Link_DispatchObjectLinks(&first, FLOOR_ENTER, &s_level->actors[0]);
    Test_Check(s_logged == start && s_level->counters[GROUP] == 1, "a group member counts once");
    Link_DispatchObjectLinks(&second, FLOOR_ENTER, &s_level->actors[0]);
    Test_Check(logged_since(start, (const int[]){305, RECORDS, RECORDS + 1}, 3),
               "the last member fires the group, actor records first");
    return finish_level();
}

/* Outside play mode a trigger whose bit is persisted never fires again, repeating or not. */
static uint64_t run_persisted(int actor, unsigned char poison) {
    build_level(poison, 1);
    enter_actor(actor);
    const int fired = s_logged;
    Test_Check(fired > 0, "a fresh trigger fires");
    enter_actor(actor);
    Test_Check(s_logged == fired, "a persisted trigger stays quiet");
    memset(s_level->persisted, 0, sizeof s_level->persisted);
    enter_actor(actor);
    Test_Check(s_logged > fired, "a cleared bit lets the repeating trigger fire");
    return finish_level();
}

static void queue_links(int count) {
    List_InitializeIntrusive(&g_world.activeLinks, offsetof(struct CActiveLink, prev),
                             offsetof(struct CActiveLink, next));
    List_InitializeIntrusive(&g_world.freeLinks, offsetof(struct CActiveLink, prev),
                             offsetof(struct CActiveLink, next));
    for (int i = 0; i < count; i++) {
        List_PrependIntrusive(&g_world.freeLinks, &g_world.linkPool[i]);
    }
}

/* Two timed triggers wait two seconds of game time, whatever the tick rate. */
static uint64_t run_timers(int rate, unsigned char poison) {
    build_level(poison, 4);
    queue_links(3);
    s_level->records[0].flags.bytes.state = TIMED;
    s_level->records[1].flags.bytes.state = TIMED;
    Link_ActivateTrigger(&s_level->records[0]);
    Link_ActivateTrigger(&s_level->records[1]);
    Test_Check(s_logged == 0 && g_world.activeLinks.count == 2, "a timed trigger waits");

    g_frameElapsedTime = 0.0f;
    Scene_UpdateTriggerTimers(&g_world);
    Test_Check(s_logged == 0, "no time passes in a zero step");

    g_frameElapsedTime = Harness_FrameStep(g_tickRates[rate]);
    int frames = 0;
    while (s_logged == 0 && frames < 2 * g_tickRates[rate]) {
        Scene_UpdateTriggerTimers(&g_world);
        frames++;
    }
    Test_Check(frames >= g_tickRates[rate] && frames <= g_tickRates[rate] + 1,
               "two seconds pass before they fire");
    Test_Check(s_logged == 2 && g_world.activeLinks.count == 0 && g_world.freeLinks.count == 3,
               "both fire together and give their links back");
    Digest digest;
    Digest_Start(&digest);
    Digest_Int(&digest, frames);
    Digest_Int(&digest, (int64_t)finish_level());
    return digest.value;
}

/* A full pool fires its oldest timer at once, and one huge step expires everything left. */
static uint64_t run_full_pool(int links, unsigned char poison) {
    build_level(poison, 4);
    queue_links(links);
    for (int i = 0; i <= links; i++) {
        s_level->records[i].flags.bytes.state = TIMED;
        Link_ActivateTrigger(&s_level->records[i]);
    }
    Test_Check(logged_since(0, (const int[]){0}, 1), "a full pool fires the oldest timer");
    g_frameElapsedTime = 1.0e9f;
    Scene_UpdateTriggerTimers(&g_world);
    Test_Check(g_world.activeLinks.count == 0 && g_world.freeLinks.count == links,
               "a huge step empties the pool");
    return finish_level();
}

void Suite_Triggers(void) {
    const uint64_t once =
        Harness_Deterministic(run_links, 1, "dispatch does not depend on the fill");
    const uint64_t thrice =
        Harness_Deterministic(run_links, 3, "dispatch does not depend on the fill");
    Test_Check(once != thrice, "another number of visits gives another digest");
    const uint64_t own =
        Harness_Deterministic(run_persisted, 0, "persisted bits do not depend on the fill");
    const uint64_t other =
        Harness_Deterministic(run_persisted, 1, "persisted bits do not depend on the fill");
    Test_Check(own != other, "another actor gives another digest");

    uint64_t timed[RATE_COUNT];
    for (int rate = 0; rate < RATE_COUNT; rate++) {
        timed[rate] = Harness_Deterministic(run_timers, rate, "timers do not depend on the fill");
        for (int earlier = 0; earlier < rate; earlier++) {
            Test_Check(timed[rate] != timed[earlier],
                       "each tick rate takes its own number of frames");
        }
    }
    const uint64_t narrow =
        Harness_Deterministic(run_full_pool, 2, "a full pool does not depend on the fill");
    const uint64_t wide =
        Harness_Deterministic(run_full_pool, 4, "a full pool does not depend on the fill");
    Test_Check(narrow != wide, "another pool size gives another digest");
}
