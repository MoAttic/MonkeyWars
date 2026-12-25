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
    c.size = S_COMMAND_PAYLOAD;
    CHECK(S_CommandRingPush(&ring, &c) == MOTECH_OK);
    CHECK(S_CommandRingPop(&ring, &out) == MOTECH_OK && out.size == S_COMMAND_PAYLOAD);
    CHECK(S_CommandRingPush(&ring, nullptr) == MOTECH_ERR_INVALID);
    CHECK(S_CommandRingPush(nullptr, &c) == MOTECH_ERR_INVALID);
    CHECK(S_CommandRingPop(&ring, nullptr) == MOTECH_ERR_INVALID);
    CHECK(S_CommandRingPop(nullptr, &out) == MOTECH_ERR_INVALID);
    CHECK(S_CommandRingCount(nullptr) == 0 && S_CommandRingCapacity(nullptr) == 0);

    /* bursts of odd sizes wrap the eight slots many times and keep the order */
    static const uint32_t bursts[] = {37, 984};
    uint32_t sent = 0, taken = 0;
    for (size_t b = 0; b < sizeof bursts / sizeof bursts[0]; b++) {
        for (uint32_t i = 0; i < bursts[b]; i++) {
            c.kind = ++sent;
            CHECK(S_CommandRingPush(&ring, &c) == MOTECH_OK);
            while (S_CommandRingCount(&ring) > sent % 5)
                CHECK(S_CommandRingPop(&ring, &out) == MOTECH_OK && out.kind == ++taken);
        }
    }
    while (S_CommandRingPop(&ring, &out) == MOTECH_OK)
        CHECK(out.kind == ++taken);
    CHECK(taken == sent && sent == 37 + 984);

    S_CommandRingFree(&ring);
    CHECK(S_CommandRingPush(&ring, &c) == MOTECH_ERR_INVALID && S_CommandRingPop(&ring, &out) == MOTECH_ERR_INVALID);
    CHECK(S_CommandRingCount(&ring) == 0 && S_CommandRingCapacity(&ring) == 0);
    S_CommandRingFree(&ring);
    S_CommandRingFree(nullptr);

    for (size_t small = 0; small < 2; small++) {
        CHECK(S_CommandRingInit(&ring, small) == MOTECH_OK && S_CommandRingCapacity(&ring) == 2);
        S_CommandRingFree(&ring);
    }
    CHECK(S_CommandRingInit(&ring, SIZE_MAX) == MOTECH_ERR_INVALID);
    return 0;
}
