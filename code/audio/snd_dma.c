/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdint.h>
#include "snd_dma.h"

#include <string.h>

/* Critically damped (zeta = 1) PI drift tracker parameters:
 * - Natural time constant tau = 2.0 s gives imperceptible pitch slew while locking +-1000 ppm crystal error
 *   within a tiny fraction of the 3-VI target budget.
 * - Maximum trim +-0.5% (5000 ppm) stays below human pitch JND while covering 25x typical +-200 ppm crystal drift. */
static const double S_DRIFT_TAU_S = 2.0;
static const double S_DRIFT_MAX_TRIM = 0.005;

static size_t frame_bytes(const S_PcmRing *ring)
{
    return 2 * (ring->format == S_PCM_S16 ? sizeof(int16_t) : sizeof(float));
}

static size_t capacity(const S_PcmRing *ring)
{
    return S_CapacityFrames(ring->rate);
}

static bool primed(const S_PcmRing *ring)
{
    if (!ring->rate) return false;
    const size_t need = ring->recovering ? S_RecoverFrames(ring->rate) : S_TargetFrames(ring->rate);
    return ring->queued >= need;
}

static double clamp_unit(double x)
{
    return x > 1.0 ? 1.0 : x < -1.0 ? -1.0 : x;
}

static double clamp_trim(double x)
{
    return x > S_DRIFT_MAX_TRIM ? S_DRIFT_MAX_TRIM : x < -S_DRIFT_MAX_TRIM ? -S_DRIFT_MAX_TRIM : x;
}

static void reset_resampler(S_PcmRing *ring)
{
    ring->phase = 0.0;
    ring->integrator = 0.0;
    ring->ratio = ring->clock_sync && ring->nominal_ratio > 0.0 ? ring->nominal_ratio : 1.0;
}

void S_EnableClockSync(S_PcmRing *ring, double nominal_ratio)
{
    if (!ring) return;
    if (nominal_ratio > 0.0) {
        ring->clock_sync = true;
        ring->nominal_ratio = nominal_ratio;
    } else {
        ring->clock_sync = false;
        ring->nominal_ratio = 0.0;
    }
    reset_resampler(ring);
}

double S_ClockRatio(const S_PcmRing *ring)
{
    if (!ring || !ring->clock_sync || ring->nominal_ratio <= 0.0) return 1.0;
    return ring->ratio > 0.0 ? ring->ratio : ring->nominal_ratio;
}

static void transition(S_PcmRing *ring, S_PcmState state)
{
    ring->state = state;
    ring->steps = 0;
    ring->phase = 0.0;
    memcpy(&ring->anchor, &ring->last, sizeof ring->anchor);
}

static void underrun(S_PcmRing *ring)
{
    ring->underruns++;
    ring->recovering = true;
    transition(ring, S_FADE_OUT);
}

void S_ClearSoundBuffer(S_PcmRing *ring)
{
    ring->read = ring->queued = 0;
    ring->recovering = false;
    reset_resampler(ring);
    if (ring->state == S_PLAY || ring->state == S_BLEND) transition(ring, S_FADE_OUT);
}

void S_ResetSoundBuffer(S_PcmRing *ring)
{
    ring->state = S_BUFFERING;
    ring->steps = 0;
    ring->read = ring->queued = 0;
    ring->recovering = false;
    reset_resampler(ring);
    memset(&ring->last, 0, sizeof ring->last);
    memset(&ring->anchor, 0, sizeof ring->anchor);
    memset(&ring->prev, 0, sizeof ring->prev);
}

void S_QueuePcm(S_PcmRing *ring, const void *pcm, size_t frames, unsigned rate)
{
    if (!frames || rate < S_MIN_RATE || rate > S_MAX_RATE) return;
    if (rate != ring->rate) {
        S_ClearSoundBuffer(ring);
        ring->rate = rate;
    }
    const size_t limit = capacity(ring);
    const size_t stride = frame_bytes(ring);
    const unsigned char *src = pcm;
    const bool overflow = frames > limit - ring->queued;
    if (frames > limit) {
        src += (frames - limit) * stride;
        frames = limit;
    }
    if (overflow) {
        const size_t skip = frames - (limit - ring->queued);
        ring->read = (ring->read + skip) % limit;
        ring->queued -= skip;
        ring->overflows++;
        if (ring->state == S_PLAY || ring->state == S_BLEND) transition(ring, S_BLEND);
    }
    const size_t write = (ring->read + ring->queued) % limit;
    const size_t first = frames < limit - write ? frames : limit - write;
    memcpy(ring->pcm + write * stride, src, first * stride);
    memcpy(ring->pcm, src + first * stride, (frames - first) * stride);
    ring->queued += frames;
}

unsigned S_PcmRate(const S_PcmRing *ring, unsigned output_rate)
{
    return ring->state == S_BUFFERING && primed(ring) ? ring->rate : output_rate;
}

static void advance(S_PcmRing *ring, size_t frames)
{
    ring->read = (ring->read + frames) % capacity(ring);
    ring->queued -= frames;
}

static void update_clock_ratio(S_PcmRing *ring, size_t frames, unsigned output_rate)
{
    if (!ring->clock_sync || ring->nominal_ratio <= 0.0 || !ring->rate || !output_rate) return;
    const double target = (double)S_TargetFrames(ring->rate);
    const double target_s = target / (double)ring->rate;
    double dt = (double)frames / (double)output_rate;
    if (dt > target_s) dt = target_s;
    const double fill = (double)ring->queued - ring->phase;
    const double err = clamp_unit((fill - target) / target);
    const double kp = 2.0 * target_s / S_DRIFT_TAU_S;
    const double ki = target_s / (S_DRIFT_TAU_S * S_DRIFT_TAU_S);
    const double raw = kp * err + ring->integrator;
    const double trim = clamp_trim(raw);
    const bool saturated_hi = trim >= S_DRIFT_MAX_TRIM && err > 0.0;
    const bool saturated_lo = trim <= -S_DRIFT_MAX_TRIM && err < 0.0;
    if (!saturated_hi && !saturated_lo)
        ring->integrator = clamp_trim(ring->integrator + ki * err * dt);
    ring->ratio = ring->nominal_ratio * (1.0 + clamp_trim(kp * err + ring->integrator));
}

static void interp_frame(const S_PcmRing *ring, const void *a_ptr, const void *b_ptr, double t, void *out)
{
    if (ring->format == S_PCM_S16) {
        const int16_t *a = a_ptr;
        const int16_t *b = b_ptr;
        int16_t *dst = out;
        for (size_t ch = 0; ch < 2; ++ch) {
            const double v = (double)a[ch] + ((double)b[ch] - (double)a[ch]) * t;
            const long rounded = v >= 0.0 ? (long)(v + 0.5) : (long)(v - 0.5);
            dst[ch] = rounded > INT16_MAX ? INT16_MAX : rounded < INT16_MIN ? INT16_MIN : (int16_t)rounded;
        }
    } else {
        const float *a = a_ptr;
        const float *b = b_ptr;
        float *dst = out;
        for (size_t ch = 0; ch < 2; ++ch)
            dst[ch] = a[ch] + (b[ch] - a[ch]) * (float)t;
    }
}

static void paint_transition(S_PcmRing *ring, unsigned char *out, unsigned length)
{
    const unsigned step = ++ring->steps;
    const size_t stride = frame_bytes(ring);
    const bool blend = ring->state == S_BLEND;
    if (blend) memcpy(&ring->prev, ring->pcm + ring->read * stride, stride);
    if (ring->format == S_PCM_S16) {
        int16_t target[2] = {0};
        if (blend) memcpy(target, &ring->prev, stride);
        for (size_t ch = 0; ch < 2; ++ch) {
            const int a = ring->anchor.pcm16[ch];
            ring->last.pcm16[ch] = (int16_t)(a + (target[ch] - a) * (int)step / (int)length);
        }
    } else {
        float target[2] = {0};
        if (blend) memcpy(target, &ring->prev, stride);
        for (size_t ch = 0; ch < 2; ++ch) {
            const float a = ring->anchor.pcmf[ch];
            ring->last.pcmf[ch] = step == length ? target[ch] : a + (target[ch] - a) * ((float)step / length);
        }
    }
    if (blend) advance(ring, 1);
    memcpy(out, &ring->last, stride);
    if (step == length) {
        ring->phase = 0.0;
        if (blend) {
            ring->recovering = false;
            ring->state = S_PLAY;
        } else {
            ring->state = S_BUFFERING;
        }
    }
}

void S_PaintPcm(S_PcmRing *ring, void *pcm, size_t frames, unsigned output_rate)
{
    const size_t stride = frame_bytes(ring);
    const unsigned ramp = S_RampFrames(output_rate);
    unsigned char *dst = pcm;
    bool ratio_updated = false;
    while (frames) {
        if (ring->state == S_BUFFERING) {
            if (ring->rate != output_rate || !primed(ring)) {
                memset(dst, 0, frames * stride);
                return;
            }
            transition(ring, S_BLEND);
        }
        if (ring->state == S_FADE_OUT && ring->recovering && ring->rate == output_rate &&
            ring->queued >= S_RecoverFrames(output_rate)) {
            transition(ring, S_BLEND);
        }
        if ((ring->state == S_PLAY || ring->state == S_BLEND) && !ring->queued) {
            underrun(ring);
        }
        if (ring->state == S_PLAY) {
            if (!ring->clock_sync || ring->nominal_ratio <= 0.0) {
                size_t count = frames < ring->queued ? frames : ring->queued;
                const size_t contiguous = capacity(ring) - ring->read;
                if (count > contiguous) count = contiguous;
                const unsigned char *src = ring->pcm + ring->read * stride;
                memcpy(dst, src, count * stride);
                memcpy(&ring->last, src + (count - 1) * stride, stride);
                memcpy(&ring->prev, &ring->last, stride);
                advance(ring, count);
                dst += count * stride;
                frames -= count;
            } else {
                if (!ratio_updated) {
                    update_clock_ratio(ring, frames, output_rate);
                    ratio_updated = true;
                }
                const double step = S_ClockRatio(ring);
                while (frames && ring->state == S_PLAY) {
                    ring->phase += step;
                    while (ring->phase >= 1.0) {
                        if (!ring->queued) {
                            underrun(ring);
                            break;
                        }
                        memcpy(&ring->prev, ring->pcm + ring->read * stride, stride);
                        advance(ring, 1);
                        ring->phase -= 1.0;
                    }
                    if (ring->state != S_PLAY) break;
                    if (ring->phase == 0.0) {
                        memcpy(&ring->last, &ring->prev, stride);
                    } else {
                        if (!ring->queued) {
                            underrun(ring);
                            break;
                        }
                        interp_frame(ring, &ring->prev, ring->pcm + ring->read * stride, ring->phase, &ring->last);
                    }
                    memcpy(dst, &ring->last, stride);
                    dst += stride;
                    frames--;
                }
            }
        } else {
            paint_transition(ring, dst, ramp);
            dst += stride;
            frames--;
        }
    }
}
