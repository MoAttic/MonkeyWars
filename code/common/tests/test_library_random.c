/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Local layer of com_rng: every module draws the library sequence of its own monkeywars label, two modules never
 * share a sequence, and a reseed restarts them all from the whole 64 bit seed. */
#include "qcommon/com_rng.h"
#include "test_check.h"

static const char *const labels[] = {
    [COM_RNG_QUICKMATCH] = "monkeywars.quickmatch",
    [COM_RNG_NOISE] = "monkeywars.noise",
    [COM_RNG_SPRITE] = "monkeywars.sprite",
    [COM_RNG_RIBBON] = "monkeywars.ribbon",
    [COM_RNG_CAMERA] = "monkeywars.camera",
    [COM_RNG_QUIP] = "monkeywars.quip",
};
static_assert(sizeof labels / sizeof labels[0] == COM_RNG_MODULE_COUNT, "every module has its label here");

enum { DRAWS = 1000 };

/** Compares every module with a generator keyed by its label. The draws of one module come before the next is read. */
static void check_seed(uint64_t seed) {
    Com_RngReseed(seed);
    for (int module = 0; module < COM_RNG_MODULE_COUNT; ++module) {
        MoTechRng expected;
        motech_rng_seed(&expected, seed, motech_rng_key(labels[module]));
        Test_Check(Com_RngLocal((Com_RngModule)module)->state == expected.state, "the draws of a module move no other");
        for (int other = 0; other < module; ++other) {
            MoTechRng start;
            motech_rng_seed(&start, seed, motech_rng_key(labels[other]));
            Test_Check(start.state != expected.state, "two modules never share a sequence");
        }
        for (int i = 0; i < DRAWS; ++i)
            Test_Check(motech_rng_next_u32(Com_RngLocal((Com_RngModule)module)) == motech_rng_next_u32(&expected),
                       "a module draws the sequence of its label");
    }
}

int main(void) {
    check_seed(1);
    check_seed(UINT64_MAX);
    Com_RngReseed(7);
    const uint32_t first = motech_rng_next_u32(Com_RngLocal(COM_RNG_QUICKMATCH));
    (void)motech_rng_next_u32(Com_RngLocal(COM_RNG_QUICKMATCH));
    Com_RngReseed(7);
    Test_Check(motech_rng_next_u32(Com_RngLocal(COM_RNG_QUICKMATCH)) == first, "a reseed restarts every module");
    Com_RngReseed(UINT64_C(7) + (UINT64_C(1) << 32U));
    Test_Check(motech_rng_next_u32(Com_RngLocal(COM_RNG_QUICKMATCH)) != first, "the high half of a seed counts");
    return 0;
}
