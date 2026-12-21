/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Pure C unit test of the native audio sample clock (audio/sample_clock.h): frames per simulation tick are exact, equal
 * the old per-VI accumulator at 60/1, never drift at 60000/1001, and do not depend on how ticks are batched. */
#include "../../code/audio/sample_clock.h"
#include "../boot/pacing.h"

#include <stdint.h>
#include <stdio.h>

static int fails;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static const uint32_t rates[] = {8000, 22050, 32000, 44100, 48000, 96000};
static const uint32_t ratios[][2] = {{60, 1}, {60000, 1001}, {30, 1}, {120, 1}, {50, 1}};

/* At 60/1 every tick owes what the old guest VI accumulator gave. */
static void test_matches_vi_accumulator(void)
{
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
        S_SampleClock clock = {0};
        unsigned fraction = 0;
        for (unsigned tick = 0; tick < 60u * 3600u; ++tick) {
            fraction += rates[r];
            const unsigned old_frames = fraction / N64C_GUEST_VI_HZ;
            fraction %= N64C_GUEST_VI_HZ;
            CHECK(S_SampleClockStep(&clock, rates[r], 60, 1) == old_frames);
        }
    }
}

/* After n ticks the total is the exact floor(n * rate * den / num), for every ratio and rate. */
static void test_total_is_exact(void)
{
    for (size_t q = 0; q < sizeof ratios / sizeof ratios[0]; ++q)
        for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
            S_SampleClock clock = {0};
            uint64_t sum = 0;
            for (uint64_t n = 1; n <= 200000; ++n) {
                sum += S_SampleClockStep(&clock, rates[r], ratios[q][0], ratios[q][1]);
                if (n % 997 == 0 || n == 200000)
                    CHECK(sum == n * rates[r] * ratios[q][1] / ratios[q][0]);
            }
        }
}

/* One hour at 60000/1001: no drift against the real rate, a whole frame at most off the exact product. */
static void test_ntsc_hour_has_no_drift(void)
{
    S_SampleClock clock = {0};
    const uint64_t ticks = 60000ull * 3600 / 1001;
    uint64_t sum = 0;
    for (uint64_t n = 0; n < ticks; ++n) sum += S_SampleClockStep(&clock, 48000, 60000, 1001);
    const uint64_t exact = ticks * 48000ull * 1001 / 60000;
    CHECK(sum == exact);
    CHECK(clock.remainder < 60000);
}

/* The same ticks in any batching give the same frames: a stall's catch-up burst equals steady stepping. */
static void test_batching_is_irrelevant(void)
{
    static const uint64_t batches[] = {1, 2, 3, 7, 8, 60, 400};
    for (size_t q = 0; q < sizeof ratios / sizeof ratios[0]; ++q)
        for (size_t b = 0; b < sizeof batches / sizeof batches[0]; ++b) {
            S_SampleClock steady = {0}, burst = {0};
            uint64_t steady_sum = 0, burst_sum = 0;
            for (uint64_t n = 0; n < 4800; ++n) steady_sum += S_SampleClockStep(&steady, 44100, ratios[q][0], ratios[q][1]);
            for (uint64_t n = 0; n < 4800; n += batches[b]) {
                const uint64_t take = n + batches[b] <= 4800 ? batches[b] : 4800 - n;
                burst_sum += S_SampleClockAdvance(&burst, take, 44100, ratios[q][0], ratios[q][1]);
            }
            CHECK(steady_sum == burst_sum);
            CHECK(steady.remainder == burst.remainder);
        }
}

/* No tick owes more than ceil(rate * den / num) frames: the bound a caller sizes its per tick buffer by. */
static void test_per_tick_bound(void)
{
    for (size_t q = 0; q < sizeof ratios / sizeof ratios[0]; ++q)
        for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
            S_SampleClock clock = {0};
            const uint64_t bound = ((uint64_t)rates[r] * ratios[q][1] + ratios[q][0] - 1) / ratios[q][0];
            for (unsigned n = 0; n < 100000; ++n)
                CHECK(S_SampleClockStep(&clock, rates[r], ratios[q][0], ratios[q][1]) <= bound);
        }
}

/* A rate that is a whole multiple of the tick rate owes the same count every tick. Zero parts owe nothing. */
static void test_edges(void)
{
    S_SampleClock clock = {0};
    for (int i = 0; i < 100; ++i) CHECK(S_SampleClockStep(&clock, 48000, 60, 1) == 800);
    CHECK(clock.remainder == 0);
    CHECK(S_SampleClockStep(&clock, 0, 60, 1) == 0);
    CHECK(S_SampleClockStep(&clock, 48000, 0, 1) == 0);
    CHECK(S_SampleClockStep(&clock, 48000, 60, 0) == 0);
    CHECK(S_SampleClockAdvance(&clock, 0, 48000, 60, 1) == 0);
    CHECK(clock.remainder == 0);
    /* A tick rate above the sample rate owes whole frames only on some ticks and keeps the total exact. */
    S_SampleClock slow = {0};
    uint64_t sum = 0;
    for (int i = 0; i < 1000; ++i) sum += S_SampleClockStep(&slow, 100, 1000, 1);
    CHECK(sum == 100);
    /* A very long catch-up (a billion ticks, years of play) stays exact inside 64 bits at the highest rate. */
    S_SampleClock huge = {0};
    const uint64_t frames = S_SampleClockAdvance(&huge, 1000000000ull, 96000, 60000, 1001);
    CHECK(frames == 1000000000ull * 96000ull * 1001ull / 60000ull);
    CHECK(huge.remainder == 1000000000ull * 96000ull * 1001ull % 60000ull);
}

int main(void)
{
    test_matches_vi_accumulator();
    test_total_is_exact();
    test_ntsc_hour_has_no_drift();
    test_batching_is_irrelevant();
    test_per_tick_bound();
    test_edges();
    if (fails) return 1;
    printf("sample_clock: ok\n");
    return 0;
}
