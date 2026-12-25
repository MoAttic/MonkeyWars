/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The bounds of the engine's cache, heap, event handlers and math: inputs no table or buffer has room for are refused,
 * and inputs that are not finite or have no size give finite answers. The real code runs. The stand ins record draws,
 * spawns and fatal stops. */
#include "COMMON/WORLD.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/RESOURCE_CACHE.H"
#include "COMMON/RESULTS.H"
#include "COMMON/LONE/RUNTIME_HEAP.H"
#include "UTIL/HEAP.H"
#include "SYSTEM/LIST.H"
#include "COMMON/BOX_CONTACT.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/ENTRYRECAT18V3.H"
#include "COMMON/MANAGER.H"
#include "SYSTEM/CONTACT_EFFECT.H"
#include "test_check.h"

#include <math.h>
#include <setjmp.h>
#include <stdint.h>
#include <string.h>

extern float g_frameElapsedTime;
extern s32 g_hudReferenceViewportHeight;

extern void *Cache_AllocateMemory(s32 size);
extern void Cache_FreeMemory(void *allocation);
extern s32 Cache_FinishResourceSlot(void);
extern void Cache_SelectResourceSlot(s32 unused, s32 slot);
extern void Cache_ClearCurrentResourceSlot(void);
extern void Cache_MarkResourceInUse(s32 unused, struct CacheResourceNode *resource);
extern void Cache_AcknowledgeResourceSlotRelease(s32 unused, s32 slot);
extern void Cache_DrawMemoryUsage(s32 unused, s32 left, s32 top, s32 right, s32 bottom);
extern void HashTable_InitializeResourceTable(s32 capacity);
extern s32 HashTable_RoundCapacityToPowerOfTwo(s32 value);
extern void HashTable_SetResourceByKey(u32 key, struct ResourceLoadRequest *value);
extern void HashTable_RemoveResourceByKey(s32 key);
extern void Events_DispatchCallback(void *actor, void *source, s32 event, CVector3 position, struct ResourceManagerState state);
extern void Events_ForwardCallback(void *actor, void *source, s32 event, CVector3 position, struct ResourceManagerState state);
extern void Events_DeliverContactEffect(void *target, void *source, s32 effect, s32 delay, CVector3 position, ContactEffectStyle style);
extern void Events_SetActorEventBit(void *actor, void *unused1, s32 unused2, CVector3 position, ContactEffectStyle style);
extern void Events_ClearActorEventBit(void *actor, void *unused1, s32 unused2, CVector3 position, ContactEffectStyle style);
extern void Events_SpawnFilteredActorEffect(void *actor, void *filter, s32 unused, CVector3 position, ContactEffectStyle style);
extern void Events_IncrementNearbyPlayerCounter(void *source, void *player, s32 unused, CVector3 position, ContactEffectStyle style);
extern f32 Events_ComputeDamageScale(LevelActor *self, LevelActor *target, CVector3 position, f32 radius, s32 falloff, s32 flags,
                                     struct Shield **found);
extern f32 Graphu64_ArcCos(f32 cosine);
extern f32 Graphu64_NegateWrappedValue(f32 value);
extern f32 Graphu64_GetNegatedWrappedDifference(f32 a, f32 b);
extern f32 Graphu64_GetAngleDistance(f32 target, f32 current);
extern s32 Graphu64_IntegrateBoundedInteger(s32 value, s32 velocity, s32 limit);
extern void Graphu64_BuildLookAtMatrix(float m[4][4], float xEye, float yEye, float zEye, float xAt, float yAt, float zAt,
                                       float xUp, float yUp, float zUp);
extern void Graphu64_BuildPlaneProjectionMatrix(void *projection, void *direction, f32 plane);
extern void *AllocateActorFromPool(EffectSlotPool *pool);
extern int GetRecordBlockSize(int *header);
extern void *GetChunkPayload(int *chunk, int *size);
extern void DrawCreditsLines(void);

static jmp_buf stopped;
static int fills, spawns, counted, counted_amount;
static float filled[8][4];

_Noreturn void G_Fatal(const char *format, ...)
{
    (void)format;
    longjmp(stopped, 1);
}

int R_HudFill(float x0, float y0, float x1, float y1, const uint8_t rgba[4])
{
    (void)rgba;
    if (fills < 8) {
        filled[fills][0] = x0;
        filled[fills][1] = y0;
        filled[fills][2] = x1;
        filled[fills][3] = y1;
    }
    fills++;
    return 0;
}

void Barrel_SpawnActorEffect(void *actor, s32 kind, Triple input, s32 unused)
{
    spawns++;
}

void Playerai_AddCappedEventCounter(void *player, s32 amount)
{
    counted++;
    counted_amount = amount;
}

f32 Gobjinst_GetActorHeight(LevelActor *actor)
{
    return 0.0f;
}

f32 Gobjinst_GetActorRadius(LevelActor *actor)
{
    return 0.0f;
}

s32 Gobjinst_FindNearestBoneBounds(LevelActor *actor, CVector3 position, struct Shield *shield)
{
    return 0;
}

static ContactEffectStyle payload(s32 first, s32 second)
{
    ContactEffectStyle style;
    struct IntPair pair = {first, second};

    memset(&style, 0, sizeof style);
    memcpy(&style, &pair, sizeof pair);
    return style;
}

static void heap_and_cache_refuse_impossible_sizes(void)
{
    static _Alignas(16) char arena[65536];
    struct Heap heap;

    Heap_InitializeArena(&heap, arena, sizeof arena);
    Test_Check(Heap_AllocateFromFront(&heap, -1) == NULL, "a negative size takes no block");
    Test_Check(Heap_AllocateFromFront(&heap, INT32_MAX) == NULL, "a size past 32 bits takes no block");
    Test_Check(Heap_AllocateFromBack(&heap, -100) == NULL, "a negative size takes no block from the back");
    Test_Check(Heap_AllocateAtAddress(&heap, NULL, 16) == NULL, "no block stands at no address");
    Test_Check(Heap_AllocateFromFront(&heap, 100) != NULL, "the heap still serves after the refusals");
    Test_Check(Cache_AllocateMemory(-1) == NULL, "a negative allocation fails");
    Test_Check(Cache_AllocateMemory(INT32_MAX) == NULL, "an allocation with no room for its header fails");
    Cache_FreeMemory(NULL);
}

static void hash_table_keeps_colliding_keys(void)
{
    static _Alignas(16) char arena[65536];
    const u32 keys[3] = {0x40u, 0x40u + 0x10000u, 0x40u + 0x20000u};
    int values[3];
    CacheHashEntry *buckets;
    int found[3] = {0, 0, 0};

    Heap_InitializeArena(&g_runtimeHeap, arena, sizeof arena);
    HashTable_InitializeResourceTable(5);
    Test_Check(HashTable_RoundCapacityToPowerOfTwo(5) == 8 && g_resourceHashSlotCount == 16, "the capacity rounds up");
    for (int i = 0; i < 3; i++) {
        HashTable_SetResourceByKey(keys[i], (void *)&values[i]);
    }
    HashTable_RemoveResourceByKey((s32)keys[0]);
    HashTable_RemoveResourceByKey(12345);
    buckets = g_resourceHashBuckets;
    for (u32 slot = 0; slot < g_resourceHashSlotCount; slot++) {
        for (int i = 0; i < 3; i++) {
            found[i] += buckets[slot].value == (void *)&values[i] && buckets[slot].key == keys[i];
        }
    }
    Test_Check(found[0] == 0 && found[1] == 1 && found[2] == 1, "removing one key keeps the others");
}

static void no_slot_means_no_write(void)
{
    CacheResourceNode node = {0};

    g_resourceCacheManager.selectedSlot = -1;
    Test_Check(Cache_FinishResourceSlot() == 0, "no selected slot holds no frame");
    Cache_ClearCurrentResourceSlot();
    Cache_MarkResourceInUse(0, &node);
    Test_Check(node.flags == 0, "a draw between frames holds no node");
    Cache_AcknowledgeResourceSlotRelease(0, 5);
    Cache_AcknowledgeResourceSlotRelease(0, -1);
    if (setjmp(stopped) == 0) {
        Cache_SelectResourceSlot(0, 2);
        Test_Check(false, "there is no third frame slot");
    }
}

static void memory_map_scales_large_heaps(void)
{
    static HeapArenaBlock block;
    static struct CacheEvictionNode node;
    char *base = (char *)&block;
    const s32 heights[2] = {1000, 10984};
    const float rows[2][2] = {{399.0f, 500.0f}, {4393.0f, 5492.0f}};

    block.offset = 0;
    block.size = 1000000000;
    g_runtimeHeap.start = base;
    g_runtimeHeap.first = &block;
    node.start = (u8 *)((uintptr_t)base + 500000000u);
    node.end = 100000000u;
    node.flags = 1;
    g_resourcesByAddress.head = &node;
    for (int i = 0; i < 2; i++) {
        fills = 0;
        Cache_DrawMemoryUsage(0, 0, 0, 20000, heights[i]);
        Test_Check(fills == 4, "the frame, the low memory, the entry and its edge are drawn");
        Test_Check(filled[2][1] == rows[i][0] && filled[2][3] == rows[i][1], "the entry stands at its place");
    }
    g_resourcesByAddress.head = NULL;
    g_runtimeHeap.first = NULL;
    fills = 0;
    Cache_DrawMemoryUsage(0, 0, 0, 1337, 777);
    Test_Check(fills == 1, "a heap with no block draws only the frame");
}

static void events_refuse_numbers_past_their_tables(void)
{
    static LevelActor actor, filter;
    CVector3 at = {0.0f, 0.0f, 0.0f};
    ResourceManagerState state;
    const s32 kinds[3] = {-1, 37, INT32_MAX};

    memset(&state, 0, sizeof state);
    g_world.mode = 4;
    for (int i = 0; i < 3; i++) {
        Events_DispatchCallback(&actor, &actor, kinds[i], at, state);
        Events_ForwardCallback(&actor, &actor, kinds[i], at, state);
        Events_DeliverContactEffect(&actor, &actor, kinds[i], 0, at, payload(0, 0));
    }

    actor.kind = 1;
    Events_SetActorEventBit(&actor, NULL, 0, at, payload(40, 0));
    Test_Check(actor.renderFlags == 0, "a bit past the word sets nothing");
    Events_SetActorEventBit(&actor, NULL, 0, at, payload(3, 0));
    Test_Check(actor.renderFlags == 8, "a bit in the word is set");
    Events_ClearActorEventBit(&actor, NULL, 0, at, payload(-1, 0));
    Events_ClearActorEventBit(&actor, NULL, 0, at, payload(3, 0));
    Test_Check(actor.renderFlags == 0, "a bit in the word is cleared");

    filter.kind = 1;
    filter.behavior.handle = -1;
    spawns = 0;
    Events_SpawnFilteredActorEffect(&actor, &filter, 0, at, payload(7, 33));
    Test_Check(spawns == 0, "a team past the mask is on no actor");
    Events_SpawnFilteredActorEffect(&actor, &filter, 0, at, payload(7, 31));
    Test_Check(spawns == 1, "the last team of the mask is matched");
}

static void blasts_of_no_size_stay_finite(void)
{
    static LevelActor source, target;
    static SharedPlayer owner, player;
    CVector3 at = {0.0f, 0.0f, 0.0f};
    struct Shield *shield;
    float scale;

    source.kind = 1;
    source.flags = 0x300000;
    source.behavior.animation = (void *)&owner;
    owner.score = 1;
    counted = 0;
    Events_IncrementNearbyPlayerCounter(&source, &player, 0, at, payload(0, 100));
    Test_Check(counted == 0, "a blast of no radius counts nothing");
    Events_IncrementNearbyPlayerCounter(&source, &player, 0, at, payload(1000, 100));
    Test_Check(counted == 1 && counted_amount == 100, "a player at the centre takes the whole amount");

    source.flags = 0;
    target.kind = 1;
    scale = Events_ComputeDamageScale(&source, &target, at, 0.0f, 1, 0, &shield);
    Test_Check(isfinite(scale), "a hit inside a body of no size has a scale");
}

static void math_takes_any_input(void)
{
    const float frames[3] = {30.0f / 984.0f, 30.0f / 37.0f, 1.0f};
    float look[4][4];
    float projection[16];
    CVector3 flat = {1.0f, 0.0f, 1.0f};

    Test_Check(Graphu64_ArcCos(NAN) == Graphu64_ArcCos(1.0f), "a cosine that is no number takes the endpoint");
    Test_Check(Graphu64_ArcCos(2.0f) == Graphu64_ArcCos(1.0f), "a cosine past one takes the endpoint");
    Test_Check(Graphu64_ArcCos(-INFINITY) == Graphu64_ArcCos(-1.0f), "a cosine past minus one takes the endpoint");

    Test_Check(Graphu64_NegateWrappedValue(INFINITY) == 0.0f, "an infinite angle counts as zero");
    Test_Check(fabsf(Graphu64_NegateWrappedValue(1e30f)) <= 3.1416f, "a huge angle wraps");
    Test_Check(fabsf(Graphu64_NegateWrappedValue(4.0f) - 2.2831855f) < 1e-5f, "an ordinary angle wraps as before");
    Test_Check(fabsf(Graphu64_GetNegatedWrappedDifference(1e30f, NAN)) <= 3.1416f, "a difference of wild angles wraps");
    Test_Check(Graphu64_GetAngleDistance(-INFINITY, 0.0f) == 0.0f, "an infinite heading counts as zero");

    for (int i = 0; i < 3; i++) {
        s32 value;
        g_frameElapsedTime = frames[i];
        value = Graphu64_IntegrateBoundedInteger(0, 20000, 500);
        Test_Check(value >= 0 && value <= 500, "a counter stays inside its limit at any frame time");
    }
    g_frameElapsedTime = 1.0f;
    Test_Check(Graphu64_IntegrateBoundedInteger(INT32_MAX - 1, 10, INT32_MAX) == INT32_MAX, "a counter saturates");
    Test_Check(Graphu64_IntegrateBoundedInteger(5, 10, 100) == 15, "an ordinary step is added");

    for (int i = 0; i < 2; i++) {
        /* The eye on its target, then a view along the up vector. */
        Graphu64_BuildLookAtMatrix(look, 1.0f, 2.0f, 3.0f, 1.0f + (float)i, 2.0f, 3.0f, 1.0f, 0.0f, 0.0f);
        for (int row = 0; row < 4; row++) {
            for (int column = 0; column < 4; column++) {
                Test_Check(isfinite(look[row][column]), "the view matrix is finite");
            }
        }
    }

    memset(projection, 0, sizeof projection);
    Graphu64_BuildPlaneProjectionMatrix(projection, &flat, 10.0f);
    for (int i = 0; i < 16; i++) {
        Test_Check(isfinite(projection[i]), "a direction along the plane projects finitely");
    }
}

static void pools_and_blocks_refuse_what_they_cannot_hold(void)
{
    static EffectSlotPool pool;
    int header[2] = {3, 4};
    int size = 0;

    Test_Check(AllocateActorFromPool(&pool) == NULL, "an empty pool gives no node");
    Test_Check(GetRecordBlockSize(header) == 20, "a block of three by four has twelve bytes after its header");
    header[0] = -1;
    if (setjmp(stopped) == 0) {
        GetChunkPayload(header, &size);
        Test_Check(false, "a negative dimension stops the game");
    }
    header[0] = 65536;
    header[1] = 65536;
    if (setjmp(stopped) == 0) {
        GetRecordBlockSize(header);
        Test_Check(false, "a block past 32 bits stops the game");
    }

    g_hudReferenceViewportHeight = 0;
    DrawCreditsLines();
}

int main(void)
{
    heap_and_cache_refuse_impossible_sizes();
    hash_table_keeps_colliding_keys();
    no_slot_means_no_write();
    memory_map_scales_large_heaps();
    events_refuse_numbers_past_their_tables();
    blasts_of_no_size_stay_finite();
    math_takes_any_input();
    pools_and_blocks_refuse_what_they_cannot_hold();
    puts("engine_bounds: ok");
    return 0;
}
