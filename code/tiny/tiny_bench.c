/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "tiny/tiny_bench.h"

#include <stdlib.h>
#include <sys/resource.h>
#include <time.h>

#include "qcommon/com_hash.h"
#include "tiny/tiny_scene.h"
#include "tiny/tiny_view.h"

static constexpr double NS_A_MS = 1e6;
static constexpr double NS_A_SECOND = 1e9;
static constexpr double BYTES_A_MIB = 1024.0 * 1024.0;

/** Reads a clock of the system. */
static uint64_t read_clock(clockid_t clock) {
    struct timespec now = {0};
    if (clock_gettime(clock, &now) != 0)
        abort();
    return (uint64_t)now.tv_sec * 1000000000u + (uint64_t)now.tv_nsec;
}

static uint64_t steady_ns(void) {
    return read_clock(CLOCK_MONOTONIC);
}

static uint64_t process_ns(void) {
    return read_clock(CLOCK_PROCESS_CPUTIME_ID);
}

static uint64_t process_peak(void) {
    struct rusage used = {0};
    if (getrusage(RUSAGE_SELF, &used) != 0)
        abort();
    return (uint64_t)used.ru_maxrss * 1024u; /* Linux counts it in KiB */
}

static double machine_load(void) {
    double load = 0.0;
    if (getloadavg(&load, 1) != 1)
        abort();
    return load;
}

TinyHost Tiny_HostReal(void) {
    return (TinyHost){steady_ns, process_ns, process_peak, machine_load};
}

/** Orders frame times, the longest first. */
static int longer_first(const void *a, const void *b) {
    const uint64_t left = *(const uint64_t *)a;
    const uint64_t right = *(const uint64_t *)b;
    return (left < right) - (left > right);
}

/** The rate of the first frames of a list. */
static double rate_of(const uint64_t *frame_ns, size_t count) {
    uint64_t total = 0;
    for (size_t i = 0; i < count; i++)
        total += frame_ns[i];
    return total == 0 ? 0.0 : (double)count * NS_A_SECOND / (double)total;
}

/** The time that a share of the frames, in percent, does not go over. */
static double share_ms(const uint64_t *sorted, size_t count, size_t percent) {
    const size_t at = count * percent / 100u;
    const size_t index = at < count ? at : count - 1u;
    return (double)sorted[count - 1u - index] / NS_A_MS;
}

bool Tiny_Sum(uint64_t *frame_ns, size_t count, TinyNumbers *out) {
    if (count == 0)
        return false;
    qsort(frame_ns, count, sizeof *frame_ns, longer_first);
    *out = (TinyNumbers){.frames = count,
                         .least_fps = rate_of(frame_ns, 1),
                         .average_fps = rate_of(frame_ns, count),
                         .low_fps = rate_of(frame_ns, (count + 99u) / 100u),
                         .p50_ms = share_ms(frame_ns, count, 50),
                         .p95_ms = share_ms(frame_ns, count, 95),
                         .p99_ms = share_ms(frame_ns, count, 99)};
    return true;
}

/** What a run works with. */
typedef struct Work {
    const TinyRun *run;
    const TinyHost *host;
    TinyScene *scene;
    TinyView *view;
    uint64_t *frame_ns;
} Work;

/** Takes the picture into the hash of a run. */
static void hash_picture(const Work *work, TinyResult *out) {
    const uint32_t *pixels = Tiny_ViewPixels(work->view);
    const size_t count = (size_t)work->run->width * work->run->height;
    for (size_t i = 0; i < count; i++)
        out->pictures = Com_Fnv64(out->pictures, pixels[i]);
}

/** Builds and draws one frame and returns its time, 0 when it failed. */
static uint64_t time_frame(const Work *work, uint32_t frame) {
    const uint64_t start = work->host->now_ns();
    const R_CommandList *list =
        Tiny_SceneFrame(work->scene, frame, work->run->width, work->run->height);
    if (list == nullptr || !Tiny_ViewDraw(work->view, list))
        return 0;
    const uint64_t spent = work->host->now_ns() - start;
    return spent > 0 ? spent : 1u;
}

/** Draws every frame of a run. */
static bool draw_frames(const Work *work, TinyResult *out) {
    const TinyRun *run = work->run;
    uint64_t cpu = 0;
    for (uint32_t frame = 0; frame < run->frames; frame++) {
        const uint64_t cpu_start = work->host->cpu_ns();
        const uint64_t spent = time_frame(work, frame);
        if (spent == 0)
            return false;
        if (frame >= run->warm) {
            cpu += work->host->cpu_ns() - cpu_start;
            work->frame_ns[frame - run->warm] = spent;
        }
        if (frame == 0 || frame + 1u == run->frames)
            hash_picture(work, out);
    }
    const size_t count = run->frames - run->warm;
    if (!Tiny_Sum(work->frame_ns, count, &out->numbers))
        return false;
    out->triangles = Tiny_ViewTriangles(work->view);
    out->numbers.cpu_ms = (double)cpu / (double)count / NS_A_MS;
    const uint64_t peak = work->host->peak_bytes();
    out->numbers.peak_mib = (double)peak / BYTES_A_MIB;
    out->numbers.load = work->host->load();
    return true;
}

bool Tiny_Bench(const TinyRun *run, const TinyHost *host, const TinySink *sink, TinyResult *out) {
    *out = (TinyResult){.pictures = COM_FNV64_OFFSET};
    if (run->frames <= run->warm)
        return false;
    Work work = {.run = run, .host = host};
    work.view = Tiny_ViewCreate(run->width, run->height);
    if (work.view == nullptr)
        return false;
    work.scene = Tiny_SceneCreate();
    work.frame_ns = calloc(run->frames - run->warm, sizeof *work.frame_ns);
    bool done = work.scene != nullptr && work.frame_ns != nullptr && draw_frames(&work, out);
    if (done && sink != nullptr)
        done = sink->take(sink->self, Tiny_ViewPixels(work.view), run->width, run->height);
    free(work.frame_ns);
    Tiny_SceneDestroy(work.scene);
    Tiny_ViewDestroy(work.view);
    return done;
}

bool Tiny_Report(FILE *stream, const TinyRun *run, const TinyResult *result) {
    const TinyNumbers *n = &result->numbers;
    const int scene = fprintf(
        stream, "tiny: renderer=software output=%ux%u threads=1 triangles=%zu pictures=%016llx\n",
        run->width, run->height, result->triangles, (unsigned long long)result->pictures);
    const int numbers =
        fprintf(stream,
                "benchmark: frames=%zu min_fps=%.2f average_fps=%.2f low1_fps=%.2f "
                "frame_ms p50=%.3f p95=%.3f p99=%.3f cpu_ms=%.3f gpu_ms=unavailable "
                "peak_ram_mib=%.2f load=%.2f\n",
                n->frames, n->least_fps, n->average_fps, n->low_fps, n->p50_ms, n->p95_ms,
                n->p99_ms, n->cpu_ms, n->peak_mib, n->load);
    return scene > 0 && numbers > 0;
}
