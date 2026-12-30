#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/ENTRYRECAT18V3.H"
#include "COMMON/S1.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/STATERECAT34.H"
#include "TYPES.H"
#include "UTIL/MEASUREDRECAT8V2.H"
#include "stddef.h"
#include <stdint.h>
#include "UTIL/HEAP.H"

/* The game's main heap, set up by Heap_InitializeArena over a native arena at boot. */
struct Heap g_runtimeHeap;

/* Every block carries one header of sizeof(HeapArenaBlock) bytes, 48 on a 64 bit host and 32 on the cartridge, and every
 * block size is a multiple of 16, and the payload starts right after the header. */
#define HEAP_ALIGNMENT 16
_Static_assert(sizeof(HeapArenaBlock) % HEAP_ALIGNMENT == 0, "a heap block header keeps the payload aligned");

/* A size rounded down to the alignment. */
static u32 align_down(u32 bytes) {
    return bytes & ~((u32)HEAP_ALIGNMENT - 1U);
}

/* The size a request occupies: its header plus its bytes, rounded up to the alignment. It is 0 for a request no block can
 * hold, a negative one or one whose block size would not fit in 32 bits. */
static s32 block_bytes(s32 request) {
    const s32 overhead = (s32)sizeof(HeapArenaBlock) + (HEAP_ALIGNMENT - 1);

    if (request < 0 || request > INT32_MAX - overhead) {
        return 0;
    }
    return (s32)align_down((u32)(request + overhead));
}

/* Puts a block into the free list right after another free block. */
static void insert_free_after(struct Heap *heap, HeapArenaBlock *block, HeapArenaBlock *before) {
    HeapArenaBlock *next = (HeapArenaBlock *)before->next;

    block->prev = before;
    block->next = next;
    if (next != NULL) {
        next->prev = block;
    }
    before->next = block;
    if (heap->last == (void *)before) {
        heap->last = block;
    }
}

/* Puts a block at the front of the free list. */
static void insert_free_first(struct Heap *heap, HeapArenaBlock *block) {
    block->next = heap->free;
    if (heap->free != NULL) {
        ((HeapArenaBlock *)heap->free)->prev = block;
    } else {
        heap->last = block;
    }
    heap->free = block;
}

/* Takes a block out of the free list. */
static void remove_free(struct Heap *heap, HeapArenaBlock *block) {
    HeapArenaBlock *previous = (HeapArenaBlock *)block->prev;
    HeapArenaBlock *next = (HeapArenaBlock *)block->next;

    if (previous != NULL) {
        previous->next = next;
    }
    if (next != NULL) {
        next->prev = previous;
    }
    if (heap->free == (void *)block) {
        heap->free = next;
    }
    if (heap->last == (void *)block) {
        heap->last = next != NULL ? next : previous;
    }
    block->prev = NULL;
    block->next = NULL;
}

/* Links a new block into the address order right after the block it was cut from. */
static void link_physical_after(HeapArenaBlock *block, HeapArenaBlock *before) {
    HeapArenaBlock *next = (HeapArenaBlock *)before->next_phys;

    block->prev_phys = before;
    block->next_phys = next;
    if (next != NULL) {
        next->prev_phys = block;
    }
    before->next_phys = block;
}

/* The nearest block with free space at or before a block in address order, or NULL. */
static HeapArenaBlock *free_at_or_before(HeapArenaBlock *block) {
    while (block != NULL && block->size == 0) {
        block = (HeapArenaBlock *)block->prev_phys;
    }
    return block;
}

/* Gives a block and its free space back to the block before it in address order, which joins the free list when it had
 * no free space, and returns that block. */
static HeapArenaBlock *merge_into_previous(struct Heap *heap, HeapArenaBlock *header) {
    HeapArenaBlock *block = (HeapArenaBlock *)header->prev_phys;

    if (block->size == 0) {
        HeapArenaBlock *before = (HeapArenaBlock *)header->prev;
        if (before == NULL) {
            before = free_at_or_before(block);
        }
        if (before != NULL) {
            insert_free_after(heap, block, before);
        } else {
            insert_free_first(heap, block);
        }
    }

    block->size += header->offset + header->size;
    if (header->next_phys != NULL) {
        ((HeapArenaBlock *)header->next_phys)->prev_phys = header->prev_phys;
    }
    ((HeapArenaBlock *)header->prev_phys)->next_phys = header->next_phys;

    if (header->size != 0) {
        if (header->prev != NULL) {
            ((HeapArenaBlock *)header->prev)->next = header->next;
        }
        if (header->next != NULL) {
            ((HeapArenaBlock *)header->next)->prev = header->prev;
        }
        if (heap->last == (void *)header) {
            heap->last = header->prev;
        }
    }
    return block;
}

/* Takes the block that starts at requestedAddress minus its header out of the free span that holds it. The free list is
 * address ordered. Returns requestedAddress when the whole block lies inside one free span, and NULL when it does not. */
void *Heap_AllocateAtAddress(HeapArena_Heap *arena, void *requestedAddress, s32 requestedBytes) {
    HeapArenaBlock *containing;
    HeapArenaBlock *header;
    u8 *freeSpanStart;
    u8 *freeSpanEnd;
    u8 *allocationEnd;
    s32 alignedBlockBytes;

    alignedBlockBytes = block_bytes(requestedBytes);
    containing = (HeapArenaBlock *)arena->free;
    if (containing == NULL || requestedAddress == NULL || alignedBlockBytes == 0) {
        return NULL;
    }
    while (containing->next != NULL && (uintptr_t)containing->next < (uintptr_t)requestedAddress) {
        containing = (HeapArenaBlock *)containing->next;
    }
    freeSpanStart = (u8 *)containing + containing->offset;
    freeSpanEnd = freeSpanStart + containing->size;
    header = (HeapArenaBlock *)(void *)((u8 *)requestedAddress - sizeof(HeapArenaBlock));
    allocationEnd = (u8 *)header + alignedBlockBytes;
    if ((u8 *)header < freeSpanStart || freeSpanEnd < allocationEnd) {
        return NULL;
    }

    header->offset = alignedBlockBytes;
    header->size = (s32)(freeSpanEnd - allocationEnd);
    if (header->size != 0) {
        /* the remainder of the span stays on the free list in the place of the span that held it */
        insert_free_after(arena, header, containing);
    } else {
        header->prev = NULL;
        header->next = NULL;
    }

    containing->size = (s32)((u8 *)header - freeSpanStart);
    if (containing->size == 0) {
        /* nothing is left in front of the block, so the span that held it leaves the free list */
        remove_free(arena, containing);
    }

    link_physical_after(header, containing);
    return requestedAddress;
}

/* Coalesces every block that physically follows a pool's anchor block at 0x10 into its physical
   predecessor: first puts an empty predecessor on the free list (after the next non-empty block, or
   at the head), then grows it by the block's header and size, unlinks the block from the physical
   chain and, when it was free, from the free list. */
void Heap_CoalesceEmptyPhysicalBlocks(HeapArena_Heap *arena)
{
    while (((HeapArenaBlock *)arena->first)->next_phys != NULL) {
        (void)merge_into_previous(arena, (HeapArenaBlock *)((HeapArenaBlock *)arena->first)->next_phys);
    }
}

/* Initialises a heap over a memory range: records its start and unrounded end, places one free block at the
   first 16-byte boundary covering the rest rounded down to 16 bytes, less one block header, and
   points the free list at that block when it has room. */
void Heap_InitializeArena(struct Heap *heap, char *start, s32 size) {
    HeapArenaBlock *block;
    const s32 header = (s32)sizeof(HeapArenaBlock);

    heap->start = start;
    heap->end = start + size;
    block = (HeapArenaBlock *)(((uintptr_t)start + (HEAP_ALIGNMENT - 1)) & ~(uintptr_t)(HEAP_ALIGNMENT - 1));
    size -= (s32)((char *)block - start);
    size = (s32)align_down((u32)size);
    block->next = NULL;
    block->prev = NULL;
    block->next_phys = NULL;
    block->prev_phys = NULL;
    block->offset = header;
    block->size = size - header;
    heap->first = block;
    if (block->size != 0) {
        heap->last = block;
        heap->free = block;
    } else {
        heap->last = NULL;
        heap->free = NULL;
    }
}

/* Allocates from a heap with a first-fit search of its free list: the request plus the block header is
 * rounded up to 16 bytes, a block after the found block's used part takes that size and inherits the
 * remaining free space in the free list (replacing the found block), the found block leaves the free list,
 * the new block is linked after it in address order, and its data pointer is returned (NULL when nothing
 * fits). */
void *Heap_AllocateFromFront(HeapFreeBlockList *heap, s32 request) {
    HeapArenaBlock *block;
    HeapArenaBlock *split;
    u32 size;

    size = (u32)block_bytes(request);
    if (size == 0U) {
        return NULL;
    }
    for (block = (HeapArenaBlock *)heap->free; block != NULL; block = (HeapArenaBlock *)block->next) {
        if ((u32)block->size >= size) {
            split = (HeapArenaBlock *)(void *)((u8 *)block + block->offset);
            split->offset = (s32)size;
            split->size = (s32)((u32)block->size - size);
            if (split->size != 0) {
                insert_free_after(heap, split, block);
            } else {
                split->prev = NULL;
                split->next = NULL;
            }
            block->size = 0;
            remove_free(heap, block);
            link_physical_after(split, block);
            return (u8 *)split + sizeof(HeapArenaBlock);
        }
    }
    return NULL;
}

/* Allocates from the top of a heap's free space with a first-fit search of its free list: the request plus the block header is rounded up to 16 bytes and carved from the end of the found block's free space. The found block leaves the free list once its free space is used up, the new block is linked after it in address order, and its data pointer is returned (NULL when nothing fits). */
void *Heap_AllocateFromBack(HeapFreeBlockList *heap, s32 request)
{
    HeapArenaBlock *block;
    HeapArenaBlock *split;
    u32 size;

    size = (u32)block_bytes(request);
    if (size == 0U) {
        return NULL;
    }
    for (block = (HeapArenaBlock *)heap->last; block != NULL; block = (HeapArenaBlock *)block->prev) {
        if ((u32)block->size >= size) {
            split = (HeapArenaBlock *)(void *)((u8 *)block + (u32)block->offset + (u32)block->size - size);
            split->offset = (s32)size;
            split->size = 0;
            block->size = (s32)((u32)block->size - size);
            split->next = NULL;
            split->prev = NULL;
            if (block->size == 0) {
                remove_free(heap, block);
            }
            link_physical_after(split, block);
            return (u8 *)split + sizeof(HeapArenaBlock);
        }
    }
    return NULL;
}

s32 Heap_FreeAllocation(HeapArena_Entryrecat18v3 *arena, void *dataToFree) {
    HeapArenaBlock *header = (HeapArenaBlock *)(void *)((u8 *)dataToFree - sizeof(HeapArenaBlock));

    return merge_into_previous(arena, header)->size - (s32)sizeof(HeapArenaBlock);
}

void Heap_GetFreeByteCounts(HeapArena_Entryrecat18v3 *arena, s32 *totalBytesOut, u32 *largestBlockBytesOut) {
    u32 previousLargestBytes;
    u32 largestBytes;
    HeapArenaBlock *freeBlockCursor;

    *totalBytesOut = 0;
    *largestBlockBytesOut = 0;
    freeBlockCursor = (HeapArenaBlock *)arena->free;
    while (freeBlockCursor != NULL) {
        *totalBytesOut += (s32)freeBlockCursor->size;
        largestBytes = (u32)freeBlockCursor->size;
        previousLargestBytes = *largestBlockBytesOut;
        if (largestBytes < previousLargestBytes) {
            largestBytes = previousLargestBytes;
        }
        *largestBlockBytesOut = largestBytes;
        freeBlockCursor = (HeapArenaBlock *)freeBlockCursor->next;
    }
}
