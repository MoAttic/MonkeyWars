#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef TEXTURE_CARTRIDGE_DMA_AND_AUDIO_TIMING_VIEWS_H
#define TEXTURE_CARTRIDGE_DMA_AND_AUDIO_TIMING_VIEWS_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"

typedef struct AudioInitializeTiming { u32 frequency, frameTime, samples; } AudioInitializeTiming;
struct Chunk {
    u32 source; /* cartridge device address */
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr destination;
#else
#line 9
    void *destination;
#endif
#line 10
    s32 length;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr queue;
#else
#line 11
    void *queue;
#endif
#line 12
    s32 value;
};
struct CartridgeReadRequest {
    u32 devAddr;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr buffer;
#else
#line 16
    void *buffer;
#endif
#line 17
    s32 size;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr replyQueue;
#else
#line 18
    void *replyQueue;
#endif
#line 19
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr replyMsg;
#else
#line 19
    void *replyMsg;
#endif
#line 20
    s32 active; /* 0x14 */
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 21
    void *next;
#endif
#line 22
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr prev;
#else
#line 22
    void *prev;
#endif
#line 23
};
struct Item57BD4 {
    s16 exclusiveKey;
    s16 priority;
    s16 reservedHalf;
    u16 flags;
};
struct Window;
/* The audio DMA state (libultra dmaNew pattern): the in-use and free cartridge read windows. */
struct AudioDmaState {
    u8 initialized;
    unsigned char padding_1[3];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr firstUsed;
#else
#line 35
    struct Window *firstUsed;
#endif
#line 36
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr firstFree;
#else
#line 36
    struct Window *firstFree;
#endif
#line 37
};
extern struct AudioDmaState g_audioDmaState;
#if __SIZEOF_POINTER__ > 4
typedef struct CacheCountdownEntry { N64cGuestPtr next; char pad4[4]; u16 state; } CacheCountdownEntry;
#else
#line 39
typedef struct CacheCountdownEntry { struct CacheCountdownEntry *next; char pad4[4]; u16 state; } CacheCountdownEntry;
#endif
#line 40
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_TEXTURE_CARTRIDGE_DMA_AND_AUDIO_TIMING_VIEWS_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_TEXTURE_CARTRIDGE_DMA_AND_AUDIO_TIMING_VIEWS_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
