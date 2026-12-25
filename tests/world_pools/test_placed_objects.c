/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Scene_FindPlacedObjectsByKey queues the objects of a key on a list of fixed size before it copies them out. A key
 * with more objects than that, or a room of less than one, must stay inside both. The real unit and list run. */
#include "COMMON/LEVEL_TRACK.H"
#include "COMMON/WORLD.H"
#include "test_check.h"

enum { OBJECTS = 100, LIMIT = 64 };

static struct {
    s32 tag, count, keys[OBJECTS];
} keys;
static struct {
    s32 tag, count;
    Shared_Placed objects[OBJECTS];
} list;
static Shared_World world;
static Shared_Placed out[OBJECTS + 1];

void *GetPackSection(void *table, s32 index)
{
    (void)table;
    return index == 0 ? (void *)&keys : (void *)&list;
}

s32 Defs_FindSortedGroupRange(u32 *sorted, s32 count, u32 group, s32 *first, s32 *last)
{
    (void)sorted;
    (void)group;
    *first = 0;
    *last = count - 1;
    return 1;
}

u32 Graphu64_NextRandom(void)
{
    return 0;
}

int main(void)
{
    int i;

    keys.count = list.count = OBJECTS;
    for (i = 0; i < OBJECTS; i++) {
        list.objects[i].kind = 3;
    }
    out[LIMIT].kind = -7;
    Test_Check(Scene_FindPlacedObjectsByKey(&world, -1, 1, out, OBJECTS) == LIMIT, "a long key range is cut off");
    Test_Check(out[LIMIT - 1].kind == 3 && out[LIMIT].kind == -7, "only the queued objects are copied");
    Test_Check(Scene_FindPlacedObjectsByKey(&world, -1, 1, out, 2) == 2, "the room of the caller is kept");
    Test_Check(Scene_FindPlacedObjectsByKey(&world, -1, 1, out, 0) == 0, "no room copies nothing");
    Test_Check(Scene_FindPlacedObjectsByKey(&world, -1, 1, out, -1) == 0, "a negative room copies nothing");
    Test_Check(Scene_FindPlacedObjectsByKey(&world, 4, 1, out, OBJECTS) == 0, "another kind matches nothing");
    puts("placed_objects: ok");
    return 0;
}
