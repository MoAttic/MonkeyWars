/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The audio tap of the debug flavour (n64c_audio.h), linked only when RAGE_DEBUG_SWITCHES is on, in place of
 * n64c_audio_tap_off.c.
 *
 * N64C_RELEASE_AUDIO_CAPTURE: what the sink gets, appended as raw s16 stereo; <path>.rate holds "<rate>\n", replaced whole
 * whenever the rate changes, so a reader can wrap the growing file as WAV while it plays. It keeps to wall time: a block is
 * written only while the file holds less than the wall time since its first block plus TAP_LEAD_MS, so a guest faster than
 * real time (N64C_SPEED) is heard in real-time snippets, skipping the rest. Host-only: the guest's AI FIFO and clock never
 * see it. */
#include "n64c_audio.h"
#include <stdio.h>
#include <time.h>

#define TAP_LEAD_MS 250
static FILE *tap;
static uint32_t tap_rate;
static double tap_seconds; /* audio written, in seconds */
static struct timespec tap_start;
static int tap_started;
static char tap_rate_path[1024];

void n64c_audio_tap_close(void)
{
    if (tap) fclose(tap);
    tap = NULL;
    tap_rate = 0;
    n64c_audio_set_tap(NULL);
}

static int tap_note_rate(uint32_t rate)
{
    char tmp[sizeof tap_rate_path + 4];
    snprintf(tmp, sizeof tmp, "%s.tmp", tap_rate_path);
    FILE *f = fopen(tmp, "w");
    int ok = f && fprintf(f, "%u\n", (unsigned)rate) > 0;
    if (f && fclose(f)) ok = 0;
    return ok && !rename(tmp, tap_rate_path);
}

static void tap_write(const int16_t *frames, size_t count, uint32_t rate)
{
    if (tap && rate != tap_rate) {
        if (tap_note_rate(rate)) tap_rate = rate;
        else n64c_audio_tap_close();
    }
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    if (tap && !tap_started) {
        tap_start = now;
        tap_started = 1;
    }
    double wall = (double)(now.tv_sec - tap_start.tv_sec) + (now.tv_nsec - tap_start.tv_nsec) / 1e9;
    if (tap && rate && tap_seconds < wall + TAP_LEAD_MS / 1000.0) {
        if (fwrite(frames, 2 * sizeof *frames, count, tap) != count || fflush(tap)) n64c_audio_tap_close();
        else tap_seconds += (double)count / rate;
    }
}

int n64c_audio_tap(const char *path)
{
    n64c_audio_tap_close();
    if (!path) return 1;
    if (snprintf(tap_rate_path, sizeof tap_rate_path, "%s.rate", path) >= (int)sizeof tap_rate_path) return 0;
    tap = fopen(path, "ab");
    tap_seconds = 0;
    tap_started = 0;
    if (tap) n64c_audio_set_tap(tap_write);
    return tap != NULL;
}
