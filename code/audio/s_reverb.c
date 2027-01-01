/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio/s_reverb.h"

#include <math.h>
#include <stddef.h>
#include <stdlib.h>

constexpr uint32_t MIN_RATE = 8000;
constexpr uint32_t MAX_RATE = 192000;
constexpr uint32_t AUTHORED_RATE = 22050;
constexpr uint32_t AUTHORED_LINE = 0x12c0;
constexpr size_t SECTIONS = 6;
constexpr float QUARTER_TURN = 1.57079632679f;

/* One section as the cartridge's effect block writes it: delays in samples, factors in 1/32768. */
typedef struct Authored {
    uint32_t input, output;
    int32_t feedback, feed_forward, gain, lowpass;
} Authored;

/* The effect block the game hands its synth, without the chorus words, which are zero in every section. */
static const Authored AUTHORED[SECTIONS] = {
    {0x0a0, 0x03b0, 0x2666, -0x2666, 0x0aff, 0x3fff}, {0x1a0, 0x0300, 0x3333, -0x3333, 0, 0},
    {0x310, 0x0390, 0x4ccc, -0x4ccc, 0, 0},           {0x680, 0x0b30, 0x3333, -0x3333, 0x0a9f, 0x3fff},
    {0x7c0, 0x09c0, 0x371b, -0x371b, 0, 0},           {0x040, 0x11f0, 0x4bb8, 0, 0x4fff, 0x54ff},
};

typedef struct Section {
    size_t input, output;
    float feedback, feed_forward, gain, lowpass;
    float filtered;
} Section;

struct S_Reverb {
    size_t length;
    size_t cursor;
    size_t quiet; /* the frames in a row, up to length, that wrote nothing but zeros */
    Section sections[SECTIONS];
    float line[];
};

/**
 * Scales a delay of the 22050 Hz synth to the output rate.
 *
 * @param delay The delay in samples.
 * @param rate The output rate.
 * @return The delay in output frames.
 */
static size_t scaled(uint32_t delay, uint32_t rate)
{
    return (size_t)(((uint64_t)delay * rate + AUTHORED_RATE / 2) / AUTHORED_RATE);
}

S_Reverb *S_ReverbCreate(uint32_t sample_rate)
{
    /* far under the range a section delay rounds to 0 frames and the line reads what it has just written */
    if (sample_rate < MIN_RATE || sample_rate > MAX_RATE)
        return nullptr;
    const size_t length = scaled(AUTHORED_LINE, sample_rate) + 1;
    S_Reverb *r = calloc(1, sizeof *r + length * sizeof r->line[0]);
    if (!r)
        return nullptr;
    r->length = length;
    for (size_t i = 0; i < SECTIONS; i++) {
        const Authored *a = &AUTHORED[i];
        r->sections[i] = (Section){.input = scaled(a->input, sample_rate),
                                   .output = scaled(a->output, sample_rate),
                                   .feedback = (float)a->feedback / 32768.0f,
                                   .feed_forward = (float)a->feed_forward / 32768.0f,
                                   .gain = (float)a->gain / 32768.0f,
                                   .lowpass = (float)a->lowpass / 32768.0f};
    }
    return r;
}

void S_ReverbDestroy(S_Reverb *reverb)
{
    free(reverb);
}

/**
 * Finds the place in the line of some frames ago.
 *
 * @param cursor The place of this frame.
 * @param delay The frames, under length.
 * @param length The length of the line.
 * @return The place.
 */
static size_t place_ago(size_t cursor, size_t delay, size_t length)
{
    return cursor >= delay ? cursor - delay : cursor + length - delay;
}

float S_ReverbSample(S_Reverb *reverb, float send)
{
    float *line = reverb->line;
    const size_t length = reverb->length;
    const size_t cursor = reverb->cursor;
    /* one send that is not finite would circulate in the feedback lines for good */
    const float sent = isfinite(send) ? send : 0.0f;
    reverb->cursor = cursor + 1 == length ? 0 : cursor + 1;
    bool still = sent == 0.0f;
    /* Each place of the line was written since it last held a sound, so all of it is zero and so is what comes out. */
    if (still && reverb->quiet == length)
        return 0.0f;
    line[cursor] = sent;
    float wet = 0.0f;
    for (size_t i = 0; i < SECTIONS; i++) {
        Section *s = &reverb->sections[i];
        const size_t input = place_ago(cursor, s->input, length);
        const size_t output = place_ago(cursor, s->output, length);
        const float delayed = line[output] + line[input] * s->feed_forward;
        line[input] += delayed * s->feedback;
        s->filtered = delayed * (1.0f - s->lowpass) + s->filtered * s->lowpass;
        /* a tail this small is silence: it is cut before it turns into slow denormal arithmetic */
        if (fabsf(s->filtered) < 1e-6f)
            s->filtered = 0.0f;
        line[output] = s->filtered;
        still = still && line[input] == 0.0f && s->filtered == 0.0f;
        wet += s->filtered * s->gain;
    }
    reverb->quiet = still ? reverb->quiet + 1 : 0;
    return wet;
}

void S_ReverbSplit(unsigned effect, float *dry, float *wet)
{
    const float angle = (float)(effect < 127 ? effect : 127) * (QUARTER_TURN / 127.0f);
    *dry = effect >= 127 ? 0.0f : cosf(angle);
    *wet = effect >= 127 ? 1.0f : sinf(angle);
}
