/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "mixer_reverb.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct {
    MixerReverbSection config;
    float filtered;
} Section;

struct MixerReverb {
    size_t length, cursor, count;
    float *line;
    Section sections[];
};

MixerReverb *mixer_reverb_create(size_t length, const MixerReverbSection *sections, size_t count)
{
    if (!length || length > SIZE_MAX / sizeof(float) || !sections || !count ||
        count > (SIZE_MAX - sizeof(MixerReverb)) / sizeof(Section))
        return NULL;
    for (size_t i = 0; i < count; ++i) {
        const MixerReverbSection s = sections[i];
        if (s.input_delay >= s.output_delay || s.output_delay >= length ||
            !(fabsf(s.feedback) < 1) || !(fabsf(s.feed_forward) <= 1) ||
            !(fabsf(s.gain) <= 1) || !(s.lowpass >= 0 && s.lowpass < 1))
            return NULL;
    }

    MixerReverb *reverb = calloc(1, sizeof *reverb + count * sizeof(Section));
    if (!reverb) return NULL;
    reverb->line = calloc(length, sizeof *reverb->line);
    if (!reverb->line) {
        free(reverb);
        return NULL;
    }
    reverb->length = length;
    reverb->count = count;
    for (size_t i = 0; i < count; ++i) reverb->sections[i].config = sections[i];
    return reverb;
}

enum { BLOCK_HEADER_WORDS = 2, SECTION_WORDS = 8 };

MixerReverb *mixer_reverb_from_block(const int32_t *block, char *why, size_t why_size)
{
    if (!block) {
        snprintf(why, why_size, "no effect block");
        return NULL;
    }
    if (block[0] <= 0 || block[1] <= 0) {
        snprintf(why, why_size, "effect block has %d sections and a delay line of %d words", (int)block[0], (int)block[1]);
        return NULL;
    }
    const size_t count = (size_t)block[0];
    MixerReverbSection *sections = calloc(count, sizeof *sections);
    if (!sections) {
        snprintf(why, why_size, "no memory for %zu effect sections", count);
        return NULL;
    }
    MixerReverb *reverb = NULL;
    for (size_t i = 0; i < count; i++) {
        const int32_t *s = block + BLOCK_HEADER_WORDS + SECTION_WORDS * i;
        if (s[0] < 0 || s[1] < 0) {
            snprintf(why, why_size, "effect section %zu has a negative delay (%d, %d)", i, (int)s[0], (int)s[1]);
            goto done;
        }
        if (s[5] || s[6]) {
            snprintf(why, why_size, "effect section %zu is a chorus (rate %d, depth %d), which the native effect does not model",
                     i, (int)s[5], (int)s[6]);
            goto done;
        }
        sections[i] = (MixerReverbSection){
            .input_delay = (size_t)s[0], .output_delay = (size_t)s[1],
            .feedback = s[2] / 32768.0f, .feed_forward = s[3] / 32768.0f,
            .gain = s[4] / 32768.0f, .lowpass = s[7] / 32768.0f
        };
    }
    reverb = mixer_reverb_create((size_t)block[1], sections, count);
    if (!reverb)
        snprintf(why, why_size, "effect block of %zu sections over %d words is not a stable delay network", count, (int)block[1]);
done:
    free(sections);
    return reverb;
}

void mixer_reverb_destroy(MixerReverb *reverb)
{
    if (!reverb) return;
    free(reverb->line);
    free(reverb);
}

static size_t behind(const MixerReverb *reverb, size_t delay)
{
    return delay <= reverb->cursor ? reverb->cursor - delay :
           reverb->length - (delay - reverb->cursor);
}

float mixer_reverb_sample(MixerReverb *reverb, float send)
{
    float *line = reverb->line;
    line[reverb->cursor] = send;
    float wet = 0;
    for (size_t i = 0; i < reverb->count; ++i) {
        Section *section = &reverb->sections[i];
        const MixerReverbSection s = section->config;
        const size_t input = behind(reverb, s.input_delay);
        const size_t output = behind(reverb, s.output_delay);
        const float delayed = line[output] + line[input] * s.feed_forward;
        line[input] += delayed * s.feedback;
        section->filtered = delayed * (1 - s.lowpass) + section->filtered * s.lowpass;
        line[output] = section->filtered;
        wet += section->filtered * s.gain;
    }
    if (++reverb->cursor == reverb->length) reverb->cursor = 0;
    return wet;
}
