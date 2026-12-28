/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Edge cases of the image cache (keys made of parts, empty and large requests, many entries through table rebuilds) and
 * of the frame queue (empty, full, wrapped and closed queues, unusable command lists). */
#include "renderer/r_framequeue.h"
#include "renderer/r_imagecache.h"
#include "test_check.h"

#include <stdlib.h>
#include <string.h>

enum { MANY = 200, CYCLES = 300, LARGE_BYTES = 1048576 };

typedef struct {
    _Atomic int calls;
    size_t last_size;
    unsigned last_sum;
} Decoder;

/* Makes a one texel picture whose size is the request size and whose first byte is the first request byte. A request
 * that starts with '!' is refused, one that starts with '?' claims success without a picture. */
static bool fake_decode(void *context, const unsigned char *input, size_t size, R_DecodedImage *out) {
    Decoder *decoder = context;
    ++decoder->calls;
    if (size && input[0] == '!')
        return false;
    if (size && input[0] == '?')
        return true;
    uint8_t *rgba = calloc(1, 4);
    if (!rgba)
        return false;
    rgba[0] = size ? input[0] : 0;
    *out = (R_DecodedImage){(uint32_t)size, 1, rgba};
    return true;
}

/* The decoder of the large request, run on the asker: it also records what arrived. */
static bool summing_decode(void *context, const unsigned char *input, size_t size, R_DecodedImage *out) {
    Decoder *decoder = context;
    decoder->last_size = size;
    decoder->last_sum = 0;
    for (size_t i = 0; i < size; ++i)
        decoder->last_sum += input[i];
    return fake_decode(context, input, size, out);
}

static R_ImageStatus ask_number(R_ImageCache *cache, char lead, unsigned number, R_DecodedImage *out) {
    const unsigned char tail[2] = {(unsigned char)(number & 0xFFu), (unsigned char)(number >> 8u)};
    const R_ImagePart parts[2] = {{&lead, 1}, {tail, sizeof tail}};
    return R_ImageCacheRequest(cache, parts, 2, out);
}

static void check_cache_keys(void) {
    Decoder decoder = {0};
    R_ImageCache *cache = R_ImageCacheCreate(NULL, fake_decode, &decoder);
    Test_Check(cache != NULL, "cache");
    R_DecodedImage image;

    Test_Check(R_ImageCacheRequest(cache, NULL, 0, &image) == R_IMAGE_READY && image.width == 0 && image.rgba,
               "a request of no parts reaches the decoder with no bytes");
    free(image.rgba);

    const R_ImagePart refused[3] = {{NULL, 0}, {"!a", 2}, {NULL, 0}};
    Test_Check(R_ImageCacheRequest(cache, refused, 3, &image) == R_IMAGE_FAILED, "an empty part needs no pointer");
    const int calls = decoder.calls;
    const R_ImagePart split[2] = {{"!", 1}, {"a", 1}};
    Test_Check(R_ImageCacheRequest(cache, split, 2, &image) == R_IMAGE_FAILED && decoder.calls == calls,
               "the same bytes split another way are the same key");

    Test_Check(R_ImageCacheRequest(cache, &(R_ImagePart){"?", 1}, 1, &image) == R_IMAGE_FAILED && !image.rgba,
               "success without a picture is a failure");

    image = (R_DecodedImage){7, 7, NULL};
    Test_Check(R_ImageCacheRequest(cache, &(R_ImagePart){NULL, 1}, 1, &image) == R_IMAGE_FAILED && image.width == 0 &&
                   image.height == 0,
               "a refused ask clears the result");
    R_ImageCacheWait(cache);
    R_ImageCacheWait(cache);
    R_ImageCacheDestroy(cache);
    R_ImageCacheDestroy(NULL);
    R_ImageCacheDestroy(NULL);
}

static void check_cache_large(void) {
    Decoder decoder = {0};
    R_ImageCache *cache = R_ImageCacheCreate(NULL, summing_decode, &decoder);
    unsigned char *large = malloc(LARGE_BYTES);
    Test_Check(cache && large, "large request");
    memset(large, 1, LARGE_BYTES);
    R_DecodedImage image;
    Test_Check(R_ImageCacheRequest(cache, &(R_ImagePart){large, LARGE_BYTES}, 1, &image) == R_IMAGE_READY &&
                   decoder.last_size == LARGE_BYTES && decoder.last_sum == LARGE_BYTES,
               "a large request arrives whole");
    free(image.rgba);
    large[LARGE_BYTES - 1] = 2;
    Test_Check(R_ImageCacheRequest(cache, &(R_ImagePart){large, LARGE_BYTES}, 1, &image) == R_IMAGE_READY &&
                   decoder.last_sum == LARGE_BYTES + 1u,
               "the last byte is part of the request");
    free(image.rgba);
    free(large);
    R_ImageCacheDestroy(cache);
}

static void check_cache_many(void) {
    Decoder decoder = {0};
    R_ImageCache *cache = R_ImageCacheCreate(NULL, fake_decode, &decoder);
    Test_Check(cache != NULL, "cache");
    R_DecodedImage image;
    /* Refusals stay: the table has to grow and keep every one. */
    for (unsigned i = 0; i < MANY; ++i)
        Test_Check(ask_number(cache, '!', i, &image) == R_IMAGE_FAILED, "refused");
    /* Handed pictures leave tombstones: the table has to rebuild over them. */
    for (unsigned i = 0; i < 5 * MANY; ++i) {
        Test_Check(ask_number(cache, 'k', i, &image) == R_IMAGE_READY && image.rgba[0] == 'k', "handed");
        free(image.rgba);
    }
    for (unsigned i = 0; i < MANY; ++i)
        Test_Check(ask_number(cache, '!', i, &image) == R_IMAGE_FAILED, "still refused");
    Test_Check(decoder.calls == 6 * MANY, "no refusal was decoded twice");
    for (unsigned i = 0; i < MANY; ++i) {
        Test_Check(ask_number(cache, 'k', 3, &image) == R_IMAGE_READY, "a repeated lookup decodes again");
        free(image.rgba);
    }
    const R_ImageCacheStats stats = R_ImageCacheGetStats(cache);
    const uint64_t many = MANY;
    Test_Check(stats.requests == 8u * many && stats.decoded == 6u * many && stats.handed == 6u * many &&
                   stats.failed == many && stats.deferred == 0,
               "the counters add up");
    R_ImageCacheDestroy(cache);
}

/* Pictures nobody took survive the table growing, and destroy frees the rest (the sanitizer build proves it). */
static void check_cache_pool(void) {
    Decoder decoder = {0};
    Sys_Jobs *jobs = Sys_JobsCreate(2, MANY);
    R_ImageCache *cache = R_ImageCacheCreate(jobs, fake_decode, &decoder);
    Test_Check(jobs && cache, "pool");
    static bool taken[MANY];
    R_DecodedImage image;
    for (unsigned i = 0; i < MANY; ++i) {
        const R_ImageStatus status = ask_number(cache, 'p', i, &image);
        Test_Check(status == R_IMAGE_PENDING || status == R_IMAGE_READY, "queued");
        taken[i] = status == R_IMAGE_READY;
        free(image.rgba);
    }
    R_ImageCacheWait(cache);
    for (unsigned i = 0; i < MANY / 2; ++i) {
        if (taken[i])
            continue;
        Test_Check(ask_number(cache, 'p', i, &image) == R_IMAGE_READY && image.rgba[0] == 'p',
                   "an untaken picture is still there");
        free(image.rgba);
    }
    Test_Check(decoder.calls == MANY, "each request was decoded once");
    R_ImageCacheDestroy(cache);
    Sys_JobsDestroy(jobs);
}

/* Captures a frame of one empty pass, marked by its clear red, into the packet. */
static void fill(R_FramePacket *packet, unsigned mark) {
    R_Pass pass = {0};
    const R_CommandList list = {.clear = {(float)mark}, .passes = &pass, .pass_count = 1, .pass_capacity = 1};
    Test_Check(packet && R_FramePacketCapture(packet, &list, R_TEXELS_BORROW), "capture");
}

static void publish(R_FrameQueue *queue, unsigned mark) {
    R_FramePacket *packet = R_FrameQueueBeginWrite(queue);
    fill(packet, mark);
    R_FrameQueuePublish(queue, packet);
}

/* Reads one frame without waiting and gives it back; 0 when none is ready. */
static unsigned take(R_FrameQueue *queue) {
    const R_FramePacket *packet = R_FrameQueueBeginRead(queue, 0);
    if (!packet)
        return 0;
    const unsigned mark = (unsigned)packet->list.clear[0];
    R_FrameQueueEndRead(queue, packet);
    return mark;
}

static void check_queue_arguments(void) {
    static const unsigned depths[] = {0, 1, 4, UINT32_MAX};
    for (size_t i = 0; i < sizeof depths / sizeof depths[0]; ++i)
        Test_Check(R_FrameQueueCreate(depths[i], R_FRAMEQUEUE_FIFO) == NULL, "an unusable depth is refused");
    Test_Check(R_FrameQueueCreate(R_FRAMEQUEUE_DOUBLE, (R_FrameQueuePolicy)2) == NULL, "an unknown policy");

    Test_Check(R_FrameQueueDepth(NULL) == 0 && R_FrameQueuePolicyOf(NULL) == R_FRAMEQUEUE_MAILBOX &&
                   R_FrameQueueBeginWrite(NULL) == NULL && R_FrameQueueBeginRead(NULL, 0) == NULL &&
                   R_FrameQueueGetStats(NULL).published == 0,
               "no queue answers empty");
    R_FrameQueuePublish(NULL, NULL);
    R_FrameQueueCancelWrite(NULL, NULL);
    R_FrameQueueEndRead(NULL, NULL);
    R_FrameQueueClose(NULL);
    R_FrameQueueDestroy(NULL);

    R_FrameQueue *queue = R_FrameQueueCreate(R_FRAMEQUEUE_DOUBLE, R_FRAMEQUEUE_FIFO);
    Test_Check(queue && R_FrameQueueDepth(queue) == 2 && R_FrameQueuePolicyOf(queue) == R_FRAMEQUEUE_FIFO, "queue");
    R_FrameQueuePublish(queue, NULL);
    R_FrameQueueCancelWrite(queue, NULL);
    R_FrameQueueEndRead(queue, NULL);
    Test_Check(R_FrameQueueBeginRead(queue, 0) == NULL && R_FrameQueueBeginRead(queue, 1) == NULL,
               "an empty queue gives nothing, waiting or not");
    const R_FrameQueueStats stats = R_FrameQueueGetStats(queue);
    Test_Check(stats.published == 0 && stats.presented == 0 && stats.dropped == 0, "nothing was counted");
    R_FrameQueueDestroy(queue);
}

static void check_queue_fifo_wrap(void) {
    R_FrameQueue *queue = R_FrameQueueCreate(R_FRAMEQUEUE_TRIPLE, R_FRAMEQUEUE_FIFO);
    Test_Check(queue != NULL, "queue");
    unsigned written = 0, read = 0;
    for (unsigned cycle = 0; cycle < CYCLES; ++cycle) {
        /* Never more than three in flight, so the producer never waits. */
        while (written - read < R_FRAMEQUEUE_TRIPLE)
            publish(queue, ++written);
        for (unsigned n = 0; n <= cycle % 3u; ++n)
            Test_Check(take(queue) == ++read, "frames come out in publish order as the slots wrap");
    }
    while (read < written)
        Test_Check(take(queue) == ++read, "the rest drains in order");
    Test_Check(take(queue) == 0, "then the queue is empty");
    const R_FrameQueueStats stats = R_FrameQueueGetStats(queue);
    Test_Check(stats.published == written && stats.presented == written && stats.dropped == 0 &&
                   stats.producer_waits == 0,
               "no frame was dropped");
    R_FrameQueueDestroy(queue);
}

static void check_queue_mailbox_full(void) {
    R_FrameQueue *queue = R_FrameQueueCreate(R_FRAMEQUEUE_DOUBLE, R_FRAMEQUEUE_MAILBOX);
    Test_Check(queue != NULL, "queue");
    publish(queue, 1);
    const R_FramePacket *held = R_FrameQueueBeginRead(queue, 0);
    Test_Check(held && held->sequence == 1, "the consumer holds the first frame");
    for (unsigned mark = 2; mark <= CYCLES; ++mark)
        publish(queue, mark);
    Test_Check(held->list.clear[0] == 1.0f, "the held frame is never overwritten");
    R_FrameQueueEndRead(queue, held);
    Test_Check(take(queue) == CYCLES && take(queue) == 0, "only the newest frame waits");
    R_FrameQueueStats stats = R_FrameQueueGetStats(queue);
    Test_Check(stats.published == CYCLES && stats.presented == 2 && stats.dropped == CYCLES - 2u &&
                   stats.producer_waits == 0,
               "every replaced frame is counted as dropped");

    R_FramePacket *cancelled = R_FrameQueueBeginWrite(queue);
    fill(cancelled, 9);
    R_FrameQueueCancelWrite(queue, cancelled);
    Test_Check(take(queue) == 0, "a cancelled write is never read");
    stats = R_FrameQueueGetStats(queue);
    Test_Check(stats.published == CYCLES, "a cancelled write is not published");
    R_FrameQueueDestroy(queue);
}

static void check_queue_close(void) {
    R_FrameQueue *queue = R_FrameQueueCreate(R_FRAMEQUEUE_DOUBLE, R_FRAMEQUEUE_FIFO);
    Test_Check(queue != NULL, "queue");
    publish(queue, 1);
    publish(queue, 2);
    R_FrameQueueClose(queue);
    R_FrameQueueClose(queue);
    Test_Check(R_FrameQueueBeginWrite(queue) == NULL, "a closed full queue refuses a write without waiting");
    Test_Check(take(queue) == 1 && take(queue) == 2, "what was published still drains");
    Test_Check(R_FrameQueueBeginRead(queue, R_FRAMEQUEUE_FOREVER) == NULL, "a closed empty queue never blocks");
    Test_Check(R_FrameQueueBeginWrite(queue) == NULL, "free slots do not reopen it");
    R_FrameQueueDestroy(queue);

    /* Destroy frees frames nobody read. */
    queue = R_FrameQueueCreate(R_FRAMEQUEUE_TRIPLE, R_FRAMEQUEUE_MAILBOX);
    publish(queue, 1);
    publish(queue, 2);
    R_FrameQueueDestroy(queue);
}

static void check_packet_refusals(void) {
    R_FramePacket packet = {0};
    Test_Check(!R_FramePacketCapture(NULL, NULL, R_TEXELS_BORROW), "no packet is refused");
    const R_CommandList empty = {0};
    Test_Check(R_FramePacketCapture(&packet, &empty, R_TEXELS_COPY) && packet.list.pass_count == 0 &&
                   !packet.list.passes,
               "an empty list captures as empty");
    fill(&packet, 5);
    const R_CommandList missing = {.pass_count = 3};
    Test_Check(!R_FramePacketCapture(&packet, &missing, R_TEXELS_BORROW) && packet.list.pass_count == 0,
               "passes without a pointer are refused and the old frame is gone");

    static const R_Vertex vertex;
    R_Pass pass = {.has_mesh = true, .mesh = {.vertices = &vertex, .vertex_count = SIZE_MAX}};
    const R_CommandList huge = {.passes = &pass, .pass_count = 1};
    Test_Check(!R_FramePacketCapture(&packet, &huge, R_TEXELS_BORROW) && packet.list.pass_count == 0,
               "a vertex array past size_t is refused");
    static const uint8_t texel[4];
    static const R_Texture giant = {UINT32_MAX, UINT32_MAX, texel, 0};
    pass.mesh = (R_Mesh){.textures = &giant, .texture_count = 1};
    Test_Check(!R_FramePacketCapture(&packet, &huge, R_TEXELS_COPY), "copied texels past size_t are refused");
    Test_Check(R_FramePacketCapture(&packet, &huge, R_TEXELS_BORROW) && packet.list.passes[0].mesh.textures &&
                   packet.list.passes[0].mesh.textures[0].rgba8 == texel,
               "borrowed texels are never measured");
    R_FramePacketFree(&packet);
    R_FramePacketFree(&packet);
    R_FramePacketFree(NULL);
    Test_Check(!packet.storage && !packet.scratch && !packet.storage_capacity, "free leaves a zeroed packet");
    fill(&packet, 6);
    Test_Check(packet.list.clear[0] == 6.0f, "a freed packet captures again");
    R_FramePacketFree(&packet);
}

int main(void) {
    check_cache_keys();
    check_cache_large();
    check_cache_many();
    check_cache_pool();
    check_queue_arguments();
    check_queue_fifo_wrap();
    check_queue_mailbox_full();
    check_queue_close();
    check_packet_refusals();
    return 0;
}
