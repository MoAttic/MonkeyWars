/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "renderer/r_imagecache.h"
#include "sys/sys_thread.h"
#include "test_check.h"
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

/* The async image cache with a fake decoder: the request bytes are a width, a height and a fill byte, or the word bad.
 * Inline decoding answers at once. A pool answers PENDING first and READY later, hands each picture over once, keeps a
 * refusal for good, decodes its own copy of the request, turns a full queue back without losing the next ask, and frees
 * what nobody took. A stress run asks for many images from many decodes at once. */

static Sys_Fence gate;
static _Atomic bool gated;
static _Atomic int decodes;

static bool fake_decode(void *context, const unsigned char *input, size_t size, R_DecodedImage *out) {
    (void)context;
    if (gated)
        Sys_FenceWait(&gate, 1);
    atomic_fetch_add(&decodes, 1);
    if (size == 3 && memcmp(input, "bad", 3) == 0)
        return false;
    if (size < 3)
        return false;
    const uint32_t width = input[0], height = input[1];
    uint8_t *rgba = malloc((size_t)width * height * 4);
    if (!rgba)
        return false;
    memset(rgba, input[2], (size_t)width * height * 4);
    *out = (R_DecodedImage){width, height, rgba};
    return true;
}

static R_ImageStatus ask(R_ImageCache *cache, const unsigned char *bytes, size_t size, R_DecodedImage *out) {
    const R_ImagePart parts[2] = {{bytes, 1}, {bytes + 1, size - 1}};
    return R_ImageCacheRequest(cache, parts, 2, out);
}

static void check_inline(void) {
    Test_Check(R_ImageCacheCreate(NULL, NULL, NULL) == NULL, "a decoder is needed");
    R_ImageCache *cache = R_ImageCacheCreate(NULL, fake_decode, NULL);
    Test_Check(cache != NULL, "inline cache");
    const unsigned char red[3] = {2, 3, 0xAA};
    R_DecodedImage image;
    Test_Check(ask(cache, red, 3, &image) == R_IMAGE_READY && image.width == 2 && image.height == 3 &&
                   image.rgba[23] == 0xAA,
               "inline decoding answers at once");
    free(image.rgba);
    Test_Check(ask(cache, red, 3, &image) == R_IMAGE_READY, "a handed picture is decoded again on the next ask");
    free(image.rgba);
    Test_Check(ask(cache, (const unsigned char *)"bad", 3, &image) == R_IMAGE_FAILED && !image.rgba,
               "a refusal answers FAILED");
    const int before = atomic_load(&decodes);
    Test_Check(ask(cache, (const unsigned char *)"bad", 3, &image) == R_IMAGE_FAILED &&
                   atomic_load(&decodes) == before,
               "a refusal is kept and never decoded again");
    const R_ImageCacheStats stats = R_ImageCacheGetStats(cache);
    Test_Check(stats.requests == 4 && stats.decoded == 2 && stats.failed == 1 && stats.handed == 2, "inline counters");
    R_ImageCacheDestroy(cache);
    R_ImageCacheDestroy(NULL);
}

static void check_pool(void) {
    Sys_Jobs *jobs = Sys_JobsCreate(1, 1);
    Test_Check(jobs != NULL && Sys_FenceInit(&gate, 0), "pool and gate");
    R_ImageCache *cache = R_ImageCacheCreate(jobs, fake_decode, NULL);
    gated = true;
    unsigned char blue[3] = {4, 4, 0x11};
    R_DecodedImage image;
    Test_Check(ask(cache, blue, 3, &image) == R_IMAGE_PENDING && !image.rgba, "a pool answers PENDING first");
    blue[2] = 0x99; /* the job decodes its own copy */
    Test_Check(ask(cache, (const unsigned char *)"\4\4\21", 3, &image) == R_IMAGE_PENDING,
               "asking again while it decodes stays PENDING");
    while (Sys_JobsQueued(jobs) != 0) {
    }
    const unsigned char green[3] = {1, 1, 0x22}, white[3] = {1, 1, 0xFF};
    Test_Check(ask(cache, green, 3, &image) == R_IMAGE_PENDING, "the second decode waits in the queue");
    Test_Check(ask(cache, white, 3, &image) == R_IMAGE_PENDING, "a full queue turns the ask back");
    Test_Check(R_ImageCacheGetStats(cache).deferred == 1, "the turned back ask is counted");
    gated = false;
    Sys_FenceSignal(&gate, 1);
    R_ImageCacheWait(cache);
    Test_Check(ask(cache, (const unsigned char *)"\4\4\21", 3, &image) == R_IMAGE_READY && image.rgba[0] == 0x11 &&
                   image.width == 4,
               "READY hands over the picture of the bytes asked for");
    free(image.rgba);
    R_ImageStatus status;
    while ((status = ask(cache, white, 3, &image)) == R_IMAGE_PENDING)
        R_ImageCacheWait(cache);
    Test_Check(status == R_IMAGE_READY && image.rgba[0] == 0xFF, "a turned back ask decodes on a later ask");
    free(image.rgba);
    /* green stays READY and untaken: destroy frees it (the sanitizer build proves no leak). */
    R_ImageCacheDestroy(cache);
    Sys_JobsDestroy(jobs);
    Sys_FenceClose(&gate);
}

enum { STRESS_IMAGES = 2000 };

static void check_stress(void) {
    Sys_Jobs *jobs = Sys_JobsCreate(4, 64);
    R_ImageCache *cache = R_ImageCacheCreate(jobs, fake_decode, NULL);
    Test_Check(jobs && cache, "stress pool");
    static bool done[STRESS_IMAGES];
    size_t remaining = STRESS_IMAGES, wrong = 0;
    while (remaining) {
        for (size_t i = 0; i < STRESS_IMAGES; ++i) {
            if (done[i])
                continue;
            const unsigned char bytes[4] = {(unsigned char)(1 + i % 7), (unsigned char)(1 + i % 5),
                                            (unsigned char)(i & 0xFFu), (unsigned char)(i >> 8u)};
            R_DecodedImage image;
            const R_ImageStatus status = R_ImageCacheRequest(cache, &(R_ImagePart){bytes, 4}, 1, &image);
            if (status == R_IMAGE_PENDING)
                continue;
            if (status != R_IMAGE_READY || image.width != bytes[0] || image.height != bytes[1] ||
                image.rgba[image.width * image.height * 4 - 1] != bytes[2])
                wrong++;
            free(image.rgba);
            done[i] = true;
            remaining--;
        }
    }
    Test_Check(wrong == 0, "every image arrives whole and matches its request");
    const R_ImageCacheStats stats = R_ImageCacheGetStats(cache);
    Test_Check(stats.handed == STRESS_IMAGES, "every image handed over once");
    R_ImageCacheDestroy(cache);
    Sys_JobsDestroy(jobs);
}

/* Answers the size the request names, with a one texel stand-in, or allocates and then refuses. */
static bool sized_decode(void *context, const unsigned char *input, size_t size, R_DecodedImage *out) {
    (void)context;
    uint32_t dims[2];
    if (size != sizeof dims) {
        uint8_t *left = malloc(4);
        if (!left)
            return false;
        out->rgba = left;
        return false;
    }
    memcpy(dims, input, sizeof dims);
    uint8_t *rgba = calloc(1, 4);
    if (!rgba)
        return false;
    *out = (R_DecodedImage){dims[0], dims[1], rgba};
    return true;
}

static void check_sizes_and_refusals(void) {
    R_ImageCache *cache = R_ImageCacheCreate(NULL, sized_decode, NULL);
    Test_Check(cache != NULL, "cache");
    static const uint32_t sizes[][2] = {{20000, 10984}, {1337, 777}, {419, 1999}};
    R_DecodedImage image;
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        const R_ImagePart part = {sizes[i], sizeof sizes[i]};
        Test_Check(R_ImageCacheRequest(cache, &part, 1, &image) == R_IMAGE_READY && image.width == sizes[i][0] &&
                       image.height == sizes[i][1],
                   "the decoded size arrives unchanged");
        free(image.rgba);
    }
    /* A refusing decoder that allocated leaks nothing (the sanitizer build proves it). */
    Test_Check(R_ImageCacheRequest(cache, &(R_ImagePart){"x", 1}, 1, &image) == R_IMAGE_FAILED && !image.rgba,
               "a refusal that allocated answers FAILED");

    const uint64_t requests = R_ImageCacheGetStats(cache).requests;
    Test_Check(R_ImageCacheRequest(cache, NULL, 1, &image) == R_IMAGE_FAILED, "missing parts are refused");
    Test_Check(R_ImageCacheRequest(cache, &(R_ImagePart){NULL, 4}, 1, &image) == R_IMAGE_FAILED,
               "bytes with no pointer are refused");
    const R_ImagePart wrapping[2] = {{"a", SIZE_MAX}, {"b", SIZE_MAX}};
    Test_Check(R_ImageCacheRequest(cache, wrapping, 2, &image) == R_IMAGE_FAILED,
               "a joined size past size_t is refused before a byte is read");
    Test_Check(R_ImageCacheRequest(cache, NULL, 0, NULL) == R_IMAGE_FAILED &&
                   R_ImageCacheRequest(NULL, NULL, 0, &image) == R_IMAGE_FAILED,
               "no cache or no result is refused");
    Test_Check(R_ImageCacheGetStats(cache).requests == requests && R_ImageCacheGetStats(NULL).requests == 0,
               "a refused ask is not counted");
    R_ImageCacheWait(NULL);
    R_ImageCacheDestroy(cache);
}

int main(void) {
    check_inline();
    check_pool();
    check_stress();
    check_sizes_and_refusals();
    return 0;
}
