/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Boundaries of the frame queue, the interpolation registry, the image cache, the lava and particle
 * lights and the glyph helpers. */
#include "renderer/r_framequeue.h"
#include "renderer/r_glyph.h"
#include "renderer/r_imagecache.h"
#include "renderer/r_interp.h"
#include "renderer/r_lava_lights.h"
#include "renderer/r_lights.h"
#include "renderer/r_particle_lights.h"
#include "sys/sys_thread.h"
#include "test_check.h"

#include <limits.h>
#include <math.h>
#include <sched.h>
#include <string.h>

#define CHECK(x) Test_Check((x), #x)

/* ---- frame queue ---- */

static void publish(R_FrameQueue *queue) {
    R_FramePacket *packet = R_FrameQueueBeginWrite(queue);
    CHECK(packet != nullptr);
    R_FrameQueuePublish(queue, packet);
}

static uint64_t take(R_FrameQueue *queue) {
    const R_FramePacket *packet = R_FrameQueueBeginRead(queue, 0);
    CHECK(packet != nullptr);
    const uint64_t sequence = packet->sequence;
    R_FrameQueueEndRead(queue, packet);
    return sequence;
}

static void test_queue_ring(unsigned depth) {
    R_FrameQueue *fifo = R_FrameQueueCreate(depth, R_FRAMEQUEUE_FIFO);
    CHECK(fifo != nullptr && R_FrameQueueDepth(fifo) == depth);
    CHECK(R_FrameQueueBeginRead(fifo, 0) == nullptr && R_FrameQueueBeginRead(fifo, 1) == nullptr);
    uint64_t next = 1;
    for (int round = 0; round < 200; ++round) { /* fill to the brim, drain in order, wrap */
        for (unsigned i = 0; i < depth; ++i)
            publish(fifo);
        for (unsigned i = 0; i < depth; ++i)
            CHECK(take(fifo) == next++);
    }
    for (unsigned i = 0; i < depth; ++i)
        publish(fifo);
    R_FrameQueueClose(fifo);
    CHECK(R_FrameQueueBeginWrite(fifo) == nullptr);
    for (unsigned i = 0; i < depth; ++i)
        CHECK(take(fifo) == next++);
    CHECK(R_FrameQueueBeginRead(fifo, R_FRAMEQUEUE_FOREVER) == nullptr);
    const R_FrameQueueStats stats = R_FrameQueueGetStats(fifo);
    CHECK(stats.published == next - 1 && stats.presented == next - 1 && stats.dropped == 0);
    R_FrameQueueDestroy(fifo);

    R_FrameQueue *mailbox = R_FrameQueueCreate(depth, R_FRAMEQUEUE_MAILBOX);
    CHECK(mailbox != nullptr);
    for (int i = 0; i < 100; ++i)
        publish(mailbox);
    CHECK(take(mailbox) == 100 && R_FrameQueueBeginRead(mailbox, 0) == nullptr);
    CHECK(R_FrameQueueGetStats(mailbox).dropped == 99);
    publish(mailbox);
    const R_FramePacket *held = R_FrameQueueBeginRead(mailbox, 0);
    CHECK(held != nullptr);
    for (int i = 0; i < 50; ++i) { /* the producer never gets the packet the consumer holds */
        R_FramePacket *packet = R_FrameQueueBeginWrite(mailbox);
        CHECK(packet != nullptr && packet != held);
        R_FrameQueueCancelWrite(mailbox, packet);
        publish(mailbox);
    }
    CHECK(held->sequence == 101);
    R_FrameQueueEndRead(mailbox, held);
    CHECK(take(mailbox) == 151);
    R_FrameQueueDestroy(mailbox);
}

static void test_queue_arguments(void) {
    CHECK(R_FrameQueueCreate(0, R_FRAMEQUEUE_FIFO) == nullptr);
    CHECK(R_FrameQueueCreate(1, R_FRAMEQUEUE_FIFO) == nullptr);
    CHECK(R_FrameQueueCreate(4, R_FRAMEQUEUE_MAILBOX) == nullptr);
    CHECK(R_FrameQueueCreate(UINT_MAX, R_FRAMEQUEUE_MAILBOX) == nullptr);
    CHECK(R_FrameQueueBeginWrite(nullptr) == nullptr);
    CHECK(R_FrameQueueBeginRead(nullptr, 0) == nullptr && R_FrameQueueDepth(nullptr) == 0);
    R_FrameQueuePublish(nullptr, nullptr);
    R_FrameQueueCancelWrite(nullptr, nullptr);
    R_FrameQueueEndRead(nullptr, nullptr);
    R_FrameQueueClose(nullptr);
    R_FrameQueueDestroy(nullptr);
}

static void test_capture_overflow(void) {
    static const uint8_t texel[4] = {1, 2, 3, 4};
    const R_Texture small = {1, 1, texel};
    const R_Texture huge = {UINT32_MAX, UINT32_MAX, texel};
    const R_Vertex vertex = {0};
    R_Pass pass = {.has_mesh = true, .mesh = {.textures = &small, .texture_count = 1}};
    const R_CommandList list = {.passes = &pass, .pass_count = 1};
    R_FramePacket packet = {0};
    CHECK(R_FramePacketCapture(&packet, &list, R_TEXELS_COPY) && packet.list.pass_count == 1);
    pass.mesh.textures = &huge;
    CHECK(!R_FramePacketCapture(&packet, &list, R_TEXELS_COPY) && packet.list.pass_count == 0);
    CHECK(R_FramePacketCapture(&packet, &list, R_TEXELS_BORROW));
    pass.mesh.texture_count = SIZE_MAX;
    CHECK(!R_FramePacketCapture(&packet, &list, R_TEXELS_COPY));
    CHECK(!R_FramePacketCapture(&packet, &list, R_TEXELS_BORROW));
    pass.mesh = (R_Mesh){.vertices = &vertex, .vertex_count = SIZE_MAX};
    CHECK(!R_FramePacketCapture(&packet, &list, R_TEXELS_BORROW));
    const R_CommandList missing = {.passes = nullptr, .pass_count = 1};
    CHECK(!R_FramePacketCapture(&packet, &missing, R_TEXELS_BORROW));
    CHECK(!R_FramePacketCapture(&packet, nullptr, R_TEXELS_BORROW));
    CHECK(!R_FramePacketCapture(nullptr, &list, R_TEXELS_BORROW));
    const R_CommandList empty = {0};
    CHECK(R_FramePacketCapture(&packet, &empty, R_TEXELS_COPY) && packet.storage_used == 0);
    R_FramePacketFree(&packet);
}

/* ---- interpolation ---- */

/* A yaw of angle radians and a translation of x along the x axis, row vectors. */
static void pose(float m[16], float angle, float x) {
    memset(m, 0, 16 * sizeof(float));
    m[0] = cosf(angle);
    m[2] = -sinf(angle);
    m[5] = 1.0f;
    m[8] = sinf(angle);
    m[10] = cosf(angle);
    m[12] = x;
    m[15] = 1.0f;
}

static bool same(const float a[16], const float b[16]) {
    for (int i = 0; i < 16; ++i)
        if (a[i] != b[i])
            return false;
    return true;
}

static void test_eval_alpha(void) {
    float prev[16];
    float curr[16];
    float out[16];
    pose(prev, 0.0f, 0.0f);
    pose(curr, 1.5f, 100.0f);
    static const float early[] = {NAN, -INFINITY, -1.0f, -0.0f, 0.0f};
    static const float late[] = {1.0f, 1.0001f, 1e30f, INFINITY};
    for (uint32_t kind = 0; kind <= R_INTERP_KIND_COUNT; ++kind) {
        for (size_t i = 0; i < sizeof early / sizeof *early; ++i) {
            R_InterpEvalMatrix(prev, curr, early[i], kind, out);
            CHECK(same(out, prev));
        }
        for (size_t i = 0; i < sizeof late / sizeof *late; ++i) {
            R_InterpEvalMatrix(prev, curr, late[i], kind, out);
            CHECK(same(out, curr));
        }
    }
    static const int rates[] = {1, 37, 984};
    for (size_t r = 0; r < sizeof rates / sizeof *rates; ++r) {
        float last = -1.0f;
        for (int i = 0; i <= rates[r]; ++i) {
            const float alpha = (float)i / (float)rates[r];
            R_InterpEvalMatrix(prev, curr, alpha, R_INTERP_ACTOR_BONE, out);
            CHECK(fabsf(out[12] - 100.0f * alpha) < 1e-3f && out[12] > last);
            CHECK(fabsf(out[0] * out[0] + out[2] * out[2] - 1.0f) < 1e-4f);
            last = out[12];
        }
    }
    CHECK(!R_InterpApplyViewTurn(prev, NAN, 0.0f, out) && same(out, prev));
    CHECK(!R_InterpApplyViewTurn(curr, 0.0f, INFINITY, out) && same(out, curr));
}

static R_InterpSample record(R_InterpState *state, uint64_t owner, float x) {
    float m[16];
    pose(m, 0.0f, x);
    R_InterpRecord(state, owner, R_INTERP_SIMPLE, 0, 0, (uintptr_t)owner * 64u, m, 0);
    R_InterpSample sample;
    CHECK(R_InterpLookupOwner(state, owner, R_INTERP_SIMPLE, 0, &sample));
    return sample;
}

static void test_interp_ticks(void) {
    R_InterpState *state = R_InterpCreate();
    CHECK(state != nullptr);
    R_InterpBeginTick(state);
    float bad[16];
    pose(bad, 0.0f, 0.0f);
    R_InterpRecord(state, 0, R_INTERP_SIMPLE, 0, 0, 64, bad, 0);
    R_InterpRecord(state, 1, R_INTERP_KIND_COUNT, 0, 0, 64, bad, 0);
    R_InterpRecord(state, 1, UINT32_MAX, 0, 0, 64, bad, 0);
    R_InterpRecord(state, 1, R_INTERP_SIMPLE, 0, 0, 64, nullptr, 0);
    R_InterpRecordPackedFixed(state, 1, R_INTERP_SIMPLE, 0, 0, 64, nullptr, 0);
    bad[5] = NAN;
    R_InterpRecord(state, 1, R_INTERP_SIMPLE, 0, 0, 64, bad, 0);
    bad[5] = -INFINITY;
    R_InterpRecord(state, 1, R_INTERP_SIMPLE, 0, 0, 64, bad, 0);
    CHECK(R_InterpBindingCount(state) == 0);

    CHECK(record(state, 1, 0.0f).snapped == 1);
    R_InterpBeginTick(state);
    CHECK(record(state, 1, 2048.0f).snapped == 0); /* the longest move that still blends */
    R_InterpBeginTick(state);
    CHECK(record(state, 1, 4097.0f).snapped == 1);
    R_InterpBeginTick(state);
    R_InterpCutOwner(state, 1);
    CHECK(record(state, 1, 4098.0f).snapped == 1);
    R_InterpBeginTick(state);
    CHECK(record(state, 1, 4099.0f).snapped == 0);

    /* A picture once a second sees 30 ticks go by: only the last two still answer by tick. */
    for (int i = 0; i < 30; ++i) {
        R_InterpBeginTick(state);
        (void)record(state, 1, (float)i);
    }
    const uint64_t tick = R_InterpTick(state);
    R_InterpSample sample;
    CHECK(R_InterpLookupAddrAt(state, 64, tick, &sample) && sample.curr[12] == 29.0f);
    CHECK(R_InterpLookupAddrAt(state, 64, tick - 1, &sample) && sample.curr[12] == 28.0f);
    CHECK(!R_InterpLookupAddrAt(state, 64, tick - 2, &sample));
    CHECK(!R_InterpLookupAddrAt(state, 64, tick + 1, &sample));
    CHECK(!R_InterpLookupAddrAt(state, 64, UINT64_MAX, &sample));

    /* Past every initial table size: tracks, bindings, snapshots and cuts grow and keep their
     * entries. */
    R_InterpBeginTick(state);
    for (uint64_t owner = 1; owner <= 5000; ++owner)
        R_InterpCutOwner(state, owner);
    for (uint64_t owner = 1; owner <= 5000; ++owner)
        (void)record(state, owner, (float)owner);
    CHECK(R_InterpBindingCount(state) == 5000);
    for (uint64_t owner = 1; owner <= 5000; ++owner) {
        CHECK(R_InterpLookupAddr(state, (uintptr_t)owner * 64u, &sample));
        CHECK(sample.owner == owner && sample.curr[12] == (float)owner);
    }
    R_InterpReset(state);
    CHECK(R_InterpBindingCount(state) == 0 && !R_InterpLookupAddr(state, 64, &sample));
    CHECK(!R_InterpLookupOwner(state, 1, R_INTERP_SIMPLE, 0, &sample));
    R_InterpDestroy(state);
    R_InterpDestroy(nullptr);
}

/* ---- image cache ---- */

typedef struct {
    Sys_Mutex *gate;
    unsigned calls;
    size_t last_size;
} Decoder;

/* One pixel for any request but one that starts with 'x' (refused) or 'n' (a success with no
 * pixels). */
static bool decode(void *context, const unsigned char *input, size_t size, R_DecodedImage *out) {
    Decoder *decoder = context;
    decoder->calls++;
    decoder->last_size = size;
    if (size && input[0] == 'x') {
        out->rgba = malloc(4); /* a refusing decoder's buffer is the cache's to free */
        return false;
    }
    if (size && input[0] == 'n')
        return true;
    *out = (R_DecodedImage){1, 1, calloc(4, 1)};
    return out->rgba != nullptr;
}

static R_ImageStatus ask(R_ImageCache *cache, const void *bytes, size_t size) {
    const R_ImagePart part = {bytes, size};
    R_DecodedImage image;
    const R_ImageStatus status = R_ImageCacheRequest(cache, &part, 1, &image);
    CHECK((status == R_IMAGE_READY) == (image.rgba != nullptr));
    free(image.rgba);
    return status;
}

static void test_cache_inline(void) {
    Decoder decoder = {0};
    CHECK(R_ImageCacheCreate(nullptr, nullptr, nullptr) == nullptr);
    R_ImageCache *cache = R_ImageCacheCreate(nullptr, decode, &decoder);
    CHECK(cache != nullptr);
    R_DecodedImage image;
    CHECK(R_ImageCacheRequest(cache, nullptr, 1, &image) == R_IMAGE_FAILED);
    CHECK(R_ImageCacheRequest(cache, nullptr, 0, nullptr) == R_IMAGE_FAILED);
    CHECK(R_ImageCacheRequest(nullptr, nullptr, 0, &image) == R_IMAGE_FAILED);
    const R_ImagePart overflow[2] = {{"a", SIZE_MAX}, {"b", 1}};
    CHECK(R_ImageCacheRequest(cache, overflow, 2, &image) == R_IMAGE_FAILED);
    CHECK(ask(cache, nullptr, 1) == R_IMAGE_FAILED && decoder.calls == 0);

    CHECK(R_ImageCacheRequest(cache, nullptr, 0, &image) == R_IMAGE_READY &&
          decoder.last_size == 0);
    free(image.rgba);
    CHECK(ask(cache, "n", 1) == R_IMAGE_FAILED);
    for (unsigned i = 0; i < 1000; ++i) { /* taken pictures leave the cache: the table rebuilds */
        const char key[8] = {'k', (char)i, (char)(i / 256u)};
        CHECK(ask(cache, key, sizeof key) == R_IMAGE_READY);
    }
    for (unsigned i = 0; i < 500; ++i) { /* refusals stay: the table grows */
        const char key[8] = {'x', (char)i, (char)(i / 256u)};
        CHECK(ask(cache, key, sizeof key) == R_IMAGE_FAILED);
    }
    const unsigned calls = decoder.calls;
    for (unsigned i = 0; i < 500; ++i) {
        const char key[8] = {'x', (char)i, (char)(i / 256u)};
        CHECK(ask(cache, key, sizeof key) == R_IMAGE_FAILED);
    }
    const R_ImagePart split[2] = {{"", 0}, {"n", 1}}; /* the same key as the joined "n" */
    CHECK(R_ImageCacheRequest(cache, split, 2, &image) == R_IMAGE_FAILED && decoder.calls == calls);
    const char first[8] = {'k'}; /* taken above, so asked again it decodes again */
    CHECK(ask(cache, first, sizeof first) == R_IMAGE_READY && decoder.calls == calls + 1);
    R_ImageCacheDestroy(cache);
    R_ImageCacheDestroy(nullptr);
}

static void hold_worker(void *context) {
    Sys_MutexLock(context);
    Sys_MutexUnlock(context);
}

static void test_cache_full_queue(void) {
    Decoder decoder = {0};
    Sys_Mutex *gate = Sys_MutexCreate();
    Sys_Jobs *jobs = Sys_JobsCreate(1, 1);
    R_ImageCache *cache = R_ImageCacheCreate(jobs, decode, &decoder);
    CHECK(gate != nullptr && jobs != nullptr && cache != nullptr);
    Sys_MutexLock(gate);
    Sys_JobFence fence = {0};
    CHECK(Sys_JobsSubmit(jobs, hold_worker, gate, &fence));
    while (Sys_JobsQueued(jobs) != 0) /* until the worker has taken the blocker */
        (void)sched_yield();
    CHECK(ask(cache, "a", 1) == R_IMAGE_PENDING); /* fills the queue */
    CHECK(ask(cache, "a", 1) == R_IMAGE_PENDING);
    CHECK(ask(cache, "b", 1) == R_IMAGE_PENDING); /* turned back */
    CHECK(R_ImageCacheGetStats(cache).deferred == 1);
    Sys_MutexUnlock(gate);
    R_ImageCacheWait(cache);
    Sys_JobsWait(jobs, &fence);
    CHECK(ask(cache, "a", 1) == R_IMAGE_READY);
    CHECK(ask(cache, "b", 1) != R_IMAGE_FAILED);
    R_ImageCacheDestroy(cache); /* waits for any decode still running */
    Sys_JobsDestroy(jobs);
    Sys_MutexDestroy(gate);
}

/* ---- lights ---- */

static void triangle(float x, float z) {
    const float a[3] = {x, 0.0f, z};
    const float b[3] = {x + 10.0f, 0.0f, z};
    const float c[3] = {x, 0.0f, z + 10.0f};
    R_LavaAddTriangle(a, b, c);
}

static void check_lights(const R_LightFrame *frame) {
    for (int i = 0; i < frame->count; ++i) {
        const R_DynamicLight *l = &frame->lights[i];
        CHECK(isfinite(l->pos[0]) && isfinite(l->pos[1]) && isfinite(l->pos[2]));
        CHECK(l->radius >= R_LIGHT_RADIUS_MIN && l->radius <= R_LIGHT_RADIUS_MAX);
        CHECK(l->intensity >= 0.0f && l->intensity <= R_LIGHT_INTENSITY_MAX);
    }
}

static void test_lava(void) {
    R_LavaScanBegin(1);
    static const float broken[] = {NAN, INFINITY, -INFINITY, 1.1e7f, -3e38f};
    for (size_t i = 0; i < sizeof broken / sizeof *broken; ++i)
        triangle(broken[i], 0.0f);
    const float point[3] = {1.0f, 1.0f, 1.0f};
    R_LavaAddTriangle(point, point, point);
    R_LavaAddTriangle(nullptr, point, point);
    CHECK(R_LavaScannedTriangles() == 0);
    /* Four cells that meet at the origin, one far out, then a row longer than the cluster table. */
    triangle(-12.0f, -12.0f);
    triangle(-12.0f, 1.0f);
    triangle(1.0f, -12.0f);
    triangle(1.0f, 1.0f);
    triangle(9.0e6f, -9.0e6f);
    for (int i = 1; i <= 200; ++i)
        triangle((float)i * R_LAVA_CELL, 0.0f);
    R_LavaScanEnd();
    int count = 0;
    const R_LavaCluster *clusters = R_LavaClusters(&count);
    CHECK(count == R_LAVA_MAX_CLUSTERS && R_LavaScannedTriangles() == 205);
    CHECK(R_LavaMergedTriangles() == 205 - R_LAVA_MAX_CLUSTERS);
    for (int i = 0; i < count; ++i) {
        CHECK(isfinite(clusters[i].pos[0]) && isfinite(clusters[i].extent) && clusters[i].area > 0);
        R_LavaLight light;
        static const float times[] = {NAN, INFINITY, -1e30f, 1e30f};
        R_LavaClusterLight(&clusters[i], INT_MAX - i, times[i % 4], &light);
        CHECK(isfinite(light.intensity) && isfinite(light.radius));
    }
    R_LavaLight none;
    R_LavaClusterLight(nullptr, 0, 0.0f, &none);
    CHECK(none.intensity == 0.0f && none.radius == 0.0f);
    int picked[R_LAVA_MAX_LIGHTS];
    CHECK(R_LavaSelect(NAN, 0, 0, picked) == 0 && R_LavaSelect(0, INFINITY, 0, picked) == 0);
    CHECK(R_LavaSelect(3e38f, -3e38f, 3e38f, picked) == 0);
    CHECK(R_LavaSelect(0, 0, 0, nullptr) == 0);
    CHECK(R_LavaSelect(0, 0, 0, picked) == R_LAVA_MAX_LIGHTS); /* four reach, three are taken */
    for (int i = 0; i < R_LAVA_MAX_LIGHTS; ++i)
        CHECK(picked[i] >= 0 && picked[i] < 4);

    /* A frame full of muzzle flashes at the camera gives the lava no slot. */
    R_LightsReset();
    R_LightsBeginFrame();
    const float eye[3] = {0.0f, 0.0f, 0.0f};
    const float forward[3] = {0.0f, 0.0f, 0.0f};
    R_LightsSetCamera(eye, forward);
    for (int i = 0; i < 100; ++i)
        R_LightsAdd(0, 0, 0, 500.0f, 1, 1, 1, 3.0f, R_LIGHT_MUZZLE);
    CHECK(R_LavaEmit(0, 0, 0, NAN) == R_LAVA_MAX_LIGHTS);
    R_LightsCommitFrame();
    R_LightFrame frame;
    R_LightsSnapshot(&frame);
    CHECK(frame.count == R_MAX_DYNAMIC_LIGHTS);
    for (int i = 0; i < frame.count; ++i)
        CHECK((frame.lights[i].flags & R_LIGHT_LAVA) == 0);
    check_lights(&frame);
    R_LavaReset();
    CHECK(R_LavaEmit(0, 0, 0, 0) == 0 && R_LavaNeedsScan(1));
}

static void add_profile(const R_ParticleLight *p, float x) {
    R_LightsAddEx(x, 0, 0, p->radius, p->tint[0], p->tint[1], p->tint[2], p->intensity, p->falloff,
                  p->wrap, p->spec_scale, p->flags);
}

static void test_particle_lights(void) {
    unsigned count = 0;
    const R_ParticleLight *table = R_ParticleLightTable(&count);
    CHECK(count > R_MAX_DYNAMIC_LIGHTS);
    R_LightsReset();
    R_LightsBeginFrame();
    static const float broken[] = {NAN, INFINITY, -INFINITY};
    for (size_t i = 0; i < sizeof broken / sizeof *broken; ++i)
        add_profile(&table[0], broken[i]);
    R_LightsCommitFrame();
    R_LightFrame frame;
    R_LightsSnapshot(&frame);
    CHECK(frame.count == 0);
    R_LightsBeginFrame();
    for (unsigned i = 0; i < count; ++i) {
        CHECK(R_ParticleLightFor(table[i].type) == &table[i]);
        add_profile(&table[i], (i & 1u) ? 1e30f : -1e30f);
    }
    R_LightsCommitFrame();
    R_LightsSnapshot(&frame);
    CHECK(frame.count == R_MAX_DYNAMIC_LIGHTS);
    check_lights(&frame);
    CHECK(R_ParticleLightFor(0) == nullptr && R_ParticleLightFor(UINT_MAX) == nullptr);
    CHECK(R_PickupLight(UINT_MAX) == nullptr && R_ViewmodelFlashLight(UINT_MAX) == nullptr);
    CHECK(!R_ParticleLightDark(0) && !R_ParticleLightDark(UINT_MAX));
    CHECK(R_HeldWeaponLightFor(INT_MIN) == nullptr);
    CHECK(R_HeldWeaponLightProfile(nullptr, 0) == nullptr);
    CHECK(R_WorldLightProfileFor(R_WORLD_LIGHT_KIND_COUNT) == nullptr);
    CHECK(R_WorldLightProfileFor(UINT_MAX) == nullptr);
    static const float times[] = {NAN, INFINITY, -INFINITY, -5.0f, 0.0f, 1.0f, 2.0f, 1e38f};
    for (size_t e = 0; e < sizeof times / sizeof *times; ++e)
        for (size_t t = 0; t < sizeof times / sizeof *times; ++t) {
            float intensity = -1.0f;
            float radius = -1.0f;
            R_FlareLifetimeDecay(times[e], times[t], &intensity, &radius);
            CHECK(intensity >= 0.0f && intensity <= 1.0f && radius >= 0.25f && radius <= 1.0f);
        }
    R_LightsReset();
}

/* ---- glyphs ---- */

static void test_glyph_image(int32_t width, int32_t height) {
    const size_t pixels = (size_t)width * (size_t)height;
    uint8_t *texels = malloc((pixels + 1u) / 2u);
    uint8_t *out = malloc(pixels * 4u);
    CHECK(texels != nullptr && out != nullptr);
    for (size_t i = 0; i < (pixels + 1u) / 2u; ++i)
        texels[i] = (uint8_t)(i * 37u);
    CHECK(R_GlyphExpandI4(texels, width, height, out) == 1);
    for (size_t i = 0; i < pixels; ++i) {
        const unsigned byte = texels[i / 2u];
        const unsigned want = ((i & 1u) ? byte & 0xFu : byte >> 4u) * 17u;
        CHECK(out[i * 4u] == want && out[i * 4u + 3u] == want);
    }
    free(texels);
    free(out);
}

static void test_glyph(void) {
    test_glyph_image(1, 1);
    test_glyph_image(1337, 777);
    test_glyph_image(419, 1999);
    uint8_t texel = 0;
    uint8_t out[4] = {0};
    CHECK(!R_GlyphExpandI4(nullptr, 1, 1, out) && !R_GlyphExpandI4(&texel, 1, 1, nullptr));
    CHECK(!R_GlyphExpandI4(&texel, 0, 1, out) && !R_GlyphExpandI4(&texel, 1, 0, out));
    CHECK(!R_GlyphExpandI4(&texel, -1, 1, out) && !R_GlyphExpandI4(&texel, 1, INT32_MIN, out));
    float rect[4] = {1, 1, 1, 1};
    R_GlyphQuadRect(nullptr, rect);
    CHECK(rect[0] == 0 && rect[1] == 0 && rect[2] == 0 && rect[3] == 0);
    R_GlyphQuadRect(nullptr, nullptr);
    CHECK(R_GlyphAdvance(0, 3.0f) == 0.0f && R_GlyphAdvance(-8, 0.5f) == -4.0f);
    const uint8_t white[3] = {255, 255, 255};
    const uint8_t black[3] = {0, 0, 0};
    CHECK(R_GlyphShadowStrength(nullptr, white, 255) == 0.0f);
    CHECK(R_GlyphShadowStrength(black, black, 255) == 0.0f);
    CHECK(R_GlyphShadowStrength(white, white, 0) == 0.0f);
    CHECK(R_GlyphShadowStrength(white, black, 255) == 0.28f);
}

int main(void) {
    test_queue_arguments();
    test_queue_ring(R_FRAMEQUEUE_DOUBLE);
    test_queue_ring(R_FRAMEQUEUE_TRIPLE);
    test_capture_overflow();
    test_eval_alpha();
    test_interp_ticks();
    test_cache_inline();
    test_cache_full_queue();
    test_lava();
    test_particle_lights();
    test_glyph();
    return 0;
}
