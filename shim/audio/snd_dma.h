/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SND_DMA_H
#define SND_DMA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "../vi_rate.h"

/* Frames per simulation tick come from sample_clock.h, which takes the tick rate as a ratio.
 * Audio latency budget derived from the one pacing model (60 Hz guest VI rate):
 * - Target fill (prefill and PI controller setpoint): 3 guest VIs (50 ms) covers one producer VI, one consumer
 *   callback cadence, and one VI of OS scheduling jitter. This alone sets the steady-state latency.
 * - Catch-up headroom: 8 guest VIs, the most simulation ticks one loop pass runs after a stall (boot/pacing.h
 *   N64C_SIM_MAX_STEPS_DEFAULT; test_audio_burst holds the two equal). Each tick queues one VI of audio.
 * - Ring capacity: target + catch-up = 11 guest VIs (183 ms), rounded up to whole frames. A full burst fits on top of
 *   a ring at its setpoint, so overflow never drops the start of a sound begun inside a burst. Overflow still drops
 *   the oldest audio when a producer outruns the device for good.
 * - De-click transition ramp: 1 cycle at 300 Hz (~3.3 ms), preventing audible step discontinuities.
 *
 * Latency: capacity is storage, not delay. Prefill and the PI setpoint read only the target, so a run without a
 * burst plays the same bytes at the same 50 ms latency as a 6 VI ring. A stall of S VIs drains S VIs from the ring.
 * When S < 3 the burst of S ticks only refills it and adds nothing. When the stall underruns the ring, a burst of
 * k <= 8 ticks plays from its first frame and leaves k - 3 <= 5 VIs (83 ms) above target. The PI error saturates
 * from 1.1 * target, so the tracker drains that excess at its 0.5% trim limit: 5 VIs in 16.7 s, falling linearly,
 * with no skip and no audible pitch change. The 6 VI ring instead dropped the first k - 6 ticks of the burst and
 * still left 3 VIs (50 ms) to drain over 10 s. */
enum {
    S_GUEST_VI_HZ = OS_VI_GUEST_HZ,
    S_RECOVER_VIS = 1,
    S_TARGET_VIS = 3,
    S_CATCHUP_VIS = 8,
    S_CAPACITY_VIS = S_TARGET_VIS + S_CATCHUP_VIS,
    S_RAMP_CUTOFF_HZ = 300,
    S_MIN_RATE = 4000,
    S_MAX_RATE = 192000
};

static inline size_t S_RecoverFrames(unsigned rate) { return (size_t)rate * S_RECOVER_VIS / S_GUEST_VI_HZ; }
static inline size_t S_TargetFrames(unsigned rate) { return (size_t)rate * S_TARGET_VIS / S_GUEST_VI_HZ; }
/* Rounded up: a target-full ring (rounded down) plus 8 ticks of a fractional per-tick producer (at most rounded up)
 * always fits. */
static inline size_t S_CapacityFrames(unsigned rate)
{
    return ((size_t)rate * S_CAPACITY_VIS + S_GUEST_VI_HZ - 1) / S_GUEST_VI_HZ;
}
static inline unsigned S_RampFrames(unsigned rate) { return rate / S_RAMP_CUTOFF_HZ; }

typedef enum { S_PCM_S16, S_PCM_F32 } S_PcmFormat;
typedef enum { S_BUFFERING, S_PLAY, S_BLEND, S_FADE_OUT } S_PcmState;

/* One producer and one consumer. The device adapter serializes access.
 * A zero-initialized ring is empty with 1:1 passthrough. Call S_EnableClockSync to lock the consumer to the guest
 * clock ratio (pacing.h) and absorb host audio crystal drift via critically damped PI resampling. */
typedef struct {
    S_PcmFormat format;
    S_PcmState state;
    unsigned rate;
    unsigned steps;
    size_t read;
    size_t queued;
    bool recovering;
    bool clock_sync;
    double nominal_ratio;
    double ratio;
    double integrator;
    double phase;
    uint64_t overflows;
    uint64_t underruns;
    union {
        int16_t s16[2];
        float f32[2];
    } last, anchor, prev;
    unsigned char pcm[(S_MAX_RATE * S_CAPACITY_VIS + S_GUEST_VI_HZ - 1) / S_GUEST_VI_HZ * 2 * sizeof(float)];
} S_PcmRing;

void S_EnableClockSync(S_PcmRing *ring, double nominal_ratio);
double S_ClockRatio(const S_PcmRing *ring);
void S_ClearSoundBuffer(S_PcmRing *ring);
/* Reset to buffered silence when the output device is paused and flushed (no stale pre-pause fade-out on resume). */
void S_ResetSoundBuffer(S_PcmRing *ring);
void S_QueuePcm(S_PcmRing *ring, const void *pcm, size_t frames, unsigned rate);
unsigned S_PcmRate(const S_PcmRing *ring, unsigned output_rate);
/* Call at the current output rate until S_PcmRate selects a new one. */
void S_PaintPcm(S_PcmRing *ring, void *pcm, size_t frames, unsigned output_rate);

#endif
