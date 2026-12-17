#include "PORT/STORAGE_VIEW.H"
#include "n64c_guest_os.h"
#include "include_asm.h"
#include "TEXTURE/CARTRIDGE_DMA_AND_AUDIO_TIMING_VIEWS.H"
#include "COMMON/CARTRIDGEREADWORKER.H"
#include "TYPES.H"
#include "TEXTURE/AUDIOMGR_INITHEAP.H"
#include "ENGINE/AUDIO/AUDIOMGR/AUDIOMGR_WORKER_DMA_AND_FRAME.H"
#include "TYPES.H"
#include "n64c_guest_os.h"
#include "RESMGR/X_PLUS.H"
#include "TYPES.H"
#include "COMMON/CARTRIDGEREADWORKER.H"
#include "n64c_guest_al.h"

/* Clears and sizes the 0x8016E000 heap region against the detected RAM size, then initialises the
   five dependent subsystems over it. */

extern u8 g_runtimeHeapStart[];
extern u8 g_runtimeHeap[];
extern u8 g_resourceCacheWorker[];
extern struct CartridgeReadWorker g_cartridgeReadWorker;
#define g_cartridgeReadWorker STORAGE_VIEW(g_cartridgeReadWorker, u8 [])

extern s32 Defs_GetMemorySize(void);
extern void Heap_InitializeArena(void *, void *, s32);
extern void Cache_StartResourceLoadWorker(void *, s32);
extern void Cartridge_StartReadWorker(void *, s32);
#if defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
extern void Vhandler_InitializePagerEuroExtended(void);
#elif defined(VERSION_EU_X)
extern void Vhandler_InitializePagerEuroExtended(void);
#else
extern void Vhandler_InitializePagerEuroExtended(void);
#endif
extern void Cache_InitializeResourceCache(s32, s32);

void Audiomgr_InitHeap(void) {
    u8 *heapStart;
    s32 heapEnd;
    s32 size;

    heapEnd = 0x80400000;
    heapStart = g_runtimeHeapStart;
    if (Defs_GetMemorySize() != 0x400000) {
        heapEnd = Defs_GetMemorySize() | 0x80000000;
    }

#if __SIZEOF_POINTER__ > 4
    size = heapEnd - GUEST_WORD(s32, heapStart);
#else
#line 47
    size = heapEnd - (s32)heapStart;
#endif
#line 48
    XPlus_FillMemory(heapStart, 0, size);
    Heap_InitializeArena(g_runtimeHeap, heapStart, size);
    Cache_StartResourceLoadWorker(g_resourceCacheWorker, 3);
    Cartridge_StartReadWorker(g_cartridgeReadWorker, 4);

#if defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
Vhandler_InitializePagerEuroExtended
#elif defined(VERSION_EU_X)
Vhandler_InitializePagerEuroExtended
#else
Vhandler_InitializePagerEuroExtended
#endif
();
    Cache_InitializeResourceCache(0, 5);
}

#include "COMMON/AUDIO_INITIALIZE.H"
#include "COMMON/ALAUXBUS_S.H"
extern u32 g_audioSamplesPerFrame, g_audioCommandBufferSamples;
extern GUEST_FIELD(void *) g_audioCacheCountdownHead;
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_audioHeap;
#else
#line 74
extern ALHeap *g_audioHeap;
#endif
extern unsigned char g_audioDmaCacheEntries[];
#define g_audioDmaCacheEntries STORAGE_VIEW(g_audioDmaCacheEntries, AudioCacheEntry [60])
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_audioFrameTasks[3];
#else
#line 76
extern unsigned char g_audioFrameTasks[];
#define g_audioFrameTasks STORAGE_VIEW(g_audioFrameTasks, AudioWork *[3])
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_audioCommandBuffers[2];
#else
#line 77
extern s16 *g_audioCommandBuffers[2];
#endif
extern u32 g_audioTaskCompletionMessages[10], g_audioWorkerEventMessages[10], g_audioDmaCompletionMessages[60];
extern u8 g_audioWorkerThread[], g_audioWorkerStack[10240];
extern u8 rspbootTextStart[208], g_audioMicrocodeText[4096], g_audioMicrocodeData[2048];
extern u8 g_graphicsMicrocodeText[];
extern char g_audioDmaInitializerEntry, g_audioWorkerEntry;
s32 osAiSetFrequency(u32);
void alInit(void *, void *);
void *alHeapDBAlloc(void *, s32, void *, s32, u32);
void osSetEventMesg(s32, void *, s32);
void osCreateThread(void *, s32, void (*)(void), void *, void *, s32);

/* Reset the DMA cache, allocate sample/task buffers, then start the audio worker. */
void Audiomgr_InitializeAudioWorker(ALSynConfig *config, s32 priority, AudioInitializeTiming *timing) {
    u32 i;
    f32 samplesPerFrame;
    g_audioDmaState.initialized = 0;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_CB(config->dmaproc, &g_audioDmaInitializerEntry);
#else
#line 88
    config->dmaproc = (void *)&g_audioDmaInitializerEntry;
#endif
#line 89
    config->outputRate = osAiSetFrequency(timing->frequency);
    samplesPerFrame = (f32)timing->frameTime * config->outputRate * (1.0f / 60.0f);
    g_audioSamplesPerFrame = (s32)samplesPerFrame;
    if ((f32)g_audioSamplesPerFrame < samplesPerFrame) g_audioSamplesPerFrame++;
    if (g_audioSamplesPerFrame & 15) g_audioSamplesPerFrame = (g_audioSamplesPerFrame & ~15U) + 16;
    alInit(&g_audioSynthGlobals, config);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(g_audioDmaCacheEntries[0].prev, 0);
#else
#line 95
    g_audioDmaCacheEntries[0].prev = 0;
#endif
#line 96
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(g_audioDmaCacheEntries[0].next, 0);
#else
#line 96
    g_audioDmaCacheEntries[0].next = 0;
#endif
#line 97
    for (i = 0; i < 59; i++) {
        alLink(&g_audioDmaCacheEntries[i+1], &g_audioDmaCacheEntries[i]);
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(g_audioDmaCacheEntries[i].buffer, alHeapDBAlloc(0, 0, GUEST_GET(config->heap, void *), 1, 768));
#else
#line 99
        g_audioDmaCacheEntries[i].buffer = alHeapDBAlloc(0, 0, config->heap, 1, 768);
#endif
#line 100
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_audioDmaCacheEntries[i].buffer, alHeapDBAlloc(0, 0, GUEST_GET(config->heap, void *), 1, 768));
#else
#line 101
    g_audioDmaCacheEntries[i].buffer = alHeapDBAlloc(0, 0, config->heap, 1, 768);
#endif
#line 102
#if __SIZEOF_POINTER__ > 4
    for (i = 0; i < 2; i++) ((s16 *)n64c_guest_set_ret(&g_audioCommandBuffers[i], (void *)(alHeapDBAlloc(0, 0, GUEST_GET(config->heap, void *), 1, timing->samples * 8))));
#else
#line 102
    for (i = 0; i < 2; i++) g_audioCommandBuffers[i] = alHeapDBAlloc(0, 0, config->heap, 1, timing->samples * 8);
#endif
#line 103
    g_audioCommandBufferSamples = timing->samples;
    for (i = 0; i < 3; i++) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(g_audioFrameTasks[i], alHeapDBAlloc(0, 0, GUEST_GET(config->heap, void *), 1, sizeof(AudioWork)));
#else
#line 105
        g_audioFrameTasks[i] = alHeapDBAlloc(0, 0, config->heap, 1, sizeof(AudioWork));
#endif
#line 106
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(g_audioFrameTasks[i], AudioWork *)->samples, alHeapDBAlloc(0, 0, GUEST_GET(config->heap, void *), 1, g_audioSamplesPerFrame * 4));
#else
#line 106
        g_audioFrameTasks[i]->samples = alHeapDBAlloc(0, 0, config->heap, 1, g_audioSamplesPerFrame * 4);
#endif
#line 107
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(g_audioFrameTasks[i], AudioWork *)->queue, &g_audioTaskCompletionQueue);
#else
#line 107
        g_audioFrameTasks[i]->queue = &g_audioTaskCompletionQueue;
#endif
#line 108
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(g_audioFrameTasks[i], AudioWork *)->message, GUEST_GET(g_audioFrameTasks[i], AudioWork *));
#else
#line 108
        g_audioFrameTasks[i]->message = g_audioFrameTasks[i];
#endif
#line 109
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_audioFrameTasks[i], AudioWork *)->task.type = 2;
#else
#line 109
        g_audioFrameTasks[i]->task.type = 2;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(g_audioFrameTasks[i], AudioWork *)->task.boot, rspbootTextStart); GUEST_GET(g_audioFrameTasks[i], AudioWork *)->task.bootSize = GUEST_WORD(u32, g_graphicsMicrocodeText) - GUEST_WORD(u32, rspbootTextStart);
#else
#line 110
        g_audioFrameTasks[i]->task.boot = rspbootTextStart; g_audioFrameTasks[i]->task.bootSize = (u32)g_graphicsMicrocodeText - (u32)rspbootTextStart;
#endif
#line 111
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_audioFrameTasks[i], AudioWork *)->task.flags = 0;
#else
#line 111
        g_audioFrameTasks[i]->task.flags = 0;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(g_audioFrameTasks[i], AudioWork *)->task.code, g_audioMicrocodeText); GUEST_GET(g_audioFrameTasks[i], AudioWork *)->task.codeSize = sizeof(g_audioMicrocodeText);
#else
#line 112
        g_audioFrameTasks[i]->task.code = g_audioMicrocodeText; g_audioFrameTasks[i]->task.codeSize = sizeof(g_audioMicrocodeText);
#endif
#line 113
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(g_audioFrameTasks[i], AudioWork *)->task.codeData, g_audioMicrocodeData); GUEST_GET(g_audioFrameTasks[i], AudioWork *)->task.codeDataSize = sizeof(g_audioMicrocodeData);
#else
#line 113
        g_audioFrameTasks[i]->task.codeData = g_audioMicrocodeData; g_audioFrameTasks[i]->task.codeDataSize = sizeof(g_audioMicrocodeData);
#endif
#line 114
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(GUEST_GET(g_audioFrameTasks[i], AudioWork *)->task.yield, 0); GUEST_GET(g_audioFrameTasks[i], AudioWork *)->task.yieldSize = 0;
#else
#line 114
        g_audioFrameTasks[i]->task.yield = 0; g_audioFrameTasks[i]->task.yieldSize = 0;
#endif
#line 115
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(GUEST_GET(g_audioFrameTasks[i], AudioWork *)->task.stack, 0); GUEST_GET(g_audioFrameTasks[i], AudioWork *)->task.stackSize = 0;
#else
#line 115
        g_audioFrameTasks[i]->task.stack = 0; g_audioFrameTasks[i]->task.stackSize = 0;
#endif
#line 116
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(GUEST_GET(g_audioFrameTasks[i], AudioWork *)->task.output, 0); GUEST_GET(g_audioFrameTasks[i], AudioWork *)->task.outputSize = 0;
#else
#line 116
        g_audioFrameTasks[i]->task.output = 0; g_audioFrameTasks[i]->task.outputSize = 0;
#endif
#line 117
    }
    osCreateMesgQueue(&g_audioTaskCompletionQueue, g_audioTaskCompletionMessages, 10);
    osCreateMesgQueue(&g_audioWorkerEventQueue, g_audioWorkerEventMessages, 10);
    osCreateMesgQueue(&g_audioDmaCompletionQueue, g_audioDmaCompletionMessages, 60);
    osSetEventMesg(6, &g_audioWorkerEventQueue, 7);
    g_audioCacheCountdownHead = 0;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_audioHeap, GUEST_GET(config->heap, ALHeap *));
#else
#line 123
    g_audioHeap = config->heap;
#endif
#line 124
    XPlus_FillMemory(g_audioWorkerStack, 8, sizeof(g_audioWorkerStack));
    osCreateThread(g_audioWorkerThread, 8, (void (*)(void))&g_audioWorkerEntry, 0, g_audioWorkerStack + sizeof(g_audioWorkerStack), priority);
    osStartThread(g_audioWorkerThread);
    osSendMesg(&g_audioWorkerEventQueue, (OSMesg)7, 0);
}
