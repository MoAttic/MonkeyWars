/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio/s_reverb.h"

#include <math.h>
#include <stddef.h>

#include "motech/status.h"

constexpr uint32_t MIN_RATE = 8000;
constexpr uint32_t MAX_RATE = 192000;
constexpr uint32_t AUTHORED_RATE = 22050;
constexpr size_t SECTIONS = 6;
constexpr float AUTHORED_ONE = 32768.0f; /* 1.0 in the factors of the cartridge */
constexpr float SILENCE = 1e-6f;         /* a tail this small, in 16 bit units, is cut */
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

MoTechEcho *S_ReverbCreate(uint32_t sample_rate)
{
    /* far under the range a section delay rounds to 0 frames, which no echo takes */
    if (sample_rate < MIN_RATE || sample_rate > MAX_RATE)
        return nullptr;
    MoTechEchoSection sections[SECTIONS];
    for (size_t i = 0; i < SECTIONS; i++) {
        const Authored *a = &AUTHORED[i];
        sections[i] = (MoTechEchoSection){.input = scaled(a->input, sample_rate),
                                          .output = scaled(a->output, sample_rate),
                                          .feedback = (float)a->feedback / AUTHORED_ONE,
                                          .feed_forward = (float)a->feed_forward / AUTHORED_ONE,
                                          .gain = (float)a->gain / AUTHORED_ONE,
                                          .lowpass = (float)a->lowpass / AUTHORED_ONE};
    }
    const MoTechEchoDesc desc = {.sections = sections, .section_count = SECTIONS, .silence = SILENCE};
    MoTechEcho *echo = nullptr;
    return motech_echo_create(&desc, &echo) == MOTECH_OK ? echo : nullptr;
}

void S_ReverbSplit(unsigned effect, float *dry, float *wet)
{
    const float angle = (float)(effect < 127 ? effect : 127) * (QUARTER_TURN / 127.0f);
    *dry = effect >= 127 ? 0.0f : cosf(angle);
    *wet = effect >= 127 ? 1.0f : sinf(angle);
}
