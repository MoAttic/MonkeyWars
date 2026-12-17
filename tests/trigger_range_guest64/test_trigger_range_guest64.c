/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Exercises Scene_FindAlternateTriggerRange, Scene_FindActorTriggerRange, Link_DispatchObjectLinks,
   and Link_DispatchActorLinks under 64-bit guest pointer translation with stack poisoning so any
   unsequenced argument evaluation or 64-bit pointer truncation fails deterministically. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/GAMEPLAY_SOUND_TABLE.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/LIGHT_VOLUME_AND_TRIGGER_VIEWS.H"
#include "COMMON/LISTHEADER.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/NAVIGATION_NODE_AND_ROUTE_VIEWS.H"
#include "COMMON/WORLD.H"
#include "TYPES.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64-bit guest pointer path"
#endif

extern s32 Scene_FindAlternateTriggerRange(char *world, u16 *triggerIds, s32 *firstIndex, s32 *lastIndex);
extern void Scene_FindActorTriggerRange(char *world, void *levelActor, s32 *firstIndex, s32 *lastIndex);
extern void Link_DispatchObjectLinks(void *actorAddress, s32 event, void *actor);
extern void Link_DispatchActorLinks(struct Shared_Actor *actor, s32 event, void *context);
extern void Link_RequestOwnerTrack(void *owner, void *unused1, void *trackId);
extern void Link_RequestGlobalTrack(void *trackId);

#define GUEST_BASE 0x80200000u
#define TEST_ACTOR_COUNT 4
#define TEST_TRIGGER_COUNT 5
#define TEST_CALLBACK_TOKEN 1u

typedef struct TestNavCallbackPair {
    N64cGuestPtr primary;
    N64cGuestPtr secondary;
} TestNavCallbackPair;

typedef struct TestActorSlot {
    u8 raw[744];
} TestActorSlot;

static struct {
    u32 alternateKeys[TEST_TRIGGER_COUNT];
    Trigger alternateTriggers[TEST_TRIGGER_COUNT];
    u32 actorKeys[TEST_TRIGGER_COUNT];
    Trigger actorTriggers[TEST_TRIGGER_COUNT];
    TestActorSlot actors[TEST_ACTOR_COUNT];
    u16 modelTriggerIds[4];
    TestNavCallbackPair dispatchTable[4];
    u8 playerBlock[64];
} arena;

Shared_World g_world;
MenuMatchGlobals g_frontendScreenStatus;
N64cGuestPtr g_actorTriggerDispatchTables[4];
N64cGuestPtr g_gameLoopFrameCount;
N64cGuestPtr g_navigationPlatformActors;
s32 g_activeLinkSequenceId;
GameplaySoundEntry g_gameplaySoundTable[4];
f32 k_triggerSoundWeight_de = 1.0f;

static int secondary_callback_calls;
static Trigger *secondary_callback_triggers[8];
static int trigger_state_bits_set;
static Trigger *trigger_state_last;
static int reset_viewport_calls;
static int track_request_calls;
static void *track_request_last_owner;
static void *track_request_last_obj;

void *n64c_guest_pointer(unsigned int word) {
    if (word < GUEST_BASE || word - GUEST_BASE >= sizeof arena) {
        return 0;
    }
    return (char *)&arena + (word - GUEST_BASE);
}

unsigned int n64c_guest_word(const void *host) {
    if (host == 0) {
        return 0;
    }
    if ((const char *)host >= (const char *)&arena && (const char *)host < (const char *)&arena + sizeof arena) {
        return (unsigned int)((const char *)host - (const char *)&arena) + GUEST_BASE;
    }
    return 0;
}

static void record_secondary_callback(Trigger *trigger) {
    assert(secondary_callback_calls < 8);
    secondary_callback_triggers[secondary_callback_calls++] = trigger;
}

void (*n64c_callback_resolve(unsigned int token))(void) {
    if (token == TEST_CALLBACK_TOKEN) {
        return (void (*)(void))record_secondary_callback;
    }
    return 0;
}

s32 Scene_TestTriggerStateBit(void *world, void *trigger) {
    (void)world;
    (void)trigger;
    return 0;
}

void Scene_SetTriggerStateBit(void *world, void *trigger, s32 value) {
    (void)world;
    assert(value == 1);
    trigger_state_bits_set++;
    trigger_state_last = trigger;
}

s32 Scene_QueueTriggerTimer(struct SceneVisibilityGeometryView *world, Record14 *trigger) {
    (void)world;
    (void)trigger;
    return 0;
}

void Scene_DispatchSecondaryTriggersOfKind(void *world, s32 kind) {
    (void)world;
    (void)kind;
}

void Scene_DecrementTriggerCounter(void *world, s32 kind) {
    (void)world;
    (void)kind;
}

s32 Scene_TestTriggerCounterZero(void *world, s32 kind) {
    (void)world;
    (void)kind;
    return 0;
}

s32 Action_ShowTriggerMessage(struct NavigationPlatform *object, struct ActorMotionState *guard, struct Player *actor) {
    (void)object;
    (void)guard;
    (void)actor;
    return 1;
}

void Gsky_PostTargetedScreenMessage(void *status, void *camera, s32 msg, void *frame, f32 weight) {
    (void)status;
    (void)camera;
    (void)msg;
    (void)frame;
    (void)weight;
}

void SoundElement_PlayDialogGroup(s32 callback) {
    (void)callback;
}

s32 Track_RequestTrackByKey(s32 key) {
    (void)key;
    return 0;
}

void Scene_ResetTransitionViewport(void) {
    reset_viewport_calls++;
}

struct SharedTrackObject;
struct TrackRequestIds;
void Track_RequestTrackByIds(struct SharedTrackObject *owner, struct TrackRequestIds *obj) {
    track_request_calls++;
    track_request_last_owner = owner;
    track_request_last_obj = obj;
}

__attribute__((noinline)) static void poison_stack_with_garbage(void) {
    volatile uint32_t pad[512];
    int i;
    for (i = 0; i < 512; ++i) {
        pad[i] = 0x100D3D70u ^ (uint32_t)(i * 0x9E3779B9u);
    }
}

static void reset_world(void) {
    int i;

    memset(&arena, 0, sizeof arena);
    memset(&g_world, 0, sizeof g_world);
    memset(&g_frontendScreenStatus, 0, sizeof g_frontendScreenStatus);
    memset(g_actorTriggerDispatchTables, 0, sizeof g_actorTriggerDispatchTables);
    secondary_callback_calls = 0;
    trigger_state_bits_set = 0;
    trigger_state_last = 0;
    g_activeLinkSequenceId = 99;

    g_world.mode = 0;
    g_world.actorCount = TEST_ACTOR_COUNT;
    GUEST_SET(g_world.actors, &arena.actors[0]);

    /* Sorted alternate trigger keys: [10, 25, 25, 40, 77] */
    arena.alternateKeys[0] = 10u;
    arena.alternateKeys[1] = 25u;
    arena.alternateKeys[2] = 25u;
    arena.alternateKeys[3] = 40u;
    arena.alternateKeys[4] = 77u;
    g_world.alternateRecordCount = TEST_TRIGGER_COUNT;
    GUEST_SET(g_world.alternateRecordIndex, &arena.alternateKeys[0]);
    GUEST_SET(g_world.alternateRecordArray, &arena.alternateTriggers[0]);

    /* Sorted actor trigger keys: [0, 2, 2, 3, 3] */
    arena.actorKeys[0] = 0u;
    arena.actorKeys[1] = 2u;
    arena.actorKeys[2] = 2u;
    arena.actorKeys[3] = 3u;
    arena.actorKeys[4] = 3u;
    g_world.recordCount = TEST_TRIGGER_COUNT;
    GUEST_SET(g_world.recordIndex, &arena.actorKeys[0]);
    GUEST_SET(g_world.recordArray, &arena.actorTriggers[0]);

    for (i = 0; i < TEST_TRIGGER_COUNT; ++i) {
        arena.alternateTriggers[i].table = 0;
        arena.alternateTriggers[i].entry = 1;
        arena.alternateTriggers[i].owner = 1;
        arena.alternateTriggers[i].mask = 0x0001;
        arena.actorTriggers[i].table = 0;
        arena.actorTriggers[i].entry = 1;
        arena.actorTriggers[i].owner = 1;
        arena.actorTriggers[i].mask = 0x0002;
    }

    GUEST_SET_WORD(arena.dispatchTable[1].secondary, TEST_CALLBACK_TOKEN);
    GUEST_SET(g_actorTriggerDispatchTables[0], &arena.dispatchTable[0]);
}

static void test_find_alternate_trigger_range(void) {
    u16 key;
    s32 first_addr = -1;
    s32 count = -1;
    s32 ret;
    s32 expected_addr;

    reset_world();

    key = 25u;
    poison_stack_with_garbage();
    ret = Scene_FindAlternateTriggerRange((char *)&g_world, &key, &first_addr, &count);
    expected_addr = (s32)(GUEST_GET_WORD(g_world.alternateRecordArray) + 1u * sizeof(Trigger));
    assert(ret == 2);
    assert(count == 2);
    assert(first_addr == expected_addr);
    assert(GUEST_PTR(first_addr, Trigger *) == &arena.alternateTriggers[1]);

    key = 77u;
    poison_stack_with_garbage();
    ret = Scene_FindAlternateTriggerRange((char *)&g_world, &key, &first_addr, &count);
    expected_addr = (s32)(GUEST_GET_WORD(g_world.alternateRecordArray) + 4u * sizeof(Trigger));
    assert(ret == 1);
    assert(count == 1);
    assert(first_addr == expected_addr);

    key = 999u;
    poison_stack_with_garbage();
    ret = Scene_FindAlternateTriggerRange((char *)&g_world, &key, &first_addr, &count);
    assert(ret == 0);
    assert(first_addr == 0);
    assert(count == 0);

    /* Empty table: must not dereference alternateRecordIndex. */
    g_world.alternateRecordCount = 0;
    GUEST_SET_WORD(g_world.alternateRecordIndex, 0xDEADBEEFu);
    key = 25u;
    poison_stack_with_garbage();
    ret = Scene_FindAlternateTriggerRange((char *)&g_world, &key, &first_addr, &count);
    assert(ret == 0);
    assert(first_addr == 0);
    assert(count == 0);
}

static void test_find_actor_trigger_range(void) {
    LevelActor *actor;
    s32 first_addr;
    s32 count;
    s32 expected_addr;
    TestActorSlot outside_actor;

    reset_world();
    memset(&outside_actor, 0, sizeof outside_actor);

    /* Actor index 2 has two records at indices [1, 2]. */
    actor = (LevelActor *)&arena.actors[2];
    first_addr = -1;
    count = -1;
    poison_stack_with_garbage();
    Scene_FindActorTriggerRange((char *)&g_world, actor, &first_addr, &count);
    expected_addr = (s32)(GUEST_GET_WORD(g_world.recordArray) + 1u * sizeof(Trigger));
    assert(count == 2);
    assert(first_addr == expected_addr);
    assert(GUEST_PTR(first_addr, Trigger *) == &arena.actorTriggers[1]);

    /* Actor index 1 has no matching records. */
    actor = (LevelActor *)&arena.actors[1];
    first_addr = -1;
    count = -1;
    poison_stack_with_garbage();
    Scene_FindActorTriggerRange((char *)&g_world, actor, &first_addr, &count);
    assert(first_addr == 0);
    assert(count == 0);

    /* Actor with 0x80000 flag skips trigger lookup. */
    actor = (LevelActor *)&arena.actors[2];
    actor->flags = 0x80000;
    count = -1;
    poison_stack_with_garbage();
    Scene_FindActorTriggerRange((char *)&g_world, actor, &first_addr, &count);
    assert(count == 0);
    actor->flags = 0;

    /* Actor outside the guest arena yields count 0. */
    count = -1;
    poison_stack_with_garbage();
    Scene_FindActorTriggerRange((char *)&g_world, &outside_actor, &first_addr, &count);
    assert(count == 0);

    /* Empty actor trigger table must not dereference recordIndex. */
    g_world.recordCount = 0;
    GUEST_SET_WORD(g_world.recordIndex, 0xDEADBEEFu);
    first_addr = -1;
    count = -1;
    poison_stack_with_garbage();
    Scene_FindActorTriggerRange((char *)&g_world, actor, &first_addr, &count);
    assert(first_addr == 0);
    assert(count == 0);
}

static void test_link_dispatch_object_and_actor_links(void) {
    s32 model_guest_word;
    s32 stored_model_word;

    reset_world();

    arena.modelTriggerIds[0] = 25u;
    arena.modelTriggerIds[1] = 40u;
    model_guest_word = GUEST_WORD(s32, &arena.modelTriggerIds[0]);
    assert(model_guest_word != 0);
    /* Verify host pointer differs from 32-bit guest address so truncation would fail. */
    assert((uintptr_t)&arena.modelTriggerIds[0] != (uintptr_t)(uint32_t)model_guest_word);

    /* Dispatch alternate triggers for trigger id 25 with event mask 1. */
    poison_stack_with_garbage();
    Link_DispatchObjectLinks(GUEST_PTR(model_guest_word, void *), 1, &arena.playerBlock);
    assert(secondary_callback_calls == 2);
    assert(secondary_callback_triggers[0] == &arena.alternateTriggers[1]);
    assert(secondary_callback_triggers[1] == &arena.alternateTriggers[2]);
    assert(trigger_state_bits_set == 2);

    /* Simulate actor offset +20 holding a 32-bit guest model address (as in player reset/camera callers). */
    *(s32 *)(arena.playerBlock + 20) = GUEST_WORD(s32, &arena.modelTriggerIds[1]);
    stored_model_word = *(s32 *)(arena.playerBlock + 20);
    poison_stack_with_garbage();
    Link_DispatchObjectLinks(GUEST_PTR(stored_model_word, void *), 1, &arena.playerBlock);
    assert(secondary_callback_calls == 3);
    assert(secondary_callback_triggers[2] == &arena.alternateTriggers[3]);

    /* Zero and unmapped guest addresses must not crash or dispatch. */
    poison_stack_with_garbage();
    Link_DispatchObjectLinks(0, 1, &arena.playerBlock);
    Link_DispatchObjectLinks(GUEST_PTR((s32)0xDEADBEEFu, void *), 1, &arena.playerBlock);
    assert(secondary_callback_calls == 3);

    /* Dispatch actor links for actor index 2 with event mask 2. */
    poison_stack_with_garbage();
    Link_DispatchActorLinks((struct Shared_Actor *)&arena.actors[2], 2, &arena.playerBlock);
    assert(secondary_callback_calls == 5);
    assert(secondary_callback_triggers[3] == &arena.actorTriggers[1]);
    assert(secondary_callback_triggers[4] == &arena.actorTriggers[2]);
}

static void test_link_track_callbacks_preserve_host_pointers(void) {
    Trigger stack_trigger;
    int stack_owner = 42;

    reset_world();
    memset(&stack_trigger, 0, sizeof stack_trigger);
    g_world.mode = 4;
    reset_viewport_calls = 0;
    track_request_calls = 0;
    track_request_last_owner = 0;
    track_request_last_obj = 0;

    /* Both stack pointers sit outside the 32-bit guest arena and must not be truncated via GUEST_PTR. */
    Link_RequestOwnerTrack(&stack_owner, 0, &stack_trigger);
    assert(reset_viewport_calls == 1);
    assert(track_request_calls == 1);
    assert(track_request_last_owner == &stack_owner);
    assert(track_request_last_obj == &stack_trigger);

    Link_RequestGlobalTrack(&stack_trigger);
    assert(reset_viewport_calls == 2);
    assert(track_request_calls == 2);
    assert(track_request_last_owner == 0);
    assert(track_request_last_obj == &stack_trigger);
}

int main(void) {
    assert(sizeof(LevelActor) == 744);
    assert(sizeof(Trigger) == 20);
    test_find_alternate_trigger_range();
    test_find_actor_trigger_range();
    test_link_dispatch_object_and_actor_links();
    test_link_track_callbacks_preserve_host_pointers();
    puts("trigger_range_guest64: ok");
    return 0;
}
