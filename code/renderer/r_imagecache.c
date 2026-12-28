/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "renderer/r_imagecache.h"
#include "qcommon/com_hash.h"
#include "sys/sys_thread.h"
#include <stdlib.h>
#include <string.h>

/* The cache is an open addressing table of entries by the FNV-1a 64 hash of the request bytes, under one mutex the
 * asker and the decode jobs share. An entry is PENDING while its job runs, READY with a picture until an ask takes it,
 * and FAILED for good. A taken entry leaves a tombstone so probes run past it, and the table rebuilds when live entries
 * and tombstones fill three quarters of it. */

enum { SLOT_EMPTY, SLOT_TOMB, SLOT_PENDING, SLOT_READY, SLOT_FAILED };
enum { FIRST_SLOTS = 64 };

typedef struct {
    uint64_t key;
    unsigned char state;
    R_DecodedImage image;
} Entry;

struct R_ImageCache {
    Sys_Jobs *jobs;
    R_ImageDecodeFn decode;
    void *context;
    Sys_Mutex *mutex;
    Sys_JobFence fence;
    Entry *slots;
    size_t capacity, used; /* used counts live entries and tombstones */
    R_ImageCacheStats stats;
};

typedef struct {
    R_ImageCache *cache;
    uint64_t key;
    size_t size;
    unsigned char input[];
} DecodeJob;

/**
 * Hashes a request's bytes.
 *
 * @param parts The request's parts.
 * @param count The parts.
 * @param total Receives the joined size.
 * @param key Receives the FNV-1a 64 hash of the joined bytes, mixed with their size.
 * @return False for a missing part, a part with bytes and no pointer, or a joined size past size_t.
 */
static bool hash_parts(const R_ImagePart *parts, size_t count, size_t *total, uint64_t *key) {
    if (count && !parts)
        return false;
    size_t size = 0;
    for (size_t p = 0; p < count; ++p) {
        const bool missing = parts[p].size && !parts[p].bytes;
        if (missing || parts[p].size > SIZE_MAX - size)
            return false;
        size += parts[p].size;
    }
    uint64_t hash = COM_FNV64_OFFSET;
    for (size_t p = 0; p < count; ++p)
        hash = Com_Fnv64Bytes(hash, parts[p].bytes, parts[p].size);
    *total = size;
    *key = hash ^ ((uint64_t)size * UINT64_C(0x9E3779B97F4A7C15));
    return true;
}

/**
 * Finds a key's entry, or the slot to put it in. The caller holds the mutex.
 *
 * @param cache The cache.
 * @param key The request's hash.
 * @param found Receives whether the slot holds the key.
 * @return The slot.
 */
static Entry *probe(R_ImageCache *cache, uint64_t key, bool *found) {
    const size_t mask = cache->capacity - 1;
    Entry *tomb = NULL;
    for (size_t i = (size_t)(key ^ key >> 29u) & mask;; i = (i + 1) & mask) {
        Entry *slot = &cache->slots[i];
        if (slot->state == SLOT_EMPTY) {
            *found = false;
            return tomb ? tomb : slot;
        }
        if (slot->state == SLOT_TOMB) {
            if (!tomb)
                tomb = slot;
        } else if (slot->key == key) {
            *found = true;
            return slot;
        }
    }
}

/**
 * Rebuilds the table at twice its size, or at its size to clear tombstones. The caller holds the mutex.
 *
 * @param cache The cache.
 * @return False when memory ran out; the table is unchanged then.
 */
static bool rebuild(R_ImageCache *cache) {
    size_t live = 0;
    for (size_t i = 0; i < cache->capacity; ++i)
        live += cache->slots[i].state >= SLOT_PENDING;
    const size_t capacity = live * 2 >= cache->capacity / 2 ? cache->capacity * 2 : cache->capacity;
    if (capacity == 0 || capacity < cache->capacity)
        return false;
    Entry *slots = calloc(capacity, sizeof *slots);
    if (!slots)
        return false;
    Entry *old = cache->slots;
    const size_t old_capacity = cache->capacity;
    cache->slots = slots;
    cache->capacity = capacity;
    cache->used = live;
    for (size_t i = 0; i < old_capacity; ++i) {
        if (old[i].state < SLOT_PENDING)
            continue;
        bool found;
        *probe(cache, old[i].key, &found) = old[i];
    }
    free(old);
    return true;
}

/**
 * Starts a cache.
 *
 * @param jobs The pool decodes run on, NULL to decode on the asker.
 * @param decode The decoder.
 * @param context Passed to the decoder.
 * @return The cache, or NULL for a missing decoder or no memory.
 */
R_ImageCache *R_ImageCacheCreate(Sys_Jobs *jobs, R_ImageDecodeFn decode, void *context) {
    if (!decode)
        return NULL;
    R_ImageCache *cache = calloc(1, sizeof *cache);
    if (!cache)
        return NULL;
    cache->jobs = jobs;
    cache->decode = decode;
    cache->context = context;
    cache->capacity = FIRST_SLOTS;
    cache->slots = calloc(cache->capacity, sizeof *cache->slots);
    cache->mutex = Sys_MutexCreate();
    if (!cache->slots || !cache->mutex) {
        Sys_MutexDestroy(cache->mutex);
        free(cache->slots);
        free(cache);
        return NULL;
    }
    return cache;
}

/**
 * Waits for a cache's decodes and frees it with every picture it still holds.
 *
 * @param cache The cache, may be NULL.
 */
void R_ImageCacheDestroy(R_ImageCache *cache) {
    if (!cache)
        return;
    R_ImageCacheWait(cache);
    for (size_t i = 0; i < cache->capacity; ++i)
        if (cache->slots[i].state == SLOT_READY)
            free(cache->slots[i].image.rgba);
    Sys_MutexDestroy(cache->mutex);
    free(cache->slots);
    free(cache);
}

/**
 * Records a decode's outcome. The caller holds the mutex.
 *
 * @param cache The cache.
 * @param key The request's hash.
 * @param ok Whether the decoder made a picture.
 * @param image The picture when ok.
 */
static void settle_locked(R_ImageCache *cache, uint64_t key, bool ok, R_DecodedImage image) {
    bool found;
    Entry *entry = probe(cache, key, &found);
    if (ok)
        cache->stats.decoded++;
    else
        cache->stats.failed++;
    if (!found || entry->state != SLOT_PENDING) {
        free(ok ? image.rgba : NULL);
        return;
    }
    entry->state = ok ? SLOT_READY : SLOT_FAILED;
    entry->image = ok ? image : (R_DecodedImage){0};
}

/**
 * Decodes one request on a worker and settles its entry.
 *
 * @param context The DecodeJob, freed here.
 */
static void decode_job(void *context) {
    DecodeJob *job = context;
    R_ImageCache *cache = job->cache;
    R_DecodedImage image = {0};
    const bool ok = cache->decode(cache->context, job->input, job->size, &image) && image.rgba;
    if (!ok) {
        free(image.rgba); /* a refusing decoder may have allocated */
        image = (R_DecodedImage){0};
    }
    Sys_MutexLock(cache->mutex);
    settle_locked(cache, job->key, ok, image);
    Sys_MutexUnlock(cache->mutex);
    free(job);
}

/**
 * Answers an entry that is not pending, handing a picture over. The caller holds the mutex.
 *
 * @param cache The cache.
 * @param entry The entry.
 * @param out Receives a READY picture.
 * @return The entry's status.
 */
static R_ImageStatus answer_locked(R_ImageCache *cache, Entry *entry, R_DecodedImage *out) {
    if (entry->state == SLOT_FAILED)
        return R_IMAGE_FAILED;
    if (entry->state != SLOT_READY)
        return R_IMAGE_PENDING;
    *out = entry->image;
    entry->image = (R_DecodedImage){0};
    entry->state = SLOT_TOMB;
    cache->stats.handed++;
    return R_IMAGE_READY;
}

/**
 * Builds a decode job with its own copy of the request's bytes.
 *
 * @param cache The cache.
 * @param key What the bytes hash to.
 * @param size Sum of the sizes of the parts.
 * @param parts The parts.
 * @param count The parts.
 * @return The job, or NULL when memory ran out.
 */
static DecodeJob *job_make(R_ImageCache *cache, uint64_t key, size_t size, const R_ImagePart *parts, size_t count) {
    DecodeJob *job = size <= SIZE_MAX - sizeof *job ? malloc(sizeof *job + size) : NULL;
    if (!job)
        return NULL;
    *job = (DecodeJob){cache, key, size};
    unsigned char *at = job->input;
    for (size_t p = 0; p < count; ++p) {
        if (parts[p].size)
            memcpy(at, parts[p].bytes, parts[p].size);
        at += parts[p].size;
    }
    return job;
}

/**
 * Asks for the image some bytes name.
 *
 * @param cache The cache.
 * @param parts The request's parts, copied into the decode job.
 * @param count The parts.
 * @param out Receives the picture on READY.
 * @return PENDING while the decode runs or the queue is full, READY with the picture, FAILED for good or for a NULL
 *         cache or out and parts that cannot be read.
 */
R_ImageStatus R_ImageCacheRequest(R_ImageCache *cache, const R_ImagePart *parts, size_t count, R_DecodedImage *out) {
    if (!out)
        return R_IMAGE_FAILED;
    *out = (R_DecodedImage){0};
    size_t size;
    uint64_t key;
    if (!cache || !hash_parts(parts, count, &size, &key))
        return R_IMAGE_FAILED;
    Sys_MutexLock(cache->mutex);
    cache->stats.requests++;
    bool found;
    Entry *entry = probe(cache, key, &found);
    if (found) {
        const R_ImageStatus status = answer_locked(cache, entry, out);
        Sys_MutexUnlock(cache->mutex);
        return status;
    }
    if ((cache->used + 1) * 4 > cache->capacity * 3) {
        if (!rebuild(cache)) {
            Sys_MutexUnlock(cache->mutex);
            return R_IMAGE_PENDING;
        }
        entry = probe(cache, key, &found);
    }
    if (entry->state == SLOT_EMPTY)
        cache->used++;
    *entry = (Entry){key, SLOT_PENDING, {0}};
    Sys_MutexUnlock(cache->mutex);

    DecodeJob *job = job_make(cache, key, size, parts, count);
    bool queued = false;
    if (job && cache->jobs)
        queued = Sys_JobsSubmit(cache->jobs, decode_job, job, &cache->fence);
    else if (job) {
        decode_job(job);
        queued = true;
    }
    Sys_MutexLock(cache->mutex);
    entry = probe(cache, key, &found);
    R_ImageStatus status = R_IMAGE_PENDING;
    if (!queued) {
        free(job);
        cache->stats.deferred++;
        if (found && entry->state == SLOT_PENDING)
            entry->state = SLOT_TOMB;
    } else if (found) {
        status = answer_locked(cache, entry, out);
    }
    Sys_MutexUnlock(cache->mutex);
    return status;
}

/**
 * Blocks until every decode the cache started finished.
 *
 * @param cache The cache.
 */
void R_ImageCacheWait(R_ImageCache *cache) {
    if (cache && cache->jobs)
        Sys_JobsWait(cache->jobs, &cache->fence);
}

/**
 * Reads a cache's counters.
 *
 * @param cache The cache.
 * @return A copy of the counters.
 */
R_ImageCacheStats R_ImageCacheGetStats(R_ImageCache *cache) {
    if (!cache)
        return (R_ImageCacheStats){0};
    Sys_MutexLock(cache->mutex);
    const R_ImageCacheStats stats = cache->stats;
    Sys_MutexUnlock(cache->mutex);
    return stats;
}
