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

/* Takes the block that starts at requestedAddress minus its header out of the free span that holds it. The free list is
 * address ordered. Returns requestedAddress when the whole block lies inside one free span, and NULL when it does not. */
void *Heap_AllocateAtAddress(HeapArena_Heap *arena, void *requestedAddress, s32 requestedBytes) {
    HeapArenaBlock *containing;
    HeapArenaBlock *header;
    HeapArenaBlock *following;
    HeapArenaBlock *previous;
    HeapArenaBlock *successor;
    HeapArenaBlock *replacementTail;
    HeapArenaBlock *nextPhysical;
    u8 *freeSpanStart;
    u8 *freeSpanEnd;
    u8 *allocationEnd;
    s32 alignedBlockBytes;
    s32 leadingFreeBytes;
    s32 trailingFreeBytes;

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
    header = (HeapArenaBlock *)((u8 *)requestedAddress - sizeof(HeapArenaBlock));
    allocationEnd = (u8 *)header + alignedBlockBytes;
    if ((u8 *)header < freeSpanStart || freeSpanEnd < allocationEnd) {
        return NULL;
    }

    trailingFreeBytes = (s32)(freeSpanEnd - allocationEnd);
    header->offset = alignedBlockBytes;
    header->size = trailingFreeBytes;
    if (trailingFreeBytes != 0) {
        /* the remainder of the span stays on the free list in the place of the span that held it */
        header->prev = containing;
        following = (HeapArenaBlock *)containing->next;
        header->next = following;
        if (following != NULL) {
            following->prev = header;
        }
        containing->next = header;
        if (arena->last == (void *)containing) {
            arena->last = header;
        }
    } else {
        header->prev = NULL;
        header->next = NULL;
    }

    leadingFreeBytes = (s32)((u8 *)header - ((u8 *)containing + containing->offset));
    containing->size = leadingFreeBytes;
    if (leadingFreeBytes == 0) {
        /* nothing is left in front of the block, so the span that held it leaves the free list */
        previous = (HeapArenaBlock *)containing->prev;
        if (previous != NULL) {
            previous->next = containing->next;
        }
        successor = (HeapArenaBlock *)containing->next;
        if (successor != NULL) {
            successor->prev = containing->prev;
        }
        if (arena->free == (void *)containing) {
            arena->free = containing->next;
        }
        if (arena->last == (void *)containing) {
            replacementTail = (HeapArenaBlock *)containing->next;
            if (replacementTail == NULL) {
                replacementTail = (HeapArenaBlock *)containing->prev;
            }
            arena->last = replacementTail;
        }
        containing->prev = NULL;
        containing->next = NULL;
    }

    header->prev_phys = containing;
    nextPhysical = (HeapArenaBlock *)containing->next_phys;
    header->next_phys = nextPhysical;
    if (nextPhysical != NULL) {
        nextPhysical->prev_phys = header;
    }
    containing->next_phys = header;
    return requestedAddress;
}

/* Coalesces every block that physically follows a pool's anchor block at 0x10 into its physical
   predecessor: first puts an empty predecessor on the free list (after the next non-empty block, or
   at the head), then grows it by the block's header and size, unlinks the block from the physical
   chain and, when it was free, from the free list. Written like Heap_FreeAllocation, which absorbs one block. */
void Heap_CoalesceEmptyPhysicalBlocks(HeapArena_Heap *arena)
{
    HeapArenaBlock *block;
    HeapArenaBlock *header;
    HeapArenaBlock *other;
    HeapArenaBlock *scan;
    HeapArenaBlock *next;

    while (((HeapArenaBlock *)arena->first)->next_phys != NULL) {
        header = (HeapArenaBlock *)((HeapArenaBlock *)arena->first)->next_phys;
        block = (HeapArenaBlock *)header->prev_phys;
        if (block->size == 0) {
            other = (HeapArenaBlock *)header->prev;
            if (other != NULL) {
                block->prev = other;
            } else {
                scan = block;
                while (scan != NULL) {
                    if (scan->size != 0) {
                        break;
                    }
                    scan = (HeapArenaBlock *)scan->prev_phys;
                }
                if (scan != NULL) {
                    block->prev = scan;
                } else {
                    goto insert_head;
                }
                other = scan;
            }
            next = (HeapArenaBlock *)other->next;
            block->next = next;
            if (other->next != NULL) {
                next->prev = block;
            }
            other->next = block;
            if (arena->last == (void *)other) {
                arena->last = block;
            }
            goto merge;
insert_head:
            block->next = arena->free;
            if (arena->free != NULL) {
                ((HeapArenaBlock *)arena->free)->prev = block;
            } else {
                arena->last = block;
            }
            arena->free = block;
        }

merge:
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
            if (arena->last == (void *)header) {
                arena->last = header->prev;
            }
        }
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
            split = (HeapArenaBlock *)((u8 *)block + block->offset);
            split->offset = (s32)size;
            split->size = (s32)((u32)block->size - size);
            if (split->size != 0) {
                split->prev = block;
                split->next = block->next;
                if (block->next != NULL) {
                    ((HeapArenaBlock *)split->next)->prev = split;
                }
                block->next = split;
                if (heap->last == (void *)block) {
                    heap->last = split;
                }
            } else {
                split->prev = NULL;
                split->next = NULL;
            }
            block->size = 0;
            if (block->prev != NULL) {
                ((HeapArenaBlock *)block->prev)->next = block->next;
            }
            if (block->next != NULL) {
                ((HeapArenaBlock *)block->next)->prev = block->prev;
            }
            if (heap->free == (void *)block) {
                heap->free = block->next;
            }
            if (heap->last == (void *)block) {
                heap->last = block->next != NULL ? block->next : block->prev;
            }
            block->prev = NULL;
            block->next = NULL;
            split->prev_phys = block;
            split->next_phys = block->next_phys;
            if (block->next_phys != NULL) {
                ((HeapArenaBlock *)split->next_phys)->prev_phys = split;
            }
            block->next_phys = split;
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
            split = (HeapArenaBlock *)((u8 *)block + (u32)block->offset + (u32)block->size - size);
            split->offset = (s32)size;
            split->size = 0;
            block->size = (s32)((u32)block->size - size);
            split->next = NULL;
            split->prev = NULL;
            if (block->size == 0) {
                if (block->prev != NULL) {
                    ((HeapArenaBlock *)block->prev)->next = block->next;
                }
                if (block->next != NULL) {
                    ((HeapArenaBlock *)block->next)->prev = block->prev;
                }
                if (heap->free == (void *)block) {
                    heap->free = block->next;
                }
                if (heap->last == (void *)block) {
                    heap->last = block->next != NULL ? block->next : block->prev;
                }
                block->prev = NULL;
                block->next = NULL;
            }
            split->prev_phys = block;
            split->next_phys = block->next_phys;
            if (block->next_phys != NULL) {
                ((HeapArenaBlock *)split->next_phys)->prev_phys = split;
            }
            block->next_phys = split;
            return (u8 *)split + sizeof(HeapArenaBlock);
        }
    }
    return NULL;
}

s32 Heap_FreeAllocation(HeapArena_Entryrecat18v3 *arena, void *dataToFree) {
    HeapArenaBlock *block;
    HeapArenaBlock *header;
    HeapArenaBlock *other;
    HeapArenaBlock *scan;
    HeapArenaBlock *next;

    header = (HeapArenaBlock *)((u8 *)dataToFree - sizeof(HeapArenaBlock));
    block = (HeapArenaBlock *)header->prev_phys;
    if (block->size == 0) {
        other = (HeapArenaBlock *)header->prev;
        if (other != NULL) {
            block->prev = other;
        } else {
            scan = block;
            while (scan != NULL) {
                if (scan->size != 0) {
                    break;
                }
                scan = (HeapArenaBlock *)scan->prev_phys;
            }
            if (scan != NULL) {
                block->prev = scan;
            } else {
                goto insert_head;
            }
            other = scan;
        }
        next = (HeapArenaBlock *)other->next;
        block->next = next;
        if (other->next != NULL) {
            next->prev = block;
        }
        other->next = block;
        if (arena->last == (void *)other) {
            arena->last = block;
        }
        goto merge;
insert_head:
        block->next = arena->free;
        if (arena->free != NULL) {
            ((HeapArenaBlock *)arena->free)->prev = block;
        } else {
            arena->last = block;
        }
        arena->free = block;
    }

merge:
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
        if (arena->last == (void *)header) {
            arena->last = header->prev;
        }
    }
    return block->size - (s32)sizeof(HeapArenaBlock);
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
