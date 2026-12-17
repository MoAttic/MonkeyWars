/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Public AI path: channel order, conversion, chunking, rates, and completion. */
#include "../audio/n64c_audio.h"
#include "../core/n64c_internal.h"
#include "../core/n64c_mmio.h"
#include "../audio/snd_dma.h"
#include <fenv.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)
typedef struct {
    size_t frames, calls;
    u32 rate;
    OSMesgQueue *events;
} Sink;
static void receive(void *user, const int16_t *samples, size_t count, uint32_t rate)
{
    Sink *sink = user;
    CHECK(rate == sink->rate);
    CHECK(count > 0 && count <= 256);
    OSMesg msg;
    CHECK(osRecvMesg(sink->events, &msg, OS_MESG_NOBLOCK) == -1);
    for (size_t i = 0; i < count; i++) {
        CHECK(samples[2*i] == (int16_t)((sink->frames+i) - 150));
        CHECK(samples[2*i+1] == (int16_t)(30000 - (sink->frames+i)));
    }
    sink->frames += count;
    sink->calls++;
    volatile double host = 1.0;
    host /= 3.0; /* host work a sink does (a stream's conversion, the tap's seconds): raises FE_INEXACT here */
    CHECK(fegetround() == FE_TONEAREST); /* the sink runs in the default environment, not the guest's */
}
static void drop(void *user, const int16_t *samples, size_t count, uint32_t rate)
{
    (void)user; (void)samples; (void)count; (void)rate;
}

enum { RATE = 32000, PREFILL = RATE * S_TARGET_VIS / S_GUEST_VI_HZ, RAMP = RATE / S_RAMP_CUTOFF_HZ,
       CAPACITY = (RATE * S_CAPACITY_VIS + S_GUEST_VI_HZ - 1) / S_GUEST_VI_HZ };

static void constant(int16_t *pcm, size_t frames, int16_t left, int16_t right)
{
    for (size_t i = 0; i < frames; ++i) {
        pcm[2 * i] = left;
        pcm[2 * i + 1] = right;
    }
}

static void continuous_pcm(void)
{
    S_PcmRing ring = {0};
    int16_t input[PREFILL * 2], output[PREFILL * 2];
    for (size_t i = 0; i < PREFILL; ++i) {
        input[2 * i] = (int16_t)(i * 11) - 12000;
        input[2 * i + 1] = 12000 - (int16_t)(i * 17);
    }
    S_QueuePcm(&ring, input, PREFILL - 1, RATE);
    S_PaintPcm(&ring, output, PREFILL, RATE);
    for (size_t i = 0; i < PREFILL * 2; ++i) CHECK(output[i] == 0);
    CHECK(ring.queued == PREFILL - 1);
    S_QueuePcm(&ring, input + 2 * (PREFILL - 1), 1, RATE);
    S_PaintPcm(&ring, output, PREFILL, RATE);
    CHECK(memcmp(input + 2 * RAMP, output + 2 * RAMP, (PREFILL - RAMP) * 2 * sizeof *output) == 0);

    /* Simulate a producer hiccup and cursor wrap. */
    S_QueuePcm(&ring, input, PREFILL, RATE);
    size_t offset = 0;
    for (size_t chunk = 0; chunk < 40; ++chunk) {
        enum { STEP = PREFILL / 4 };
        S_PaintPcm(&ring, output, STEP, RATE);
        CHECK(memcmp(input + offset * 2, output, STEP * 2 * sizeof *output) == 0);
        if (chunk == 2) S_QueuePcm(&ring, input, 3 * STEP, RATE);
        if (chunk > 2) S_QueuePcm(&ring, input + offset * 2, STEP, RATE);
        offset = (offset + STEP) % PREFILL;
    }
}

static void stalled_pcm(void)
{
    S_PcmRing ring = {0};
    int16_t input[PREFILL * 2], output[(PREFILL + RAMP + 1) * 2];
    constant(input, PREFILL, 30000, -15000);
    S_QueuePcm(&ring, input, PREFILL, RATE);
    S_PaintPcm(&ring, output, PREFILL + RAMP + 1, RATE);
    CHECK(output[2 * (PREFILL - 1)] == 30000);
    CHECK(output[2 * (PREFILL - 1) + 1] == -15000);
    for (size_t i = PREFILL; i < PREFILL + RAMP; ++i) {
        const int left_delta = output[2 * (i - 1)] - output[2 * i];
        const int right_delta = output[2 * i + 1] - output[2 * (i - 1) + 1];
        CHECK(left_delta >= 0 && left_delta <= 313);
        CHECK(right_delta >= 0 && right_delta <= 157);
    }
    CHECK(output[2 * (PREFILL + RAMP - 1)] == 0 && output[2 * (PREFILL + RAMP - 1) + 1] == 0);
    CHECK(output[2 * (PREFILL + RAMP)] == 0 && output[2 * (PREFILL + RAMP) + 1] == 0);

    const size_t recover = S_RecoverFrames(RATE);
    S_QueuePcm(&ring, input, recover - 1, RATE);
    S_PaintPcm(&ring, output, 1, RATE);
    CHECK(output[0] == 0 && output[1] == 0);
    S_QueuePcm(&ring, input, 1, RATE);
    S_PaintPcm(&ring, output + 2, RAMP + 1, RATE);
    for (size_t i = 1; i <= RAMP; ++i) {
        const int left_delta = output[2 * i] - output[2 * (i - 1)];
        const int right_delta = output[2 * (i - 1) + 1] - output[2 * i + 1];
        CHECK(left_delta >= 0 && left_delta <= 313);
        CHECK(right_delta >= 0 && right_delta <= 157);
    }
    CHECK(output[2 * RAMP] == 30000 && output[2 * RAMP + 1] == -15000);
}

static void discontinuous_pcm(void)
{
    S_PcmRing ring = {0};
    int16_t input[(CAPACITY + 1) * 2], output[(PREFILL + RAMP) * 2];
    constant(input, PREFILL, INT16_MAX, INT16_MIN);
    S_QueuePcm(&ring, input, PREFILL, RATE);
    S_PaintPcm(&ring, output, PREFILL, RATE);
    CHECK(ring.queued == 0);

    constant(input, CAPACITY + 1, INT16_MIN, INT16_MAX);
    S_QueuePcm(&ring, input, CAPACITY + 1, RATE);
    CHECK(ring.queued == CAPACITY);
    S_PaintPcm(&ring, output, RAMP / 2, RATE);
    CHECK(abs(output[0] - INT16_MAX) <= 683 && abs(output[1] - INT16_MIN) <= 683);
    for (size_t i = 1; i < RAMP / 2; ++i) {
        CHECK(abs(output[2 * i] - output[2 * (i - 1)]) <= 683);
        CHECK(abs(output[2 * i + 1] - output[2 * (i - 1) + 1]) <= 683);
    }
    S_QueuePcm(&ring, input, CAPACITY + 1, RATE);
    CHECK(ring.queued == CAPACITY);
    S_PaintPcm(&ring, output + RAMP, RAMP, RATE);
    CHECK(abs(output[RAMP] - output[RAMP - 2]) <= 683);
    CHECK(abs(output[RAMP + 1] - output[RAMP - 1]) <= 683);
    CHECK(output[3 * RAMP - 2] == INT16_MIN && output[3 * RAMP - 1] == INT16_MAX);

    enum { SLOW_RATE = 8000, SLOW_PREFILL = SLOW_RATE * S_TARGET_VIS / S_GUEST_VI_HZ,
           SLOW_RAMP = SLOW_RATE / S_RAMP_CUTOFF_HZ };
    constant(input, SLOW_PREFILL, 12000, -12000);
    S_QueuePcm(&ring, input, SLOW_PREFILL, SLOW_RATE);
    CHECK(ring.queued == SLOW_PREFILL);
    CHECK(S_PcmRate(&ring, RATE) == RATE);
    S_PaintPcm(&ring, output, RAMP - 1, RATE);
    CHECK(S_PcmRate(&ring, RATE) == RATE);
    S_PaintPcm(&ring, output + 2 * (RAMP - 1), 1, RATE);
    CHECK(output[2 * (RAMP - 1)] == 0 && output[2 * (RAMP - 1) + 1] == 0);
    int prior = INT16_MIN;
    for (size_t i = 0; i < RAMP; ++i) {
        const int step = output[2 * i] - prior;
        CHECK(step >= 0 && step <= 342);
        prior = output[2 * i];
    }
    CHECK(S_PcmRate(&ring, RATE) == SLOW_RATE);
    S_PaintPcm(&ring, output, SLOW_RAMP + 1, SLOW_RATE);
    CHECK(output[0] == 12000 / SLOW_RAMP && output[1] == -12000 / SLOW_RAMP);
    CHECK(output[2 * SLOW_RAMP] == 12000 && output[2 * SLOW_RAMP + 1] == -12000);
    S_ClearSoundBuffer(&ring);
    S_PaintPcm(&ring, output, SLOW_RAMP + 1, SLOW_RATE);
    CHECK(ring.queued == 0);
    CHECK(output[0] == 12000 - 12000 / SLOW_RAMP && output[1] == -12000 + 12000 / SLOW_RAMP);
    CHECK(output[2 * SLOW_RAMP] == 0 && output[2 * SLOW_RAMP + 1] == 0);
}

static void float_pcm(void)
{
    S_PcmRing ring = {.format = S_PCM_F32};
    float input[PREFILL * 2], output[(PREFILL + RAMP) * 2];
    for (size_t i = 0; i < PREFILL; ++i) {
        input[2 * i] = 0.75f;
        input[2 * i + 1] = -0.375f;
    }
    S_QueuePcm(&ring, input, PREFILL, RATE);
    S_PaintPcm(&ring, output, PREFILL + RAMP, RATE);
    CHECK(memcmp(input + 2 * RAMP, output + 2 * RAMP, (PREFILL - RAMP) * 2 * sizeof *output) == 0);
    for (size_t i = PREFILL; i < PREFILL + RAMP; ++i) {
        const float step = output[2 * (i - 1)] - output[2 * i];
        CHECK(step >= 0 && step <= 0.008f);
    }
    CHECK(output[2 * (PREFILL + RAMP - 1)] == 0 && output[2 * (PREFILL + RAMP - 1) + 1] == 0);
}

int main(int argc, char **argv)
{
    (void)argv;
    if (argc == 1) {
        continuous_pcm();
        stalled_pcm();
        discontinuous_pcm();
        float_pcm();
    }
    _Alignas(8) u8 ram[300*4];
    for (size_t i = 0; i < 300; i++) {
        const int16_t left = (int16_t)(i - 150), right = (int16_t)(30000 - i);
        memcpy(ram + (i*4 ^ 2u), &left, 2);
        memcpy(ram + ((i*4+2) ^ 2u), &right, 2);
    }
    n64c_init(NULL);
    OSMesgQueue events;
    OSMesg messages[4], message;
    osCreateMesgQueue(&events, messages, 4);
    osSetEventMesg(OS_EVENT_AI, &events, (OSMesg){.data32=42});
    Sink sink = {.rate=32000, .events=&events};
    if (argc == 1) n64c_set_audio_sink(receive, &sink);
    CHECK(osAiSetNextBuffer(NULL, 4) == -1);
    CHECK(osAiSetNextBuffer(ram, 0) == -1);
    CHECK(osAiSetNextBuffer(ram, 6) == -1);
    CHECK(osAiSetNextBuffer(ram+1, 4) == -1);
    CHECK(osAiSetNextBuffer(ram, 0x1000004u) == -1);
    CHECK(osAiSetFrequency(0) == -1);
    CHECK(osAiSetFrequency(192001) == -1);
    /* The guest audio thread's FPU environment: round toward zero, no flag. The sink's host work leaks no flag into it
     * (the guest's FCSR read stops on any) and does not run in its rounding mode (sweep.md "guest FPU environment"). */
    CHECK(fesetround(FE_TOWARDZERO) == 0 && feclearexcept(FE_ALL_EXCEPT) == 0);
    CHECK(osAiSetNextBuffer(ram, sizeof ram) == 0);
    CHECK(!fetestexcept(FE_ALL_EXCEPT) && fegetround() == FE_TOWARDZERO);
    CHECK(fesetround(FE_TONEAREST) == 0);
    if (argc == 1) CHECK(sink.frames == 300 && sink.calls == 2);
    CHECK(osAiGetLength() == 0);
    CHECK(osRecvMesg(&events, &message, OS_MESG_NOBLOCK) == -1); /* no interrupt until the buffer has played */
    n64c_clock_advance_to(500000);                               /* 300 frames at 32 kHz end at 439453 ticks */
    CHECK(osRecvMesg(&events, &message, OS_MESG_NOBLOCK) == 0 && message.data32 == 42);
    CHECK(osRecvMesg(&events, &message, OS_MESG_NOBLOCK) == -1);
    CHECK(osAiSetFrequency(44100) == 44100);
    sink.rate = 44100;
    sink.frames = sink.calls = 0;
    CHECK(osAiSetNextBuffer(ram, 4) == 0);
    if (argc == 1) CHECK(sink.frames == 1 && sink.calls == 1);
    CHECK(osRecvMesg(&events, &message, OS_MESG_NOBLOCK) == -1);
    n64c_clock_advance_to(n64c_clock_now() + 2000);              /* one frame at 44.1 kHz is 1063 ticks */
    CHECK(osRecvMesg(&events, &message, OS_MESG_NOBLOCK) == 0 && message.data32 == 42);
    n64c_shutdown();
    /* Init restores the default rate and releases any SDL device. */
    n64c_init(NULL);
    osCreateMesgQueue(&events, messages, 4);
    osSetEventMesg(OS_EVENT_AI, &events, (OSMesg){.data32=42});
    sink.frames = sink.calls = 0;
    sink.rate = 32000;
    if (argc == 1) n64c_set_audio_sink(receive, &sink);
    CHECK(osAiSetNextBuffer(ram, 4) == 0);
    if (argc == 1) CHECK(sink.frames == 1);
    n64c_shutdown();
    /* Two-entry FIFO: full with two held buffers, refuses a third, drains as virtual time plays them. */
    n64c_init(NULL);
    n64c_set_audio_sink(drop, NULL);
    CHECK(osAiGetStatus() == 0);
    CHECK(osAiSetFrequency(32000) == 32000);
    CHECK(osAiSetNextBuffer(ram, 32*4) == 0);   /* 1 ms of audio: 46875 ticks */
    CHECK(osAiGetStatus() == AI_STATUS_DMA_BUSY);
    CHECK(osAiSetNextBuffer(ram, 64*4) == 0);   /* 2 ms more, ends at 140625 */
    CHECK(osAiGetStatus() == (AI_STATUS_FIFO_FULL | AI_STATUS_DMA_BUSY));
    CHECK(osAiSetNextBuffer(ram, 4) == -1);
    u32 status;
    CHECK(n64c_mmio_read(0x0450000Cu, &status) && status == osAiGetStatus());
    n64c_clock_advance_to(46875);
    CHECK(osAiGetStatus() == AI_STATUS_DMA_BUSY);
    CHECK(osAiSetNextBuffer(ram, 4) == 0);      /* queued after the 2 ms buffer */
    CHECK(osAiGetStatus() & AI_STATUS_FIFO_FULL);
    n64c_clock_advance_to(140625);
    CHECK(osAiGetStatus() == AI_STATUS_DMA_BUSY);
    n64c_clock_advance_to(150000);
    CHECK(osAiGetStatus() == 0);
    n64c_shutdown();
    /* One AI interrupt per buffer, each at the end of its own playing time. */
    n64c_init(NULL);
    n64c_set_audio_sink(drop, NULL);
    osCreateMesgQueue(&events, messages, 4);
    osSetEventMesg(OS_EVENT_AI, &events, (OSMesg){.data32=42});
    CHECK(osAiSetFrequency(32000) == 32000);
    CHECK(osAiSetNextBuffer(ram, 32*4) == 0);   /* ends at 46875 */
    CHECK(osAiSetNextBuffer(ram, 64*4) == 0);   /* ends at 140625 */
    n64c_clock_advance_to(46874);
    CHECK(osRecvMesg(&events, &message, OS_MESG_NOBLOCK) == -1);
    n64c_clock_advance_to(46875);
    CHECK(osRecvMesg(&events, &message, OS_MESG_NOBLOCK) == 0 && osRecvMesg(&events, &message, OS_MESG_NOBLOCK) == -1);
    n64c_clock_advance_to(140625);
    CHECK(osRecvMesg(&events, &message, OS_MESG_NOBLOCK) == 0 && osRecvMesg(&events, &message, OS_MESG_NOBLOCK) == -1);
    n64c_clock_advance_to(900000);
    CHECK(osRecvMesg(&events, &message, OS_MESG_NOBLOCK) == -1);
    n64c_shutdown();
    /* The tap (N64C_RELEASE_AUDIO_CAPTURE): every frame the sink gets is appended, the rate kept beside it; reset closes it. */
    n64c_init(NULL);
    n64c_set_audio_sink(drop, NULL);
    const char *tap_path = "n64c_test_audio.pcm", *rate_path = "n64c_test_audio.pcm.rate";
    (void)remove(tap_path);
    (void)remove(rate_path);
    CHECK(n64c_audio_tap(tap_path));
    CHECK(osAiSetFrequency(22050) == 22050);
    CHECK(osAiSetNextBuffer(ram, sizeof ram) == 0);
    n64c_shutdown();
    FILE *pcm = fopen(tap_path, "rb");
    int16_t got[601] = {0};
    size_t words = pcm ? fread(got, sizeof *got, 601, pcm) : 0;
    if (pcm) fclose(pcm);
    CHECK(words == 600);
    for (size_t i = 0; i < 300 && words == 600; i++)
        CHECK(got[2*i] == (int16_t)(i - 150) && got[2*i+1] == (int16_t)(30000 - i));
    FILE *rate = fopen(rate_path, "r");
    char line[16] = {0};
    CHECK(rate && fgets(line, sizeof line, rate) && !strcmp(line, "22050\n"));
    if (rate) fclose(rate);
    CHECK(!n64c_audio_tap("/nonexistent-dir/x.pcm"));
    CHECK(remove(tap_path) == 0 && remove(rate_path) == 0);
    /* A guest far faster than real time: 1.36 s of audio in no wall time is tapped only up to the 250 ms lead
     * (plus the block that crosses it); every buffer still reaches the sink and the FIFO, so the guest sees no change. */
    n64c_init(NULL);
    n64c_set_audio_sink(drop, NULL);
    CHECK(n64c_audio_tap(tap_path));
    CHECK(osAiSetFrequency(22050) == 22050);
    OSTime at = 0;
    for (int i = 0; i < 100; i++) {
        CHECK(osAiSetNextBuffer(ram, sizeof ram) == 0);
        at += 10000000;
        n64c_clock_advance_to(at);
    }
    n64c_shutdown();
    pcm = fopen(tap_path, "rb");
    long bytes = 0;
    if (pcm) { fseek(pcm, 0, SEEK_END); bytes = ftell(pcm); fclose(pcm); }
    CHECK(bytes >= 1200 * 18 && bytes <= 1200 * 22); /* 300-frame blocks of 13.6 ms: 19 or 20 of them */
    CHECK(remove(tap_path) == 0 && remove(rate_path) == 0);
    printf("n64c_audio: %s\n", fails ? "FAIL" : "ok");
    return fails ? 1 : 0;
}
