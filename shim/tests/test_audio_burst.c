/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Pure C unit test of the catch-up audio policy (snd_dma.h, boot/pacing.h). After a frame stall the loop runs up to
 * NATIVE_SIM_MAX_STEPS_DEFAULT ticks in one pass, and each tick queues one VI of audio before the device pulls again.
 * The ring keeps the whole burst, so a sound that starts inside it plays from its first frame at its place in the
 * stream, and the PI tracker drains the excess back to the 3 VI setpoint with no skip. */
#include "../../code/audio/snd_dma.h"
#include "../boot/pacing.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

_Static_assert((unsigned)S_CATCHUP_VIS == (unsigned)NATIVE_SIM_MAX_STEPS_DEFAULT,"the ring's catch-up headroom is the loop's burst bound");

static int fails;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

enum { RATE = 32000, MAX_PULL = S_MAX_RATE / S_GUEST_VI_HZ + 1, ONSET_TICK = 1 };

/* The guest side: one VI of frames a tick with the fraction carried, as the AI path and the release mixer queue it.
 * Before the onset the left channel is silent. From the onset it carries 1 + the sound's frame index, so an output
 * value names the sound frame being played. */
typedef struct {
    unsigned rate;
    unsigned fraction;
    bool sounding;
    size_t sound_frames;
    int16_t pcm[MAX_PULL * 2];
} Producer;

static size_t produce_tick(S_PcmRing *ring, Producer *p)
{
    p->fraction += p->rate;
    const size_t n = p->fraction / S_GUEST_VI_HZ;
    p->fraction %= S_GUEST_VI_HZ;
    for (size_t i = 0; i < n; ++i) {
        p->pcm[2 * i] = p->sounding ? (int16_t)(1 + p->sound_frames++ % 20000) : 0;
        p->pcm[2 * i + 1] = 0;
    }
    S_QueuePcm(ring, p->pcm, n, p->rate);
    return n;
}

/* The device side: it pulls one wall VI (1001/60000 s) of frames at its own rate, whatever the guest does. */
typedef struct {
    double accum;
    int16_t pcm[MAX_PULL * 2];
} Device;

static size_t pull_vi(S_PcmRing *ring, Device *d)
{
    d->accum += (double)RATE * OS_VI_NTSC_HZ_DEN / OS_VI_NTSC_HZ_NUM;
    const size_t n = (size_t)d->accum;
    d->accum -= (double)n;
    S_PaintPcm(ring, d->pcm, n, RATE);
    return n;
}

/* A stall longer than the target drains and underruns the ring. The 8 tick burst that follows lands in one pass with a
 * sound starting at tick 1, inside the ticks a 6 VI ring dropped (8 - 6 = 2). The whole burst must play: tick 0's
 * silence first, then the sound from its first frame. */
static void burst_keeps_sound_start(void)
{
    static S_PcmRing ring = {.format = S_PCM_S16};
    static Producer producer = {.rate = RATE};
    static Device device;
    S_EnableClockSync(&ring, n64c_audio_nominal_ratio());

    for (unsigned v = 0; v < 120; ++v) {
        produce_tick(&ring, &producer);
        pull_vi(&ring, &device);
    }
    CHECK(ring.state == S_PLAY && ring.underruns == 0 && ring.overflows == 0);

    for (unsigned v = 0; v < NATIVE_SIM_MAX_STEPS_DEFAULT; ++v) pull_vi(&ring, &device);
    CHECK(ring.state == S_BUFFERING && ring.queued == 0 && ring.underruns == 1);

    size_t burst = 0, before_onset = 0;
    for (unsigned s = 0; s < NATIVE_SIM_MAX_STEPS_DEFAULT; ++s) {
        producer.sounding = s >= ONSET_TICK;
        const size_t n = produce_tick(&ring, &producer);
        burst += n;
        if (s < ONSET_TICK) before_onset += n;
    }
    CHECK(burst > (size_t)RATE * 6 / S_GUEST_VI_HZ); /* more than a 6 VI ring holds */
    CHECK(ring.overflows == 0);
    CHECK(ring.queued == burst);

    /* Find the onset in the output: the frames ahead of it are tick 0, and the value there is the sound's first frame. */
    size_t played = 0, onset = 0;
    int onset_value = 0, later_value = 0;
    bool found = false;
    enum { LATER = 100 };
    for (unsigned v = 0; v < 4; ++v) {
        const size_t n = pull_vi(&ring, &device);
        for (size_t i = 0; i < n; ++i, ++played) {
            const int left = device.pcm[2 * i];
            if (!found && left) {
                found = true;
                onset = played;
                onset_value = left;
            }
            if (found && played == onset + LATER) later_value = left;
        }
        producer.sounding = true;
        produce_tick(&ring, &producer);
    }
    CHECK(found);
    /* The tracker runs at its 0.5% trim limit here, so tick 0 plays in 0.995..1.0 of its frames (the blend in is 1:1). */
    CHECK(onset + 4 >= before_onset && onset <= before_onset + 1);
    CHECK(onset_value >= 1 && onset_value <= 2);
    CHECK(later_value >= LATER && later_value <= LATER + 3);
    CHECK(ring.overflows == 0 && ring.underruns == 1);
    printf("ok   burst=%zu frames (%u ticks) tick0=%zu onset_at=%zu onset_value=%d value_at_+%d=%d cap=%zu\n", burst,
           (unsigned)NATIVE_SIM_MAX_STEPS_DEFAULT, before_onset, onset, onset_value, LATER, later_value,
           S_CapacityFrames(RATE));

    /* No steady-state latency: the excess over target drains through the PI trim limit, never by a skip, and the
     * ring then holds the 3 VI setpoint. The analysis in snd_dma.h bounds the drain at (k - 3) VIs / 0.5%. */
    const size_t target = S_TargetFrames(RATE);
    const double excess_vis = (double)(burst - target) * S_GUEST_VI_HZ / RATE;
    const double bound_s = excess_vis / S_GUEST_VI_HZ / 0.005;
    unsigned drained_vi = 0;
    size_t max_late = 0;
    for (unsigned v = 0; v < 40 * S_GUEST_VI_HZ; ++v) {
        pull_vi(&ring, &device);
        produce_tick(&ring, &producer);
        if (!drained_vi && ring.queued <= target + target / 10) drained_vi = v + 1;
        if (drained_vi && v >= drained_vi + S_GUEST_VI_HZ && ring.queued > max_late) max_late = ring.queued;
    }
    const double drained_s = (double)drained_vi * OS_VI_NTSC_HZ_DEN / OS_VI_NTSC_HZ_NUM;
    CHECK(drained_vi > 0);
    CHECK(drained_s <= bound_s * 1.05 && drained_s >= bound_s * 0.8);
    CHECK(max_late < target + target / 2);
    CHECK(ring.overflows == 0 && ring.underruns == 1 && ring.state == S_PLAY);
    printf("ok   drain excess=%.2f VIs in %.2fs (bound %.2fs), steady fill max=%zu target=%zu\n", excess_vis,
           drained_s, bound_s, max_late, target);
}

/* The worst fill a burst can meet is a ring at its setpoint with no pull between the ticks: it must still fit at every
 * rate and every producer fraction, so overflow never takes a burst's first frames. */
static void burst_on_setpoint_fits(void)
{
    static const unsigned rates[] = {S_MIN_RATE, 8000, 11025, 22050, 32000, 44100, 48000, 96000, S_MAX_RATE};
    static S_PcmRing ring;
    static Producer producer;
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
        for (unsigned fraction = 0; fraction < S_GUEST_VI_HZ; ++fraction) {
            ring = (S_PcmRing){.format = S_PCM_S16};
            producer.rate = rates[r];
            producer.fraction = fraction;
            producer.sounding = true;
            producer.sound_frames = 0;
            int16_t *fill = calloc(S_TargetFrames(rates[r]) * 2, sizeof *fill);
            CHECK(fill != NULL);
            if (!fill) return;
            S_QueuePcm(&ring, fill, S_TargetFrames(rates[r]), rates[r]);
            free(fill);
            for (unsigned s = 0; s < NATIVE_SIM_MAX_STEPS_DEFAULT; ++s) produce_tick(&ring, &producer);
            CHECK(ring.overflows == 0);
            CHECK(ring.queued <= S_CapacityFrames(rates[r]));
        }
    }
}

int main(void)
{
    burst_keeps_sound_start();
    burst_on_setpoint_fits();
    printf("audio_burst: %s\n", fails ? "FAIL" : "ok");
    return fails ? 1 : 0;
}
