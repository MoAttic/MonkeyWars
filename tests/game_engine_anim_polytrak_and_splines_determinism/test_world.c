/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The visibility region grid and frustum queries, the fixed pool lists with their reuse cycles and
 * the weighted picks over the shared random stream. */
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LISTHEADER.H"
#include "COMMON/OBJRECAT5F14.H"
#include "COMMON/SCENERECAT10C0.H"
#include "COMMON/VECTOR4F.H"
#include "determinism.h"
#include "qcommon/com_rng.h"

#include <math.h>

extern void Visdata_DecodeRegionGrid(ResourceBitGrid *grid, s32 originX, s32 originZ,
                                     DraftStreamData *source, CVector3 *position);
extern s32 Visdata_GetVisibilityCellState(ResourceBitGrid *grid, s32 x, s32 y);
extern int Visdata_TestVisibilityGridBit(ResourceBitGrid *grid, int x, int y, int z);
extern void Visdata_SelectVisibilityCell(ResourceBitGrid *grid, s32 x, s32 y);
extern s32 Visdata_ReadNextVisibilityBit(ResourceBitGrid *grid);
extern void Visdata_BuildFrustumPlanes(void *planes, CVector3 *eye, CVector3 *c0, CVector3 *c1,
                                       CVector3 *c2, CVector3 *c3);
extern s32 Visdata_ContainsPoint(f32 (*planes)[4], f32 *point);
extern s32 Visdata_TestBoxAgainstFrustum(f32 (*planes)[4], f32 *bounds);
extern f32 Visdata_EvaluatePlaneAtPoint(f32 *plane, f32 *point);
extern f32 Visdata_GetPlaneSegmentFraction(f32 *plane, f32 *start, f32 *end);
extern void Lists_ClearHeader(ListHeader *list);
extern s32 Lists_Append(void *header, void *node);
extern void Lists_PrependNode(void *header, void *node);
extern int Lists_Remove(ListLinkHeader *header, ListLink *node);
extern void Lists_InitFromPool(ListHeader *lists, void *pool, s32 stride, s32 count);
extern ListLink *Lists_MoveHeadToInactiveList(Lists18 *lists);
extern void Lists_MoveNodeToActiveList(Lists18 *lists, ListLink *node);
extern void Lists_ClearWeightedTable(WeightedTable *table);
extern s32 Lists_AppendWeightedEntry(WeightedTable *table, s16 value, s16 weight);
extern s16 Lists_ChooseWeightedTableEntry(WeightedTable *table);

enum {
    SIDE = 17,
    CELLS = SIDE * SIDE,
    REACH = 8,
    REGIONS = 3,
    REGION_BYTES = 1600,
    GRID_WORDS = 8 + REGIONS * REGION_BYTES / 4,
    CODE_HIDDEN = 0,
    CODE_SEEN = 1,
    CODE_RUN = 2,
    LENGTH_BITS = 9,
    POOL_NODES = 16,
    CHOICES = 24
};

/* ---- Visibility grid ---- */

static void put_bits(unsigned char *bytes, int *position, int width, uint32_t value) {
    for (int i = 0; i < width; i++, (*position)++) {
        if ((value >> (unsigned)i) & 1u) {
            bytes[*position / 8] |= (unsigned char)(1u << ((unsigned)*position % 8u));
        }
    }
}

static int cell_code(int region, int cell) {
    return (cell * 7 + region * 3 + cell / 11) % 3;
}

static int run_length(int cell) {
    return 4 + cell % 13;
}

static int run_bit(int region, int cell, int z) {
    return ((cell * 5 + z * 3 + region) % 7) < 3;
}

/* Region 0 is the fallback without bounds. The others open with their six bounds. */
static void write_region(unsigned char *bytes, int region) {
    int position = 0;

    if (region != 0) {
        const float low = (float)(region - 1) * 100.0f;
        const float bounds[6] = {low, low, low, low + 50.0f, low + 50.0f, low + 50.0f};

        for (int i = 0; i < 6; i++) {
            uint32_t word;

            memcpy(&word, &bounds[i], sizeof word);
            put_bits(bytes, &position, 32, word);
        }
    }
    for (int cell = 0; cell < CELLS; cell++) {
        put_bits(bytes, &position, 2, (uint32_t)cell_code(region, cell));
    }
    for (int cell = 0; cell < CELLS; cell++) {
        if (cell_code(region, cell) == CODE_RUN) {
            put_bits(bytes, &position, LENGTH_BITS, (uint32_t)run_length(cell));
            for (int z = 0; z < run_length(cell); z++) {
                put_bits(bytes, &position, 1, (uint32_t)run_bit(region, cell, z));
            }
        }
    }
    Test_Check(position <= REGION_BYTES * 8, "a region fits its section");
}

/* input selects the region the eye stands in, the walk across the grid follows the tick rate. */
static uint64_t grid_scenario(int region, int hz, int poison) {
    static uint32_t pack[GRID_WORDS];
    static ResourceBitGrid grid;
    const float inside = region == 0 ? -500.0f : (float)(region - 1) * 100.0f + 25.0f;
    CVector3 eye = {inside, inside, inside};
    const int originX = 40 + region;
    const int originY = -12;
    Digest digest;

    Digest_Start(&digest);
    memset(pack, 0, sizeof pack);
    pack[0] = REGIONS;
    for (int i = 0; i <= REGIONS; i++) {
        pack[1 + i] = 32u + (uint32_t)(i * REGION_BYTES);
    }
    for (int i = 0; i < REGIONS; i++) {
        write_region((unsigned char *)pack + 32 + (size_t)i * REGION_BYTES, i);
    }
    memset(&grid, poison, sizeof grid);
    Visdata_DecodeRegionGrid(&grid, originX, originY, (DraftStreamData *)pack, &eye);

    for (int dy = -REACH; dy <= REACH; dy++) {
        for (int dx = -REACH; dx <= REACH; dx++) {
            const int cell = (dy + REACH) * SIDE + dx + REACH;
            const int code = cell_code(region, cell);
            const int x = originX + dx;
            const int y = originY + dy;
            const int state = code == CODE_SEEN ? 1 : code == CODE_HIDDEN ? 0 : 2;

            Test_Check(Visdata_GetVisibilityCellState(&grid, x, y) == state,
                       "a cell reads back its code");
            Visdata_SelectVisibilityCell(&grid, x, y);
            if (code == CODE_RUN) {
                Test_Check(grid.cellValue == run_length(cell), "a run cell reads its length");
                for (int z = 0; z < run_length(cell); z++) {
                    Test_Check(Visdata_ReadNextVisibilityBit(&grid) == run_bit(region, cell, z),
                               "runs read in order");
                }
                for (int z = 0; z < run_length(cell); z++) {
                    Test_Check(Visdata_TestVisibilityGridBit(&grid, x, y, z) ==
                                   run_bit(region, cell, z),
                               "a run bit reads by height");
                }
            } else {
                Test_Check(Visdata_ReadNextVisibilityBit(&grid) == (code == CODE_SEEN),
                           "a whole column answers");
            }
        }
    }
    Test_Check(Visdata_GetVisibilityCellState(&grid, originX + REACH + 1, originY) == 0 &&
                   Visdata_TestVisibilityGridBit(&grid, originX, originY - REACH - 1, 0) == 0,
               "cells out of reach are hidden");

    for (int tick = 0; tick < hz; tick++) {
        const int x = originX - REACH + tick % SIDE;
        const int y = originY - REACH + (tick / 3) % SIDE;
        const int state = Visdata_GetVisibilityCellState(&grid, x, y);
        const int bit = Visdata_TestVisibilityGridBit(&grid, x, y, tick % 4);

        Digest_Int(&digest, state);
        Digest_Int(&digest, bit);
    }
    Digest_Bytes(&digest, grid.cells, sizeof grid.cells);
    return digest.hash;
}

/* ---- Frustum ---- */

static uint64_t frustum_scenario(int input, int hz, int poison) {
    const float half = 5.0f + (float)input;
    CVector3 eye = {0.0f, 0.0f, 0.0f};
    CVector3 c0 = {-half, half, 10.0f};
    CVector3 c1 = {half, half, 10.0f};
    CVector3 c2 = {-half, -half, 10.0f};
    CVector3 c3 = {half, -half, 10.0f};
    float planes[6][4];
    float middle[3] = {0.0f, 0.0f, 5.0f};
    float behind[3] = {0.0f, 0.0f, -5.0f};
    Digest digest;

    Digest_Start(&digest);
    memset(planes, poison, sizeof planes);
    Visdata_BuildFrustumPlanes(planes, &eye, &c0, &c1, &c2, &c3);
    Digest_Bytes(&digest, planes, sizeof planes);
    Test_Check(Visdata_ContainsPoint(planes, middle) == 1, "the view axis is inside");
    Test_Check(Visdata_ContainsPoint(planes, behind) == 0, "a point behind the eye is outside");
    Test_Check(fabsf(Visdata_GetPlaneSegmentFraction(planes[2], behind, middle) - 1.5f) < 1e-4f,
               "the segment meets the far plane past its end");

    for (int tick = 0; tick <= hz; tick++) {
        float point[3] = {-20.0f + 40.0f * (float)tick / (float)hz, 1.0f, 6.0f};
        float box[6] = {point[0] - 1.0f, 0.0f, 5.0f, point[0] + 1.0f, 2.0f, 7.0f};
        const int contains = Visdata_ContainsPoint(planes, point);
        const int overlaps = Visdata_TestBoxAgainstFrustum(planes, box);
        const float distance = Visdata_EvaluatePlaneAtPoint(planes[1], point);

        Test_Check(!contains || overlaps, "a box around an inside point overlaps");
        Digest_Int(&digest, contains);
        Digest_Int(&digest, overlaps);
        DIGEST_VALUE(&digest, distance);
    }
    return digest.hash;
}

/* ---- Pool lists ---- */

typedef struct {
    ListLink link;
    int id;
} PoolNode;

/* Walks a list from its head and checks the count the header carries. */
static void digest_list(Digest *digest, const void *head, int count) {
    int seen = 0;

    for (const ListLink *node = head; node != NULL && seen <= POOL_NODES; node = node->prev) {
        Digest_Int(digest, ((const PoolNode *)node)->id);
        seen++;
    }
    Test_Check(seen == count, "a list holds as many nodes as it counts");
    Digest_Int(digest, count);
}

static uint64_t pool_scenario(int seed, int hz, int poison) {
    static PoolNode nodes[POOL_NODES];
    static Lists18 lists;
    PoolNode *held[POOL_NODES];
    int holding = 0;
    Digest digest;

    Digest_Start(&digest);
    Com_RngReseed(0x1000u + (uint64_t)seed);
    memset(nodes, poison, sizeof nodes);
    memset(&lists, poison, sizeof lists);
    for (int i = 0; i < POOL_NODES; i++) {
        nodes[i].id = i;
    }
    Lists_InitFromPool((ListHeader *)&lists, nodes, (s32)sizeof nodes[0], POOL_NODES);
    Test_Check(lists.active.count == POOL_NODES && lists.inactive.count == 0, "a new pool is free");

    for (int tick = 0; tick < hz; tick++) {
        MoTechRng rng = Com_RngSharedKeyed((uint64_t)tick, (uint32_t)seed, 1u);
        const uint32_t draw = motech_rng_next_u32(&rng);

        if (holding == 0 || (holding < POOL_NODES && (draw & 3u) != 0)) {
            ListLink *taken = Lists_MoveHeadToInactiveList(&lists);

            Test_Check(taken != NULL, "a free node is handed out");
            held[holding++] = (PoolNode *)taken;
        } else {
            const int which = (int)((draw / 4u) % (uint32_t)holding);

            Lists_MoveNodeToActiveList(&lists, &held[which]->link);
            held[which] = held[--holding];
        }
        Test_Check(lists.active.count + lists.inactive.count == POOL_NODES &&
                       lists.inactive.count == holding,
                   "no node is lost or doubled");
        digest_list(&digest, lists.active.head, lists.active.count);
        digest_list(&digest, lists.inactive.head, lists.inactive.count);
    }
    while (holding > 0) {
        Lists_MoveNodeToActiveList(&lists, &held[--holding]->link);
    }
    Test_Check(lists.active.count == POOL_NODES, "every node returns");
    while (lists.active.count > 0) {
        Test_Check(Lists_MoveHeadToInactiveList(&lists) != NULL, "the pool drains");
    }
    Test_Check(Lists_MoveHeadToInactiveList(&lists) == NULL, "an empty pool hands out nothing");

    /* The plain list: append, prepend and remove from the middle and both ends. */
    ListHeader list;
    memset(&list, poison, sizeof list);
    Lists_ClearHeader(&list);
    for (int i = 0; i < POOL_NODES; i++) {
        if ((i + seed) % 3 == 0) {
            Lists_PrependNode(&list, &nodes[i].link);
        } else {
            Lists_Append(&list, &nodes[i].link);
        }
    }
    digest_list(&digest, list.head, list.count);
    for (int i = 0; i < POOL_NODES; i++) {
        Lists_Remove((ListLinkHeader *)&list, &nodes[(i * 5 + seed) % POOL_NODES].link);
        digest_list(&digest, list.head, list.count);
    }
    Test_Check(list.head == NULL && list.tail == NULL, "a drained list is empty");
    return digest.hash;
}

/* ---- Weighted picks ---- */

static uint64_t pick_scenario(int seed, int hz, int poison) {
    WeightedTable table;
    int picks[CHOICES] = {0};
    Digest digest;

    Digest_Start(&digest);
    Com_RngReseed(0x2000u + (uint64_t)seed);
    memset(&table, poison, sizeof table);
    Lists_ClearWeightedTable(&table);
    Test_Check(Lists_ChooseWeightedTableEntry(&table) == -1, "an empty table picks nothing");
    for (int i = 0; i < CHOICES; i++) {
        Test_Check(Lists_AppendWeightedEntry(&table, (s16)(100 + i), (s16)(1 + i % 5)) == 1,
                   "a free slot takes a choice");
    }
    Test_Check(Lists_AppendWeightedEntry(&table, 999, 1) == 0 && table.count == CHOICES,
               "a full table refuses");

    for (int tick = 0; tick < hz; tick++) {
        const s16 pick = Lists_ChooseWeightedTableEntry(&table);

        Test_Check(pick >= 100 && pick < 100 + CHOICES, "a pick is one of the choices");
        picks[pick - 100]++;
        DIGEST_VALUE(&digest, pick);
    }
    Digest_Bytes(&digest, picks, sizeof picks);
    return digest.hash;
}

int main(void) {
    Determinism_Check(grid_scenario, REGIONS, "grid");
    Determinism_Check(frustum_scenario, 2, "frustum");
    Determinism_Check(pool_scenario, 3, "pool");
    Determinism_Check(pick_scenario, 3, "pick");
    return 0;
}
