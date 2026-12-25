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

int main(void) {
    rates();
    snapshots();
    return 0;
}
