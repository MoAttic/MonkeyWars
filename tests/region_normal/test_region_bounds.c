/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The bounds of the visibility stream and of the model tables: a stream offset past 32767 stays positive, a hit-box table
 * must hold every part it names, and a queued draw without a placement is dropped. */
#include "COMMON/BOX_CONTACT.H"
#include "COMMON/OBJRECAT5F14.H"
#include "test_check.h"

#include <stdint.h>
#include <string.h>

extern int Visdata_TestVisibilityGridBit(ResourceBitGrid *grid, int x, int y, int z);
extern void Visdata_SelectVisibilityCell(ResourceBitGrid *grid, s32 x, s32 y);
extern bool Geometry_HitboxTableFits(const void *data, uint32_t bytes);
extern void Geometry_QueueKey(uint32_t key, const void *matrix, int segment, const void *lights, struct LitModel *lit,
                              int32_t variation, bool level, uint64_t caster, uint32_t bake);
extern void Geometry_DrawMaterialGroups(void);

/* The cell of the origin in the 17 by 17 grid, and a stream offset that is negative as a signed 16-bit word. */
enum { ORIGIN_CELL = 8 + 8 * 17, OFFSET = 0x8002, PART_BYTES = 112, TABLE_BYTES = 8 + 2 * PART_BYTES };

_Static_assert(sizeof(BoxContactTransform) == PART_BYTES, "the hit-box check counts this many bytes a part");

static uint8_t stream[0x2000];
static ResourceBitGrid grid;

static void set_bit(unsigned int position)
{
    stream[position >> 3U] |= (uint8_t)(1U << (position & 7U));
}

static bool fits(int32_t stride, int32_t count, uint32_t bytes)
{
    static uint8_t table[TABLE_BYTES];
    const int32_t header[2] = {stride, count};

    memcpy(table, header, sizeof header);
    return Geometry_HitboxTableFits(table, bytes);
}

int main(void)
{
    grid.reader.data = (void *)stream;
    grid.cells[ORIGIN_CELL] = (s16)OFFSET;

    set_bit(OFFSET + 9 + 3);
    Test_Check(Visdata_TestVisibilityGridBit(&grid, 0, 0, 3) == 1, "a bit past 32767 is read where it was written");
    Test_Check(Visdata_TestVisibilityGridBit(&grid, 0, 0, 2) == 0, "its neighbour is clear");

    set_bit(OFFSET);
    Visdata_SelectVisibilityCell(&grid, 0, 0);
    Test_Check(grid.cellState == 2 && grid.cellValue == 1, "a cell past 32767 reads its length");

    Test_Check(fits(PART_BYTES, 2, TABLE_BYTES), "a whole table fits");
    Test_Check(!fits(PART_BYTES, 3, TABLE_BYTES), "one part too many does not fit");
    Test_Check(!fits(PART_BYTES, 2, TABLE_BYTES - 1), "a table cut one byte short does not fit");
    Test_Check(!fits(PART_BYTES, -1, TABLE_BYTES), "a negative count does not fit");
    Test_Check(!fits(-PART_BYTES, 2, TABLE_BYTES), "a negative stride does not fit");
    Test_Check(!fits(INT32_MAX, INT32_MAX, TABLE_BYTES), "a product past 32 bits does not fit");
    Test_Check(fits(0, 0, 8), "a table without parts is its header");
    Test_Check(!fits(0, 0, 7), "a cut header does not fit");

    /* No model has this key, so drawing the entry would stop the game. */
    Geometry_QueueKey(0x12345678u, nullptr, 0, nullptr, nullptr, 0, false, 0, 0);
    Geometry_DrawMaterialGroups();
    return 0;
}
