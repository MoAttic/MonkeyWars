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
#include "UTIL/HEAP.H"

s32 Heap_AllocateAtAddress(s8 *arena, void *requestedAddress, s32 requestedBytes) {
    s32 alignedBlockBytes;
    s32 leadingFreeBytes;
    u32 followingFreeAddress;
    u32 unlinkSuccessorAddress;
    u32 candidateNextAddress;
    u32 replacementTailAddress;
    void *nextPhysicalBlock;
    void *previousFreeBlock;
    void *allocationEnd;
    void *freeSpanEnd;
    void *freeSpanStart;
    void *firstFreeBlock;
    void *allocationHeader;
    void *containingBlock;
    alignedBlockBytes = (requestedBytes + 47) & ~0xF;
#if __SIZEOF_POINTER__ > 4
    firstFreeBlock = GUEST_GET(((struct HeapFirstFreeBlockView *)(arena))->value, void *);
#else
#line 29
    firstFreeBlock = ((struct HeapFirstFreeBlockView *)(arena))->value;
#endif
#line 30
    if (firstFreeBlock != NULL) {
        containingBlock = firstFreeBlock;
        while (((struct HeapNextBlockAddressView *)(containingBlock))->value != 0) {
            candidateNextAddress = ((struct HeapNextBlockAddressView *)(containingBlock))->value;
#if __SIZEOF_POINTER__ > 4
            if (candidateNextAddress >= GUEST_WORD(u32, requestedAddress)) {
                break;
            }
            containingBlock = GUEST_PTR(candidateNextAddress, void *);
#else
#line 34
            if (candidateNextAddress >= (u32) requestedAddress) {
                break;
            }
            containingBlock = (void *) candidateNextAddress;
#endif
#line 38
        }
        freeSpanStart = containingBlock + ((struct RegionAllocatedBlockSizeView *)(containingBlock))->value;
        freeSpanEnd = freeSpanStart + ((struct RegionFreeBlockSizeView *)(containingBlock))->value;
        allocationHeader = requestedAddress - sizeof(HeapArenaBlock);
        allocationEnd = allocationHeader + alignedBlockBytes;
#if __SIZEOF_POINTER__ > 4
        if (GUEST_WORD(u32, allocationHeader) >= GUEST_WORD(u32, freeSpanStart)) {
            if (GUEST_WORD(u32, freeSpanEnd) >= GUEST_WORD(u32, allocationEnd)) {
#else
#line 43
        if ((u32) allocationHeader >= (u32) freeSpanStart) {
            if ((u32) freeSpanEnd >= (u32) allocationEnd) {
#endif
#line 45
                s32 trailingFreeBytes = freeSpanEnd - allocationEnd;
                ((struct RegionAllocatedBlockSizeView *)(allocationHeader))->value = alignedBlockBytes;
                ((struct RegionFreeBlockSizeView *)(allocationHeader))->value = trailingFreeBytes;
                if (trailingFreeBytes != 0) {
#if __SIZEOF_POINTER__ > 4
                    GUEST_SET(((struct HeapAllocationOwnerHeader *)(requestedAddress))[-1].value, containingBlock);
#else
#line 49
                    ((struct HeapAllocationOwnerHeader *)(requestedAddress))[-1].value = containingBlock;
#endif
#line 50
                    followingFreeAddress = ((struct HeapNextBlockAddressView *)(containingBlock))->value;
                    ((struct HeapNextBlockAddressView *)(allocationHeader))->value = followingFreeAddress;
                    if (((struct HeapNextBlockAddressView *)(containingBlock))->value != 0) {
#if __SIZEOF_POINTER__ > 4
                        GUEST_SET(*GUEST_PTR(followingFreeAddress, N64cGuestPtr *), allocationHeader);
                    }
                    ((struct HeapNextBlockAddressView *)(containingBlock))->value = GUEST_WORD(u32, allocationHeader);
#else
#line 53
                        *(void **) followingFreeAddress = allocationHeader;
                    }
                    ((struct HeapNextBlockAddressView *)(containingBlock))->value = (u32) allocationHeader;
#endif
#line 56
#if __SIZEOF_POINTER__ > 4
                    if (GUEST_GET(((struct HeapLastFreeBlockView *)(arena))->value, void *)== containingBlock) {
#else
#line 56
                    if (((struct HeapLastFreeBlockView *)(arena))->value == containingBlock) {
#endif
#line 57
#if __SIZEOF_POINTER__ > 4
                        GUEST_SET(((struct HeapLastFreeBlockView *)(arena))->value, allocationHeader);
#else
#line 57
                        ((struct HeapLastFreeBlockView *)(arena))->value = allocationHeader;
#endif
#line 58
                    }
                } else {
#if __SIZEOF_POINTER__ > 4
                    GUEST_SET_WORD(((struct HeapAllocationOwnerHeader *)(requestedAddress))[-1].value, 0);
#else
#line 60
                    ((struct HeapAllocationOwnerHeader *)(requestedAddress))[-1].value = NULL;
#endif
#line 61
                    ((struct HeapNextBlockAddressView *)(allocationHeader))->value = 0U;
                }
                leadingFreeBytes = allocationHeader - (containingBlock + ((struct RegionAllocatedBlockSizeView *)(containingBlock))->value);
                ((struct RegionFreeBlockSizeView *)(containingBlock))->value = leadingFreeBytes;
                if (leadingFreeBytes == 0) {
#if __SIZEOF_POINTER__ > 4
                    previousFreeBlock = GUEST_GET(((struct HeapPreviousFreeLinkView *)(containingBlock))->value, void *);
#else
#line 66
                    previousFreeBlock = ((struct HeapPreviousFreeLinkView *)(containingBlock))->value;
#endif
#line 67
                    if (previousFreeBlock != NULL) {
                        ((struct HeapNextBlockAddressView *)(previousFreeBlock))->value = ((struct HeapNextBlockAddressView *)(containingBlock))->value;
                    }
                    unlinkSuccessorAddress = ((struct HeapNextBlockAddressView *)(containingBlock))->value;
                    if (unlinkSuccessorAddress != 0) {
#if __SIZEOF_POINTER__ > 4
                        GUEST_SET(*GUEST_PTR(unlinkSuccessorAddress, N64cGuestPtr *), GUEST_GET(((struct HeapPreviousFreeLinkView *)(containingBlock))->value, void *));
#else
#line 72
                        *(void **) unlinkSuccessorAddress = ((struct HeapPreviousFreeLinkView *)(containingBlock))->value;
#endif
#line 73
                    }
#if __SIZEOF_POINTER__ > 4
                    if (GUEST_GET(((struct HeapFirstFreeBlockView *)(arena))->value, void *)== containingBlock) {
#else
#line 74
                    if (((struct HeapFirstFreeBlockView *)(arena))->value == containingBlock) {
#endif
#line 75
                        ((struct HeapFirstFreeBlockView *)(arena))->value = ((struct HeapNextFreeLinkView *)(containingBlock))->value;
                    }
#if __SIZEOF_POINTER__ > 4
                    if (GUEST_GET(((struct HeapLastFreeBlockView *)(arena))->value, void *)== containingBlock) {
#else
#line 77
                    if (((struct HeapLastFreeBlockView *)(arena))->value == containingBlock) {
#endif
#line 78
                        replacementTailAddress = ((struct HeapNextBlockAddressView *)(containingBlock))->value;
                        if (replacementTailAddress == 0) {
#if __SIZEOF_POINTER__ > 4
                            replacementTailAddress = ((u32)GUEST_GET_WORD(((struct HeapPreviousFreeLinkView *)(containingBlock))->value));
                        }
                        GUEST_SET(((struct HeapLastFreeBlockView *)(arena))->value, GUEST_PTR(replacementTailAddress, void *));
#else
#line 80
                            replacementTailAddress = (u32) ((struct HeapPreviousFreeLinkView *)(containingBlock))->value;
                        }
                        ((struct HeapLastFreeBlockView *)(arena))->value = (void *) replacementTailAddress;
#endif
#line 83
                    }
#if __SIZEOF_POINTER__ > 4
                    GUEST_SET_WORD(((struct HeapPreviousFreeLinkView *)(containingBlock))->value, 0);
#else
#line 84
                    ((struct HeapPreviousFreeLinkView *)(containingBlock))->value = NULL;
#endif
#line 85
                    ((struct HeapNextBlockAddressView *)(containingBlock))->value = 0U;
                }
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(((struct HeapFirstFreeBlockView *)(allocationHeader))->value, containingBlock);
#else
#line 87
                ((struct HeapFirstFreeBlockView *)(allocationHeader))->value = containingBlock;
#endif
#line 88
#if __SIZEOF_POINTER__ > 4
                nextPhysicalBlock = GUEST_GET(((struct HeapLastFreeBlockView *)(containingBlock))->value, void *);
#else
#line 88
                nextPhysicalBlock = ((struct HeapLastFreeBlockView *)(containingBlock))->value;
#endif
#line 89
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(((struct HeapLastFreeBlockView *)(allocationHeader))->value, nextPhysicalBlock);
#else
#line 89
                ((struct HeapLastFreeBlockView *)(allocationHeader))->value = nextPhysicalBlock;
#endif
#line 90
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET(((struct HeapLastFreeBlockView *)(containingBlock))->value, void *)!= NULL) {
#else
#line 90
                if (((struct HeapLastFreeBlockView *)(containingBlock))->value != NULL) {
#endif
#line 91
#if __SIZEOF_POINTER__ > 4
                    GUEST_SET(((struct HeapFirstFreeBlockView *)(nextPhysicalBlock))->value, allocationHeader);
#else
#line 91
                    ((struct HeapFirstFreeBlockView *)(nextPhysicalBlock))->value = allocationHeader;
#endif
#line 92
                }
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(((struct HeapLastFreeBlockView *)(containingBlock))->value, allocationHeader);
#else
#line 93
                ((struct HeapLastFreeBlockView *)(containingBlock))->value = allocationHeader;
#endif
#line 94
#if __SIZEOF_POINTER__ > 4
                return GUEST_WORD(s32, requestedAddress);
#else
#line 94
                return (s32) requestedAddress;
#endif
#line 95
            }
        }
    }
    return 0;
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

#if __SIZEOF_POINTER__ > 4
    while (GUEST_GET_WORD(GUEST_GET(arena->anchor, struct HeapArenaBlock *)->next_phys)!= 0) {
#else
#line 120
    while (arena->anchor->next_phys != 0) {
#endif
#line 121
#if __SIZEOF_POINTER__ > 4
        header = GUEST_GET(GUEST_GET(arena->anchor, struct HeapArenaBlock *)->next_phys, HeapArenaBlock *);
#else
#line 121
        header = arena->anchor->next_phys;
#endif
#line 122
#if __SIZEOF_POINTER__ > 4
        block = GUEST_GET(header->prev_phys, HeapArenaBlock *);
#else
#line 122
        block = header->prev_phys;
#endif
#line 123
        if (block->size == 0) {
#if __SIZEOF_POINTER__ > 4
            other = GUEST_GET(header->prev, HeapArenaBlock *);
#else
#line 124
            other = header->prev;
#endif
#line 125
            if (other != 0) {
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(block->prev, other);
#else
#line 126
                block->prev = other;
#endif
#line 127
            } else {
                scan = block;
                while (scan != 0) {
                    if (scan->size != 0) {
                        break;
                    }
#if __SIZEOF_POINTER__ > 4
                    scan = GUEST_GET(scan->prev_phys, HeapArenaBlock *);
#else
#line 133
                    scan = scan->prev_phys;
#endif
#line 134
                }
                if (scan != 0) {
#if __SIZEOF_POINTER__ > 4
                    GUEST_SET(block->prev, scan);
#else
#line 136
                    block->prev = scan;
#endif
#line 137
                } else {
                    goto insert_head;
                }
                other = scan;
            }
#if __SIZEOF_POINTER__ > 4
            next = GUEST_GET(other->next, HeapArenaBlock *);
#else
#line 142
            next = other->next;
#endif
#line 143
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(block->next, next);
#else
#line 143
            block->next = next;
#endif
#line 144
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET_WORD(other->next)!= 0) {
#else
#line 144
            if (other->next != 0) {
#endif
#line 145
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(next->prev, block);
#else
#line 145
                next->prev = block;
#endif
#line 146
            }
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(other->next, block);
#else
#line 147
            other->next = block;
#endif
#line 148
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(arena->tail, HeapArenaBlock *)== other) {
#else
#line 148
            if (arena->tail == other) {
#endif
#line 149
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(arena->tail, block);
#else
#line 149
                arena->tail = block;
#endif
#line 150
            }
            goto merge;
insert_head:
            block->next = arena->head;
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET_WORD(arena->head)!= 0) {
#else
#line 154
            if (arena->head != 0) {
#endif
#line 155
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(GUEST_GET(arena->head, HeapArenaBlock *)->prev, block);
#else
#line 155
                arena->head->prev = block;
#endif
#line 156
            } else {
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(arena->tail, block);
#else
#line 157
                arena->tail = block;
#endif
#line 158
            }
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(arena->head, block);
#else
#line 159
            arena->head = block;
#endif
#line 160
        }

merge:
        block->size += header->offset + header->size;
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(header->next_phys)!= 0) {
#else
#line 164
        if (header->next_phys != 0) {
#endif
#line 165
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(header->next_phys, struct HeapArenaBlock *)->prev_phys = header->prev_phys;
#else
#line 165
            header->next_phys->prev_phys = header->prev_phys;
#endif
#line 166
        }
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(header->prev_phys, struct HeapArenaBlock *)->next_phys = header->next_phys;
#else
#line 167
        header->prev_phys->next_phys = header->next_phys;
#endif
#line 168

        if (header->size != 0) {
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET_WORD(header->prev)!= 0) {
#else
#line 170
            if (header->prev != 0) {
#endif
#line 171
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(header->prev, struct HeapArenaBlock *)->next = header->next;
#else
#line 171
                header->prev->next = header->next;
#endif
#line 172
            }
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET_WORD(header->next)!= 0) {
#else
#line 173
            if (header->next != 0) {
#endif
#line 174
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(header->next, struct HeapArenaBlock *)->prev = header->prev;
#else
#line 174
                header->next->prev = header->prev;
#endif
#line 175
            }
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(arena->tail, HeapArenaBlock *)== header) {
#else
#line 176
            if (arena->tail == header) {
#endif
#line 177
                arena->tail = header->prev;
            }
        }
    }
}

/* Initialises a heap over a memory range: records its start and unrounded end, places one free block at the
   first 16-byte boundary covering the rest rounded down to 16 bytes, less a 0x20-byte header, and
   points the free list at that block when it has room. */




void Heap_InitializeArena(struct Heap *heap, char *start, s32 size) {
    struct HeapAllocationBlock *block;

#if __SIZEOF_POINTER__ > 4
    GUEST_SET(heap->start, start);
#else
#line 193
    heap->start = start;
#endif
#line 194
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(heap->end, start + size);
#else
#line 194
    heap->end = start + size;
#endif
#line 195
#if __SIZEOF_POINTER__ > 4
    block = GUEST_PTR(((GUEST_WORD(u32, start) + 15) & ~15), struct HeapAllocationBlock *);
#else
#line 195
    block = (struct HeapAllocationBlock *) (((u32) start + 15) & ~15);
#endif
#line 196
    size -= (char *) block - start;
    size &= ~15;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(block->nextFree, 0);
#else
#line 198
    block->nextFree = 0;
#endif
#line 199
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(block->prevFree, 0);
#else
#line 199
    block->prevFree = 0;
#endif
#line 200
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(block->next, 0);
#else
#line 200
    block->next = 0;
#endif
#line 201
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(block->prev, 0);
#else
#line 201
    block->prev = 0;
#endif
#line 202
    block->size = 32;
    block->free = size - 32;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(heap->first, block);
#else
#line 204
    heap->first = block;
#endif
#line 205
    if (block->free != 0) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(heap->last, block);
#else
#line 206
        heap->last = block;
#endif
#line 207
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(heap->free, block);
#else
#line 207
        heap->free = block;
#endif
#line 208
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(heap->last, 0);
#else
#line 209
        heap->last = 0;
#endif
#line 210
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(heap->free, 0);
#else
#line 210
        heap->free = 0;
#endif
#line 211
    }
}

/* Allocates from a heap with a first-fit search of its free list: the request plus the 0x20-byte header is
 * rounded up to 16 bytes, a block after the found block's used part takes that size and inherits the
 * remaining free space in the free list (replacing the found block), the found block leaves the free list,
 * the new block is linked after it in address order, and its data pointer is returned (0 when nothing
 * fits). */








void *Heap_AllocateFromFront(HeapFreeBlockList *heap, s32 request) {
    HeapAllocationBlock *block;
    HeapAllocationBlock *split;
    u32 size;

    size = (request + 47) & ~0xF;
#if __SIZEOF_POINTER__ > 4
    for (block = GUEST_GET(heap->head, HeapAllocationBlock *); block != 0; block = GUEST_GET(block->nextFree, HeapAllocationBlock *)) {
#else
#line 233
    for (block = heap->head; block != 0; block = block->nextFree) {
#endif
#line 234
        if (block->free >= size) {
            { u8 *cursor = (u8 *)block; cursor += block->size; split = (HeapAllocationBlock *)cursor; }
            split->size = size;
            split->free = block->free - size;
            if (split->free != 0) {
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(split->prevFree, block);
#else
#line 239
                split->prevFree = block;
#endif
#line 240
                split->nextFree = block->nextFree;
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET_WORD(block->nextFree)!= 0) {
#else
#line 241
                if (block->nextFree != 0) {
#endif
#line 242
#if __SIZEOF_POINTER__ > 4
                    GUEST_SET(GUEST_GET(split->nextFree, struct HeapAllocationBlock *)->prevFree, split);
#else
#line 242
                    split->nextFree->prevFree = split;
#endif
#line 243
                }
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(block->nextFree, split);
#else
#line 244
                block->nextFree = split;
#endif
#line 245
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET(heap->tail, HeapAllocationBlock *)== block) {
#else
#line 245
                if (heap->tail == block) {
#endif
#line 246
#if __SIZEOF_POINTER__ > 4
                    GUEST_SET(heap->tail, split);
#else
#line 246
                    heap->tail = split;
#endif
#line 247
                }
            } else {
#if __SIZEOF_POINTER__ > 4
                GUEST_SET_WORD(split->prevFree, 0);
#else
#line 249
                split->prevFree = 0;
#endif
#line 250
#if __SIZEOF_POINTER__ > 4
                GUEST_SET_WORD(split->nextFree, 0);
#else
#line 250
                split->nextFree = 0;
#endif
#line 251
            }
            block->free = 0;
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET_WORD(block->prevFree)!= 0) {
#else
#line 253
            if (block->prevFree != 0) {
#endif
#line 254
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(block->prevFree, struct HeapAllocationBlock *)->nextFree = block->nextFree;
#else
#line 254
                block->prevFree->nextFree = block->nextFree;
#endif
#line 255
            }
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET_WORD(block->nextFree)!= 0) {
#else
#line 256
            if (block->nextFree != 0) {
#endif
#line 257
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(block->nextFree, struct HeapAllocationBlock *)->prevFree = block->prevFree;
#else
#line 257
                block->nextFree->prevFree = block->prevFree;
#endif
#line 258
            }
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(heap->head, HeapAllocationBlock *)== block) {
#else
#line 259
            if (heap->head == block) {
#endif
#line 260
                heap->head = block->nextFree;
            }
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(heap->tail, HeapAllocationBlock *)== block) {
#else
#line 262
            if (heap->tail == block) {
#endif
#line 263
#if __SIZEOF_POINTER__ > 4
                heap->tail = GUEST_GET_WORD(block->nextFree)!= 0 ? block->nextFree : block->prevFree;
#else
#line 263
                heap->tail = block->nextFree != 0 ? block->nextFree : block->prevFree;
#endif
#line 264
            }
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(block->prevFree, 0);
#else
#line 265
            block->prevFree = 0;
#endif
#line 266
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(block->nextFree, 0);
#else
#line 266
            block->nextFree = 0;
#endif
#line 267
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(split->prev, block);
#else
#line 267
            split->prev = block;
#endif
#line 268
            split->next = block->next;
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET_WORD(block->next)!= 0) {
#else
#line 269
            if (block->next != 0) {
#endif
#line 270
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(GUEST_GET(split->next, struct HeapAllocationBlock *)->prev, split);
#else
#line 270
                split->next->prev = split;
#endif
#line 271
            }
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(block->next, split);
#else
#line 272
            block->next = split;
#endif
#line 273
            return split->data;
        }
    }
    return 0;
}

/* Allocates from the top of a heap's free space with a first-fit search of its free list: the request plus the 0x20-byte header is rounded up to 16 bytes and carved from the end of the found block's free space; the found block leaves the free list once its free space is used up, the new block is linked after it in address order, and its data pointer is returned (0 when nothing fits). */








void *Heap_AllocateFromBack(HeapFreeBlockList *heap, s32 request)
{
    HeapAllocationBlock *block;
    HeapAllocationBlock *split;
    u32 size;

    size = (request + 47) & ~0xF;
#if __SIZEOF_POINTER__ > 4
    for (block = GUEST_GET(heap->tail, HeapAllocationBlock *); block != 0; block = GUEST_GET(block->prevFree, HeapAllocationBlock *)) {
#else
#line 295
    for (block = heap->tail; block != 0; block = block->prevFree) {
#endif
#line 296
        if (block->free >= size) {
            { u8 *cursor = (u8 *)block; cursor += block->size; cursor += block->free; cursor -= size; split = (HeapAllocationBlock *)cursor; }
            split->size = size;
            split->free = 0;
            block->free -= size;
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(split->nextFree, 0);
#else
#line 301
            split->nextFree = 0;
#endif
#line 302
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(split->prevFree, 0);
#else
#line 302
            split->prevFree = 0;
#endif
#line 303
            if (block->free == 0) {
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET_WORD(block->prevFree)!= 0) {
#else
#line 304
                if (block->prevFree != 0) {
#endif
#line 305
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(block->prevFree, struct HeapAllocationBlock *)->nextFree = block->nextFree;
#else
#line 305
                    block->prevFree->nextFree = block->nextFree;
#endif
#line 306
                }
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET_WORD(block->nextFree)!= 0) {
#else
#line 307
                if (block->nextFree != 0) {
#endif
#line 308
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(block->nextFree, struct HeapAllocationBlock *)->prevFree = block->prevFree;
#else
#line 308
                    block->nextFree->prevFree = block->prevFree;
#endif
#line 309
                }
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET(heap->head, HeapAllocationBlock *)== block) {
#else
#line 310
                if (heap->head == block) {
#endif
#line 311
                    heap->head = block->nextFree;
                }
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET(heap->tail, HeapAllocationBlock *)== block) {
#else
#line 313
                if (heap->tail == block) {
#endif
#line 314
#if __SIZEOF_POINTER__ > 4
                    heap->tail = GUEST_GET_WORD(block->nextFree)!= 0 ? block->nextFree : block->prevFree;
#else
#line 314
                    heap->tail = block->nextFree != 0 ? block->nextFree : block->prevFree;
#endif
#line 315
                }
#if __SIZEOF_POINTER__ > 4
                GUEST_SET_WORD(block->prevFree, 0);
#else
#line 316
                block->prevFree = 0;
#endif
#line 317
#if __SIZEOF_POINTER__ > 4
                GUEST_SET_WORD(block->nextFree, 0);
#else
#line 317
                block->nextFree = 0;
#endif
#line 318
            }
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(split->prev, block);
#else
#line 319
            split->prev = block;
#endif
#line 320
            split->next = block->next;
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET_WORD(block->next)!= 0) {
#else
#line 321
            if (block->next != 0) {
#endif
#line 322
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(GUEST_GET(split->next, struct HeapAllocationBlock *)->prev, split);
#else
#line 322
                split->next->prev = split;
#endif
#line 323
            }
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(block->next, split);
#else
#line 324
            block->next = split;
#endif
#line 325
            return split->data;
        }
    }
    return 0;
}

s32 Heap_FreeAllocation(HeapArena_Entryrecat18v3 *arena, char *dataToFree) {
    HeapArenaBlock *block;
    HeapArenaBlock *header;
    HeapArenaBlock *other;
    HeapArenaBlock *scan;
    u32 next;

    header = (HeapArenaBlock *)(dataToFree - sizeof(HeapArenaBlock));
#if __SIZEOF_POINTER__ > 4
    block = GUEST_GET(header->prev_phys, HeapArenaBlock *);
#else
#line 339
    block = header->prev_phys;
#endif
#line 340
    if (block->size == 0) {
#if __SIZEOF_POINTER__ > 4
        other = GUEST_GET(header->prev, HeapArenaBlock *);
#else
#line 341
        other = header->prev;
#endif
#line 342
        if (other != 0) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(block->prev, other);
#else
#line 343
            block->prev = other;
#endif
#line 344
        } else {
            scan = block;
            while (scan != 0) {
                if (scan->size != 0) {
                    break;
                }
#if __SIZEOF_POINTER__ > 4
                scan = GUEST_GET(scan->prev_phys, HeapArenaBlock *);
#else
#line 350
                scan = scan->prev_phys;
#endif
#line 351
            }
            if (scan != 0) {
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(block->prev, scan);
#else
#line 353
                block->prev = scan;
#endif
#line 354
            } else {
                goto insert_head;
            }
            other = scan;
        }
#if __SIZEOF_POINTER__ > 4
        next = ((u32)GUEST_GET_WORD(other->next));
        GUEST_SET(block->next, GUEST_PTR(next, HeapArenaBlock *));
        if (GUEST_GET_WORD(other->next)!= 0) {
            GUEST_SET(*GUEST_PTR(next, N64cGuestPtr *), block);
#else
#line 359
        next = (u32)other->next;
        block->next = (HeapArenaBlock *)next;
        if (other->next != 0) {
            *(HeapArenaBlock **)next = block;
#endif
#line 363
        }
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(other->next, block);
#else
#line 364
        other->next = block;
#endif
#line 365
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(arena->tail, HeapArenaBlock *)== other) {
#else
#line 365
        if (arena->tail == other) {
#endif
#line 366
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(arena->tail, block);
#else
#line 366
            arena->tail = block;
#endif
#line 367
        }
        goto merge;
insert_head:
        block->next = arena->head;
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(arena->head)!= 0) {
#else
#line 371
        if (arena->head != 0) {
#endif
#line 372
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(GUEST_GET(arena->head, HeapArenaBlock *)->prev, block);
#else
#line 372
            arena->head->prev = block;
#endif
#line 373
        } else {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(arena->tail, block);
#else
#line 374
            arena->tail = block;
#endif
#line 375
        }
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(arena->head, block);
#else
#line 376
        arena->head = block;
#endif
#line 377
    }

merge:
    block->size += header->offset + header->size;
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(header->next_phys)!= 0) {
#else
#line 381
    if (header->next_phys != 0) {
#endif
#line 382
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(header->next_phys, struct HeapArenaBlock *)->prev_phys = header->prev_phys;
#else
#line 382
        header->next_phys->prev_phys = header->prev_phys;
#endif
#line 383
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(header->prev_phys, struct HeapArenaBlock *)->next_phys = header->next_phys;
#else
#line 384
    header->prev_phys->next_phys = header->next_phys;
#endif
#line 385

    if (header->size != 0) {
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(header->prev)!= 0) {
#else
#line 387
        if (header->prev != 0) {
#endif
#line 388
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(header->prev, struct HeapArenaBlock *)->next = header->next;
#else
#line 388
            header->prev->next = header->next;
#endif
#line 389
        }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(header->next)!= 0) {
#else
#line 390
        if (header->next != 0) {
#endif
#line 391
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(header->next, struct HeapArenaBlock *)->prev = header->prev;
#else
#line 391
            header->next->prev = header->prev;
#endif
#line 392
        }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(arena->tail, HeapArenaBlock *)== header) {
#else
#line 393
        if (arena->tail == header) {
#endif
#line 394
            arena->tail = header->prev;
        }
    }
    return block->size - 32;
}

void Heap_GetFreeByteCounts(HeapArena_Entryrecat18v3 *arena, s32 *totalBytesOut, u32 *largestBlockBytesOut) {
    u32 previousLargestBytes;
    u32 largestBytes;
    void *freeBlockCursor;

    *totalBytesOut = 0;
    *largestBlockBytesOut = 0;
#if __SIZEOF_POINTER__ > 4
    freeBlockCursor = GUEST_GET(arena->head, void *);
#else
#line 407
    freeBlockCursor = arena->head;
#endif
#line 408
    if (freeBlockCursor != 0) {
        do {
            *totalBytesOut += (u32)((HeapArenaBlock *)freeBlockCursor)->size;
            largestBytes = (u32)((HeapArenaBlock *)freeBlockCursor)->size;
            previousLargestBytes = *largestBlockBytesOut;
            if (largestBytes < previousLargestBytes) {
                largestBytes = previousLargestBytes;
            }
            *largestBlockBytesOut = largestBytes;
#if __SIZEOF_POINTER__ > 4
            freeBlockCursor = GUEST_GET(((HeapArenaBlock *)freeBlockCursor)->next, void *);
#else
#line 417
            freeBlockCursor = ((HeapArenaBlock *)freeBlockCursor)->next;
#endif
#line 418
        } while (freeBlockCursor != 0);
    }
}
