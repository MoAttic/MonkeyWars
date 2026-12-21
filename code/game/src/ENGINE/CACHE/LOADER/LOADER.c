#include <stddef.h>
#include "n64c_guest_os.h"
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


void *Cartridge_AcquireReadRequest(CartridgeReadWorker *cartridgeReadWorker);

extern s32 osJamMesg(void *messageQueue, OSMesg message, s32 waitMode);

typedef struct Queue Queue;

extern s32 osJamMesg(void *, OSMesg, s32);


extern s32 osPiRawStartDma(s32, u32, void *, u32);
extern void Cartridge_ReleaseReadRequest(CartridgeReadWorker *, CartridgeReadRequest *);

/* One read request of the cartridge read worker, run as a native task step. The device read completes inside
 * osPiRawStartDma and its completion message is already on the completion queue, so the step never blocks and the
 * worker needs no thread and no stack. */
static void Cartridge_ReadWorkerStep(void *message, unsigned guest_word, void *arg) {
    CartridgeReadWorker *worker = arg;
    CartridgeReadRequest *request;
    OSMesg done;

    (void)guest_word;
    request = message;
    osPiRawStartDma(0, request->devAddr, ((void *)(request->buffer)), request->size);
    osRecvMesg(&worker->completionQueueStorage, &done, 1);
    if (((uintptr_t)(request->replyQueue)) != 0) {
        osSendMesg(((struct OSMesgQueue *)(request->replyQueue)), (OSMesg)((uintptr_t)(request->replyMsg)), 1);
    }
    Cartridge_ReleaseReadRequest(worker, request);
}

void Cartridge_StartReadWorker(CartridgeReadWorker *worker, s32 count) {
    OSMesgQueue *completionQueue;


    osCreateMesgQueue(&worker->requestQueueStorage, worker->requestMessages, 512);
    completionQueue = &worker->completionQueueStorage;
    osCreateMesgQueue(completionQueue, &worker->completionMessage, 1);
    osSetEventMesg(8, completionQueue, 2001);
    const int prev = offsetof(CartridgeReadRequest, prev);
    const int next = offsetof(CartridgeReadRequest, next);
    List_InitializeIntrusive(&worker->available, prev, next);
    List_InitializeIntrusive(&worker->pending, prev, next);
    for (size_t i = 0; i < sizeof worker->requests / sizeof worker->requests[0]; ++i) {
        worker->requests[i].active = 0;
        List_AppendIntrusive(&worker->available, &worker->requests[i]);
    }
    XPlus_FillMemory(&worker->stack, count, 0x400);
    Sys_TaskCreate(worker, count, g_cartridgeReadWorkerPriority, &worker->requestQueueStorage, Cartridge_ReadWorkerStep, worker);
    osStartThread(worker);
}

void Cartridge_ReadChunksAndWait(struct CartridgeReadWorker *cartridgeReadWorker, u32 sourceAddress, s32 byteCount, void *extra) {
    OSMesgQueue queue[1];
    OSMesg queue_init, completed;
    s32 remaining;
    s32 length;
    CartridgeReadRequest *chunk;

    if (Sys_TaskActive()) {
        /* A native task step never blocks, and the read worker is itself a task that cannot run inside a step. The device
         * read completes inside osPiRawStartDma, so the step reads each chunk itself, as the worker's step does. */
        OSMesg done;

        remaining = byteCount;
        do {
            length = remaining < 8193 ? remaining : 0x2000;
            osPiRawStartDma(0, sourceAddress + (byteCount - remaining), (char *)extra + (byteCount - remaining), length);
            osRecvMesg(&cartridgeReadWorker->completionQueueStorage, &done, 1);
            remaining -= length;
        } while (remaining != 0);
        return;
    }

    osCreateMesgQueue(queue, (OSMesg *)&queue_init, 1);
#line 66
    remaining = byteCount;
    do {
        chunk = Cartridge_AcquireReadRequest(cartridgeReadWorker);
        length = 0x2000;
        if (chunk == 0) {
            break;
        }
        chunk->devAddr = sourceAddress + (byteCount - remaining);
        ((chunk->buffer) = ((char *) extra + (byteCount - remaining)));
#line 75
        if ((u32) remaining < 8193U) {
            length = remaining;
        }
        chunk->size = length;
        chunk->replyQueue = queue;
        chunk->replyMsg = NULL;
#line 80
        osJamMesg(&cartridgeReadWorker->requestQueueStorage, ((OSMesg)(chunk)), 1);
        osRecvMesg(queue, &completed, 1);
        remaining -= length;
    } while (remaining != 0);
}

void Cartridge_SubmitReadChunks(struct CartridgeReadWorker *worker, u32 source, s32 length, void *destination,
                   Queue *queue, uintptr_t value, s32 direct) {
    s32 remaining;
    s32 chunk_length;
    CartridgeReadRequest *chunk;

    if (direct != 0) {
        chunk = Cartridge_AcquireReadRequest(worker);
        if (chunk != 0) {
            chunk->devAddr = source;
            ((chunk->buffer) = (destination));
#line 97
            chunk->size = length;
            ((chunk->replyQueue) = (queue));
#line 99
            chunk->replyMsg = (void *)(uintptr_t)value;
            osJamMesg(&worker->requestQueueStorage, ((OSMesg)(chunk)), 1);
        }
    } else {
        remaining = length;
        do {
            chunk = Cartridge_AcquireReadRequest(worker);
            chunk_length = 0x2000;
            if (chunk == 0) {
                break;
            }
            chunk->devAddr = source + (length - remaining);
            ((chunk->buffer) = ((char *)destination + (length - remaining)));
#line 112
            if ((u32)remaining < 8193U) {
                chunk_length = remaining;
            }
            remaining -= chunk_length;
            chunk->size = chunk_length;
            if (remaining != 0) {
                ((chunk->replyQueue) = (void *)(0));
#line 119
                chunk->replyMsg = 0;
            } else {
                ((chunk->replyQueue) = (queue));
#line 122
                chunk->replyMsg = (void *)(uintptr_t)value;
            }
            osSendMesg(&worker->requestQueueStorage, ((OSMesg)(chunk)), 1);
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
/* Cartridge read thread loop: waits on the manager's request queue; every message is a read request that is
 * read from the device through osPiRawStartDma, awaited on the completion queue, acknowledged to its reply
 * queue when one is given and finally retired through Cartridge_ReleaseReadRequest. */





extern s32 osPiRawStartDma(s32, u32, void *, u32);
extern void Cartridge_ReleaseReadRequest(CartridgeReadWorker *, CartridgeReadRequest *);



void Cartridge_RunReadWorkerRev1(struct CartridgeReadWorker *worker) {
    struct CartridgeReadRequest *request;
    OSMesg msg;
    OSMesg done;

    for (;;) {
        osRecvMesg(&worker->requestQueueStorage, &msg, 1);
        request = ((struct CartridgeReadRequest *)(msg));
        osPiRawStartDma(0, request->devAddr, ((void *)(request->buffer)), request->size);
        osRecvMesg(&worker->completionQueueStorage, &done, 1);
        if (((uintptr_t)(request->replyQueue)) != 0) {
            osSendMesg(((struct OSMesgQueue *)(request->replyQueue)), (OSMesg)((uintptr_t)(request->replyMsg)), 1);
        }
        Cartridge_ReleaseReadRequest(worker, request);
    }
}
#line 180
#endif

#if !(defined(VERSION_US_REV1))
/* Receives read requests, transfers and acknowledges each one. The timer-message
 * handling belongs to the separate US-rev1 routine, which this item does not contain. */

extern s32 osPiRawStartDma(s32, u32, void *, u32);
extern void Cartridge_ReleaseReadRequest(CartridgeReadWorker *, CartridgeReadRequest *);

void Cartridge_RunReadWorker(CartridgeReadWorker *worker) {
    CartridgeReadRequest *request;
    void *done;

    for (;;) {
        osRecvMesg(&worker->requestQueueStorage, &request, 1);
        osPiRawStartDma(0, request->devAddr, request->buffer, request->size);
        osRecvMesg(&worker->completionQueueStorage, &done, 1);
        if (request->replyQueue != 0) {
            osSendMesg(request->replyQueue, request->replyMsg, 1);
        }
        Cartridge_ReleaseReadRequest(worker, request);
    }
}
#endif

void *Cartridge_AcquireReadRequest(CartridgeReadWorker *cartridgeReadWorker) {
    void *head;

    head = ((void *)(cartridgeReadWorker->available.head));
#line 216
    if (head != 0) {
        List_RemoveIntrusive(&cartridgeReadWorker->available, head);
        ((CartridgeReadRequest *)head)->active = 1;
        List_PrependIntrusive(&cartridgeReadWorker->pending, head);
    }
    return head;
}







void Cartridge_ReleaseReadRequest(CartridgeReadWorker * worker, CartridgeReadRequest *request) {

    List_RemoveIntrusive(&worker->pending, request);
    request->active = 0;
    List_PrependIntrusive(&worker->available, request);
#line 238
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

