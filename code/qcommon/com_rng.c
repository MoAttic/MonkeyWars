/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "qcommon/com_rng.h"

#include <stdio.h>
#include <stdlib.h>

#include "motech/shared_random.h"
#include "motech/status.h"

/** The event generator of the original game: its step, its increment and the state its data section starts with. The
 * original draws once for each level it loads. The boot, the Controller Pak screen and the profile screen load one each,
 * and a reseed starts past those three. */
enum : uint32_t { EVENT_MULTIPLIER = 0x343FD, EVENT_INCREMENT = 0x269EC3, EVENT_START = 1, EVENT_BOOT_DRAWS = 3 };

static_assert(COM_RNG_SNAPSHOT_BYTES == MOTECH_SHARED_RANDOM_BYTES + sizeof(uint32_t),
              "a snapshot holds the MoTech record and the event state");

static const char *const module_labels[COM_RNG_MODULE_COUNT] = {
    [COM_RNG_QUICKMATCH] = "monkeywars.quickmatch",
    [COM_RNG_NOISE] = "monkeywars.noise",
    [COM_RNG_SPRITE] = "monkeywars.sprite",
    [COM_RNG_RIBBON] = "monkeywars.ribbon",
};

static MoTechSharedRandom shared_random;
static uint32_t event_state;
static MoTechRng local_random[COM_RNG_MODULE_COUNT];
static bool seeded;

/**
 * Stops the program when no seed has arrived yet.
 * @param caller Name of the function that was called too early.
 */
static void require_seed(const char *caller) {
    if (!seeded) {
        (void)fprintf(stderr, "rng: %s was called before Com_RngReseed\n", caller);
        abort();
    }
}

/** Moves the event generator one step and gives bits 16 to 30 of its new state. */
static uint32_t event_next(void) {
    event_state = event_state * EVENT_MULTIPLIER + EVENT_INCREMENT;
    return event_state >> 16U & 0x7FFFU;
}

void Com_RngReseed(uint64_t seed) {
    motech_shared_random_start(&shared_random, seed);
    event_state = EVENT_START;
    for (uint32_t i = 0; i < EVENT_BOOT_DRAWS; ++i)
        (void)event_next();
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

uint32_t Com_RngSharedEvent(void) {
    require_seed(__func__);
    return event_next();
}

int Com_RngSharedWrite(uint8_t *bytes) {
    require_seed(__func__);
    const int status = motech_shared_random_write(&shared_random, bytes);
    if (status != MOTECH_OK)
        return status;
    for (size_t i = 0; i < sizeof event_state; ++i)
        bytes[MOTECH_SHARED_RANDOM_BYTES + i] = (uint8_t)(event_state >> 8 * i);
    return MOTECH_OK;
}

int Com_RngSharedRead(const uint8_t *bytes, size_t size) {
    require_seed(__func__);
    if (!bytes)
        return MOTECH_ERR_INVALID;
    if (size != COM_RNG_SNAPSHOT_BYTES)
        return MOTECH_ERR_FORMAT;
    const int status = motech_shared_random_read(&shared_random, bytes, MOTECH_SHARED_RANDOM_BYTES);
    if (status != MOTECH_OK)
        return status;
    event_state = 0;
    for (size_t i = 0; i < sizeof event_state; ++i)
        event_state |= (uint32_t)bytes[MOTECH_SHARED_RANDOM_BYTES + i] << 8 * i;
    return MOTECH_OK;
}

MoTechRng *Com_RngLocal(Com_RngModule module) {
    require_seed(__func__);
    if ((unsigned)module >= COM_RNG_MODULE_COUNT) {
        (void)fprintf(stderr, "rng: %u names no local module\n", (unsigned)module);
        abort();
    }
    return &local_random[module];
}
