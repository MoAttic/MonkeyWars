#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_AUDIO_INITIALIZE_H
#define COMMON_AUDIO_INITIALIZE_H
#include "TYPES.H"
#include "COMMON/AUDIO_QUEUES.H"
#include "COMMON/ITEMRECAT20V1.H"
typedef struct AudioTask {
    u32 type, flags;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr boot; u32 bootSize;
#else
#line 8
    void *boot; u32 bootSize;
#endif
#line 9
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr code; u32 codeSize;
#else
#line 9
    void *code; u32 codeSize;
#endif
#line 10
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr codeData; u32 codeDataSize;
#else
#line 10
    void *codeData; u32 codeDataSize;
#endif
#line 11
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr stack; u32 stackSize;
#else
#line 11
    void *stack; u32 stackSize;
#endif
#line 12
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr output; u32 outputSize;
#else
#line 12
    void *output; u32 outputSize;
#endif
#line 13
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr commands; u32 commandSize;
#else
#line 13
    void *commands; u32 commandSize;
#endif
#line 14
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr yield; u32 yieldSize;
#else
#line 14
    void *yield; u32 yieldSize;
#endif
#line 15
} AudioTask;
typedef struct AudioWork {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr samples;
#else
#line 17
    s16 *samples;
#endif
#line 18
    u8 reserved4[0x14]; AudioTask task;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr queue;
#else
#line 19
    OSMesgQueue *queue;
#endif
#line 20
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr message;
#else
#line 20
    struct AudioWork *message;
#endif
#line 21
    u8 reserved60[0x10];
} AudioWork;
typedef struct AudioCacheEntry {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
    N64cGuestPtr prev;
#else
#line 24
    struct AudioCacheEntry *next, *prev;
#endif
#line 25
    u32 state;
    u8 reserved0C[4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr buffer;
#else
#line 27
    void *buffer; /* +0x10: 80256880 allocator stores, entries stride 0x14. */
#endif
#line 28
} AudioCacheEntry;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_AUDIO_INITIALIZE_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_AUDIO_INITIALIZE_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
