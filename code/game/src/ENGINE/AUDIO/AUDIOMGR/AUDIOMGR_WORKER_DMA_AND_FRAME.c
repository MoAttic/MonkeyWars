#include "COMMON/CARTRIDGEREADWORKER.H"
#include "TEXTURE/CARTRIDGE_DMA_AND_AUDIO_TIMING_VIEWS.H"
#include "COMMON/EFFECTRENDER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/CONTROLLER_MOTOR_STATE.H"
#include "COMMON/STATERECAT34.H"
#include "COMMON/SOUNDINFO.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "COMMON/GUMTXL2F.H"
#include "COMMON/BOOT_MEMORY_AND_THREAD_BOUNDARIES.H"
#include "COMMON/LLDIVRESULT.H"
#include "TYPES.H"
#include "TYPES.H"
#include "SYSTEM/SOUND_CONTEXT_MUSIC_AND_VOICE_CONTROL.H"
#include "SYSTEM/SOUND_CONTEXT_LOCK_AND_ACTIVITY.H"
#include "ENGINE/AUDIO/AUDIOMGR/AUDIOMGR_WORKER_DMA_AND_FRAME.H"
#include "TYPES.H"
#include "n64c_guest_os.h"
#include "TYPES.H"
#include "n64c_guest_os.h"
#include "TYPES.H"
#include "COMMON/CARTRIDGEREADWORKER.H"
#include "n64c_guest_al.h"
#include "COMMON/NODERECAT1C.H"
#include "n64c_guest_os.h"
#include "TYPES.H"
#include "n64c_guest_os.h"


extern u32 g_audioWorkerElapsedTicks;









extern void Sound_RetireCompletedSampleWindows(void);


extern void *alAudioFrame(void *commandList, s32 *commandCount, void *outputBufferAddress, int sampleCount);

#if __SIZEOF_POINTER__ > 4
extern void Sched_SendSchedulerTask(void *scheduler, void *task);
#else
extern void Sched_SendSchedulerTask(int scheduler, int task);
#endif

extern void osAiSetNextBuffer(void *sampleBuffer, s32 byteCount);

void Audiomgr_RunAudioWorker(void) {
    u32 stop, argument, frame;
    u64 previous;
    OSScClientWork client;
#if __SIZEOF_POINTER__ > 4
    union { N64cGuestPtr message; u32 words[2]; } event;
#else
#line 54
    union { void *message; u32 words[2]; } event;
#endif
    CacheCountdownEntry *entry;
    void *entryObject;
    stop = 0;
    argument = stop;
    frame = stop;
    previous = 0;
    osScAddClient(&g_systemScheduler, &client, &g_audioWorkerEventQueue);
    do {
        g_audioWorkerElapsedTicks = ((osGetTime() - previous) << 6) / 3000ULL;
        osRecvMesg(&g_audioWorkerEventQueue, &event.message, 1);
        previous = osGetTime();
        switch (event.words[0]) {
        case 1:
            frame++;
            if (frame < 21) break;
            frame = 0;
        case 7:
            g_audioWorkerEventCount++;
            while (!(osAiGetStatus() & 0x80000000)) {
#if __SIZEOF_POINTER__ > 4
                Audiomgr_RenderAudioFrame(GUEST_GET(g_audioFrameTasks[g_audioTaskFrameIndex % 3], struct Work56EC8 *), argument);
#else
#line 74
                Audiomgr_RenderAudioFrame(g_audioFrameTasks[g_audioTaskFrameIndex % 3], argument);
#endif
            }
#if __SIZEOF_POINTER__ > 4
            entryObject = GUEST_GET(g_audioCacheCountdownHead, CacheEntry *);
#else
#line 76
            entryObject = g_audioCacheCountdownHead;
#endif
#if __SIZEOF_POINTER__ > 4
            for (entry = entryObject; entry; entry = GUEST_GET(entry->next, CacheCountdownEntry *)) {
#else
#line 77
            for (entry = entryObject; entry; entry = entry->next) {
#endif
#line 78
                if (entry->state) entry->state--;
            }
            break;
        case 4:
            break;
        }
    } while (stop == 0);
    alClose(&g_audioSynthGlobals);
}

s32 *Audiomgr_InitializeDmaState(s32 **dmaStateOutput) {
    if (g_audioDmaState.initialized == 0) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(g_audioDmaState.firstFree, (struct Window *)&g_audioDmaCacheEntries);
#else
#line 90
        g_audioDmaState.firstFree = (struct Window *)&g_audioDmaCacheEntries;
#endif
#line 91
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(g_audioDmaState.firstUsed, 0);
#else
#line 91
        g_audioDmaState.firstUsed = 0;
#endif
#line 92
        g_audioDmaState.initialized = 1U;
    }
    *dmaStateOutput = (s32 *)&g_audioDmaState;
    return &g_sound_GetSampleDmaWindowAddressEntry;
}

s32 Audiomgr_RenderAudioFrame(Work56EC8 *audioTask, u32 unused)
{
  s32 completed;
  s32 event;
  s32 value;
  void *item;
  Sound_RetireCompletedSampleWindows();
#if __SIZEOF_POINTER__ > 4
  value = osVirtualToPhysical(GUEST_PTR(((int)GUEST_GET_WORD(audioTask->owner)), void *));
#else
#line 105
  value = osVirtualToPhysical(audioTask->owner);
#endif
#line 106
#if __SIZEOF_POINTER__ > 4
  audioTask->id = (u16)g_audioSamplesPerFrame;
#else
#line 106
  audioTask->id = (u16)g_audioSamplesPerFrame;
#endif
#line 107
  SoundElement_AcquireContextLock();
#if __SIZEOF_POINTER__ > 4
  item = alAudioFrame(GUEST_GET(g_audioCommandBuffers[g_audioCommandBufferIndex], void *), &completed, GUEST_PTR(value, void *), audioTask->id);
#else
#line 108
  item = alAudioFrame(g_audioCommandBuffers[g_audioCommandBufferIndex], &completed, GUEST_PTR(value, void *), audioTask->id);
#endif
  SoundElement_ReleaseContextLock();
  if (completed != 0)
  {
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(audioTask->base, GUEST_GET(g_audioCommandBuffers[g_audioCommandBufferIndex], void *));
#else
#line 112
    audioTask->base = g_audioCommandBuffers[g_audioCommandBufferIndex];
#endif
#line 113
#if __SIZEOF_POINTER__ > 4
    audioTask->offset = (((GUEST_WORD(s32, item)) - (GUEST_WORD(s32, GUEST_GET(g_audioCommandBuffers[g_audioCommandBufferIndex], void *)))) >> 3) << 3;
#else
#line 113
    audioTask->offset = ((((s32) item) - ((s32) g_audioCommandBuffers[g_audioCommandBufferIndex])) >> 3) << 3;
#endif
#line 114
    osWritebackDCacheAll();
#if __SIZEOF_POINTER__ > 4
    Sched_SendSchedulerTask(&g_systemScheduler, audioTask->payload);
#else
    Sched_SendSchedulerTask(GUEST_WORD(int, &g_systemScheduler), GUEST_WORD(int, audioTask->payload));
#endif
    g_audioCommandBufferIndex ^= 1;
    SoundElement_UpdateContext();
    osRecvMesg(&g_audioTaskCompletionQueue, &event, 1);
#if __SIZEOF_POINTER__ > 4
    osAiSetNextBuffer(GUEST_GET(audioTask->owner, void *), audioTask->id << 2);
#else
#line 119
    osAiSetNextBuffer(audioTask->owner, audioTask->id << 2);
#endif
#line 120
    return 1;
  }
  if (completed || audioTask->id)
  {
    return 0;
  }
  else
  {
    return 0;
  }
}
