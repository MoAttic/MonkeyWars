#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_AUDIO_INITIALIZE_H
#define COMMON_AUDIO_INITIALIZE_H
#include "TYPES.H"
#include "COMMON/AUDIO_QUEUES.H"
#include "COMMON/ITEMRECAT20V1.H"
typedef struct AudioTask {
    u32 type, flags;
    void *boot; u32 bootSize;
#line 9
    void *code; u32 codeSize;
#line 10
    void *codeData; u32 codeDataSize;
#line 11
    void *stack; u32 stackSize;
#line 12
    void *output; u32 outputSize;
#line 13
    void *commands; u32 commandSize;
#line 14
    void *yield; u32 yieldSize;
#line 15
} AudioTask;
typedef struct AudioWork {
    void *samples;
#line 18
    u8 reserved4[0x14]; AudioTask task;
    void *queue;
#line 20
    void *message;
#line 21
    u8 reserved60[0x10];
} AudioWork;
typedef struct AudioCacheEntry {
    void *next;
    void *prev;
#line 25
    u32 state;
    u8 reserved0C[4];
    void *buffer;
#line 28
} AudioCacheEntry;
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
