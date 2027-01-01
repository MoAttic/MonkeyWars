/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "r_smp.h"
#include "qcommon/com_note.h"
#include "renderer/r_framequeue.h"
#include "sys/sys_gpu.h"
#include "sys/sys_thread.h"
#include <stdatomic.h>
#include <stdio.h>

/* The frame thread owns the write side of the queue and every call into the platform but Sys_Draw. The render thread
 * owns the read side and Sys_Draw. The fence counts the packets drawn, so a drain is a wait for the fence to reach the
 * last packet published. A draw the platform refused is kept until the next render or present call returns it. A frame
 * renders once and then presents, so its own present reports it and nothing of the frame is left in flight.
 *
 * The GPU device is current on one thread at a time. The frame thread lets go of it when the render thread starts and
 * after the platform's init (Sys_VideoUnbindThread), the render thread takes it for each draw and gives it back
 * (Sys_VideoBindThread and Sys_VideoUnbindThread), and every other platform call takes it for its own length, so one body
 * serves a device with no context (SDL_GPU) and one whose context follows a thread (OpenGL ES). */

static struct {
    const R_HostSys *inner;
    R_HostSys table;
    R_FrameQueue *queue;
    Sys_Thread *thread;
    Sys_Fence drawn;
    uint64_t published;
    _Atomic bool refused;
    _Atomic uint64_t stats_drawn, stats_drains, stats_failed;
} smp;

/**
 * The body of the render thread: draws each packet in order until the queue closes.
 *
 * @param context Unused.
 * @return 0.
 */
static int render_main(void *context) {
    (void)context;
    const R_FramePacket *packet;
    while ((packet = R_FrameQueueBeginRead(smp.queue, R_FRAMEQUEUE_FOREVER)) != NULL) {
        const bool bound = Sys_VideoBindThread();
        if (!bound || !smp.inner->render(&packet->list)) {
            atomic_store(&smp.refused, true);
            atomic_fetch_add(&smp.stats_failed, 1);
        }
        if (bound)
            Sys_VideoUnbindThread();
        const uint64_t sequence = packet->sequence;
        R_FrameQueueEndRead(smp.queue, packet);
        atomic_fetch_add(&smp.stats_drawn, 1);
        Sys_FenceSignal(&smp.drawn, sequence);
    }
    return 0;
}

/**
 * Waits until the render thread drew every published packet. Without a render thread there is nothing to wait for. A
 * caller that changes the device or the thread layout calls it so no GPU work is in flight.
 */
void R_SmpDrain(void) {
    if (!smp.thread || Sys_FenceReached(&smp.drawn, smp.published))
        return;
    atomic_fetch_add(&smp.stats_drains, 1);
    Sys_FenceWait(&smp.drawn, smp.published);
}

/**
 * Stops the render thread after it drew what was published, and frees the queue.
 */
static void stop_thread(void) {
    if (!smp.thread)
        return;
    R_SmpDrain();
    R_FrameQueueClose(smp.queue);
    (void)Sys_ThreadJoin(smp.thread);
    smp.thread = NULL;
    R_FrameQueueDestroy(smp.queue);
    smp.queue = NULL;
    Sys_FenceClose(&smp.drawn);
    (void)Sys_VideoBindThread(); /* the frame thread draws and presents on its own again */
}

/**
 * Hands a command list to the render thread.
 *
 * @param commands The list; the packet copies all of it, texels too, so the caller may reuse it at once.
 * @return False when an earlier draw was refused (this list is still drawn); a list the packet cannot hold is drawn
 *         here and answers for itself.
 */
static bool smp_render(const R_CommandList *commands) {
    R_FramePacket *packet = R_FrameQueueBeginWrite(smp.queue);
    if (packet && R_FramePacketCapture(packet, commands, R_TEXELS_BORROW)) {
        R_FrameQueuePublish(smp.queue, packet);
        smp.published = packet->sequence;
        return !atomic_exchange(&smp.refused, false);
    }
    if (packet)
        R_FrameQueueCancelWrite(smp.queue, packet);
    R_SmpDrain();
    const bool refused = atomic_exchange(&smp.refused, false);
    return smp.inner->render(commands) && !refused;
}

static bool smp_init(const Sys_Config *config) {
    R_SmpDrain();
    const bool ok = smp.inner->init(config);
    if (ok)
        Sys_VideoUnbindThread(); /* the device was made on this thread, the render thread takes it for each draw */
    return ok;
}
static void smp_shutdown(void) {
    stop_thread();
    smp.inner->shutdown();
}
static bool smp_poll_input(Sys_Input *input) {
    R_SmpDrain();
    return smp.inner->poll_input(input);
}
static bool smp_apply_display(const Sys_DisplayRequest *request, char *error, size_t error_size) {
    R_SmpDrain();
    return smp.inner->apply_display(request, error, error_size);
}
static bool smp_get_display_info(Sys_DisplayInfo *info) {
    R_SmpDrain();
    return smp.inner->get_display_info(info);
}
static bool smp_get_topology(Sys_MonitorInfo *monitors, size_t capacity, size_t *count, char *renderer,
                             size_t renderer_size, char *adapter, size_t adapter_size) {
    R_SmpDrain();
    return smp.inner->get_topology(monitors, capacity, count, renderer, renderer_size, adapter, adapter_size);
}
static bool smp_set_present_mode(Sys_PresentMode mode) {
    R_SmpDrain();
    return smp.inner->set_present_mode(mode);
}
static bool smp_set_msaa(uint32_t samples) {
    R_SmpDrain();
    return smp.inner->set_msaa(samples);
}
static bool smp_set_monitor(uint32_t monitor) {
    R_SmpDrain();
    return smp.inner->set_monitor(monitor);
}
static void smp_set_lifecycle_hook(Sys_LifecycleHook hook, void *context) {
    R_SmpDrain();
    smp.inner->set_lifecycle_hook(hook, context);
}
static void smp_set_audio_device_hook(Sys_AudioDeviceHook hook, void *context) {
    R_SmpDrain();
    smp.inner->set_audio_device_hook(hook, context);
}
static uint64_t smp_lifecycle_epoch(void) {
    R_SmpDrain();
    return smp.inner->lifecycle_epoch();
}
static bool smp_present(void) {
    R_SmpDrain();
    /* As with r_smp 0, a frame whose draw was refused fails here and the picture before it is not shown again. */
    return !atomic_exchange(&smp.refused, false) && smp.inner->present();
}
static bool smp_capture_to_memory(unsigned char **rgb, uint32_t *width, uint32_t *height) {
    R_SmpDrain();
    return smp.inner->capture_to_memory(rgb, width, height);
}
static void smp_free_capture(unsigned char *rgb) {
    smp.inner->free_capture(rgb);
}
static bool smp_arm_capture(void) {
    R_SmpDrain();
    return smp.inner->arm_capture();
}
static bool smp_read_armed_capture(unsigned char **rgb, uint32_t *width, uint32_t *height) {
    R_SmpDrain();
    return smp.inner->read_armed_capture(rgb, width, height);
}
static bool smp_capture_file(const char *path) {
    R_SmpDrain();
    return smp.inner->capture_file(path);
}
static bool smp_render_target_size(uint32_t *width, uint32_t *height) {
    R_SmpDrain();
    return smp.inner->render_target_size(width, height);
}
static bool smp_update_resources(const R_Mesh *resources, size_t keep) {
    R_SmpDrain();
    return smp.inner->update_resources(resources, keep);
}
static bool smp_video_size(uint32_t *width, uint32_t *height) {
    R_SmpDrain();
    return smp.inner->video_size(width, height);
}
static struct SDL_Window *smp_window(void) {
    R_SmpDrain();
    return smp.inner->window();
}
static bool smp_msaa_supported(uint32_t samples) {
    R_SmpDrain();
    return smp.inner->msaa_supported(samples);
}
static bool smp_capture_pending(void) {
    R_SmpDrain();
    return smp.inner->capture_pending();
}
static bool smp_set_brightness(int percent) {
    R_SmpDrain();
    return smp.inner->set_brightness(percent);
}
static bool smp_set_texture_filter(int mode) {
    R_SmpDrain();
    return smp.inner->set_texture_filter(mode);
}
static bool smp_set_world_smooth(int on) {
    R_SmpDrain();
    return smp.inner->set_world_smooth(on);
}
static bool smp_set_window_mode(int mode) {
    R_SmpDrain();
    return smp.inner->set_window_mode(mode);
}
static void smp_set_event_hook(R_HostEventHookFn hook, void *context) {
    R_SmpDrain();
    smp.inner->set_event_hook(hook, context);
}
static bool smp_set_render_size(uint32_t width, uint32_t height) {
    R_SmpDrain();
    return smp.inner->set_render_size(width, height);
}

/* Each entry the platform has is replaced by its draining twin; an entry it lacks stays NULL. */
#define SMP_WRAP(name) smp.table.name = sys->name ? smp_##name : NULL

/**
 * Gives the table the host opens with.
 *
 * @param sys The platform's table.
 * @param smp_on r_smp.
 * @return sys for r_smp 0 or when the render thread cannot start, else the wrapped table.
 */
const R_HostSys *R_SmpSys(const R_HostSys *sys, bool smp_on) {
    stop_thread();
    if (!sys || !smp_on || !sys->render)
        return sys;
    smp.inner = sys;
    atomic_store(&smp.refused, false);
    smp.published = 0;
    if (!Sys_FenceInit(&smp.drawn, 0))
        return sys;
    smp.queue = R_FrameQueueCreate(R_FRAMEQUEUE_DOUBLE, R_FRAMEQUEUE_FIFO);
    smp.thread = smp.queue ? Sys_ThreadStart("render", render_main, NULL) : NULL;
    if (!smp.thread) {
        R_FrameQueueDestroy(smp.queue);
        smp.queue = NULL;
        Sys_FenceClose(&smp.drawn);
        (void)fprintf(stderr, "r_smp: the render thread did not start, drawing on the frame thread\n");
        return sys;
    }
    Sys_VideoUnbindThread(); /* a device made before this call is current here, and the render thread needs it */
    smp.table = *sys;
    SMP_WRAP(init);
    SMP_WRAP(shutdown);
    SMP_WRAP(poll_input);
    SMP_WRAP(apply_display);
    SMP_WRAP(get_display_info);
    SMP_WRAP(get_topology);
    SMP_WRAP(set_present_mode);
    SMP_WRAP(set_msaa);
    SMP_WRAP(set_monitor);
    SMP_WRAP(set_lifecycle_hook);
    SMP_WRAP(set_audio_device_hook);
    SMP_WRAP(lifecycle_epoch);
    SMP_WRAP(present);
    SMP_WRAP(capture_to_memory);
    SMP_WRAP(free_capture);
    SMP_WRAP(arm_capture);
    SMP_WRAP(read_armed_capture);
    SMP_WRAP(capture_file);
    SMP_WRAP(render_target_size);
    SMP_WRAP(update_resources);
    SMP_WRAP(render);
    SMP_WRAP(video_size);
    SMP_WRAP(window);
    SMP_WRAP(msaa_supported);
    SMP_WRAP(capture_pending);
    SMP_WRAP(set_brightness);
    SMP_WRAP(set_texture_filter);
    SMP_WRAP(set_world_smooth);
    SMP_WRAP(set_window_mode);
    SMP_WRAP(set_event_hook);
    SMP_WRAP(set_render_size);
    Com_Note("r_smp: drawing on the render thread");
    return &smp.table;
}

/**
 * Reads the render thread's counters.
 *
 * @return A copy of the counters.
 */
R_SmpStats R_SmpGetStats(void) {
    return (R_SmpStats){atomic_load(&smp.stats_drawn), atomic_load(&smp.stats_drains),
                        atomic_load(&smp.stats_failed)};
}
