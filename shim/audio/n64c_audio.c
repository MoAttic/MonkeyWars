/* SPDX-License-Identifier: GPL-3.0-or-later */
/* AI DMA submission to a native S16 stereo sink.
 * Completion means copied to the host sink, not played by the physical device.
 * The two-entry DMA FIFO is modeled on the virtual clock (osAiGetStatus); the AI interrupt follows each buffer's end on it. */
#include "n64c_audio.h"
#include "../core/n64c_internal.h"
#include "../core/n64c_system.h"
#include "snd_sdl.h"
#include <stdio.h>
#include <fenv.h>
#include "../core/n64c_host_fpu.h"

static N64aPcmSink pcm_sink;
static void *pcm_user;
static u32 sample_rate = 32000;
static OSTime fifo_end[2]; /* virtual time each held buffer finishes playing, oldest first */
static u32 fifo_count;
static void fifo_drain_to(OSTime now)
{
    while (fifo_count && fifo_end[0] <= now) {
        fifo_end[0] = fifo_end[1];
        fifo_count--;
    }
}
static void fifo_drain(void) { fifo_drain_to(osGetTime()); }
static void buffer_done(void);

/* A tap (n64c_audio.h) sees each block before the sink does. The debug flavour installs one; the product has none. */
static N64cAudioTap audio_tap;
void n64c_audio_set_tap(N64cAudioTap tap) { audio_tap = tap; }
static void tapped_sink(void *user, const int16_t *frames, size_t count, uint32_t rate)
{
    (void)user;
    if (audio_tap) audio_tap(frames, count, rate);
    (pcm_sink ? pcm_sink : S_SubmitPcm)(pcm_user, frames, count, rate);
}

void n64c_set_audio_sink(N64aPcmSink sink, void *user)
{
    S_Shutdown();
    pcm_sink = sink;
    pcm_user = user;
}

void n64c_audio_reset(void)
{
    n64c_set_audio_sink(NULL, NULL);
    n64c_audio_tap_close();
    sample_rate = 32000;
    fifo_count = 0;
}

/* The AI interrupt: the buffer at the head of the FIFO has played, so a slot is free for the next one. */
static void buffer_done(void)
{
    fifo_drain_to(n64c_clock_now());
    n64c_event_post(OS_EVENT_AI);
}
s32 osAiSetFrequency(u32 frequency)
{
    if (frequency < 4000 || frequency > 192000) return -1;
    sample_rate = frequency;
    return (s32)sample_rate;
}

s32 osAiSetNextBuffer(void *buffer, u32 bytes)
{
    /* Whole stereo frames, and the converter's 24-bit addressing limit. */
    if (!buffer || !bytes || (bytes & 3u) || bytes > 0x1000000u || ((uintptr_t)buffer & 3u)) return -1;
    fifo_drain();
    if (fifo_count == 2) return -1; /* both FIFO entries held */
    { /* Sink work on the guest thread uses the host FPU environment. */
        N64C_HOST_FPU_SCOPE();
        n64a_ai_submit(buffer, 0, bytes, sample_rate, tapped_sink, NULL);
    }
    /* Plays after the buffer ahead of it, at the rate in force now; frames * counter / rate in exact integers. */
    OSTime start = fifo_count ? fifo_end[fifo_count - 1] : osGetTime();
    fifo_end[fifo_count++] = start + ((OSTime)(bytes / 4u) * OS_CPU_COUNTER + sample_rate - 1) / sample_rate;
    n64c_clock_arm_ai(fifo_end[fifo_count - 1], buffer_done); /* this buffer's own AI interrupt, as audio_sdl.cpp queue() */
    return 0;
}

u32 osAiGetLength(void) { return 0; } /* DMA has been copied before submission returns. */
u32 osAiGetStatus(void)
{
    fifo_drain();
    return (fifo_count == 2 ? AI_STATUS_FIFO_FULL : 0u) | (fifo_count ? AI_STATUS_DMA_BUSY : 0u);
}
