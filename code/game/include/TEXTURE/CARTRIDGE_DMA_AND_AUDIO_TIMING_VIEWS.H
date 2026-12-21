#include "PORT/PTR_OPS.H"
#line 1
#ifndef TEXTURE_CARTRIDGE_DMA_AND_AUDIO_TIMING_VIEWS_H
#define TEXTURE_CARTRIDGE_DMA_AND_AUDIO_TIMING_VIEWS_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"

typedef struct AudioInitializeTiming { u32 frequency, frameTime, samples; } AudioInitializeTiming;
struct Chunk {
    u32 source; /* cartridge device address */
    void *destination;
#line 10
    s32 length;
    void *queue;
#line 12
    s32 value;
};
struct CartridgeReadRequest {
    u32 devAddr;
    void *buffer;
#line 17
    s32 size;
    void *replyQueue;
#line 19
    void *replyMsg;
#line 20
    s32 active; /* 0x14 */
    void *next;
#line 22
    void *prev;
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
    void *firstUsed;
#line 36
    void *firstFree;
#line 37
};
extern struct AudioDmaState g_audioDmaState;
typedef struct CacheCountdownEntry { void *next; char pad4[4]; u16 state; } CacheCountdownEntry;
#line 40
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
