#include "LIBAUDIO/libaudio.h"

void    *alHeapDBAlloc(u8 *a, s32 b, ALHeap *c, s32 d, s32 e) {
    ALHeap *heap = c;
    u32 allocationStart;
    u32 allocationEnd;
    u32 allocatedAddress;

#if __SIZEOF_POINTER__ > 4
    allocationStart = ((u32)GUEST_GET_WORD(heap->cur));
    allocationEnd = allocationStart + (((d * e) + 0xF) & ~0xF);
    allocatedAddress = 0;
    if ((u32)(((s32)GUEST_GET_WORD(heap->base)) + heap->len) >= allocationEnd) {
        allocatedAddress = allocationStart;
        GUEST_SET(heap->cur, GUEST_PTR(allocationEnd, u8 *));
#else
#line 9
    allocationStart = (u32)heap->cur;
    allocationEnd = allocationStart + (((d * e) + 0xF) & ~0xF);
    allocatedAddress = 0;
    if ((u32)((s32)heap->base + heap->len) >= allocationEnd) {
        allocatedAddress = allocationStart;
        heap->cur = (u8 *)allocationEnd;
#endif
#line 15
    }
    return GUEST_PTR(allocatedAddress, void *);
#line 17
}

