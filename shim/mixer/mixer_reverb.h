/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef MIXER_REVERB_H
#define MIXER_REVERB_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct MixerReverb MixerReverb;

typedef struct {
    size_t input_delay, output_delay; /* device frames behind the ring cursor */
    float feedback, feed_forward, gain;
    float lowpass; /* one-pole memory coefficient, 0 disables filtering */
} MixerReverbSection;

/* Allocate a shared delay line and copy the section configuration.
 * Sections run in array order. No allocation takes place in the sample path. */
MixerReverb *mixer_reverb_create(size_t length, const MixerReverbSection *sections, size_t count);
/* The effect block libultra's alFxNew reads (custom effect, type 6): section count, delay line length, then eight words
 * per section: input delay, output delay, feedback, feed-forward, gain, chorus rate, chorus depth, low-pass, each
 * coefficient in Q15. Any section count and length is taken; a block the native effect cannot play is refused with its
 * reason written to why: a negative or out-of-line delay, a coefficient outside what the feedback line holds, or a
 * chorus section (the resampler of alFxNew is not modelled). NULL on refusal. */
MixerReverb *mixer_reverb_from_block(const int32_t *block, char *why, size_t why_size);
void mixer_reverb_destroy(MixerReverb *reverb);
float mixer_reverb_sample(MixerReverb *reverb, float send);

#endif
