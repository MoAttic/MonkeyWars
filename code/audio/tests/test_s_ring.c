/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Unit test of the S_CommandRing: order, capacity, and the full and empty refusals.
 */
#include "audio/s_thread.h"
#include "check.h"
#include "motech/status.h"

/**
 * Runs the ring checks.
 *
 * @return 0 when every check passes.
 */
int main(void)
{
    S_CommandRing ring;
    CHECK(S_CommandRingInit(&ring, 5) == MOTECH_OK);
    CHECK(S_CommandRingCapacity(&ring) == 8);
    S_Command c = {.kind = 1};
    S_Command out;
    CHECK(S_CommandRingPop(&ring, &out) == MOTECH_ERR_NOT_FOUND);
    for (uint32_t i = 0; i < 8; i++) {
        c.kind = i + 1;
        CHECK(S_CommandRingPush(&ring, &c) == MOTECH_OK);
    }
    CHECK(S_CommandRingCount(&ring) == 8);
    CHECK(S_CommandRingPush(&ring, &c) == MOTECH_ERR_FULL);
    for (uint32_t i = 0; i < 8; i++) {
        CHECK(S_CommandRingPop(&ring, &out) == MOTECH_OK);
        CHECK(out.kind == i + 1);
    }
    CHECK(S_CommandRingCount(&ring) == 0);
    c.size = S_COMMAND_PAYLOAD + 1;
    CHECK(S_CommandRingPush(&ring, &c) == MOTECH_ERR_INVALID);
    CHECK(S_CommandRingInit(nullptr, 4) == MOTECH_ERR_INVALID);
    S_CommandRingFree(&ring);
    return 0;
}
