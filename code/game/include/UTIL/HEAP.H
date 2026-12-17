#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef UTIL_HEAP_H
#define UTIL_HEAP_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/ENTRYRECAT18V3.H"
#include "COMMON/S1.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/STATERECAT34.H"
struct HeapArena_Heap {
    s32 reservedWord0;
    s32 reservedWord4;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr head;
#else
#line 13
    struct HeapArenaBlock *head;
#endif
#line 14
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr tail;
#else
#line 14
    struct HeapArenaBlock *tail;
#endif
#line 15
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr anchor;
#else
#line 15
    struct HeapArenaBlock *anchor;
#endif
#line 16
};
/* A first-fit heap: its byte range, the free-block list (head and tail) and the address-ordered list of all
   blocks; g_runtimeHeap is the game's main heap. */
struct Heap {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr start;
#else
#line 20
    char *start;
#endif
#line 21
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr end;
#else
#line 21
    char *end;
#endif
#line 22
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr free;
#else
#line 22
    struct HeapAllocationBlock *free;
#endif
#line 23
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr last;
#else
#line 23
    struct HeapAllocationBlock *last;
#endif
#line 24
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr first;
#else
#line 24
    struct HeapAllocationBlock *first;
#endif
#line 25
};
struct HeapFreeBlockList {
    char pad0[8];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr head;
#else
#line 28
    struct HeapAllocationBlock *head;
#endif
#line 29
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr tail;
#else
#line 29
    struct HeapAllocationBlock *tail;
#endif
#line 30
};
extern void Heap_CoalesceEmptyPhysicalBlocks(HeapArena_Heap *arena);
extern void Heap_GetFreeByteCounts(struct HeapArena_Entryrecat18v3 *arena, s32 *totalBytesOut, u32 *largestBlockBytesOut);
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_UTIL_HEAP_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_UTIL_HEAP_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
