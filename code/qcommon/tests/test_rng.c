/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Layer 1: the Shared random layer at different tick rates and across its snapshot bytes (com_rng.h). The known answers
 * of the generator contract are covered beside the engine layer. */
#include "motech/status.h"
#include "qcommon/com_rng.h"
#include "test_check.h"

#include <string.h>

enum { SEEDED_RATES = 2, EVENTS = 64 };

static void rates(void) {
    static const uint32_t hertz[SEEDED_RATES] = {984, 37};
    for (size_t r = 0; r < SEEDED_RATES; ++r) {
        uint8_t first[COM_RNG_SNAPSHOT_BYTES];
        uint8_t second[COM_RNG_SNAPSHOT_BYTES];
        for (int run = 0; run < 2; ++run) {
            Com_RngReseed(UINT64_C(20000) * 10984U);
            for (uint32_t tick = 0; tick < hertz[r]; ++tick)
                Com_RngSharedAdvance();
            Test_Check(Com_RngSharedStep() == hertz[r], "one second of ticks is one step a tick");
            Test_Check(Com_RngSharedWrite(run ? second : first) == MOTECH_OK, "the second is saved");
        }
        Test_Check(memcmp(first, second, sizeof first) == 0, "equal runs give equal bytes");
    }
}

static void snapshots(void) {
    Com_RngReseed(1337);
    uint8_t saved[COM_RNG_SNAPSHOT_BYTES];
    Test_Check(Com_RngSharedWrite(saved) == MOTECH_OK, "a snapshot is written");
    uint32_t drawn[EVENTS];
    for (size_t i = 0; i < EVENTS; ++i) {
        drawn[i] = Com_RngSharedEvent();
        Test_Check(drawn[i] <= 0x7FFFU, "an event draw holds 15 bits");
    }
    Test_Check(Com_RngSharedRead(saved, sizeof saved) == MOTECH_OK, "the snapshot is read back");
    for (size_t i = 0; i < EVENTS; ++i)
        Test_Check(Com_RngSharedEvent() == drawn[i], "the draws repeat");

    uint8_t here[COM_RNG_SNAPSHOT_BYTES];
    uint8_t after[COM_RNG_SNAPSHOT_BYTES];
    Test_Check(Com_RngSharedWrite(here) == MOTECH_OK, "the state now");
    Test_Check(Com_RngSharedRead(NULL, sizeof saved) == MOTECH_ERR_INVALID &&
                   Com_RngSharedRead(saved, sizeof saved - 1) == MOTECH_ERR_FORMAT &&
                   Com_RngSharedRead(saved, 0) == MOTECH_ERR_FORMAT &&
                   Com_RngSharedRead(saved, SIZE_MAX) == MOTECH_ERR_FORMAT &&
                   Com_RngSharedWrite(NULL) == MOTECH_ERR_INVALID,
               "bytes of another size and no bytes are refused");
    Test_Check(Com_RngSharedWrite(after) == MOTECH_OK && memcmp(here, after, sizeof here) == 0,
               "a refusal changed nothing");
}

/* What the round draws first, after a menu of some ticks that drew some numbers of its own. */
static void round_draws(int ticks, int menu_draws, uint32_t drawn[EVENTS]) {
    Com_RngReseed(7);
    (void)motech_rng_next_u32(Com_RngSharedAuthority());
    Com_RngHold();
    for (int i = 0; i < ticks; ++i)
        Com_RngSharedAdvance();
    for (int i = 0; i < menu_draws; ++i) {
        (void)motech_rng_next_u32(Com_RngSharedAuthority());
        (void)Com_RngSharedEvent();
    }
    Com_RngResume();
    Test_Check(Com_RngSharedStep() == (uint64_t)ticks, "the step goes on");
    for (size_t i = 0; i < EVENTS; ++i)
        drawn[i] = i % 2 ? Com_RngSharedEvent() : motech_rng_next_u32(Com_RngSharedAuthority());
}

static void holds(void) {
    uint32_t quiet[EVENTS];
    uint32_t busy[EVENTS];
    round_draws(0, 0, quiet);
    for (int draws = 0; draws < 12; ++draws) {
        round_draws(50 + draws, draws, busy);
        Test_Check(memcmp(quiet, busy, sizeof quiet) == 0, "a round draws the same whatever the menu drew before it");
    }
    uint8_t before[COM_RNG_SNAPSHOT_BYTES];
    uint8_t after[COM_RNG_SNAPSHOT_BYTES];
    Test_Check(Com_RngSharedWrite(before) == MOTECH_OK, "the state now");
    Com_RngResume();
    Test_Check(Com_RngSharedWrite(after) == MOTECH_OK && memcmp(before, after, sizeof before) == 0, "a hold resumes once");
    Com_RngHold();
    (void)Com_RngSharedEvent();
    Test_Check(Com_RngSharedRead(before, sizeof before) == MOTECH_OK && Com_RngSharedWrite(before) == MOTECH_OK, "a snapshot");
    (void)Com_RngSharedEvent();
    Test_Check(Com_RngSharedWrite(before) == MOTECH_OK, "a draw after it");
    Com_RngResume();
    Test_Check(Com_RngSharedWrite(after) == MOTECH_OK && memcmp(before, after, sizeof before) == 0, "a snapshot drops a hold");
    Com_RngHold();
    Com_RngReseed(8);
    Test_Check(Com_RngSharedWrite(before) == MOTECH_OK, "a new seed");
    Com_RngResume();
    Test_Check(Com_RngSharedWrite(after) == MOTECH_OK && memcmp(before, after, sizeof before) == 0, "a reseed drops a hold");
}

/* A match with a seed of its own repeats, and leaves the Quickmatch draw and what was held before it alone. */
static void match_seeds(void) {
    uint32_t fresh[COM_RNG_MODULE_COUNT];
    Com_RngReseed(8);
    for (int module = 0; module < COM_RNG_MODULE_COUNT; ++module)
        fresh[module] = motech_rng_next_u32(Com_RngLocal((Com_RngModule)module));
    const uint32_t shared = motech_rng_next_u32(Com_RngSharedAuthority());
    const uint32_t event = Com_RngSharedEvent();
    Com_RngReseed(7);
    const uint32_t quickmatch = motech_rng_next_u32(Com_RngLocal(COM_RNG_QUICKMATCH));
    const uint32_t before = motech_rng_next_u32(Com_RngSharedAuthority());
    Com_RngReseed(7);
    Com_RngHold();
    Com_RngReseedMatch(8);
    Test_Check(motech_rng_next_u32(Com_RngSharedAuthority()) == shared && Com_RngSharedEvent() == event, "the match draws from its own seed");
    for (int module = COM_RNG_QUICKMATCH + 1; module < COM_RNG_MODULE_COUNT; ++module)
        Test_Check(motech_rng_next_u32(Com_RngLocal((Com_RngModule)module)) == fresh[module], "and so does every module of it");
    Test_Check(motech_rng_next_u32(Com_RngLocal(COM_RNG_QUICKMATCH)) == quickmatch, "the Quickmatch draw goes on with the seed of the run");
    Com_RngResume();
    Test_Check(motech_rng_next_u32(Com_RngSharedAuthority()) == before, "and what was held comes back");
}

/* What the alpha noise and a sprite draw first in a round, after a world behind the menu drew for some ticks. */
static void round_locals(int menu_draws, uint32_t drawn[COM_RNG_MODULE_COUNT]) {
    Com_RngReseed(7);
    Com_RngHold();
    for (int i = 0; i < menu_draws; ++i)
        for (int module = 0; module < COM_RNG_MODULE_COUNT; ++module)
            (void)motech_rng_next_u32(Com_RngLocal((Com_RngModule)module));
    Com_RngResume();
    for (int module = 0; module < COM_RNG_MODULE_COUNT; ++module)
        drawn[module] = motech_rng_next_u32(Com_RngLocal((Com_RngModule)module));
}

static void local_holds(void) {
    uint32_t quiet[COM_RNG_MODULE_COUNT];
    uint32_t busy[COM_RNG_MODULE_COUNT];
    round_locals(0, quiet);
    round_locals(2, busy);
    Test_Check(memcmp(quiet, busy, sizeof quiet) == 0, "a round draws the same local numbers after two more menu ticks");
}

int main(void) {
    rates();
    snapshots();
    holds();
    match_seeds();
    local_holds();
    return 0;
}
