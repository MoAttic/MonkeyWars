/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_IMAGECACHE_H
#define R_IMAGECACHE_H
#include "sys/sys_jobs.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Async image decoding on the shared worker pool (PNG texture packs, replacement art). The render thread asks for an
 * image by the bytes that name it. The first ask copies those bytes into a decode job and answers PENDING at once, so
 * a frame never waits on a file read or an inflate. A later ask answers READY and hands the decoded picture over, or
 * FAILED for good when the decoder refused it. Decode jobs own a copy of their input: they never read the guest arena
 * or any buffer of the caller after the ask returns.
 *
 * With no pool (com_workerThreads 0, or a pool that would not start) the decode runs inside the first ask, which then
 * answers READY or FAILED at once, as a synchronous loader would. A full queue answers PENDING without a job, and the
 * next ask tries again. */

typedef struct {
    uint32_t width, height;
    uint8_t *rgba; /* width * height RGBA8 texels, malloc'd; the receiver frees it */
} R_DecodedImage;

/* A run of bytes of a request. The parts are hashed and copied in order, as if they were one buffer. */
typedef struct {
    const void *bytes;
    size_t size;
} R_ImagePart;

/* Runs on a worker. input is the request's parts, joined. True with out filled, false when the image cannot be had. */
typedef bool (*R_ImageDecodeFn)(void *context, const unsigned char *input, size_t size, R_DecodedImage *out);

typedef enum { R_IMAGE_PENDING, R_IMAGE_READY, R_IMAGE_FAILED } R_ImageStatus;

typedef struct R_ImageCache R_ImageCache;

typedef struct {
    uint64_t requests; /* asks */
    uint64_t decoded;  /* decodes that made a picture */
    uint64_t failed;   /* decodes the decoder refused */
    uint64_t handed;   /* pictures handed to an asker */
    uint64_t deferred; /* asks a full queue turned back */
} R_ImageCacheStats;

/* A cache that decodes on jobs (NULL: on the asker). NULL for a missing decoder or no memory. */
R_ImageCache *R_ImageCacheCreate(Sys_Jobs *jobs, R_ImageDecodeFn decode, void *context);
/* Waits for the cache's decodes, frees every picture not handed over and the cache. NULL is a no-op. */
void R_ImageCacheDestroy(R_ImageCache *cache);
/* Asks for the image the parts name. READY fills out and hands the picture over: the cache forgets it, so the asker
 * keeps it as long as it needs. */
R_ImageStatus R_ImageCacheRequest(R_ImageCache *cache, const R_ImagePart *parts, size_t count, R_DecodedImage *out);
/* Blocks until every decode the cache started finished. */
void R_ImageCacheWait(R_ImageCache *cache);
R_ImageCacheStats R_ImageCacheGetStats(R_ImageCache *cache);
#endif
