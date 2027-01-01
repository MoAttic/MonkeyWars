/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "tiny/tiny_bench.h"

#include <math.h>
#include <stdlib.h>
#include <sys/resource.h>
#include <time.h>

#include "qcommon/com_hash.h"
#include "tiny/tiny_pool.h"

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
    TinyPool *pool;
    TinyScene *scene;
    TinyView *view;
    uint64_t *frame_ns;
    double read_ns; /* what a read of the clock takes */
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

/** Adds the stages of the last picture, in nanoseconds, to a sum. */
static void add_stages(const Work *work, TinyStages *sum) {
    const TinyStages *stages = Tiny_ViewStages(work->view);
    for (size_t i = 0; i < TINY_STAGES; i++) {
        sum->ns[i] += stages->ns[i];
        sum->reads[i] += stages->reads[i];
    }
}

/** Measures a read of the clock. */
static double time_read(const TinyHost *host) {
    enum { READS = 1024 };
    const uint64_t start = host->now_ns();
    for (size_t i = 1; i < READS; i++)
        (void)host->now_ns();
    return (double)(host->now_ns() - start) / (double)READS;
}

/** Takes the reads of the clock out of the stages. A read also holds up the work around it, so the
 * stages are then brought down to the processor time of the frames when they go over it. */
static void fit_stages(const Work *work, const TinyStages *stages, uint64_t cpu, TinyNumbers *out) {
    double total = 0.0;
    for (size_t i = 0; i < TINY_STAGES; i++) {
        const double reads = work->read_ns * (double)stages->reads[i];
        out->stage_ms[i] = fmax((double)stages->ns[i] - reads, 0.0);
        total += out->stage_ms[i];
    }
    const double scale = total > (double)cpu ? (double)cpu / total : 1.0;
    for (size_t i = 0; i < TINY_STAGES; i++)
        out->stage_ms[i] *= scale / (double)out->frames / NS_A_MS;
}

/** Draws every frame of a run. */
static bool draw_frames(const Work *work, TinyResult *out) {
    const TinyRun *run = work->run;
    uint64_t cpu = 0;
    TinyStages stages = {0};
    for (uint32_t frame = 0; frame < run->frames; frame++) {
        const uint64_t cpu_start = work->host->cpu_ns();
        const uint64_t spent = time_frame(work, frame);
        if (spent == 0)
            return false;
        if (frame >= run->warm) {
            cpu += work->host->cpu_ns() - cpu_start;
            work->frame_ns[frame - run->warm] = spent;
            add_stages(work, &stages);
        }
        if (frame == 0 || frame + 1u == run->frames)
            hash_picture(work, out);
    }
    const size_t count = run->frames - run->warm;
    if (!Tiny_Sum(work->frame_ns, count, &out->numbers))
        return false;
    out->triangles = Tiny_ViewTriangles(work->view);
    out->numbers.cpu_ms = (double)cpu / (double)count / NS_A_MS;
    fit_stages(work, &stages, cpu, &out->numbers);
    const uint64_t peak = work->host->peak_bytes();
    out->numbers.peak_mib = (double)peak / BYTES_A_MIB;
    out->numbers.load = work->host->load();
    return true;
}

bool Tiny_Bench(const TinyRun *run, const TinyHost *host, const TinySink *sink, TinyResult *out) {
    *out = (TinyResult){.pictures = COM_FNV64_OFFSET};
    if (run->frames <= run->warm)
        return false;
    Work work = {.run = run, .host = host, .pool = Tiny_PoolCreate(run->threads)};
    if (work.pool == nullptr)
        return false;
    if (run->stages)
        work.read_ns = time_read(host);
    work.view = Tiny_ViewCreate(&(TinyViewSpec){.width = run->width,
                                                .height = run->height,
                                                .workers = Tiny_PoolWorkers(work.pool),
                                                .now_ns = run->stages ? host->now_ns : nullptr});
    if (work.view == nullptr) {
        Tiny_PoolDestroy(work.pool);
        return false;
    }
    work.scene = Tiny_SceneCreate(&run->scene);
    work.frame_ns = calloc(run->frames - run->warm, sizeof *work.frame_ns);
    bool done = work.scene != nullptr && work.frame_ns != nullptr && draw_frames(&work, out);
    if (done && sink != nullptr)
        done = sink->take(sink->self, Tiny_ViewPixels(work.view), run->width, run->height);
    free(work.frame_ns);
    Tiny_SceneDestroy(work.scene);
    Tiny_ViewDestroy(work.view);
    Tiny_PoolDestroy(work.pool);
    return done;
}

/** Prints the line of the stages. */
static bool report_stages(FILE *stream, const TinyNumbers *numbers) {
    static const char *const names[TINY_STAGES] = {"clear",  "transform", "clip", "setup", "depth",
                                                   "sample", "shade",     "fog",  "blend", "hud"};
    bool written = fprintf(stream, "stages_ms:") > 0;
    for (size_t i = 0; i < TINY_STAGES; i++)
        written = fprintf(stream, " %s=%.3f", names[i], numbers->stage_ms[i]) > 0 && written;
    return fprintf(stream, "\n") > 0 && written;
}

bool Tiny_Report(FILE *stream, const TinyRun *run, const TinyResult *result) {
    const TinyNumbers *n = &result->numbers;
    const int scene = fprintf(
        stream, "tiny: renderer=software output=%ux%u threads=%u triangles=%zu pictures=%016llx\n",
        run->width, run->height, run->threads, result->triangles,
        (unsigned long long)result->pictures);
    const int numbers =
        fprintf(stream,
                "benchmark: frames=%zu min_fps=%.2f average_fps=%.2f low1_fps=%.2f "
                "frame_ms p50=%.3f p95=%.3f p99=%.3f cpu_ms=%.3f gpu_ms=unavailable "
                "peak_ram_mib=%.2f load=%.2f\n",
                n->frames, n->least_fps, n->average_fps, n->low_fps, n->p50_ms, n->p95_ms,
                n->p99_ms, n->cpu_ms, n->peak_mib, n->load);
    const bool staged = !run->stages || report_stages(stream, n);
    return scene > 0 && numbers > 0 && staged;
}
