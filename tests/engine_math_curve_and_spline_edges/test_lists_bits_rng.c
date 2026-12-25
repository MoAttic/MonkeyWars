/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Linked lists and weighted tables, bit arrays and bit readers, and the random draws, at their
 * edges. */
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LISTHEADER.H"
#include "COMMON/OBJRECAT5F14.H"
#include "TYPES.H"
#include "motech/status.h"
#include "qcommon/com_rng.h"
#include "test_check.h"

#include <limits.h>
#include <stdint.h>
#include <string.h>

extern void Lists_ClearHeader(ListHeader *list);
extern void Lists_PrependNode(void *header, void *node);
extern s32 Lists_Append(void *header, void *node);
extern int Lists_Remove(ListLinkHeader *header, ListLink *link);
extern void Lists_InitFromPool(ListHeader *lists, void *pool, s32 stride, s32 count);
extern ListLink *Lists_MoveHeadToInactiveList(Lists18 *lists);
extern void Lists_MoveNodeToActiveList(Lists18 *lists, ListLink *node);
extern s16 Lists_ChooseWeightedEntry(s16 *entries);
extern void Lists_ClearWeightedTable(WeightedTable *table);
extern s32 Lists_AppendWeightedEntry(WeightedTable *table, s16 value, s16 weight);
extern s16 Lists_ChooseWeightedTableEntry(WeightedTable *table);
extern int Defs_GetBitArrayByteCount(int bits);
extern s32 Defs_TestBit(void *bits, s32 index);
extern void Defs_SetBitValue(u8 *bits, s32 index, s32 value);
extern void Defs_ToggleBit(u8 *bits, s32 index);
extern void AnimPool_InitializeBitReader(BitReader *reader, void *data);
extern s32 AnimPool_ReadSignedBits(BitReader *reader, s32 bits);
extern s32 CBitReader_ReadBits(BitReader *reader, s32 bits);
extern s32 Graphu64_NextRandom(void);
extern s32 Graphu64_NextEventRandom(void);
extern f32 Graphu64_RandomFloat(f32 range);
extern f32 Graphu64_RandomBetween(f32 low, f32 high);

typedef struct Node {
    ListLink link;
    int id;
} Node;

/* The head is the oldest node and prev walks towards the tail. */
static void check_order(const ListHeader *list, const int *ids, int count) {
    Test_Check(list->count == count, "count");
    const ListLink *link = list->head;
    const ListLink *last = NULL;
    for (int i = 0; i < count; i++) {
        Test_Check(link != NULL && ((const Node *)link)->id == ids[i], "order");
        Test_Check(link->next == last, "back link");
        last = link;
        link = link->prev;
    }
    Test_Check(link == NULL && list->tail == last, "tail");
}

static void test_lists(void) {
    ListHeader list = {&list, &list, 77};
    Lists_ClearHeader(&list);
    Test_Check(list.head == NULL && list.tail == NULL && list.count == 0, "cleared");

    Node nodes[4] = {{{0}, 0}, {{0}, 1}, {{0}, 2}, {{0}, 3}};
    Test_Check(Lists_Append(&list, &nodes[1]) == 1, "first append");
    check_order(&list, (int[]){1}, 1);
    Test_Check(Lists_Append(&list, &nodes[2]) == 2, "second append");
    Lists_PrependNode(&list, &nodes[0]);
    check_order(&list, (int[]){0, 1, 2}, 3);

    Test_Check(Lists_Remove((ListLinkHeader *)&list, &nodes[1].link) == 2, "middle");
    check_order(&list, (int[]){0, 2}, 2);
    Test_Check(Lists_Remove((ListLinkHeader *)&list, &nodes[0].link) == 1, "head");
    check_order(&list, (int[]){2}, 1);
    Test_Check(Lists_Remove((ListLinkHeader *)&list, &nodes[2].link) == 0, "only");
    Test_Check(list.head == NULL && list.tail == NULL, "empty again");
    Lists_PrependNode(&list, &nodes[3]);
    check_order(&list, (int[]){3}, 1);
}

static void test_pools(void) {
    Node pool[37];
    ListHeader lists[2];
    Lists_InitFromPool(lists, NULL, 0, 0);
    Test_Check(lists[0].count == 0 && lists[1].count == 0 && lists[0].head == NULL,
               "an empty pool");

    for (int i = 0; i < 37; i++) {
        pool[i].id = i;
    }
    Lists_InitFromPool(lists, pool, (s32)sizeof(Node), 37);
    Test_Check(lists[0].count == 37 && lists[1].count == 0, "every node is free");

    Lists18 *both = (Lists18 *)lists;
    Test_Check(Lists_MoveHeadToInactiveList(both) == &pool[0].link, "takes the head");
    for (int i = 1; i < 37; i++) {
        Test_Check(Lists_MoveHeadToInactiveList(both) == &pool[i].link, "in pool order");
    }
    Test_Check(Lists_MoveHeadToInactiveList(both) == NULL, "nothing left");
    Test_Check(both->active.count == 0 && both->inactive.count == 37, "all moved");
    Test_Check(Lists_MoveHeadToInactiveList(both) == NULL && both->active.count == 0,
               "still nothing");

    Lists_MoveNodeToActiveList(both, &pool[18].link);
    Lists_MoveNodeToActiveList(both, &pool[0].link);
    Lists_MoveNodeToActiveList(both, &pool[36].link);
    check_order(&lists[0], (int[]){18, 0, 36}, 3);
    Test_Check(both->inactive.count == 34, "the rest");
}

static void test_weighted_choice(void) {
    Com_RngReseed(0);
    s16 only[] = {42, 1, -1};
    s16 pair[] = {7, 100, 8, 200, -1};
    s16 heavy[] = {1, 32767, 2, 32767, 3, 32767, -1};
    for (int i = 0; i < 500; i++) {
        Test_Check(Lists_ChooseWeightedEntry(only) == 42, "one entry");
        s16 value = Lists_ChooseWeightedEntry(pair);
        Test_Check(value == 7 || value == 8, "a member");
        value = Lists_ChooseWeightedEntry(heavy);
        Test_Check(value >= 1 && value <= 3, "a total past 16 bits");
    }

    WeightedTable table;
    memset(&table, 0x55, sizeof table);
    Lists_ClearWeightedTable(&table);
    Test_Check(Lists_ChooseWeightedTableEntry(&table) == -1, "an empty table chooses nothing");
    for (int i = 0; i < 24; i++) {
        Test_Check(Lists_AppendWeightedEntry(&table, (s16)(100 + i), 32767) == 1, "room");
    }
    Test_Check(Lists_AppendWeightedEntry(&table, 1, 1) == 0 && table.count == 24,
               "a full table refuses");
    for (int i = 0; i < 500; i++) {
        s16 value = Lists_ChooseWeightedTableEntry(&table);
        Test_Check(value >= 100 && value < 124, "a member of a full table");
    }
    Lists_ClearWeightedTable(&table);
    Test_Check(Lists_AppendWeightedEntry(&table, 5, -3) == 1, "a negative weight is stored");
    for (int i = 0; i < 100; i++) {
        s16 value = Lists_ChooseWeightedTableEntry(&table);
        Test_Check(value == 5 || value == -1, "a negative total never reads past the table");
    }
}

static void test_bit_arrays(void) {
    Test_Check(Defs_GetBitArrayByteCount(0) == 0, "no bits");
    Test_Check(Defs_GetBitArrayByteCount(1) == 1 && Defs_GetBitArrayByteCount(8) == 1, "one byte");
    Test_Check(Defs_GetBitArrayByteCount(9) == 2 && Defs_GetBitArrayByteCount(1337) == 168,
               "rounds up");
    Test_Check(Defs_GetBitArrayByteCount(INT_MAX - 7) == INT_MAX / 8,
               "the largest width that fits");

    u8 bits[5] = {0, 0, 0, 0, 0xA5};
    for (int i = 0; i < 32; i++) {
        Defs_SetBitValue(bits, i, 1);
        Test_Check(Defs_TestBit(bits, i) == 1 && (i == 31 || Defs_TestBit(bits, i + 1) == 0),
                   "set one at a time");
    }
    for (int i = 0; i < 32; i += 2) {
        Defs_ToggleBit(bits, i);
    }
    Test_Check(bits[0] == 0xAA && bits[3] == 0xAA && bits[4] == 0xA5,
               "toggled, and no byte past the end");
    Defs_SetBitValue(bits, 1, 0);
    Defs_SetBitValue(bits, 1, 0);
    Test_Check(bits[0] == 0xA8, "clearing twice clears once");
    Defs_SetBitValue(bits, 0, INT_MIN);
    Test_Check(Defs_TestBit(bits, 0) == 1, "any non zero value sets");
}

static void test_bit_reader(void) {
    u8 data[8] = {0xEF, 0xBE, 0xAD, 0xDE, 0xFF, 0x00, 0x55, 0x7F};
    BitReader reader;
    AnimPool_InitializeBitReader(&reader, data);
    Test_Check(CBitReader_ReadBits(&reader, 0) == 0 && reader.bitPos == 0, "no bits");
    Test_Check(CBitReader_ReadBits(&reader, -5) == 0 && reader.bitPos == 0,
               "a negative width reads nothing");
    Test_Check(CBitReader_ReadBits(&reader, 4) == 0xF, "low bits first");
    Test_Check(CBitReader_ReadBits(&reader, 31) == (s32)(0xFDEADBEEu & 0x7FFFFFFFu),
               "31 bits over 5 bytes");
    Test_Check(reader.bitPos == 35, "position");
    Test_Check(CBitReader_ReadBits(&reader, 29) == 0x0FEAA01F, "up to the last bit");
    Test_Check(reader.bitPos == 64, "end");

    AnimPool_InitializeBitReader(&reader, data);
    Test_Check(AnimPool_ReadSignedBits(&reader, 5) == 0xF && reader.bitPos == 5,
               "a clear sign bit adds nothing");
    AnimPool_InitializeBitReader(&reader, data + 6);
    Test_Check(AnimPool_ReadSignedBits(&reader, 8) == 0x55, "a positive value is unchanged");
}

static void test_random(void) {
    static const uint64_t seeds[] = {0, 1, UINT64_MAX};
    for (size_t s = 0; s < sizeof seeds / sizeof *seeds; s++) {
        Com_RngReseed(seeds[s]);
        for (int i = 0; i < 1000; i++) {
            Test_Check(Graphu64_NextRandom() >= 0, "never negative, so a modulo stays in range");
            s32 event = Graphu64_NextEventRandom();
            Test_Check(event >= 0 && event <= 0x7FFF, "event range");
            float unit = Graphu64_RandomFloat(1.0f);
            Test_Check(unit >= 0.0f && unit < 1.0f, "unit range");
            Test_Check(Graphu64_RandomFloat(0.0f) == 0.0f, "empty range");
            Test_Check(Graphu64_RandomBetween(4.0f, 4.0f) == 4.0f, "equal bounds");
            float between = Graphu64_RandomBetween(2.0f, -2.0f);
            Test_Check(between >= -2.0f && between <= 2.0f, "reversed bounds");
        }
    }

    uint8_t bytes[COM_RNG_SNAPSHOT_BYTES];
    Test_Check(Com_RngSharedWrite(bytes) == MOTECH_OK, "write");
    s32 first = Graphu64_NextRandom();
    s32 event = Graphu64_NextEventRandom();
    Test_Check(Com_RngSharedRead(NULL, sizeof bytes) == MOTECH_ERR_INVALID, "no bytes");
    Test_Check(Com_RngSharedRead(bytes, 0) == MOTECH_ERR_FORMAT, "empty");
    Test_Check(Com_RngSharedRead(bytes, sizeof bytes - 1) == MOTECH_ERR_FORMAT, "short");
    Test_Check(Com_RngSharedRead(bytes, sizeof bytes + 1) == MOTECH_ERR_FORMAT, "long");
    Test_Check(Com_RngSharedRead(bytes, sizeof bytes) == MOTECH_OK, "read back");
    Test_Check(Graphu64_NextRandom() == first && Graphu64_NextEventRandom() == event,
               "the draws repeat");
}

int main(void) {
    test_lists();
    test_pools();
    test_weighted_choice();
    test_bit_arrays();
    test_bit_reader();
    test_random();
    return 0;
}
