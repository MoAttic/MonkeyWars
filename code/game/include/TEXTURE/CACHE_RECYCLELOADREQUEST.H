#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef TEXTURE_CACHE_RECYCLELOADREQUEST_H
#define TEXTURE_CACHE_RECYCLELOADREQUEST_H
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
struct EntryList {
    s32 pad0;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr first;
#else
#line 7
    struct CacheEvictionEntry *first;
#endif
#line 8
};
/* Resource-loader thread, its request queue, message slots and stack. */
typedef struct ResourceLoadWorker {
    u8 thread[560];
    struct OSMesgQueue requests;
    s32 messages[128];
    u8 stack[4096];
    s32 timestamp; /* 0x1448: frame of last dispatched request */
} ResourceLoadWorker;
struct ResourceRequest {
    u8 reserved[0x14];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr dispatch;
#else
#line 19
    void (*dispatch)(s32 argument, ResourceRequest *request);
#endif
#line 20
    s32 argument;
    u8 reserved1C[4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr replyQueue;
#else
#line 22
    void *replyQueue;
#endif
#line 23
};
extern void Cache_RecycleLoadRequest(s32 unused0, void *request);
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_TEXTURE_CACHE_RECYCLELOADREQUEST_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_TEXTURE_CACHE_RECYCLELOADREQUEST_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
