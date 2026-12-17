/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Channel routing between mono, stereo, 5.1 and 7.1: the matrices keep each channel's power, mono never clips, bass
 * management fills the subwoofer with the low band only, and refusals are named. */
#include "../mixer/mixout_route.h"
#include "test_check.h"

#include <math.h>
#include <string.h>

enum { RATE = 48000, FRAMES = 4800 };
#define TWO_PI 6.28318530717958647692
static const MixoutLayout layouts[] = {MIXOUT_MONO, MIXOUT_STEREO, MIXOUT_5_1, MIXOUT_7_1};
#define LAYOUTS (sizeof layouts / sizeof layouts[0])

static size_t channels_of(MixoutLayout layout)
{
    MixoutMapping mapping;
    Test_Check(mixout_mapping(layout, &mapping) == MIXOUT_OK, "layout has a map");
    return mapping.count;
}

static int index_of(MixoutLayout layout, MixoutChannel channel)
{
    MixoutMapping mapping;
    mixout_mapping(layout, &mapping);
    for (size_t i = 0; i < mapping.count; ++i)
        if (mapping.order[i] == channel) return (int)i;
    return -1;
}

static double channel_energy(const float *frames, size_t count, size_t channels, size_t channel)
{
    double sum = 0.0;
    for (size_t f = 0; f < count; ++f) sum += (double)frames[f * channels + channel] * frames[f * channels + channel];
    return sum;
}

static double total_energy(const float *frames, size_t count, size_t channels)
{
    double sum = 0.0;
    for (size_t c = 0; c < channels; ++c) sum += channel_energy(frames, count, channels, c);
    return sum;
}

static float in_buffer[FRAMES * MIXOUT_CHANNELS_MAX], out_buffer[FRAMES * MIXOUT_CHANNELS_MAX];

/* A tone of amplitude 0.5 on one input channel, silence on the others. */
static void tone_on(size_t channels, size_t channel, double hz)
{
    memset(in_buffer, 0, sizeof in_buffer);
    for (size_t f = 0; f < FRAMES; ++f)
        in_buffer[f * channels + channel] = (float)(0.5 * sin(TWO_PI * hz * (double)f / RATE));
}

static void test_columns_have_unit_power(void)
{
    for (size_t a = 0; a < LAYOUTS; ++a)
        for (size_t b = 0; b < LAYOUTS; ++b)
            for (int mode = MIXOUT_ROUTE_DIRECT; mode <= MIXOUT_ROUTE_PAN; ++mode) {
                MixoutRoute route;
                Test_Check(mixout_route_init(&route, layouts[a], layouts[b], (MixoutRouteMode)mode, RATE) == MIXOUT_OK,
                           "every pair of layouts routes");
                if (layouts[b] == MIXOUT_MONO) continue; /* mono averages: see test_mono_never_clips */
                for (size_t i = 0; i < route.in_channels; ++i) {
                    double power = 0.0;
                    for (size_t o = 0; o < route.out_channels; ++o) power += (double)route.gain[o][i] * route.gain[o][i];
                    Test_Check(fabs(power - 1.0) < 1e-4, "each source channel keeps its power across layouts");
                }
            }
}

static void test_energy_through_the_filter_chain(void)
{
    for (size_t a = 0; a < LAYOUTS; ++a)
        for (size_t b = 0; b < LAYOUTS; ++b) {
            if (layouts[b] == MIXOUT_MONO) continue;
            for (int mode = MIXOUT_ROUTE_DIRECT; mode <= MIXOUT_ROUTE_PAN; ++mode) {
                MixoutRoute route;
                mixout_route_init(&route, layouts[a], layouts[b], (MixoutRouteMode)mode, RATE);
                for (size_t c = 0; c < route.in_channels; ++c) {
                    MixoutMapping source;
                    mixout_mapping(layouts[a], &source);
                    tone_on(route.in_channels, c, source.order[c] == MIXOUT_LFE ? 60.0 : 440.0);
                    mixout_route_init(&route, layouts[a], layouts[b], (MixoutRouteMode)mode, RATE);
                    mixout_route_process(&route, in_buffer, out_buffer, FRAMES);
                    const double before = total_energy(in_buffer, FRAMES, route.in_channels);
                    const double after = total_energy(out_buffer, FRAMES, route.out_channels);
                    Test_Check(fabs(after / before - 1.0) < 0.03, "a tone keeps its energy through the route");
                }
            }
        }
}

static void test_mono_upmix_is_constant_power(void)
{
    MixoutRoute route;
    Test_Check(mixout_route_init(&route, MIXOUT_MONO, MIXOUT_STEREO, MIXOUT_ROUTE_PAN, RATE) == MIXOUT_OK, "mono to stereo");
    Test_Check(fabsf(route.gain[0][0] - 0.70710678f) < 1e-4f && fabsf(route.gain[1][0] - 0.70710678f) < 1e-4f,
               "mono splits to left and right at minus 3 dB");
    const float one[1] = {1.0f};
    float two[2];
    mixout_route_process(&route, one, two, 1);
    Test_Check(fabsf(two[0] * two[0] + two[1] * two[1] - 1.0f) < 1e-4f, "mono keeps its power in stereo");
}

static void test_mono_never_clips(void)
{
    MixoutRoute route;
    mixout_route_init(&route, MIXOUT_STEREO, MIXOUT_MONO, MIXOUT_ROUTE_DIRECT, RATE);
    float mono;
    const float full_scale[2] = {1.0f, 1.0f};
    mixout_route_process(&route, full_scale, &mono, 1);
    Test_Check(fabsf(mono - 1.0f) < 1e-6f, "a full scale stereo pair is full scale in mono, not twice that");
    const float opposite[2] = {1.0f, -1.0f};
    mixout_route_process(&route, opposite, &mono, 1);
    Test_Check(fabsf(mono) < 1e-6f, "out of phase channels cancel in mono");
    const float tone[2] = {0.75f, -0.5f};
    mixout_route_process(&route, tone, &mono, 1);
    Test_Check(fabsf(mono - 0.125f) < 1e-6f, "mono is the average of the channels");

    MixoutRoute surround;
    mixout_route_init(&surround, MIXOUT_7_1, MIXOUT_MONO, MIXOUT_ROUTE_PAN, RATE);
    float loud[8], sum;
    for (int i = 0; i < 8; ++i) loud[i] = 1.0f;
    mixout_route_process(&surround, loud, &sum, 1);
    Test_Check(sum <= 1.0001f, "eight full scale channels never exceed full scale in mono");
}

static void test_downmix_placement(void)
{
    MixoutRoute route;
    mixout_route_init(&route, MIXOUT_5_1, MIXOUT_STEREO, MIXOUT_ROUTE_PAN, RATE);
    tone_on(6, (size_t)index_of(MIXOUT_5_1, MIXOUT_FRONT_CENTER), 440.0);
    mixout_route_process(&route, in_buffer, out_buffer, FRAMES);
    const double left = channel_energy(out_buffer, FRAMES, 2, 0), right = channel_energy(out_buffer, FRAMES, 2, 1);
    Test_Check(fabs(left - right) < 1e-6 * left && left > 0.0, "the center speaker folds equally into left and right");

    tone_on(6, (size_t)index_of(MIXOUT_5_1, MIXOUT_REAR_LEFT), 440.0);
    mixout_route_init(&route, MIXOUT_5_1, MIXOUT_STEREO, MIXOUT_ROUTE_PAN, RATE);
    mixout_route_process(&route, in_buffer, out_buffer, FRAMES);
    Test_Check(channel_energy(out_buffer, FRAMES, 2, 0) > 2.0 * channel_energy(out_buffer, FRAMES, 2, 1),
               "the rear left speaker folds mostly into the left ear");

    tone_on(6, (size_t)index_of(MIXOUT_5_1, MIXOUT_LFE), 60.0);
    mixout_route_init(&route, MIXOUT_5_1, MIXOUT_STEREO, MIXOUT_ROUTE_PAN, RATE);
    mixout_route_process(&route, in_buffer, out_buffer, FRAMES);
    Test_Check(channel_energy(out_buffer, FRAMES, 2, 0) > 0.0 &&
                   fabs(channel_energy(out_buffer, FRAMES, 2, 0) - channel_energy(out_buffer, FRAMES, 2, 1)) < 1e-6,
               "the subwoofer channel is heard on the front pair when there is no subwoofer");

    MixoutRoute eight;
    mixout_route_init(&eight, MIXOUT_7_1, MIXOUT_5_1, MIXOUT_ROUTE_PAN, RATE);
    tone_on(8, (size_t)index_of(MIXOUT_7_1, MIXOUT_SIDE_LEFT), 440.0);
    mixout_route_process(&eight, in_buffer, out_buffer, FRAMES);
    Test_Check(channel_energy(out_buffer, FRAMES, 6, (size_t)index_of(MIXOUT_5_1, MIXOUT_REAR_LEFT)) >
                   4.0 * channel_energy(out_buffer, FRAMES, 6, (size_t)index_of(MIXOUT_5_1, MIXOUT_REAR_RIGHT)),
               "7.1 side left folds into 5.1 on the left");
}

static void test_bass_management(void)
{
    MixoutRoute route;
    mixout_route_init(&route, MIXOUT_STEREO, MIXOUT_5_1, MIXOUT_ROUTE_PAN, RATE);
    const size_t lfe = (size_t)index_of(MIXOUT_5_1, MIXOUT_LFE), front = (size_t)index_of(MIXOUT_5_1, MIXOUT_FRONT_LEFT);
    tone_on(2, 0, 50.0);
    mixout_route_process(&route, in_buffer, out_buffer, FRAMES);
    const double bass = channel_energy(out_buffer, FRAMES, 6, lfe), main = channel_energy(out_buffer, FRAMES, 6, front);
    Test_Check(bass > 0.02 * main, "a 50 Hz tone reaches the subwoofer");

    mixout_route_init(&route, MIXOUT_STEREO, MIXOUT_5_1, MIXOUT_ROUTE_PAN, RATE);
    tone_on(2, 0, 5000.0);
    mixout_route_process(&route, in_buffer, out_buffer, FRAMES);
    Test_Check(channel_energy(out_buffer, FRAMES, 6, lfe) < 1e-4 * channel_energy(out_buffer, FRAMES, 6, front),
               "a 5 kHz tone does not reach the subwoofer");

    mixout_route_init(&route, MIXOUT_STEREO, MIXOUT_5_1, MIXOUT_ROUTE_DIRECT, RATE);
    tone_on(2, 0, 50.0);
    mixout_route_process(&route, in_buffer, out_buffer, FRAMES);
    Test_Check(channel_energy(out_buffer, FRAMES, 6, lfe) == 0.0, "direct routing leaves the subwoofer silent");

    mixout_route_init(&route, MIXOUT_5_1, MIXOUT_7_1, MIXOUT_ROUTE_PAN, RATE);
    tone_on(6, (size_t)index_of(MIXOUT_5_1, MIXOUT_LFE), 60.0);
    mixout_route_process(&route, in_buffer, out_buffer, FRAMES);
    Test_Check(fabs(channel_energy(out_buffer, FRAMES, 8, (size_t)index_of(MIXOUT_7_1, MIXOUT_LFE)) /
                        total_energy(in_buffer, FRAMES, 6) - 1.0) < 1e-6,
               "a source subwoofer channel plays on the destination's subwoofer unchanged");
}

static void test_low_pass(void)
{
    MixoutLowpass filter;
    mixout_lowpass_init(&filter, 120.0f, RATE);
    float level = 0.0f;
    for (int i = 0; i < 20000; ++i) level = mixout_lowpass_step(&filter, 1.0f);
    Test_Check(fabsf(level - 1.0f) < 1e-3f, "the low pass passes DC");
    mixout_lowpass_init(&filter, 120.0f, RATE);
    double peak = 0.0;
    for (int i = 0; i < 20000; ++i) {
        const float y = mixout_lowpass_step(&filter, (i & 1) ? 1.0f : -1.0f);
        if (i > 1000 && fabs(y) > peak) peak = fabs(y);
    }
    Test_Check(peak < 1e-3, "the low pass stops the highest frequency");
}

static void test_spread_fills_the_room(void)
{
    MixoutRoute route;
    mixout_route_init(&route, MIXOUT_STEREO, MIXOUT_5_1, MIXOUT_ROUTE_PAN, RATE);
    tone_on(2, 0, 440.0);
    mixout_route_process(&route, in_buffer, out_buffer, FRAMES);
    const double fl = channel_energy(out_buffer, FRAMES, 6, 0), fr = channel_energy(out_buffer, FRAMES, 6, 1),
                 fc = channel_energy(out_buffer, FRAMES, 6, 2), rl = channel_energy(out_buffer, FRAMES, 6, 4),
                 rr = channel_energy(out_buffer, FRAMES, 6, 5);
    Test_Check(fl > fc && fc > 0.0 && rl > 0.0, "a left channel fills front left, center and rear left");
    Test_Check(fr == 0.0 && rr == 0.0, "a left channel stays out of the right side");

    mixout_route_init(&route, MIXOUT_STEREO, MIXOUT_7_1, MIXOUT_ROUTE_PAN, RATE);
    mixout_route_process(&route, in_buffer, out_buffer, FRAMES);
    Test_Check(channel_energy(out_buffer, FRAMES, 8, (size_t)index_of(MIXOUT_7_1, MIXOUT_SIDE_LEFT)) > 0.0,
               "stereo reaches the side speakers of a 7.1 layout");
    mixout_route_init(&route, MIXOUT_MONO, MIXOUT_5_1, MIXOUT_ROUTE_PAN, RATE);
    tone_on(1, 0, 440.0);
    mixout_route_process(&route, in_buffer, out_buffer, FRAMES);
    Test_Check(channel_energy(out_buffer, FRAMES, 6, 2) > channel_energy(out_buffer, FRAMES, 6, 0) &&
                   channel_energy(out_buffer, FRAMES, 6, 0) > 0.0, "mono is strongest in the center and still reaches the sides");
}

static void test_direct_mapping(void)
{
    MixoutRoute route;
    mixout_route_init(&route, MIXOUT_STEREO, MIXOUT_7_1, MIXOUT_ROUTE_DIRECT, RATE);
    const float stereo[2] = {0.25f, -0.75f};
    float eight[8];
    mixout_route_process(&route, stereo, eight, 1);
    Test_Check(eight[0] == 0.25f && eight[1] == -0.75f, "stereo keeps front left and right on a 7.1 device");
    for (int i = 2; i < 8; ++i) Test_Check(eight[i] == 0.0f, "no other speaker plays");
    mixout_route_init(&route, MIXOUT_7_1, MIXOUT_5_1, MIXOUT_ROUTE_DIRECT, RATE);
    float seven[8] = {1, 2, 3, 4, 5, 6, 7, 8}, six[6];
    mixout_route_process(&route, seven, six, 1);
    Test_Check(six[2] == 3.0f && six[3] == 4.0f && six[0] > 1.0f && six[1] > 2.0f,
               "common speakers keep their own channel and the side speakers fold in beside them");
}

static void test_azimuths_and_refusals(void)
{
    Test_Check(mixout_channel_azimuth(MIXOUT_STEREO, MIXOUT_FRONT_LEFT) == -30.0f &&
                   mixout_channel_azimuth(MIXOUT_STEREO, MIXOUT_FRONT_RIGHT) == 30.0f &&
                   mixout_channel_azimuth(MIXOUT_MONO, MIXOUT_FRONT_CENTER) == 0.0f, "front speakers sit at thirty degrees");
    Test_Check(mixout_channel_azimuth(MIXOUT_5_1, MIXOUT_REAR_RIGHT) == 110.0f &&
                   mixout_channel_azimuth(MIXOUT_7_1, MIXOUT_REAR_RIGHT) == 150.0f &&
                   mixout_channel_azimuth(MIXOUT_7_1, MIXOUT_SIDE_LEFT) == -90.0f, "surrounds sit behind and beside");
    MixoutRoute route;
    Test_Check(mixout_route_init(NULL, MIXOUT_STEREO, MIXOUT_STEREO, MIXOUT_ROUTE_PAN, RATE) == MIXOUT_INVALID, "no route is invalid");
    Test_Check(mixout_route_init(&route, MIXOUT_POSITIONAL, MIXOUT_STEREO, MIXOUT_ROUTE_PAN, RATE) == MIXOUT_UNSUPPORTED, "an unmapped source is unsupported");
    Test_Check(mixout_route_init(&route, MIXOUT_STEREO, MIXOUT_AUTO, MIXOUT_ROUTE_PAN, RATE) == MIXOUT_UNSUPPORTED, "an unresolved destination is unsupported");
    Test_Check(mixout_route_init(&route, MIXOUT_STEREO, MIXOUT_5_1, MIXOUT_ROUTE_PAN, 0) == MIXOUT_INVALID, "a rate of zero is invalid");
    Test_Check(channels_of(MIXOUT_7_1) == 8, "7.1 counts eight channels");
}

int main(void)
{
    test_columns_have_unit_power();
    test_energy_through_the_filter_chain();
    test_mono_upmix_is_constant_power();
    test_mono_never_clips();
    test_downmix_placement();
    test_bass_management();
    test_low_pass();
    test_spread_fills_the_room();
    test_direct_mapping();
    test_azimuths_and_refusals();
    puts("mixout_route ok");
    return 0;
}
