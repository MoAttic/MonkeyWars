#include "LIBAUDIO/libaudio.h"

/* heapinit.c */
#if defined(VERSION_EU)
void alHeapInit(ALHeap *heapStorage, u8 *base, s32 byteCount) {
    s32 alignmentBytes;
    alignmentBytes = 0x10 - ((s32) base & 0xF);
    if (alignmentBytes != 0x10) {
        heapStorage->base = base + alignmentBytes;
    } else {
        heapStorage->base = base;
    }
    heapStorage->len = byteCount;
    heapStorage->count = 0;
    heapStorage->cur = heapStorage->base;
}
#endif

/* heapinit.c */
#if !(defined(VERSION_EU))
void alHeapInit(ALHeap *heap, u8 *base, s32 byteLength) {
    s32 alignmentOffset;
#if __SIZEOF_POINTER__ > 4
    alignmentOffset = 0x10 - (GUEST_WORD(s32, base) & 0xF);
#else
#line 23
    alignmentOffset = 0x10 - ((s32) base & 0xF);
#endif
#line 24
    if (alignmentOffset != 0x10) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(heap->base, base + alignmentOffset);
#else
#line 25
        heap->base = base + alignmentOffset;
#endif
#line 26
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(heap->base, base);
#else
#line 27
        heap->base = base;
#endif
#line 28
    }
    heap->len = byteLength;
    heap->count = 0;
    heap->cur = heap->base;
}
#endif
