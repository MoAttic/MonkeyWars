#include "PORT/PTR_OPS.H"
#line 1
#ifndef TEXTURE_CACHE_RECYCLELOADREQUEST_H
#define TEXTURE_CACHE_RECYCLELOADREQUEST_H
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
struct EntryList {
    s32 pad0;
    void *first;
#line 8
};
/* Resource-loader thread, its request queue, message slots and stack. */
typedef struct ResourceLoadWorker {
    u8 thread[560];
    struct OSMesgQueue requests;
    OSMesg messages[128];
    u8 stack[4096];
    s32 timestamp; /* 0x1448: frame of last dispatched request */
} ResourceLoadWorker;

extern void Cache_RecycleLoadRequest(s32 unused0, void *request);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
