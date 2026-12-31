/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SYS_VIDEO_WINDOW_H
#define SYS_VIDEO_WINDOW_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/* What the GPU path did over a stretch of wall time, so a slow frame is told from a blocked one. Each drawn frame adds its
 * counts and the wall time it spent in each stage, and each swapchain image taken for the window adds the time the
 * acquire waited (where a display or compositor that is slow to release images shows). Once the stretch is long enough
 * the totals are written as one log line of averages and the next stretch starts. */
#define SYS_VIDEO_WINDOW_NS 5000000000ull /* the wall time one report covers */

typedef struct SysVideoFrame {
    uint32_t passes;
    uint32_t batches;
    uint32_t triangles;
    uint32_t pipeline_binds;
    uint32_t sampler_binds;
    uint32_t uniform_pushes;
    uint32_t state_sets; /* the viewport, scissor, camera uniforms and buffer binds set for a pass */
    uint64_t upload_bytes;
    uint64_t ring_ns;    /* the wait for the frame in flight before this one */
    uint64_t acquire_ns; /* the command buffer, and the swapchain image where the draw takes one */
    uint64_t targets_ns; /* the render targets */
    uint64_t encode_ns;  /* the uploads and the passes */
    uint64_t submit_ns;
} SysVideoFrame;

typedef struct SysVideoWindow {
    uint64_t start_ns; /* wall time the stretch began, 0 before the first report event */
    uint64_t frames;   /* frames drawn */
    uint64_t swaps;    /* swapchain images taken to show the window */
    uint64_t swap_wait_ns;
    SysVideoFrame sum;
} SysVideoWindow;

static inline void sys_video_window_begin(SysVideoWindow *window, uint64_t now_ns) {
    if (!window->start_ns)
        window->start_ns = now_ns ? now_ns : 1u;
}

static inline void sys_video_window_frame(SysVideoWindow *window, uint64_t now_ns, const SysVideoFrame *frame) {
    sys_video_window_begin(window, now_ns);
    ++window->frames;
    window->sum.passes += frame->passes;
    window->sum.batches += frame->batches;
    window->sum.triangles += frame->triangles;
    window->sum.pipeline_binds += frame->pipeline_binds;
    window->sum.sampler_binds += frame->sampler_binds;
    window->sum.uniform_pushes += frame->uniform_pushes;
    window->sum.state_sets += frame->state_sets;
    window->sum.upload_bytes += frame->upload_bytes;
    window->sum.ring_ns += frame->ring_ns;
    window->sum.acquire_ns += frame->acquire_ns;
    window->sum.targets_ns += frame->targets_ns;
    window->sum.encode_ns += frame->encode_ns;
    window->sum.submit_ns += frame->submit_ns;
}

/* A swapchain image was taken for the window, and the acquire waited wait_ns for it. */
static inline void sys_video_window_swap(SysVideoWindow *window, uint64_t now_ns, uint64_t wait_ns) {
    sys_video_window_begin(window, now_ns);
    ++window->swaps;
    window->swap_wait_ns += wait_ns;
}

/* Whether a report is due at now_ns: the stretch has run its length and drew or showed something. A clock that went back
 * is not due. */
static inline bool sys_video_window_due(const SysVideoWindow *window, uint64_t now_ns) {
    const bool worked = window->frames || window->swaps;
    const bool started = window->start_ns && worked;
    return started && now_ns >= window->start_ns &&
           now_ns - window->start_ns >= SYS_VIDEO_WINDOW_NS;
}

static inline double sys_video_window_avg(uint64_t total, uint64_t count) {
    return count ? (double)total / (double)count : 0.0;
}

/* Writes the report of the stretch to out and starts the next stretch at now_ns. Returns the length written. */
static inline size_t sys_video_window_report(SysVideoWindow *window, uint64_t now_ns, char *out, size_t size) {
    const uint64_t frames = window->frames;
    const double wall = now_ns > window->start_ns ? (double)(now_ns - window->start_ns) / 1e9 : 0.0;
    const SysVideoFrame *s = &window->sum;
    const double draw_rate = wall > 0.0 ? (double)frames / wall : 0.0;
    const int n = snprintf(
        out, size,
        "video: gpu %.1f s, %llu draws (%.1f/s), %llu swapchain frames (%.1f/s), present wait %.2f ms each; per draw: "
        "%.1f passes, %.1f batches, %.0f triangles, %.1f pipeline binds, %.1f sampler binds, %.1f uniform pushes, "
        "%.1f state sets, %.0f KiB uploaded; ms per draw: ring wait %.2f, command buffer %.2f, targets %.2f, encode %.2f, "
        "submit %.2f",
        wall, (unsigned long long)frames, draw_rate, (unsigned long long)window->swaps,
        wall > 0.0 ? (double)window->swaps / wall : 0.0, sys_video_window_avg(window->swap_wait_ns, window->swaps) / 1e6,
        sys_video_window_avg(s->passes, frames), sys_video_window_avg(s->batches, frames),
        sys_video_window_avg(s->triangles, frames), sys_video_window_avg(s->pipeline_binds, frames),
        sys_video_window_avg(s->sampler_binds, frames), sys_video_window_avg(s->uniform_pushes, frames),
        sys_video_window_avg(s->state_sets, frames), sys_video_window_avg(s->upload_bytes, frames) / 1024.0,
        sys_video_window_avg(s->ring_ns, frames) / 1e6, sys_video_window_avg(s->acquire_ns, frames) / 1e6,
        sys_video_window_avg(s->targets_ns, frames) / 1e6, sys_video_window_avg(s->encode_ns, frames) / 1e6,
        sys_video_window_avg(s->submit_ns, frames) / 1e6);
    *window = (SysVideoWindow){.start_ns = now_ns ? now_ns : 1u};
    if (n < 0 || !size)
        return 0u;
    return (size_t)n < size ? (size_t)n : size - 1u;
}

#endif
