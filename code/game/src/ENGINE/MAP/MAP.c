#include <stddef.h>
#include "include_asm.h"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/ENTRYRECAT18V3.H"
#include "COMMON/S1.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/STATERECAT34.H"
#include "COMMON/LISTHEADER.H"
#include "TYPES.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"

#include "COMMON/WORLD.H"
#include "ENGINE/MAP/MAP.H"

void Map_ResetFramePool(void *batch) {
    EntryBlock *pool = batch;
    pool->remaining = pool->half;
    pool->next = (u8 *)pool->entries + (ptrdiff_t)pool->half * g_lightingBufferIndex * 64;
}

void *Map_ReserveEntries(s32 count) {
    EntryBlock *pool = &g_world.matrixPool;
    void *start;
    if (count <= 0 || count > pool->remaining) return 0;
    start = pool->next;
    pool->next += (ptrdiff_t)count * 64;
    pool->remaining -= count;
    return start;
}

#if defined(VERSION_US)
char k_MapEncodedBytes[12] =
    "s_t\004.eos\000\000\000\000";
#endif
