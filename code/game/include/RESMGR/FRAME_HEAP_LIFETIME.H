#ifndef RESMGR_FRAME_HEAP_LIFETIME_H
#define RESMGR_FRAME_HEAP_LIFETIME_H
#include "COMMON/RECORD.H"
extern void ESmem_FreeFrameHeaps(void);
extern void ESmem_InitializeFrameHeaps(s32 heapBytes);

/* The frontend frame heap size. The two buffers are guest allocations, so every guest address after them depends on
   this number and it must not depend on the host pointer width. The Enhanced edition draws steel caps into the frame
   heap and needs the larger heap in both builds. */
#if RAGE_NATIVE_SETTINGS
#define FRONTEND_FRAME_HEAP_BYTES 0x14000
#else
#define FRONTEND_FRAME_HEAP_BYTES 0x3000
#endif
#endif
