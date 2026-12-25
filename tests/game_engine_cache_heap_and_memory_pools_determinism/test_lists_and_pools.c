/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The counted lists, the lists built over a fixed pool, the weighted table and the rumble node pool
 * with the reset of SIMPPOOL.c: exhaustion, unlinking at the head, the tail and the middle, and the
 * same order over restarts and over differently poisoned storage. A shadow array model says which
 * order each list must hold. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LISTHEADER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "LISTS/EXTERNS.H"
#include "LISTS/LISTS.H"
#include "SYSTEM/LIST.H"
#include "TYPES.H"
#include "test_check.h"

#define CHECK(x) Test_Check((x), #x)

enum { NODES = 16, CHURN_STEPS = 4000, RUMBLE_NODES = 8, RESTARTS = 200 };

extern void Rumble_InitPoolNodes(void *effectPool, void *nodeStorage, s32 nodeCount);
extern RumbleEffectNode *Rumble_AllocatePoolNode(struct RumbleNodePoolView *pool, Clip *key,
                                                 CVector3 position, f32 value0, f32 value1,
                                                 RumbleEffectNode **owner);
extern void Lists_PrependNode(void *listHeader, void *listNode);
extern void Lists_ClearWeightedTable(WeightedTable *object);
extern void Rumble_RecycleFinishedEffectNodes(void *pool);
extern void Simppool_ResetEffectsAndControllers(void);

/* The globals the real units read. */
struct RumbleNodePoolView g_controllerRumblePool;
GameSession g_gameSession;
Shared_World g_world;

static uint32_t s_state = 0x89ABCDEFU;
static int s_playerResets;
static const void *s_resetArgument;
static const void *s_finished[RUMBLE_NODES];
static int s_finishedCount;

static uint32_t next_random(void) {
    s_state ^= s_state << 13U;
    s_state ^= s_state >> 17U;
    s_state ^= s_state << 5U;
    return s_state;
}

s32 Graphu64_NextRandom(void) {
    return (s32)(next_random() >> 1U);
}

void Playerai_ResetPlayerControllers(CPlayerPool *pool) {
    s_playerResets++;
    s_resetArgument = pool;
}

void Control_InitializeCurvePlayer(struct SampledEffectCurveState *record, void *curve) {
    record->curve = curve;
    record->time = 0.0f;
    record->value = 0.0f;
}

void *Scene_GetEffectCurveRecord(Shared_World *world, s32 index) {
    CHECK(world == &g_world);
    return (void *)(uintptr_t)(0x100 + index);
}

/* A curve has finished when the test listed it. */
s32 Control_AdvanceEffectCurve(void *effectState) {
    for (int i = 0; i < s_finishedCount; i++) {
        if (s_finished[i] == effectState) {
            return 1;
        }
    }
    return 0;
}

typedef struct Item {
    ListLink link;
    unsigned char payload[24];
} Item;

typedef struct Shadow {
    int order[NODES];
    int count;
} Shadow;

static void model_add(Shadow *model, int item) {
    CHECK(model->count < NODES);
    model->order[model->count++] = item;
}

static void model_drop(Shadow *model, int position) {
    CHECK(position < model->count);
    memmove(&model->order[position], &model->order[position + 1],
            (size_t)(model->count - position - 1) * sizeof model->order[0]);
    model->count--;
}

/* A counted list runs from its head along prev to its tail, and back along next. */
static void expect_list(const void *header, const Item *items, const Shadow *model) {
    const ListLinkHeader *list = header;
    const ListLink *link = list->head;
    const ListLink *newer = NULL;

    CHECK(list->count == model->count);
    for (int i = 0; i < model->count; i++) {
        CHECK(link == &items[model->order[i]].link);
        CHECK(link->next == newer);
        newer = link;
        link = link->prev;
    }
    CHECK(link == NULL);
    if (model->count != 0) {
        CHECK(list->tail == newer);
    }
}

static void test_append_prepend_remove(void) {
    Item items[5];
    ListHeader list;
    Shadow model = {0};

    memset(items, 0xA5, sizeof items);
    memset(&list, 0xA5, sizeof list);
    Lists_ClearHeader(&list);
    CHECK(list.head == NULL && list.tail == NULL && list.count == 0);
    for (int i = 0; i < 4; i++) {
        CHECK(Lists_Append(&list, &items[i]) == i + 1);
        model_add(&model, i);
        expect_list(&list, items, &model);
    }
    /* A prepended node becomes the head. */
    Lists_PrependNode(&list, &items[4]);
    memmove(&model.order[1], &model.order[0], 4 * sizeof model.order[0]);
    model.order[0] = 4;
    model.count = 5;
    expect_list(&list, items, &model);

    /* Middle, head, tail, then the last two down to empty. */
    static const int positions[] = {2, 0, 2, 1, 0};
    for (int i = 0; i < 5; i++) {
        const int item = model.order[positions[i]];
        CHECK(Lists_Remove((ListLinkHeader *)&list, &items[item].link) == 4 - i);
        model_drop(&model, positions[i]);
        expect_list(&list, items, &model);
    }
    CHECK(list.head == NULL && list.tail == NULL);

    memset(&list, 0x5A, sizeof list);
    Lists_ClearHeader(&list);
    Lists_PrependNode(&list, &items[0]);
    model = (Shadow){.order = {0}, .count = 1};
    expect_list(&list, items, &model);
    CHECK(items[0].link.next == NULL && items[0].link.prev == NULL);
}

static void test_init_from_pool(void) {
    Item items[NODES];
    for (int count = 0; count <= NODES; count++) {
        Lists18 lists;
        Shadow model = {0};
        const Shadow empty = {0};
        memset(items, 0x5A, sizeof items);
        memset(&lists, 0x5A, sizeof lists);
        Lists_InitFromPool((ListHeader *)&lists, items, (s32)sizeof items[0], count);
        for (int i = 0; i < count; i++) {
            model_add(&model, i);
        }
        expect_list(&lists.active, items, &model);
        expect_list(&lists.inactive, items, &empty);
        /* Only the links are written. */
        for (int i = 0; i < NODES; i++) {
            for (size_t byte = 0; byte < sizeof items[i].payload; byte++) {
                CHECK(items[i].payload[byte] == 0x5A);
            }
        }
    }
}

/* Takes the whole pool, finds it empty, and gives nodes back from any place. */
static uint64_t pool_churn(int fill) {
    Item items[NODES];
    Lists18 lists;
    Shadow active = {0};
    Shadow inactive = {0};
    uint64_t digest = 0;
    int exhausted = 0;

    memset(items, fill, sizeof items);
    memset(&lists, fill, sizeof lists);
    Lists_InitFromPool((ListHeader *)&lists, items, (s32)sizeof items[0], NODES);
    for (int i = 0; i < NODES; i++) {
        model_add(&active, i);
    }
    s_state = 0x13579BDFU;
    for (int step = 0; step < CHURN_STEPS; step++) {
        /* Long takes and long returns alternate, so the pool runs dry and fills up again. */
        const int taking = next_random() % 4 < (step / 64 % 2 == 0 ? 3U : 1U);
        if (taking || inactive.count == 0) {
            ListLink *got = Lists_MoveHeadToInactiveList(&lists);
            if (active.count == 0) {
                CHECK(got == NULL);
                exhausted++;
            } else {
                const int item = active.order[0];
                CHECK(got == &items[item].link);
                model_drop(&active, 0);
                model_add(&inactive, item);
                digest = (digest ^ (uint64_t)item) * 0x100000001B3ULL;
            }
        } else {
            const int position = (int)(next_random() % (uint32_t)inactive.count);
            const int item = inactive.order[position];
            Lists_MoveNodeToActiveList(&lists, &items[item].link);
            model_drop(&inactive, position);
            model_add(&active, item);
            digest = (digest ^ (uint64_t)(item + NODES)) * 0x100000001B3ULL;
        }
        expect_list(&lists.active, items, &active);
        expect_list(&lists.inactive, items, &inactive);
    }
    CHECK(exhausted > 0);
    return digest;
}

static void test_weighted_table_capacity(void) {
    WeightedTable table;
    memset(&table, 0xA5, sizeof table);
    Lists_ClearWeightedTable(&table);
    CHECK(Lists_ChooseWeightedTableEntry(&table) == -1);
    for (s16 i = 0; i < 24; i++) {
        CHECK(Lists_AppendWeightedEntry(&table, (s16)(100 + i), 1) == 1);
    }
    CHECK(Lists_AppendWeightedEntry(&table, 999, 1) == 0);
    CHECK(table.count == 24 && table.reserved == (s16)0xA5A5);
    for (int i = 0; i < 200; i++) {
        const s16 chosen = Lists_ChooseWeightedTableEntry(&table);
        CHECK(chosen >= 100 && chosen < 124);
    }
    /* The end mark takes the last slot, inside the table. */
    CHECK(table.entries[24][0] == -1 && table.reserved == (s16)0xA5A5);
}

static void expect_pool(const IntrusiveList *list, const RumbleEffectNode *nodes,
                        const Shadow *model) {
    const RumbleEffectNode *node = list->head;
    const RumbleEffectNode *previous = NULL;

    CHECK(list->count == model->count);
    for (int i = 0; i < model->count; i++) {
        CHECK(node == &nodes[model->order[i]]);
        CHECK(node->previous == previous);
        previous = node;
        node = node->next;
    }
    CHECK(node == NULL && list->tail == previous);
}

static int rumble_take(RumbleEffectNode *nodes, RumbleEffectNode **owner) {
    static Clip clip = {.mode = 1, .frames = 2};
    const CVector3 position = {1.0f, 2.0f, 3.0f};
    const RumbleEffectNode *node =
        Rumble_AllocatePoolNode(&g_controllerRumblePool, &clip, position, 4.0f, 0.5f, owner);
    if (node == NULL) {
        return -1;
    }
    CHECK(owner == NULL || *owner == node);
    CHECK(node->key == &clip && node->value0 == 4.0f && node->value1 == 0.5f);
    CHECK(node->amplitudeHandle.curve == (void *)0x101);
    CHECK(node->lifetimeHandle.curve == (void *)0x102);
    return (int)(node - nodes);
}

/* Restarts the pool many times through the reset of SIMPPOOL.c. Returns a digest of the order nodes
 * were handed out. */
static uint64_t rumble_restarts(int fill) {
    RumbleEffectNode nodes[RUMBLE_NODES];
    RumbleEffectNode *owners[RUMBLE_NODES];
    Shadow spare = {0};
    Shadow busy = {0};
    const Shadow empty = {0};
    uint64_t digest = 0;

    memset(nodes, fill, sizeof nodes);
    memset(&g_controllerRumblePool, fill, sizeof g_controllerRumblePool);
    Rumble_InitPoolNodes(&g_controllerRumblePool, nodes, RUMBLE_NODES);
    for (int i = 0; i < RUMBLE_NODES; i++) {
        model_add(&spare, i);
    }
    s_playerResets = 0;
    s_state = 0x2468ACE1U;

    for (int restart = 0; restart < RESTARTS; restart++) {
        /* Every fourth restart runs the pool dry, the others stop part of the way. */
        const int wanted = restart % 4 == 0 ? RUMBLE_NODES : (int)(next_random() % RUMBLE_NODES);
        for (int i = 0; i < wanted; i++) {
            const int item = rumble_take(nodes, &owners[i]);
            CHECK(item == spare.order[0]);
            model_drop(&spare, 0);
            model_add(&busy, item);
            digest = (digest ^ (uint64_t)item) * 0x100000001B3ULL;
        }
        if (wanted == RUMBLE_NODES) {
            CHECK(rumble_take(nodes, NULL) == -1);
        }
        expect_pool(&g_controllerRumblePool.free, nodes, &spare);
        expect_pool(&g_controllerRumblePool.active, nodes, &busy);

        g_controllerRumblePool.baseLevel = 0.75f;
        Simppool_ResetEffectsAndControllers();
        CHECK(s_playerResets == restart + 1 && s_resetArgument == &g_gameSession.menu[0]);
        CHECK(g_controllerRumblePool.baseLevel == 0.0f);
        /* The busy nodes join the free list behind the spare ones, in the order they were taken. */
        for (int i = 0; i < busy.count; i++) {
            model_add(&spare, busy.order[i]);
        }
        busy.count = 0;
        expect_pool(&g_controllerRumblePool.free, nodes, &spare);
        expect_pool(&g_controllerRumblePool.active, nodes, &empty);
    }
    CHECK(spare.count == RUMBLE_NODES);
    return digest;
}

/* A finished node leaves the active list from the head, the tail and the middle, and clears its
 * owner. */
static void test_rumble_recycle(void) {
    RumbleEffectNode nodes[RUMBLE_NODES];
    RumbleEffectNode *owners[RUMBLE_NODES];
    Shadow spare = {0};
    Shadow busy = {0};

    memset(nodes, 0xA5, sizeof nodes);
    Rumble_InitPoolNodes(&g_controllerRumblePool, nodes, RUMBLE_NODES);
    for (int i = 0; i < RUMBLE_NODES; i++) {
        CHECK(rumble_take(nodes, &owners[i]) == i);
        model_add(&busy, i);
    }
    static const int rounds[][3] = {{0, 7, 3}, {1, 6, 4}, {2, 5, -1}};
    for (size_t round = 0; round < sizeof rounds / sizeof rounds[0]; round++) {
        s_finishedCount = 0;
        for (int i = 0; i < 3; i++) {
            if (rounds[round][i] >= 0) {
                s_finished[s_finishedCount++] = &nodes[rounds[round][i]].amplitudeHandle;
            }
        }
        Rumble_RecycleFinishedEffectNodes(&g_controllerRumblePool);
        /* The walk runs the active list in order, so the free list takes them in that order. */
        for (int position = 0; position < busy.count;) {
            const int item = busy.order[position];
            if (Control_AdvanceEffectCurve(&nodes[item].amplitudeHandle) == 0) {
                position++;
                continue;
            }
            CHECK(owners[item] == NULL);
            model_drop(&busy, position);
            model_add(&spare, item);
        }
        for (int i = 0; i < busy.count; i++) {
            CHECK(owners[busy.order[i]] == &nodes[busy.order[i]]);
        }
        expect_pool(&g_controllerRumblePool.active, nodes, &busy);
        expect_pool(&g_controllerRumblePool.free, nodes, &spare);
    }
    CHECK(busy.count == 0 && spare.count == RUMBLE_NODES);
    s_finishedCount = 0;
}

int main(void) {
    test_append_prepend_remove();
    test_init_from_pool();
    CHECK(pool_churn(0xA5) == pool_churn(0x5A));
    test_weighted_table_capacity();
    CHECK(rumble_restarts(0xA5) == rumble_restarts(0x5A));
    test_rumble_recycle();
    puts("memory lists and pools: all checks passed");
    return 0;
}
