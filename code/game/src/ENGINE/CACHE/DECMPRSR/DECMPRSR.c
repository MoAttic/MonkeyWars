#include "n64c_guest_os.h"
#if __SIZEOF_POINTER__ > 4
#include "core/n64c_completion_queue.h"
#endif
#include "include_asm.h"
#include "COMMON/BOOT_MEMORY_AND_THREAD_BOUNDARIES.H"
#include "COMMON/MANAGER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/ENTRYRECAT18V3.H"
#include "TEXTURE/CACHE_RECYCLELOADREQUEST.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "TYPES.H"
#include "n64c_guest_os.h"
#include "RESMGR/X_PLUS.H"

extern void osCreateThread(void *, s32, void *, void *, void *, s32);

/* One request of the resource load worker, run as a native task step. The request's decoder runs, then the request is
 * posted to its reply queue. A step never blocks, so the worker needs no thread and no stack. */
/* The requests whose decoder asked to be run again, each waiting for a read to land. The decoder of one level load is run
 * at a time, so a few places are enough. A place holds the message exactly as the step got it. */
#define PARKED_LOADS 8
static OSMesg s_parkedLoad[PARKED_LOADS];
static int s_parkedLoadCount;
static ResourceLoadWorker *s_parkedWorker;

/* Run the parked requests again: each goes back on its worker's queue, in the order it was parked. Called when a read has
 * landed, by the completion worker. A request the queue has no room for stays parked. */
void Cache_ResumeParkedLoads(void) {
    int kept = 0;
    int i;
    for (i = 0; i < s_parkedLoadCount; i++) {
        if (osSendMesg(&s_parkedWorker->requests, s_parkedLoad[i], 0) != 0)
            s_parkedLoad[kept++] = s_parkedLoad[i];
    }
    s_parkedLoadCount = kept;
}

static void Cache_ResourceLoadStep(void *message, unsigned guest_word, void *arg) {
    ResourceLoadWorker *worker = arg;
    ResourceRequest *request;
    extern s32 g_gameFrameCounter;

#if __SIZEOF_POINTER__ > 4
    (void)message;
    request = GUEST_PTR(guest_word, ResourceRequest *);
    worker->timestamp = g_gameFrameCounter;
    GUEST_GET_CB(request->dispatch, void (*)(s32, ResourceRequest *))(request->argument, request);
    if (n64c_native_task_take_restart() && s_parkedLoadCount < PARKED_LOADS) {
        /* The decoder issued the reads it needs and returned. It runs again when one lands. */
        s_parkedWorker = worker;
        s_parkedLoad[s_parkedLoadCount++] = guest_word;
        return;
    }
    osSendMesg(GUEST_GET(request->replyQueue, OSMesgQueue *), GUEST_WORD(OSMesg, request), 1);
#else
    (void)guest_word;
    request = (ResourceRequest *)message;
    worker->timestamp = g_gameFrameCounter;
    request->dispatch(request->argument, request);
    if (n64c_native_task_take_restart() && s_parkedLoadCount < PARKED_LOADS) {
        s_parkedWorker = worker;
        s_parkedLoad[s_parkedLoadCount++] = message;
        return;
    }
    osSendMesg(request->replyQueue, request, 1);
#endif
}

void Cache_StartResourceLoadWorker(ResourceLoadWorker *worker, s32 id) {
    osCreateMesgQueue(&worker->requests, worker->messages, 128);
    XPlus_FillMemory(worker->stack, id, 0x1000);
    n64c_native_task_create(worker, id, g_resourceLoadIdlePriority, &worker->requests, Cache_ResourceLoadStep, worker);
    osStartThread(worker);
}

extern s32 osSetThreadPri(void *, s32);
#if __SIZEOF_POINTER__ > 4
extern s32 osJamMesg(OSMesgQueue *queue, OSMesg message, s32 block);
#else
#line 26
extern s32 osJamMesg(OSMesgQueue *queue, void *message, s32 block);
#endif
#line 27







s32 Cache_SubmitResourceLoadAndWait(ResourceLoadWorker *worker, ResourceLoadRequest *message) {
    OSMesgQueue completionQueue;
    s32 replyMessageStorage;
    void *completedRequest;
    s32 busyPriority;

#if __SIZEOF_POINTER__ > 4
    u32 qpin = n64c_guest_pin(&completionQueue);
#endif
    osCreateMesgQueue(&completionQueue, &replyMessageStorage, 1);
    busyPriority = g_resourceLoadBusyPriority;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(message->replyQueue, &completionQueue);
#else
#line 42
    message->replyQueue = &completionQueue;
#endif
#line 43
    g_resourceLoadPriorityBoost = 2;
    osSetThreadPri(worker, busyPriority);
#if __SIZEOF_POINTER__ > 4
    osJamMesg(&worker->requests, GUEST_WORD(OSMesg, message), 1);
#else
#line 45
    osJamMesg(&worker->requests, message, 1);
#endif
#line 46
#if __SIZEOF_POINTER__ > 4
    { OSMesg completedMsg; osRecvMesg(&completionQueue, &completedMsg, 1); completedRequest = GUEST_PTR(completedMsg, void *); (void)completedRequest; }
    n64c_guest_release_queue(&completionQueue);
    n64c_guest_unpin(qpin);
#else
#line 46
    osRecvMesg(&completionQueue, &completedRequest, 1);
#endif
#line 47
    return 1;
}

s32 Cache_TrySubmitResourceLoad(ResourceLoadWorker *worker, ResourceRequest *request, void *replyQueue) {
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(request->replyQueue, replyQueue);
#else
#line 51
    request->replyQueue = replyQueue;
#endif
#line 52
#if __SIZEOF_POINTER__ > 4
    return ~osSendMesg(&worker->requests, GUEST_WORD(OSMesg, request), 0) != 0;
#else
#line 52
    return ~osSendMesg(&worker->requests, request, 0) != 0;
#endif
#line 53
}






s32 Cache_WaitForResourceLoads(ResourceLoadWorker *resourceLoadWorker) {
    if (resourceLoadWorker->requests.validCount != 0) {
        do {
            osSetThreadPri(resourceLoadWorker, g_resourceLoadBusyPriority);
        } while (resourceLoadWorker->requests.validCount != 0);
    }
    return osSetThreadPri(resourceLoadWorker, g_resourceLoadIdlePriority);
}

#if defined(VERSION_US)
void Cache_RunResourceLoadWorkerUs(ResourceLoadWorker *worker)
{
    ResourceRequest *request;
    extern s32 g_gameFrameCounter;

    for (;;) {
        osRecvMesg(&worker->requests, (void **)&request, 1);
        worker->timestamp = g_gameFrameCounter;
        request->dispatch(request->argument, request);
        osSendMesg(request->replyQueue, request, 1);
    }
}
#endif

#if defined(VERSION_EU)
void Cache_RunResourceLoadWorkerEu(ResourceLoadWorker *worker)
{
    ResourceRequest *request;
    extern s32 g_gameFrameCounter;

    for (;;) {
        osRecvMesg(&worker->requests, (void **)&request, 1);
        worker->timestamp = g_gameFrameCounter;
        request->dispatch(request->argument, request);
        osSendMesg(request->replyQueue, request, 1);
    }
}
#endif

#if defined(VERSION_DE)
void Cache_RunResourceLoadWorkerDe(ResourceLoadWorker *worker)
{
    ResourceRequest *request;
    extern s32 g_gameFrameCounter;

    for (;;) {
        osRecvMesg(&worker->requests, (void **)&request, 1);
        worker->timestamp = g_gameFrameCounter;
        request->dispatch(request->argument, request);
        osSendMesg(request->replyQueue, request, 1);
    }
}
#endif

#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
void Cache_RunResourceLoadWorkerEuX(ResourceLoadWorker *worker)
{
    ResourceRequest *request;
    extern s32 g_gameFrameCounter;

    for (;;) {
#if __SIZEOF_POINTER__ > 4
        OSMesg msg;
        osRecvMesg(&worker->requests, &msg, 1);
        request = GUEST_PTR(msg, ResourceRequest *);
        worker->timestamp = g_gameFrameCounter;
        GUEST_GET_CB(request->dispatch, void (*)(s32, ResourceRequest *))(request->argument, request);
        osSendMesg(GUEST_GET(request->replyQueue, OSMesgQueue *), GUEST_WORD(OSMesg, request), 1);
#else
#line 121
        osRecvMesg(&worker->requests, (void **)&request, 1);
        worker->timestamp = g_gameFrameCounter;
        request->dispatch(request->argument, request);
        osSendMesg(request->replyQueue, request, 1);
#endif
#line 125
    }
}
#endif
