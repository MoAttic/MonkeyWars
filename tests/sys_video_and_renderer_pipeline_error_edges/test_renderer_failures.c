/* SPDX-License-Identifier: GPL-3.0-or-later */
/* code/renderer when something is refused: bad handles and limits, allocations that fail, and a
 * render thread that cannot start or whose draws the device refuses. */
#include "harness.h"
#include "renderer/r_framequeue.h"
#include "renderer/r_imagecache.h"
#include "renderer/r_smp.h"
#include <math.h>

typedef void (*Spoil)(R_Pass *pass, HarnessQuad *quad);
static void texture_handle(R_Pass *pass, HarnessQuad *quad) {
    (void)pass;
    quad->material.texture_index = 2;
}
static void material_handle(R_Pass *pass, HarnessQuad *quad) {
    (void)pass;
    quad->batch.material_index = 1;
}
static void state_handle(R_Pass *pass, HarnessQuad *quad) {
    (void)pass;
    quad->batch.draw_state_index = 1;
}
static void vertex_handle(R_Pass *pass, HarnessQuad *quad) {
    (void)pass;
    quad->indices[5] = 4;
}
static void batch_range(R_Pass *pass, HarnessQuad *quad) {
    (void)pass;
    quad->batch.index_count = 9;
}
static void index_limit(R_Pass *pass, HarnessQuad *quad) {
    (void)quad;
    pass->mesh.index_count = (size_t)UINT32_MAX + 1u;
}
static void vertex_limit(R_Pass *pass, HarnessQuad *quad) {
    (void)quad;
    pass->mesh.vertex_count = (size_t)UINT32_MAX + 1u;
}
static void texture_size(R_Pass *pass, HarnessQuad *quad) {
    (void)pass;
    quad->textures[1].width = UINT32_MAX;
    quad->textures[1].height = UINT32_MAX;
}
static void clear_flags(R_Pass *pass, HarnessQuad *quad) {
    (void)quad;
    pass->clear_flags = 4;
}
static void clear_depth(R_Pass *pass, HarnessQuad *quad) {
    (void)quad;
    pass->clear_depth = 1.5f;
}
static void filter_limit(R_Pass *pass, HarnessQuad *quad) {
    (void)quad;
    pass->texture_filter = R_TEXFILTER_POINT + 1;
}
static void scissor_overflow(R_Pass *pass, HarnessQuad *quad) {
    (void)quad;
    pass->scissor = (R_Scissor){.x = INT32_MAX, .y = 0, .width = 2, .height = 1, .enabled = true};
}
static void viewport_nan(R_Pass *pass, HarnessQuad *quad) {
    (void)quad;
    pass->viewport = (R_Viewport){.width = NAN, .height = 1, .max_depth = 1, .enabled = true};
}
static void lit_without_lights(R_Pass *pass, HarnessQuad *quad) {
    (void)quad;
    pass->lit = true;
}

/* A list spoiled after it was built is refused before the device sees it. */
static void bad_handles_and_limits(void) {
    static const Spoil spoils[] = {
        texture_handle, material_handle,  state_handle, vertex_handle,     batch_range,
        index_limit,    vertex_limit,     texture_size, clear_flags,       clear_depth,
        filter_limit,   scissor_overflow, viewport_nan, lit_without_lights};
    for (size_t i = 0; i < sizeof spoils / sizeof spoils[0]; ++i) {
        HarnessQuad quad;
        const R_Mesh mesh = harness_quad(&quad, 2);
        CHECK(Sys_SetRenderResources(&mesh));
        R_CommandList commands;
        R_Begin(&commands, NULL);
        R_Pass pass;
        R_PassInit(&pass);
        pass.mesh = mesh;
        pass.has_mesh = true;
        CHECK(R_SubmitPass(&commands, &pass) && Sys_Render(&commands));
        spoils[i](&commands.passes[0], &quad);
        const unsigned draws = harness_seen.draws;
        CHECK(!Sys_Render(&commands) && harness_seen.draws == draws);
        const R_Pass bad = commands.passes[0];
        R_CommandList fresh;
        R_Begin(&fresh, NULL); /* a new list walks the texture table again */
        CHECK(!R_SubmitPass(&fresh, &bad) && fresh.pass_count == 0);
        R_Free(&fresh);
        R_Free(&commands);
    }
}

/* Each allocation of a growing, joining list fails in turn: what was accepted still draws and
 * nothing leaks. */
static void list_allocations(void) {
    HarnessQuad quad, other;
    const R_Mesh mesh = harness_quad(&quad, 1);
    R_Mesh many = harness_quad(&other, 1);
    CHECK(Sys_SetRenderResources(&mesh));
    long nth = 0;
    for (;; ++nth) {
        R_CommandList commands;
        R_Begin(&commands, NULL);
        harness_alloc_fail_at(nth);
        size_t accepted = 0;
        for (int i = 0; i < 48; ++i) {
            R_Pass pass;
            R_PassInit(&pass);
            /* Every fourth pass clears, so it starts a pass of its own instead of joining. */
            pass.clear_flags = i % 4 == 0 ? R_CLEAR_DEPTH : R_CLEAR_NONE;
            pass.mesh = i % 2 ? many : mesh;
            pass.mesh.textures = mesh.textures;
            pass.has_mesh = true;
            if (!R_SubmitPass(&commands, &pass))
                break;
            ++accepted;
        }
        const bool refused = harness_alloc_ok();
        size_t indices = 0;
        for (size_t p = 0; p < commands.pass_count; ++p)
            indices += commands.passes[p].mesh.index_count;
        CHECK(indices == accepted * mesh.index_count);
        CHECK(Sys_Render(&commands));
        R_Free(&commands);
        if (!refused)
            break;
    }
    CHECK(nth > 3);
}

static void packets_and_queues(void) {
    HarnessQuad quad;
    const R_Mesh mesh = harness_quad(&quad, 1);
    R_CommandList commands;
    CHECK(harness_scene(&commands, &mesh));
    long nth = 0;
    for (;; ++nth) {
        R_FramePacket packet = {0};
        harness_alloc_fail_at(nth);
        const bool ok = R_FramePacketCapture(&packet, &commands, R_TEXELS_COPY);
        const bool refused = harness_alloc_ok();
        CHECK(ok != refused && (ok || !packet.list.pass_count));
        R_FramePacketFree(&packet);
        if (!refused)
            break;
    }
    CHECK(nth == 2);
    R_Free(&commands);
    R_FramePacket packet = {0};
    CHECK(!R_FramePacketCapture(NULL, &commands, R_TEXELS_BORROW));
    CHECK(!R_FramePacketCapture(&packet, NULL, R_TEXELS_BORROW));

    CHECK(!R_FrameQueueCreate(1, R_FRAMEQUEUE_FIFO) && !R_FrameQueueCreate(4, R_FRAMEQUEUE_FIFO));
    for (nth = 0;; ++nth) {
        harness_alloc_fail_at(nth);
        R_FrameQueue *queue = R_FrameQueueCreate(R_FRAMEQUEUE_TRIPLE, R_FRAMEQUEUE_MAILBOX);
        const bool refused = harness_alloc_ok();
        CHECK(!queue == refused);
        R_FrameQueueDestroy(queue);
        if (!refused)
            break;
    }
    CHECK(nth > 0);
}

static bool decode(void *context, const unsigned char *input, size_t size, R_DecodedImage *out) {
    (void)context;
    out->rgba = malloc(4);
    if (!out->rgba || !size)
        return false;
    memset(out->rgba, input[0], 4);
    out->width = 1;
    out->height = 1;
    return input[0] != 0xFF; /* a refusing decoder that already allocated */
}

static void image_cache(void) {
    CHECK(!R_ImageCacheCreate(NULL, NULL, NULL));
    R_ImageCache *cache = NULL;
    for (long nth = 0; !cache; ++nth) {
        CHECK(nth < 8);
        harness_alloc_fail_at(nth);
        cache = R_ImageCacheCreate(NULL, decode, NULL);
        CHECK(!cache == harness_alloc_ok());
    }
    const unsigned char good = 7, bad = 0xFF;
    R_ImagePart part = {&good, 1};
    R_DecodedImage image;
    harness_alloc_fail_at(0); /* no memory for the job: the ask is deferred, not failed */
    CHECK(R_ImageCacheRequest(cache, &part, 1, &image) == R_IMAGE_PENDING && !image.rgba);
    CHECK(harness_alloc_ok());
    CHECK(R_ImageCacheRequest(cache, &part, 1, &image) == R_IMAGE_READY && image.rgba[0] == 7);
    free(image.rgba);
    part.bytes = &bad;
    CHECK(R_ImageCacheRequest(cache, &part, 1, &image) == R_IMAGE_FAILED && !image.rgba);
    CHECK(R_ImageCacheRequest(cache, &part, 1, &image) == R_IMAGE_FAILED);
    CHECK(R_ImageCacheRequest(cache, NULL, 1, &image) == R_IMAGE_FAILED);
    const R_ImagePart missing = {NULL, 4}, overflow[2] = {{&good, SIZE_MAX}, {&good, 2}};
    CHECK(R_ImageCacheRequest(cache, &missing, 1, &image) == R_IMAGE_FAILED);
    CHECK(R_ImageCacheRequest(cache, overflow, 2, &image) == R_IMAGE_FAILED);
    CHECK(R_ImageCacheRequest(cache, &part, 1, NULL) == R_IMAGE_FAILED);
    CHECK(R_ImageCacheRequest(NULL, &part, 1, &image) == R_IMAGE_FAILED);

    /* Fill past the first table with the rebuild refused: the ask waits, the table stays whole. */
    unsigned deferred = 0;
    for (uint32_t i = 0; i < 200; ++i) {
        const R_ImagePart key = {&i, sizeof i};
        harness_alloc_fail_at(0);
        R_ImageStatus status = R_ImageCacheRequest(cache, &key, 1, &image);
        CHECK(status == R_IMAGE_PENDING);
        CHECK(harness_alloc_ok());
        ++deferred;
        status = R_ImageCacheRequest(cache, &key, 1, &image);
        CHECK(status != R_IMAGE_PENDING);
        free(image.rgba);
    }
    CHECK(deferred == 200 && R_ImageCacheGetStats(cache).handed > 100);
    CHECK(R_ImageCacheGetStats(NULL).requests == 0);
    R_ImageCacheWait(NULL);
    R_ImageCacheDestroy(cache);
    R_ImageCacheDestroy(NULL);
}

static void render_thread(void) {
    static const R_HostSys sys = {
        .render = Sys_Draw, .present = Sys_Present, .set_msaa = Sys_SetMsaa};
    harness_fail.thread_start = true;
    CHECK(R_SmpSys(&sys, true) == &sys);
    harness_fail.thread_start = false;
    harness_fail.fence_init = true;
    CHECK(R_SmpSys(&sys, true) == &sys);
    harness_fail.fence_init = false;
    long nth = 0;
    for (;; ++nth) {
        harness_alloc_fail_at(nth);
        const R_HostSys *table = R_SmpSys(&sys, true);
        const bool refused = harness_alloc_ok();
        CHECK(table != NULL);
        if (table == &sys)
            CHECK(refused);
        (void)R_SmpSys(&sys, false);
        if (!refused)
            break;
    }
    CHECK(nth > 0);
    CHECK(R_SmpSys(NULL, true) == NULL);

    HarnessQuad quad;
    const R_Mesh mesh = harness_quad(&quad, 0);
    R_CommandList commands;
    CHECK(harness_scene(&commands, &mesh));
    const R_HostSys *table = R_SmpSys(&sys, true);
    CHECK(table != &sys && table->render && !table->window);
    const uint64_t failed = R_SmpGetStats().failed;
    CHECK(table->render(&commands));
    R_SmpDrain();

    /* A refused draw is reported exactly once: by its own render call when the render thread
     * already finished it, else by the next one. */
    harness_fail.draw = true;
    bool own = table->render(&commands);
    R_SmpDrain();
    harness_fail.draw = false;
    bool next = table->render(&commands);
    R_SmpDrain();
    CHECK(own != next);
    CHECK(table->render(&commands));
    R_SmpDrain();

    harness_fail.bind = true;
    unsigned draws = harness_seen.draws;
    own = table->render(&commands);
    R_SmpDrain();
    CHECK(harness_seen.draws == draws);
    harness_fail.bind = false;
    next = table->render(&commands);
    R_SmpDrain();
    CHECK(own != next);
    CHECK(R_SmpGetStats().failed == failed + 2);

    /* Without another render call, the present of the frame reports its refused draw, once, and shows nothing. */
    harness_fail.draw = true;
    own = table->render(&commands);
    const bool shown = table->present();
    harness_fail.draw = false;
    CHECK(own != shown);
    CHECK(table->render(&commands) && table->present());
    CHECK(R_SmpGetStats().failed == failed + 3);

    /* A packet with no memory is drawn on this thread and answers for itself. */
    (void)R_SmpSys(&sys, false);
    table = R_SmpSys(&sys, true);
    draws = harness_seen.draws;
    harness_alloc_fail_at(0);
    CHECK(table->render(&commands));
    CHECK(harness_alloc_ok() && harness_seen.draws == draws + 1);
    CHECK(table->present() && !table->set_msaa(3));
    CHECK(R_SmpSys(&sys, false) == &sys);
    R_Free(&commands);
}

int main(void) {
    harness_begin();
    CHECK(Sys_VideoInit("renderer", 640, 480, SYS_WINDOW_WINDOWED));
    bad_handles_and_limits();
    list_allocations();
    packets_and_queues();
    image_cache();
    render_thread();
    harness_end();
    return EXIT_SUCCESS;
}
