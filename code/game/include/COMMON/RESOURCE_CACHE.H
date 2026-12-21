#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_RESOURCE_CACHE_H
#define COMMON_RESOURCE_CACHE_H
#include "COMMON/MANAGER.H"
#include "TYPES.H"
#include "n64c_guest_os.h"
#include "COMMON/OSTHREAD_S.H"
struct ResLink {
    s32 reservedWord0;
    s32 reservedWord4;
    s32 reservedWord8;
    s32 reservedWordC;
    s32 owner;
    s32 reservedWord14;
    s32 reservedWord18;
    s32 reservedWord1C;
    s32 reservedWord20;
    void *nextLink;
    void *prevLink;
};
struct ResMgr {
    void *nodes;
#line 22
    void *slots;
#line 23
    s32 reservedWord8;
    void *links;
#line 25
    IntrusiveList entries;
    IntrusiveList recent;
    s32 enabled0;
    s32 enabled1;
    s32 reservedWord40;
    s32 reservedWord44;
    s32 selected;
    u32 reservedWord4C;
    OSThread_s completionWorker; /* 0x50: osCreateThread destination */
    u8 reservedAfterCompletionWorker[0x398 - 0x50 - sizeof(OSThread_s)];
    u8 completionWorkerStack[0x800]; /* top at freeLinks, +0xB98 */
    IntrusiveList freeLinks;
    IntrusiveList listBAC;
    IntrusiveList listBC0;
    s32 reservedWordBD4;
    s32 reservedWordBD8;
    s32 count;
    OSMesgQueue heapLockQueue; /* 0xBE0: g_resourceHeapLockQueue */
    OSMesg heapLockMessage;
    s32 heapLockUsers;
    OSMesgQueue lock;
    OSMesg lockSlot[1];
    s32 reservedWordC1C;
    s32 stamp;
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
