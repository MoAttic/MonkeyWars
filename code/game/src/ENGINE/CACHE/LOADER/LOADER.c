#include "n64c_guest_os.h"
#if __SIZEOF_POINTER__ > 4 && RAGE_NATIVE_SETTINGS
#include "core/n64c_completion_queue.h"
#endif
#include "COMMON/CARTRIDGEREADWORKER.H"
#include "TEXTURE/CARTRIDGE_DMA_AND_AUDIO_TIMING_VIEWS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/S1.H"
#include "COMMON/BOOT_MEMORY_AND_THREAD_BOUNDARIES.H"
#include "TYPES.H"
#include "TYPES.H"
#include "n64c_guest_os.h"
#include "RESMGR/X_PLUS.H"
#include "include_asm.h"
#include "SYSTEM/LIST.H"
#include "SYSTEM/LIST.H"

extern void osSetEventMesg(s32 event, void *queue, s32 message);


extern void osCreateThread(void *, s32, void *, void *, void *, s32);


extern char g_Cartridge_RunReadWorkerPackedAddress24;

void *Cartridge_AcquireReadRequest(CartridgeReadWorker *cartridgeReadWorker);

extern s32 osJamMesg(void *messageQueue, OSMesg message, s32 waitMode);

typedef struct Queue Queue;

extern s32 osJamMesg(void *, OSMesg, s32);


void Cartridge_StartReadWorker(CartridgeReadWorker *worker, s32 count) {
    OSMesgQueue *completionQueue;
    s32 s0;
    s32 s1;

    osCreateMesgQueue(&worker->requestQueueStorage, &worker->requestMessages, 512);
    completionQueue = &worker->completionQueueStorage;
    osCreateMesgQueue(completionQueue, &worker->completionMessage, 1);
    osSetEventMesg(8, completionQueue, 2001);
    List_InitializeIntrusive(&worker->available, 24, 28);
    List_InitializeIntrusive(&worker->pending, 24, 28);
    s1 = 0;
    s0 = 3688;
    do {
        ((struct LinkedWorldFlagsView *) ((char *)worker + s0))->flags = 0;
        List_AppendIntrusive(&worker->available, (char *)worker + s0);
        s1 += 1;
        s0 += 32;
    } while (s1 < 528);
    XPlus_FillMemory(&worker->stack, count, 0x400);
    osCreateThread(worker, count, &g_Cartridge_RunReadWorkerPackedAddress24, worker, &worker->stack[sizeof(((CartridgeReadWorker *)0)->stack)], g_cartridgeReadWorkerPriority);
    osStartThread(worker);
}

void Cartridge_ReadChunksAndWait(struct CartridgeReadWorker *cartridgeReadWorker, u32 sourceAddress, s32 byteCount, void *extra) {
    char queue[24];
    s32 queue_init;
    s32 completed;
    s32 remaining;
    s32 length;
    Chunk *chunk;

#if __SIZEOF_POINTER__ > 4
    u32 queue_pin = n64c_guest_pin(queue);
    osCreateMesgQueue(queue, (OSMesg *)&queue_init, 1);
#else
#line 65
    osCreateMesgQueue(queue, &queue_init, 1);
#endif
#line 66
    remaining = byteCount;
    do {
        chunk = Cartridge_AcquireReadRequest(cartridgeReadWorker);
        length = 0x2000;
        if (chunk == 0) {
            break;
        }
        chunk->source = sourceAddress + (byteCount - remaining);
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(chunk->destination, (char *) extra + (byteCount - remaining));
#else
#line 74
        chunk->destination = (char *) extra + (byteCount - remaining);
#endif
#line 75
        if ((u32) remaining < 8193U) {
            length = remaining;
        }
        chunk->length = length;
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(chunk->queue, queue);
#else
#line 79
        chunk->queue = queue;
#endif
#line 80
        osJamMesg(&cartridgeReadWorker->requestQueueStorage, GUEST_WORD(OSMesg, chunk), 1);
        osRecvMesg(queue, &completed, 1);
        remaining -= length;
    } while (remaining != 0);
#if __SIZEOF_POINTER__ > 4
#if RAGE_NATIVE_SETTINGS
    n64c_guest_release_queue(queue);
#endif
    n64c_guest_unpin(queue_pin);
#endif
}

void Cartridge_SubmitReadChunks(struct CartridgeReadWorker *worker, u32 source, s32 length, void *destination,
                   Queue *queue, s32 value, s32 direct) {
    s32 remaining;
    s32 chunk_length;
    Chunk *chunk;

    if (direct != 0) {
        chunk = Cartridge_AcquireReadRequest(worker);
        if (chunk != 0) {
            chunk->source = source;
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(chunk->destination, destination);
#else
#line 96
            chunk->destination = destination;
#endif
#line 97
            chunk->length = length;
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(chunk->queue, queue);
#else
#line 98
            chunk->queue = queue;
#endif
#line 99
            chunk->value = value;
            osJamMesg(&worker->requestQueueStorage, GUEST_WORD(OSMesg, chunk), 1);
        }
    } else {
        remaining = length;
        do {
            chunk = Cartridge_AcquireReadRequest(worker);
            chunk_length = 0x2000;
            if (chunk == 0) {
                break;
            }
            chunk->source = source + (length - remaining);
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(chunk->destination, (char *)destination + (length - remaining));
#else
#line 111
            chunk->destination = (char *)destination + (length - remaining);
#endif
#line 112
            if ((u32)remaining < 8193U) {
                chunk_length = remaining;
            }
            remaining -= chunk_length;
            chunk->length = chunk_length;
            if (remaining != 0) {
#if __SIZEOF_POINTER__ > 4
                GUEST_SET_WORD(chunk->queue, 0);
#else
#line 118
                chunk->queue = 0;
#endif
#line 119
                chunk->value = 0;
            } else {
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(chunk->queue, queue);
#else
#line 121
                chunk->queue = queue;
#endif
#line 122
                chunk->value = value;
            }
#if __SIZEOF_POINTER__ > 4
            osSendMesg(&worker->requestQueueStorage, GUEST_WORD(OSMesg, chunk), 1);
#else
#line 124
            osSendMesg(&worker->requestQueueStorage, GUEST_PTR(chunk, void *), 1);
#endif
#line 125
        } while ((chunk != 0) && (remaining != 0));
    }
}

#if defined(VERSION_US_REV1)
/* Phase1 source candidate; contract holds and immutable inputs in per-function JSON. */
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "TYPES.H"
#include "COMMON/CARTRIDGEREADWORKER.H"
#include "TYPES.H"
#include "n64c_guest_os.h"
/* Cartridge read thread loop: waits on the manager's request queue; a 0xBEEFDEAD message arms a
 * periodic timer that posts 0xDEADBEEF, a 0xDEADBEEF tick runs Libultra_RunDebugLinkCommands when TextLoad_IsArtsendTexturePreviewEnabled
 * reports work, and any other message is a read request whose buffer is invalidated, read from the
 * device through __osPiRawStartDma, awaited on the completion queue, flushed, acknowledged to its reply
 * queue when one is given and finally retired through Cartridge_ReleaseReadRequest. */





extern void osSetTimer(void *, u64, u64, void *, void *);
extern int TextLoad_IsArtsendTexturePreviewEnabled(void);
extern void Libultra_RunDebugLinkCommands(void);
extern void osWritebackDCache(void *, s32);
extern s32 __osPiRawStartDma(s32, u32, void *, u32);
extern void osInvalDCache(void *, s32);
extern void Cartridge_ReleaseReadRequest(s32, CartridgeReadRequest *);



#if __SIZEOF_POINTER__ > 4
void Cartridge_RunReadWorkerRev1(struct CartridgeReadWorker *worker) {
    struct OSTimer_s timer;
    struct CartridgeReadRequest *request;
    OSMesg msg;
    OSMesg done;

    for (;;) {
        osRecvMesg(&worker->requestQueueStorage, &msg, 1);
        if (msg == 0xBEEFDEADu) {
            osSetTimer(&timer, 0, 3750000, &worker->requestQueueStorage, (void *)0xDEADBEEFu);
        } else if (msg == 0xDEADBEEFu) {
            if (TextLoad_IsArtsendTexturePreviewEnabled() != 0) {
                Libultra_RunDebugLinkCommands();
            }
        } else {
            request = GUEST_PTR(msg, struct CartridgeReadRequest *);
            osWritebackDCache(GUEST_GET(request->buffer, void *), request->size);
            __osPiRawStartDma(0, request->devAddr, GUEST_GET(request->buffer, void *), request->size);
            osRecvMesg(&worker->completionQueueStorage, &done, 1);
            osInvalDCache(GUEST_GET(request->buffer, void *), request->size);
            if (GUEST_GET_WORD(request->replyQueue) != 0) {
                osSendMesg(GUEST_GET(request->replyQueue, struct OSMesgQueue *), (OSMesg)GUEST_GET_WORD(request->replyMsg), 1);
            }
            Cartridge_ReleaseReadRequest(GUEST_WORD(s32, worker), request);
        }
    }
}
#else
#line 156
void Cartridge_RunReadWorkerRev1(s32 cartridgeReadWorker) {
    struct OSTimer_s timer;
    struct CartridgeReadRequest *request;
    void *done;

    for (;;) {
        osRecvMesg(&((struct CartridgeReadWorker *)(cartridgeReadWorker))->requestQueueStorage, &request, 1);
        if (request == (struct CartridgeReadRequest *)0xBEEFDEAD) {
            osSetTimer(&timer, 0, 3750000, &((struct CartridgeReadWorker *)(cartridgeReadWorker))->requestQueueStorage, (void *)0xDEADBEEF);
        } else if (request == (struct CartridgeReadRequest *)0xDEADBEEF) {
            if (TextLoad_IsArtsendTexturePreviewEnabled() != 0) {
                Libultra_RunDebugLinkCommands();
            }
        } else {
            osWritebackDCache(request->buffer, request->size);
            __osPiRawStartDma(0, request->devAddr, request->buffer, request->size);
            osRecvMesg(&((struct CartridgeReadWorker *)(cartridgeReadWorker))->completionQueueStorage, &done, 1);
            osInvalDCache(request->buffer, request->size);
            if (request->replyQueue != 0) {
                osSendMesg(request->replyQueue, request->replyMsg, 1);
            }
            Cartridge_ReleaseReadRequest(cartridgeReadWorker, request);
        }
    }
}
#endif
#line 180
#endif

#if !(defined(VERSION_US_REV1))
/* Receives read requests, transfers and acknowledges each one. The timer-message
 * handling belongs to the separate US-rev1 routine, which this item does not contain. */

extern void osWritebackDCache(void *, s32);
extern s32 __osPiRawStartDma(s32, u32, void *, u32);
extern void osInvalDCache(void *, s32);
extern void Cartridge_ReleaseReadRequest(s32, CartridgeReadRequest *);

void Cartridge_RunReadWorker(CartridgeReadWorker *worker) {
    CartridgeReadRequest *request;
    void *done;

    for (;;) {
        osRecvMesg(&worker->requestQueueStorage, &request, 1);
        osWritebackDCache(request->buffer, request->size);
        __osPiRawStartDma(0, request->devAddr, request->buffer, request->size);
        osRecvMesg(&worker->completionQueueStorage, &done, 1);
        osInvalDCache(request->buffer, request->size);
        if (request->replyQueue != 0) {
            osSendMesg(request->replyQueue, request->replyMsg, 1);
        }
        Cartridge_ReleaseReadRequest(worker, request);
    }
}
#endif

void *Cartridge_AcquireReadRequest(CartridgeReadWorker *cartridgeReadWorker) {
    u32 mask;
    void *head;

    mask = __osDisableInt();
#if __SIZEOF_POINTER__ > 4
    head = GUEST_GET(cartridgeReadWorker->available.head, void *);
#else
#line 215
    head = cartridgeReadWorker->available.head;
#endif
#line 216
    if (head != 0) {
        List_RemoveIntrusive(&cartridgeReadWorker->available, head);
        ((CartridgeReadRequest *)head)->active = 1;
        List_PrependIntrusive(&cartridgeReadWorker->pending, head);
    }
    __osRestoreInt(mask);
    return head;
}







void Cartridge_ReleaseReadRequest(s32 worker, CartridgeReadRequest *request) {
    u32 mask;

    mask = __osDisableInt();
#if __SIZEOF_POINTER__ > 4
    List_RemoveIntrusive(&(GUEST_PTR(worker, CartridgeReadWorker *))->pending, request);
    request->active = 0;
    List_PrependIntrusive(&(GUEST_PTR(worker, CartridgeReadWorker *))->available, request);
#else
#line 235
    List_RemoveIntrusive(&((CartridgeReadWorker *)worker)->pending, request);
    request->active = 0;
    List_PrependIntrusive(&((CartridgeReadWorker *)worker)->available, request);
#endif
#line 238
    __osRestoreInt(mask);
}

#if defined(VERSION_US)
unsigned int func_80256688_de_padding_57288[2] = {
    0x00000000, 0x0278320C,
};
#endif

#if defined(VERSION_EU_X)
unsigned int func_802566E8_de_padding_572D8[2] = {
    0x24050001, 0x8E442B48,
};
#endif

#if defined(VERSION_EU)
unsigned int func_802566E8_de_padding_572A8[2] = {
    0x12A00005, 0x00000000,
};
#endif

