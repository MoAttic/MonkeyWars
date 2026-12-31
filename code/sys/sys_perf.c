/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys_perf.h"

#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "qcommon/com_format.h"

enum { PERF_SAMPLES = 16384, PERF_REPORT_NS = 1000000000 };

static struct {
    bool enabled;
    bool started;          /* an iteration has been closed, so the times below hold */
    uint64_t second_start; /* start of the second being counted */
    uint64_t last;         /* end of the previous iteration */
    uint64_t pictures;
    uint64_t passes, batches, vertices, indices;
    uint64_t noted; /* pictures that reported what they asked of the renderer */
    uint32_t sample_us[PERF_SAMPLES];
    size_t sample_count;
    uint32_t worst_us; /* over every picture, the ones past the sample store too */
    unsigned seconds;
} perf;

/**
 * Orders two frame times.
 *
 * @param a First time.
 * @param b Second time.
 * @return Below zero, zero or above zero.
 */
static int compare_us(const void *a, const void *b) {
    const uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return (x > y) - (x < y);
}

/**
 * Reads an unsigned decimal number after blanks. A sign, a line break or a number past the type is refused.
 *
 * @param at Where to read.
 * @param value Receives the number.
 * @return True when a number was there.
 */
static bool read_count(const char *at, unsigned long long *value) {
    while (*at == ' ' || *at == '\t')
        ++at;
    if (*at < '0' || *at > '9')
        return false;
    char *end = nullptr;
    errno = 0;
    const unsigned long long parsed = strtoull(at, &end, 10);
    if (errno)
        return false;
    *value = parsed;
    return true;
}

/**
 * Reads the number after a label in a status text.
 *
 * @param status The text.
 * @param label The label with its colon, such as "VmRSS:".
 * @param value Receives the number.
 * @return True when the label was there with a number.
 */
static bool status_number(const char *status, const char *label, unsigned long long *value) {
    const char *at = strstr(status, label);
    return at && read_count(at + strlen(label), value);
}

/**
 * Reads the memory lines of a /proc/self/status text.
 *
 * @param status Text of the status file.
 * @param rss_kib Receives VmRSS in KiB.
 * @param peak_kib Receives VmHWM in KiB.
 * @return True when both lines were there.
 */
bool Sys_PerfParseStatus(const char *status, unsigned long long *rss_kib,
                         unsigned long long *peak_kib) {
    const bool given = status && rss_kib && peak_kib;
    return given && status_number(status, "VmRSS:", rss_kib) && status_number(status, "VmHWM:", peak_kib);
}

/**
 * Reads a whole small file into a buffer.
 *
 * @param path File to read.
 * @param text Receives the text, ended with a zero.
 * @param capacity Size of the buffer.
 * @return True when the file was read.
 */
static bool slurp(const char *path, char *text, size_t capacity) {
    FILE *file = fopen(path, "r");
    if (!file)
        return false;
    const size_t got = fread(text, 1, capacity - 1, file);
    if (fclose(file) != 0)
        (void)fprintf(stderr, "perf: cannot close %s\n", path);
    text[got] = '\0';
    return got > 0;
}

/**
 * Reads the major page faults of the process.
 *
 * @param faults Receives the count.
 * @return True when /proc/self/stat answered.
 */
static bool major_faults(unsigned long long *faults) {
    char text[1024];
    if (!slurp("/proc/self/stat", text, sizeof text))
        return false;
    const char *at = strrchr(text, ')');
    if (!at)
        return false;
    /* After the command name come state, ppid, pgrp, session, tty, tpgid, flags, minflt, cminflt and then majflt. */
    ++at;
    for (int field = 0; field < 9; ++field) {
        while (*at == ' ')
            ++at;
        while (*at && *at != ' ')
            ++at;
    }
    return read_count(at, faults);
}

/**
 * Drops what the second being counted holds.
 */
static void clear_second(void) {
    perf.pictures = 0;
    perf.passes = perf.batches = perf.vertices = perf.indices = perf.noted = 0;
    perf.sample_count = 0;
    perf.worst_us = 0;
}

/**
 * Starts or stops the log. Starting resets every counter.
 *
 * @param enabled True to log, false to stop and drop what was counted.
 */
void Sys_PerfSet(bool enabled) {
    perf.enabled = enabled;
    perf.started = false;
    perf.second_start = perf.last = 0;
    clear_second();
    perf.seconds = 0;
}

/**
 * Tells whether the log is on.
 *
 * @return True after Sys_PerfSet(true).
 */
bool Sys_PerfEnabled(void) {
    return perf.enabled;
}

/**
 * Counts what one picture asked of the renderer.
 *
 * @param picture The picture's passes and sizes.
 */
void Sys_PerfNotePicture(const SysPerfPicture *picture) {
    if (!perf.enabled || !picture)
        return;
    perf.passes += picture->passes;
    perf.batches += picture->batches;
    perf.vertices += picture->vertices;
    perf.indices += picture->indices;
    ++perf.noted;
}

/**
 * Prints the line of the second that ended.
 *
 * @param span_ns Length of the second in nanoseconds.
 */
static void report(uint64_t span_ns) {
    qsort(perf.sample_us, perf.sample_count, sizeof *perf.sample_us, compare_us);
    uint64_t sum = 0;
    for (size_t i = 0; i < perf.sample_count; ++i)
        sum += perf.sample_us[i];
    const size_t n = perf.sample_count;
    const double avg = n ? (double)sum / (double)n / 1000.0 : 0.0;
    const size_t p99_at = n ? (n - 1) * 99 / 100 : 0;
    const double p99 = n ? (double)perf.sample_us[p99_at] / 1000.0 : 0.0;
    const double worst = perf.worst_us / 1000.0;
    const double fps = (double)perf.pictures * 1e9 / (double)span_ns;
    const double per = perf.noted ? (double)perf.noted : 1.0;
    char status[4096];
    unsigned long long rss = 0, peak = 0, faults = 0;
    const bool have_memory = slurp("/proc/self/status", status, sizeof status) &&
                             Sys_PerfParseStatus(status, &rss, &peak) && major_faults(&faults);
    char memory[96];
    if (have_memory)
        Com_Text(memory, sizeof memory, "rss_mib=%.1f peak_mib=%.1f majflt=%llu",
                 (double)rss / 1024.0, (double)peak / 1024.0, faults);
    else
        Com_Text(memory, sizeof memory, "rss_mib=n/a peak_mib=n/a majflt=n/a");
    (void)fprintf(stderr,
            "perf: t=%u pictures=%" PRIu64
            " fps=%.1f ms_avg=%.2f ms_p99=%.2f ms_max=%.2f passes=%.1f batches=%.1f "
            "vertices=%.0f indices=%.0f %s\n",
            perf.seconds, perf.pictures, fps, avg, p99, worst, (double)perf.passes / per,
            (double)perf.batches / per, (double)perf.vertices / per, (double)perf.indices / per,
            memory);
}

/**
 * Closes one iteration of the frame loop and prints the line of the second when one has passed.
 *
 * @param now_ns The time on the Sys_Nanoseconds clock at the end of the iteration.
 */
void Sys_PerfFrame(uint64_t now_ns) {
    if (!perf.enabled)
        return;
    /* The first iteration, or a clock that stepped back, starts a fresh second. */
    if (!perf.started || now_ns < perf.last) {
        perf.started = true;
        perf.last = perf.second_start = now_ns;
        clear_second();
        return;
    }
    const uint64_t frame_us = (now_ns - perf.last) / 1000;
    perf.last = now_ns;
    ++perf.pictures;
    const uint32_t held_us = frame_us > UINT32_MAX ? UINT32_MAX : (uint32_t)frame_us;
    if (held_us > perf.worst_us)
        perf.worst_us = held_us;
    if (perf.sample_count < PERF_SAMPLES)
        perf.sample_us[perf.sample_count++] = held_us;
    if (now_ns - perf.second_start < PERF_REPORT_NS)
        return;
    ++perf.seconds;
    report(now_ns - perf.second_start);
    perf.second_start = now_ns;
    clear_second();
}
