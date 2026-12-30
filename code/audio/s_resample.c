/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio/s_resample.h"

#include <math.h>
#include <stdlib.h>

#include "audio/s_sample.h"
#include "motech/status.h"

/* Half the kernel length in zero crossings of the sinc. */
constexpr double CROSSINGS = 12.0;
/* The cutoff as a share of the new Nyquist frequency, which leaves room for the slope of the filter. */
constexpr double PASS_SHARE = 0.9;
constexpr double PI = 3.14159265358979323846;

typedef struct Kernel {
    double cutoff; /* in cycles of half the source rate, under 1 */
    double half;   /* source frames each side of the place */
} Kernel;

/**
 * Weighs a source frame by its distance from the place read, a sinc under a Blackman window.
 *
 * @param kernel The filter.
 * @param distance Source frames from the place, inside the half length.
 * @return The weight.
 */
static double weight(const Kernel *kernel, double distance)
{
    const double x = PI * kernel->cutoff * distance;
    const double sinc = x == 0.0 ? 1.0 : sin(x) / x;
    const double turn = PI * distance / kernel->half;
    return sinc * (0.42 + 0.5 * cos(turn) + 0.08 * cos(2.0 * turn));
}

/**
 * Reads one channel at a place between source frames through the filter. The ends of the sound hold their frame.
 *
 * @param pcm The source.
 * @param kernel The filter.
 * @param place The source frame read.
 * @param channel The channel.
 * @return The filtered sample.
 */
static int16_t filtered(const MoTechPcm *pcm, const Kernel *kernel, double place, size_t channel)
{
    const long long first = (long long)(ceil(place - kernel->half));
    const long long last = (long long)(floor(place + kernel->half));
    const long long end = (long long)pcm->frames - 1;
    double sum = 0.0;
    double total = 0.0;
    for (long long k = first; k <= last; k++) {
        long long held = k < 0 ? 0 : k;
        if (held > end)
            held = end;
        const double w = weight(kernel, place - (double)k);
        sum += w * (double)pcm->samples[(size_t)held * pcm->channels + channel];
        total += w;
    }
    return S_Sample16((float)(sum / total));
}

size_t S_ResampleFrame(size_t frame, uint32_t from, uint32_t to)
{
    return (size_t)((uint64_t)frame * to / from);
}

int S_ResampleDown(MoTechPcm *pcm, uint32_t rate)
{
    const bool sounding = pcm && pcm->samples && pcm->frames > 0;
    if (!sounding || rate == 0 || rate >= pcm->sample_rate)
        return MOTECH_ERR_INVALID;
    const size_t scaled = S_ResampleFrame(pcm->frames, pcm->sample_rate, rate);
    const size_t frames = scaled ? scaled : 1;
    int16_t *samples = malloc(frames * pcm->channels * sizeof *samples);
    if (!samples)
        return MOTECH_ERR_NOMEM;
    const double step = (double)pcm->sample_rate / (double)rate;
    const Kernel kernel = {.cutoff = PASS_SHARE / step, .half = CROSSINGS * step / PASS_SHARE};
    for (size_t f = 0; f < frames; f++)
        for (size_t c = 0; c < pcm->channels; c++)
            samples[f * pcm->channels + c] = filtered(pcm, &kernel, (double)f * step, c);
    free(pcm->samples);
    pcm->samples = samples;
    pcm->frames = frames;
    pcm->sample_rate = rate;
    return MOTECH_OK;
}
