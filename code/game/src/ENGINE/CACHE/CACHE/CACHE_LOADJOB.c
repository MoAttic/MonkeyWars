/**
 * @module Resource load jobs and the completion queue of the resource cache.
 *
 * A read is one Sys_Jobs job that copies a span of a mapped pack section. A finished read is queued for the
 * simulation thread, where the request is decoded and finalized, so the heap, the request lists and every decoder stay
 * on one thread.
 */
#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>

#include "motech/status.h"
#include "PORT/GAME_FAIL.H"
#include "PORT/LOAD_SOURCE.H"
#include "qcommon/com_threads.h"
#include "SCENE/LEVEL_SECTIONS.H"
#include "sys/sys_jobs.h"
#include "TYPES.H"

extern ResourceLoadRequest *Cache_FinalizeResourceLoad(s32 unused, ResourceLoadRequest *request, s32 dropReference);
extern void Cache_AcknowledgeResourceSlotRelease(s32 unused, s32 request);

enum {
    CACHE_LOAD_JOBS = 528,
    CACHE_COMPLETION_SLOTS = 1024,
    CACHE_SLOT_MESSAGE_LIMIT = 2
};

static const uint32_t CACHE_REQUEST_FLAG_READING = 2U;
static const uint32_t CACHE_REQUEST_FLAG_FINALIZE = 4U;
static const uint32_t CACHE_REQUEST_FLAG_DECODE = 8U;

typedef struct CacheLoadJob {
    uint32_t source;
    uint32_t bytes;
    void *destination;
    ResourceLoadRequest *request;
    int status;
    bool inUse;
    _Atomic(struct CacheLoadJob *) next;
} CacheLoadJob;

static CacheLoadJob s_jobs[CACHE_LOAD_JOBS];
static _Atomic(CacheLoadJob *) s_finished;
static Sys_JobFence s_fence;
static Sys_Jobs *s_pool;
static uintptr_t s_completions[CACHE_COMPLETION_SLOTS];
static size_t s_completionHead;
static size_t s_completionCount;

/**
 * Takes a free job slot. The slot table is touched by the simulation thread only.
 * @return A cleared job slot, never null.
 */
static CacheLoadJob *takeJob(void) {
    for (size_t i = 0; i < CACHE_LOAD_JOBS; i++) {
        if (!s_jobs[i].inUse) {
            s_jobs[i] = (CacheLoadJob){.inUse = true};
            return &s_jobs[i];
        }
    }
    G_Fatal("resource load jobs exhausted: %d reads are in flight", CACHE_LOAD_JOBS);
}

/**
 * Worker body of one read. Pushes the finished job on the lock free stack the simulation thread drains.
 * @param context The CacheLoadJob to run.
 */
static void runJob(void *context) {
    CacheLoadJob *job = context;
    job->status = Cache_SourceRead(job->source, job->bytes, job->destination);
    CacheLoadJob *head = atomic_load_explicit(&s_finished, memory_order_relaxed);
    do {
        atomic_store_explicit(&job->next, head, memory_order_relaxed);
    } while (!atomic_compare_exchange_weak_explicit(&s_finished, &head, job, memory_order_release,
                                                    memory_order_relaxed));
}

/**
 * Binds the load queue to the shared worker pool.
 * @return MOTECH_OK on success or MOTECH_ERR_CONTRACT when the pool is absent.
 */
int Cache_LoadStart(void) {
    s_pool = Com_ThreadsJobs();
    if (s_pool == NULL) {
        return MOTECH_ERR_CONTRACT;
    }
    return MOTECH_OK;
}

/**
 * Waits for every running load job, handles every completion and releases the queue.
 */
void Cache_LoadStop(void) {
    Cache_WaitForResourceLoads();
    s_pool = NULL;
}

/**
 * Reads a span of a mapped section on the calling thread. A failed read is fatal.
 * @param source Resource address of the first byte.
 * @param bytes Number of bytes to read.
 * @param destination Buffer of at least bytes bytes.
 */
void Cache_ReadSource(uint32_t source, uint32_t bytes, void *destination) {
    const int status = Cache_SourceRead(source, bytes, destination);
    if (status != MOTECH_OK) {
        G_Fatal("read of %u bytes at resource 0x%x failed with status %d", bytes, source, status);
    }
}

/**
 * Starts the read of a span as one Sys_Jobs job. The request completes in Cache_PumpLoads.
 * @param source Resource address of the first byte.
 * @param bytes Number of bytes to read.
 * @param destination Buffer that stays valid until the completion.
 * @param request Load request that receives the completion.
 */
void Cache_ReadSourceAsync(uint32_t source, uint32_t bytes, void *destination, ResourceLoadRequest *request) {
    if (s_pool == NULL) {
        G_Fatal("asynchronous read of resource 0x%x before the load queue started", source);
    }
    CacheLoadJob *job = takeJob();
    job->source = source;
    job->bytes = bytes;
    job->destination = destination;
    job->request = request;
    Sys_JobsSubmitOrRun(s_pool, runJob, job, &s_fence);
}

/**
 * Queues one completion message for the simulation thread.
 * @param message Slot release number below 2, otherwise a ResourceLoadRequest pointer.
 */
void Cache_PostCompletion(uintptr_t message) {
    if (s_completionCount == CACHE_COMPLETION_SLOTS) {
        G_Fatal("resource completion queue is full at %d messages", CACHE_COMPLETION_SLOTS);
    }
    s_completions[(s_completionHead + s_completionCount) % CACHE_COMPLETION_SLOTS] = message;
    s_completionCount++;
}

/**
 * Runs the decoder of a request on the calling thread.
 * @param request Load request whose tag holds a CacheDecodeFn.
 */
void Cache_RunDecoder(ResourceLoadRequest *request) {
    CacheDecodeFn decode = (CacheDecodeFn)request->tag;
    if (decode == NULL) {
        G_Fatal("load request 0x%x names no decoder", (unsigned)request->key);
    }
    decode(request->owner, request);
}

/**
 * Handles one completion message: a slot release, or a request whose read or decode finished.
 * @param message Slot release number below 2, otherwise a ResourceLoadRequest pointer.
 */
static void complete(uintptr_t message) {
    if (message < CACHE_SLOT_MESSAGE_LIMIT) {
        Cache_AcknowledgeResourceSlotRelease(0, (s32)message);
        return;
    }
    ResourceLoadRequest *request = (ResourceLoadRequest *)message;
    request->flags = (s32)((uint32_t)request->flags & ~CACHE_REQUEST_FLAG_READING);
    if ((uint32_t)request->flags & CACHE_REQUEST_FLAG_DECODE) {
        request->flags = (s32)((uint32_t)request->flags & ~CACHE_REQUEST_FLAG_DECODE);
        Cache_RunDecoder(request);
    }
    request->flags = (s32)((uint32_t)request->flags & ~CACHE_REQUEST_FLAG_FINALIZE);
    Cache_FinalizeResourceLoad(0, request, 1);
}

/**
 * Moves every finished read to the completion queue in the order the reads were started.
 */
static void collectFinished(void) {
    CacheLoadJob *stack = atomic_exchange_explicit(&s_finished, NULL, memory_order_acquire);
    CacheLoadJob *ordered = NULL;
    while (stack != NULL) {
        CacheLoadJob *next = atomic_load_explicit(&stack->next, memory_order_relaxed);
        atomic_store_explicit(&stack->next, ordered, memory_order_relaxed);
        ordered = stack;
        stack = next;
    }
    while (ordered != NULL) {
        CacheLoadJob *next = atomic_load_explicit(&ordered->next, memory_order_relaxed);
        if (ordered->status != MOTECH_OK) {
            G_Fatal("read of %u bytes at resource 0x%x failed with status %d", ordered->bytes, ordered->source,
                    ordered->status);
        }
        Cache_PostCompletion((uintptr_t)ordered->request);
        ordered->inUse = false;
        ordered = next;
    }
}

/**
 * Handles every finished read and every queued completion message on the simulation thread.
 */
void Cache_PumpLoads(void) {
    collectFinished();
    while (s_completionCount != 0) {
        const uintptr_t message = s_completions[s_completionHead];
        s_completionHead = (s_completionHead + 1) % CACHE_COMPLETION_SLOTS;
        s_completionCount--;
        complete(message);
        collectFinished();
    }
}

/**
 * Blocks until every started read has finished and its completion is handled.
 */
void Cache_WaitForResourceLoads(void) {
    if (s_pool != NULL) {
        Sys_JobsWait(s_pool, &s_fence);
    }
    Cache_PumpLoads();
}
