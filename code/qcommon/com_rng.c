/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "qcommon/com_rng.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "motech/shared_random.h"
#include "motech/status.h"

/** The step and increment of the original game's event generator. Its start state comes from the seed of the run. */
enum : uint32_t { EVENT_MULTIPLIER = 0x343FD, EVENT_INCREMENT = 0x269EC3 };

static const char *const event_label = "monkeywars.event";

static_assert(COM_RNG_SNAPSHOT_BYTES == MOTECH_SHARED_RANDOM_BYTES + sizeof(uint32_t),
              "a snapshot holds the MoTech record and the event state");

static const char *const module_labels[COM_RNG_MODULE_COUNT] = {
    [COM_RNG_QUICKMATCH] = "monkeywars.quickmatch",
    [COM_RNG_NOISE] = "monkeywars.noise",
    [COM_RNG_SPRITE] = "monkeywars.sprite",
    [COM_RNG_RIBBON] = "monkeywars.ribbon",
    [COM_RNG_CAMERA] = "monkeywars.camera",
    [COM_RNG_QUIP] = "monkeywars.quip",
};

static MoTechSharedRandom shared_random;
static uint32_t event_state;

static MoTechRng local_random[COM_RNG_MODULE_COUNT];

/** The draws a match start left for its round. */
static struct {
    bool kept;
    MoTechSharedRandom random;
    uint32_t event;
    MoTechRng local[COM_RNG_MODULE_COUNT];
} held;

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

/** Starts the Shared record, the event generator and every Local generator from a module on. */
static void start_from(uint64_t seed, size_t first) {
    motech_shared_random_start(&shared_random, seed);
    MoTechRng event_seed;
    motech_rng_seed(&event_seed, seed, motech_rng_key(event_label));
    event_state = motech_rng_next_u32(&event_seed);
    for (size_t i = first; i < COM_RNG_MODULE_COUNT; ++i)
        motech_rng_seed(&local_random[i], seed, motech_rng_key(module_labels[i]));
}

void Com_RngReseed(uint64_t seed) {
    start_from(seed, 0);
    held.kept = false;
    seeded = true;
}

void Com_RngReseedMatch(uint64_t seed) {
    static_assert(COM_RNG_QUICKMATCH == 0, "the draw of the Quickmatch setups comes before the modules of a match");
    require_seed(__func__);
    start_from(seed, COM_RNG_QUICKMATCH + 1);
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
    held.kept = false;
    return MOTECH_OK;
}

void Com_RngHold(void) {
    require_seed(__func__);
    held.random = shared_random;
    held.event = event_state;
    memcpy(held.local, local_random, sizeof held.local);
    held.kept = true;
}

void Com_RngResume(void) {
    require_seed(__func__);
    if (!held.kept)
        return;
    const uint64_t step = shared_random.step;
    shared_random = held.random;
    shared_random.step = step;
    event_state = held.event;
    memcpy(local_random, held.local, sizeof local_random);
    held.kept = false;
}

MoTechRng *Com_RngLocal(Com_RngModule module) {
    require_seed(__func__);
    if ((unsigned)module >= COM_RNG_MODULE_COUNT) {
        (void)fprintf(stderr, "rng: %u names no local module\n", (unsigned)module);
        abort();
    }
    return &local_random[module];
}
