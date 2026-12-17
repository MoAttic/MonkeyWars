/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The binaural spatializer: interaural time and level differences, mirror symmetry, the loss of top end behind the head,
 * power kept for tones, the subwoofer heard by both ears, and a measured profile convolved in place of the head model. */
#include "../mixer/mixout_hrtf.h"
#include "../mixer/mixout_route.h"
#include "test_check.h"

#include <math.h>
#include <string.h>

enum { RATE = 48000, FRAMES = 4800 };
#define TWO_PI 6.28318530717958647692

static float in_buffer[FRAMES * MIXOUT_CHANNELS_MAX], ears[FRAMES * 2], mirrored[FRAMES * 2];

static int index_of(MixoutLayout layout, MixoutChannel channel)
{
    MixoutMapping mapping;
    mixout_mapping(layout, &mapping);
    for (size_t i = 0; i < mapping.count; ++i)
        if (mapping.order[i] == channel) return (int)i;
    return -1;
}

static size_t channels_of(MixoutLayout layout)
{
    MixoutMapping mapping;
    mixout_mapping(layout, &mapping);
    return mapping.count;
}

static double energy(const float *stereo, size_t frames, size_t ear, size_t from)
{
    double sum = 0.0;
    for (size_t f = from; f < frames; ++f) sum += (double)stereo[2 * f + ear] * stereo[2 * f + ear];
    return sum;
}

/* The time centre of an ear's response to an impulse, in samples. */
static double centroid(const float *stereo, size_t frames, size_t ear)
{
    double weighted = 0.0, total = 0.0;
    for (size_t f = 0; f < frames; ++f) {
        const double e = (double)stereo[2 * f + ear] * stereo[2 * f + ear];
        weighted += e * (double)f;
        total += e;
    }
    return weighted / total;
}

static MixoutHrtf *open_model(MixoutLayout layout)
{
    MixoutHrtf *hrtf;
    Test_Check(mixout_hrtf_open(&hrtf, layout, RATE, NULL) == MIXOUT_OK && hrtf, "the head model opens");
    return hrtf;
}

static void impulse_on(MixoutLayout layout, MixoutChannel channel)
{
    memset(in_buffer, 0, sizeof in_buffer);
    in_buffer[(size_t)index_of(layout, channel)] = 1.0f;
}

static void tone_on(MixoutLayout layout, MixoutChannel channel, double hz)
{
    const size_t channels = channels_of(layout), at = (size_t)index_of(layout, channel);
    memset(in_buffer, 0, sizeof in_buffer);
    for (size_t f = 0; f < FRAMES; ++f) in_buffer[f * channels + at] = (float)(0.5 * sin(TWO_PI * hz * (double)f / RATE));
}

static void test_head_model_formulas(void)
{
    Test_Check(mixout_hrtf_itd_seconds(0.0f) == 0.0f, "a source straight ahead has no time difference");
    Test_Check(fabsf(mixout_hrtf_itd_seconds(90.0f) - 0.0875f / 343.0f * (1.5707963f + 1.0f)) < 1e-7f,
               "a source at the side has the spherical head's time difference of 656 microseconds");
    Test_Check(fabsf(mixout_hrtf_itd_seconds(-90.0f) - mixout_hrtf_itd_seconds(90.0f)) < 1e-9f, "the time difference does not depend on the side");
    Test_Check(fabsf(mixout_hrtf_itd_seconds(150.0f) - mixout_hrtf_itd_seconds(30.0f)) < 1e-6f, "a source behind has the time difference of its mirror in front");
    Test_Check(mixout_hrtf_ild_db(0.0f) == 0.0f && fabsf(mixout_hrtf_ild_db(90.0f) - 6.0f) < 1e-5f &&
                   fabsf(mixout_hrtf_ild_db(-30.0f) - 3.0f) < 1e-4f, "the level difference grows to six decibels at the side");
}

static void test_time_and_level_differences(void)
{
    MixoutHrtf *hrtf = open_model(MIXOUT_STEREO);
    impulse_on(MIXOUT_STEREO, MIXOUT_FRONT_LEFT);
    mixout_hrtf_process(hrtf, in_buffer, ears, 256);
    const double lag = centroid(ears, 256, 1) - centroid(ears, 256, 0);
    const double expected = (double)mixout_hrtf_itd_seconds(-30.0f) * RATE;
    Test_Check(expected > 12.0 && expected < 13.0, "thirty degrees is about twelve and a half samples at 48 kHz");
    Test_Check(lag > expected - 1.0 && lag < expected + 1.5, "the far ear hears a front left source later by the time difference");
    const double ratio = energy(ears, 256, 0, 0) / energy(ears, 256, 1, 0);
    Test_Check(ratio > 1.5 && ratio < 9.0, "the near ear hears it louder, the far ear's shadowed and interpolated delay making up the rest");
    Test_Check(energy(ears, 256, 1, 0) > 0.0, "the far ear still hears it: the speaker crosses into the opposite ear");
    mixout_hrtf_close(hrtf);
}

static void test_mirror_symmetry(void)
{
    MixoutHrtf *left = open_model(MIXOUT_5_1), *right = open_model(MIXOUT_5_1);
    for (int rear = 0; rear < 2; ++rear) {
        const MixoutChannel a = rear ? MIXOUT_REAR_LEFT : MIXOUT_FRONT_LEFT, b = rear ? MIXOUT_REAR_RIGHT : MIXOUT_FRONT_RIGHT;
        tone_on(MIXOUT_5_1, a, 1000.0);
        mixout_hrtf_process(left, in_buffer, ears, FRAMES);
        tone_on(MIXOUT_5_1, b, 1000.0);
        mixout_hrtf_process(right, in_buffer, mirrored, FRAMES);
        double worst = 0.0;
        for (size_t f = 0; f < FRAMES; ++f) {
            worst = fmax(worst, fabs((double)ears[2 * f] - mirrored[2 * f + 1]));
            worst = fmax(worst, fabs((double)ears[2 * f + 1] - mirrored[2 * f]));
        }
        Test_Check(worst < 1e-6, "a source on the right is the mirror of the same source on the left");
    }
    mixout_hrtf_close(left);
    mixout_hrtf_close(right);
}

static void test_center_and_bass_reach_both_ears_alike(void)
{
    MixoutHrtf *hrtf = open_model(MIXOUT_5_1);
    tone_on(MIXOUT_5_1, MIXOUT_FRONT_CENTER, 1000.0);
    mixout_hrtf_process(hrtf, in_buffer, ears, FRAMES);
    double worst = 0.0;
    for (size_t f = 0; f < FRAMES; ++f) worst = fmax(worst, fabs((double)ears[2 * f] - ears[2 * f + 1]));
    Test_Check(worst < 1e-6, "a center source reaches both ears identically");
    Test_Check(fabs(energy(ears, FRAMES, 0, 0) + energy(ears, FRAMES, 1, 0) - 0.125 * FRAMES) < 0.02 * 0.125 * FRAMES,
               "a center source keeps its power across the two ears");
    mixout_hrtf_close(hrtf);

    hrtf = open_model(MIXOUT_5_1);
    tone_on(MIXOUT_5_1, MIXOUT_LFE, 50.0);
    mixout_hrtf_process(hrtf, in_buffer, ears, FRAMES);
    worst = 0.0;
    for (size_t f = 0; f < FRAMES; ++f) worst = fmax(worst, fabs((double)ears[2 * f] - ears[2 * f + 1]));
    Test_Check(worst == 0.0 && energy(ears, FRAMES, 0, 0) > 0.0, "the subwoofer channel is heard by both ears alike");
    mixout_hrtf_close(hrtf);
}

static void test_tones_keep_their_power(void)
{
    static const MixoutLayout layouts[] = {MIXOUT_MONO, MIXOUT_STEREO, MIXOUT_5_1, MIXOUT_7_1};
    for (size_t l = 0; l < sizeof layouts / sizeof layouts[0]; ++l) {
        MixoutMapping mapping;
        mixout_mapping(layouts[l], &mapping);
        for (size_t c = 0; c < mapping.count; ++c) {
            MixoutHrtf *hrtf = open_model(layouts[l]);
            tone_on(layouts[l], mapping.order[c], mapping.order[c] == MIXOUT_LFE ? 50.0 : 440.0);
            mixout_hrtf_process(hrtf, in_buffer, ears, FRAMES);
            const double before = 0.5 * 0.5 * 0.5 * FRAMES;
            const double after = energy(ears, FRAMES, 0, 0) + energy(ears, FRAMES, 1, 0);
            Test_Check(fabs(after / before - 1.0) < 0.05, "a tone keeps its power through the ears");
            mixout_hrtf_close(hrtf);
        }
    }
}

static void test_rear_sources_lose_the_top_end(void)
{
    MixoutHrtf *front = open_model(MIXOUT_5_1), *rear = open_model(MIXOUT_5_1);
    tone_on(MIXOUT_5_1, MIXOUT_FRONT_LEFT, 10000.0);
    mixout_hrtf_process(front, in_buffer, ears, FRAMES);
    tone_on(MIXOUT_5_1, MIXOUT_REAR_LEFT, 10000.0);
    mixout_hrtf_process(rear, in_buffer, mirrored, FRAMES);
    const double before = energy(ears, FRAMES, 0, 200) + energy(ears, FRAMES, 1, 200);
    const double behind = energy(mirrored, FRAMES, 0, 200) + energy(mirrored, FRAMES, 1, 200);
    Test_Check(behind < 0.7 * before, "a 10 kHz tone is duller behind the head than in front of it");
    mixout_hrtf_close(front);
    mixout_hrtf_close(rear);
}

static void test_profile_convolution(void)
{
    static const float azimuth[2] = {-30.0f, 30.0f};
    static const float left[8] = {1, 0, 0, 0, 0, 0, 0, 0.5f};
    static const float right[8] = {0, 0, 0, 0.5f, 1, 0, 0, 0};
    const MixoutHrtfProfile profile = {RATE, 4, 2, azimuth, left, right};
    MixoutHrtf *hrtf;
    Test_Check(mixout_hrtf_open(&hrtf, MIXOUT_STEREO, RATE, &profile) == MIXOUT_OK, "a profile opens");
    impulse_on(MIXOUT_STEREO, MIXOUT_FRONT_LEFT);
    mixout_hrtf_process(hrtf, in_buffer, ears, 8);
    Test_Check(ears[0] == 1.0f && ears[2] == 0.0f && ears[4] == 0.0f && ears[6] == 0.0f, "the left ear takes the left response of the nearest direction");
    Test_Check(ears[1] == 0.0f && ears[3] == 0.0f && ears[5] == 0.0f && ears[7] == 0.5f, "the right ear takes its own delayed response");
    mixout_hrtf_close(hrtf);

    Test_Check(mixout_hrtf_open(&hrtf, MIXOUT_STEREO, RATE, &profile) == MIXOUT_OK, "reopen for the right channel");
    memset(in_buffer, 0, sizeof in_buffer);
    in_buffer[1] = 1.0f;
    mixout_hrtf_process(hrtf, in_buffer, ears, 8);
    Test_Check(ears[0] == 0.0f && ears[6] == 0.5f && ears[1] == 1.0f && ears[3] == 0.0f,
               "the right channel takes the response measured at plus thirty degrees");
    mixout_hrtf_close(hrtf);

    MixoutHrtfProfile bad = profile;
    bad.rate = 44100;
    Test_Check(mixout_hrtf_open(&hrtf, MIXOUT_STEREO, RATE, &bad) == MIXOUT_INVALID && !hrtf, "a profile at another rate is refused");
    bad = profile;
    bad.taps = MIXOUT_HRTF_TAPS_MAX + 1;
    Test_Check(mixout_hrtf_open(&hrtf, MIXOUT_STEREO, RATE, &bad) == MIXOUT_INVALID, "a profile that is too long is refused");
    bad = profile;
    bad.count = 0;
    Test_Check(mixout_hrtf_open(&hrtf, MIXOUT_STEREO, RATE, &bad) == MIXOUT_INVALID, "a profile with no direction is refused");
    bad = profile;
    bad.left = NULL;
    Test_Check(mixout_hrtf_open(&hrtf, MIXOUT_STEREO, RATE, &bad) == MIXOUT_INVALID, "a profile without responses is refused");
}

static void test_refusals_and_stability(void)
{
    MixoutHrtf *hrtf = (MixoutHrtf *)1;
    Test_Check(mixout_hrtf_open(NULL, MIXOUT_STEREO, RATE, NULL) == MIXOUT_INVALID, "no destination is invalid");
    Test_Check(mixout_hrtf_open(&hrtf, MIXOUT_POSITIONAL, RATE, NULL) == MIXOUT_UNSUPPORTED && !hrtf, "an unmapped layout is unsupported");
    Test_Check(mixout_hrtf_open(&hrtf, MIXOUT_STEREO, 0, NULL) == MIXOUT_INVALID, "a rate of zero is invalid");
    mixout_hrtf_close(NULL);

    hrtf = open_model(MIXOUT_7_1);
    unsigned seed = 12345u;
    float noise[FRAMES * 8];
    for (size_t i = 0; i < sizeof noise / sizeof noise[0]; ++i) {
        seed = seed * 1664525u + 1013904223u;
        noise[i] = (float)((double)(seed >> 8) / 8388608.0 - 1.0);
    }
    static float binaural[FRAMES * 2];
    mixout_hrtf_process(hrtf, noise, binaural, FRAMES);
    for (size_t i = 0; i < FRAMES * 2; ++i) Test_Check(isfinite(binaural[i]) && fabsf(binaural[i]) < 8.0f, "noise on every speaker stays finite and bounded");
    mixout_hrtf_close(hrtf);
}

int main(void)
{
    test_head_model_formulas();
    test_time_and_level_differences();
    test_mirror_symmetry();
    test_center_and_bass_reach_both_ears_alike();
    test_tones_keep_their_power();
    test_rear_sources_lose_the_top_end();
    test_profile_convolution();
    test_refusals_and_stability();
    puts("mixout_hrtf ok");
    return 0;
}
