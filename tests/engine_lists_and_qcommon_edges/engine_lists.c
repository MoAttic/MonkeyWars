/* SPDX-License-Identifier: GPL-3.0-or-later */
/* LISTS.c: the intrusive lists, the node pool and the weighted tables. */
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LISTHEADER.H"
#include "LISTS/EXTERNS.H"
#include "LISTS/LISTS.H"
#include "test_check.h"

void Test_Lists(void);
void Lists_PrependNode(void *listHeader, void *listNode);
void Lists_ClearWeightedTable(WeightedTable *object);
s32 Test_NextRandom(void);

static s32 next_random;

/* LISTS.c is built to draw from here and not from the game's generator. */
s32 Test_NextRandom(void) {
    return next_random;
}

static void test_remove(void) {
    ListHeader list;
    ListLink a, b, c;
    Lists_ClearHeader(&list);
    Test_Check(Lists_Append(&list, &a) == 1, "lists: first node");
    Test_Check(Lists_Remove((ListLinkHeader *)&list, &a) == 0 && !list.head && !list.tail,
               "lists: removing the only node empties the list");
    /* Remove does not check membership: a second removal is the caller's error and the count goes
     * below zero. */
    Test_Check(Lists_Remove((ListLinkHeader *)&list, &a) == -1 && !list.head && !list.tail,
               "lists: double remove");

    Lists_ClearHeader(&list);
    Lists_Append(&list, &b);
    Lists_Append(&list, &c);
    Lists_PrependNode(&list, &a);
    Test_Check(list.head == &a && list.tail == &c && list.count == 3, "lists: order");
    Test_Check(a.prev == &b && b.prev == &c && !c.prev && c.next == &b, "lists: links");
    Test_Check(Lists_Remove((ListLinkHeader *)&list, &b) == 2 && a.prev == &c && c.next == &a,
               "lists: middle");
}

static void test_pool(void) {
    enum { NODES = 4 };
    ListLink pool[NODES];
    Lists18 lists;
    ListHeader *headers = (ListHeader *)&lists;

    Lists_InitFromPool(headers, pool, sizeof pool[0], 0);
    Test_Check(lists.active.count == 0 && lists.inactive.count == 0 &&
                   !Lists_MoveHeadToInactiveList(&lists),
               "pool: empty");

    /* The pool fills the first list, which MoveHeadToInactiveList takes from. */
    Lists_InitFromPool(headers, pool, sizeof pool[0], NODES);
    for (int round = 0; round < 3; ++round) {
        for (int i = 0; i < NODES; ++i)
            Test_Check(Lists_MoveHeadToInactiveList(&lists) != NULL, "pool: take");
        Test_Check(!Lists_MoveHeadToInactiveList(&lists) && !Lists_MoveHeadToInactiveList(&lists),
                   "pool: exhaustion gives nothing");
        Test_Check(lists.active.count == 0 && lists.inactive.count == NODES, "pool: all moved");
        while (lists.inactive.count)
            Lists_MoveNodeToActiveList(&lists, lists.inactive.head);
        Test_Check(lists.active.count == NODES && !lists.inactive.head && !lists.inactive.tail,
                   "pool: all back");
    }
}

static void test_weighted(void) {
    WeightedTable table;
    Lists_ClearWeightedTable(&table);
    Test_Check(Lists_ChooseWeightedTableEntry(&table) == -1, "weighted: empty table");
    for (int i = 0; i < 24; ++i)
        Test_Check(Lists_AppendWeightedEntry(&table, (s16)i, 1) == 1, "weighted: fill");
    Test_Check(!Lists_AppendWeightedEntry(&table, 99, 1) && table.count == 24,
               "weighted: full table");

    /* The walk stops at the first running total that reaches the draw, so draw 0 and draw 1 both
     * give entry 0. */
    static const struct {
        s32 draw;
        s16 entry;
    } cases[] = {{0, 0}, {1, 0}, {2, 1}, {23, 22}, {24, 0}};
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        next_random = cases[i].draw;
        Test_Check(Lists_ChooseWeightedTableEntry(&table) == cases[i].entry, "weighted: draw");
    }

    s16 pair[] = {10, 1, 20, 1, -1};
    for (next_random = 0; next_random < 4; ++next_random)
        Test_Check(Lists_ChooseWeightedEntry(pair) == 10,
                   "weighted: two equal weights of one always give the first");
    s16 single[] = {5, 32767, -1};
    next_random = 0x7FFFFFFF;
    Test_Check(Lists_ChooseWeightedEntry(single) == 5, "weighted: the largest draw");
}

void Test_Lists(void) {
    test_remove();
    test_pool();
    test_weighted();
}
