/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "qcommon/com_rng.h"

#include <stdio.h>
#include <stdlib.h>

#include "motech/shared_random.h"

static_assert(COM_RNG_SNAPSHOT_BYTES == MOTECH_SHARED_RANDOM_BYTES, "a snapshot holds the whole Shared record");

static const char *const module_labels[COM_RNG_MODULE_COUNT] = {
    [COM_RNG_QUICKMATCH] = "monkeywars.quickmatch",
    [COM_RNG_NOISE] = "monkeywars.noise",
    [COM_RNG_SPRITE] = "monkeywars.sprite",
    [COM_RNG_RIBBON] = "monkeywars.ribbon",
};

static MoTechSharedRandom shared_random;
static MoTechRng local_random[COM_RNG_MODULE_COUNT];
static bool seeded;

/**
 * Stops the program when no seed has arrived yet.
 * @param caller Name of the function that was called too early.
 */
static void require_seed(const char *caller) {
    if (!seeded) {
        fprintf(stderr, "rng: %s was called before Com_RngReseed\n", caller);
        abort();
    }
}

void Com_RngReseed(uint64_t seed) {
    motech_shared_random_start(&shared_random, seed);
    for (size_t i = 0; i < COM_RNG_MODULE_COUNT; ++i)
        motech_rng_seed(&local_random[i], seed, motech_rng_key(module_labels[i]));
    seeded = true;
}

void Com_RngSharedAdvance(void) {
    require_seed(__func__);
    motech_shared_random_advance(&shared_random);
}

uint64_t Com_RngSharedStep(void) {
    require_seed(__func__);
    return shared_random.step;
}

MoTechRng Com_RngSharedKeyed(uint64_t step, uint32_t entity, uint32_t tag) {
    require_seed(__func__);
    return motech_shared_random_keyed(&shared_random, step, entity, tag);
}

MoTechRng *Com_RngSharedAuthority(void) {
    require_seed(__func__);
    return motech_shared_random_authority(&shared_random);
}

int Com_RngSharedWrite(uint8_t *bytes) {
    require_seed(__func__);
    return motech_shared_random_write(&shared_random, bytes);
}

int Com_RngSharedRead(const uint8_t *bytes, size_t size) {
    require_seed(__func__);
    return motech_shared_random_read(&shared_random, bytes, size);
}

MoTechRng *Com_RngLocal(Com_RngModule module) {
    require_seed(__func__);
    if ((unsigned)module >= COM_RNG_MODULE_COUNT) {
        fprintf(stderr, "rng: %u names no local module\n", (unsigned)module);
        abort();
    }
    return &local_random[module];
}
