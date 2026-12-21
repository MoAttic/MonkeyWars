#include "PORT/PTR_OPS.H"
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
/* The one heap record: its byte range, the free list (first and last free block) and the address ordered list
   of every block. The arena routines call the free list head, tail and anchor, and the allocation routines call it
   free, last and first, which are these same three pointers. g_runtimeHeap is the game's main heap. */
struct Heap {
    void *start;
    void *end;
    void *free;
    void *last;
    void *first;
};
extern void *Heap_AllocateAtAddress(HeapArena_Heap *arena, void *requestedAddress, s32 requestedBytes);
extern void Heap_InitializeArena(struct Heap *heap, char *start, s32 size);
extern void *Heap_AllocateFromFront(HeapFreeBlockList *heap, s32 request);
extern void *Heap_AllocateFromBack(HeapFreeBlockList *heap, s32 request);
extern s32 Heap_FreeAllocation(HeapArena_Entryrecat18v3 *arena, void *dataToFree);
extern void Heap_CoalesceEmptyPhysicalBlocks(HeapArena_Heap *arena);
extern void Heap_GetFreeByteCounts(HeapArena_Entryrecat18v3 *arena, s32 *totalBytesOut, u32 *largestBlockBytesOut);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
