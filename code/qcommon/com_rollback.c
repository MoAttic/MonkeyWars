/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "com_rollback.h"
#include <stdlib.h>
#include <string.h>

static uint8_t *Slot(const Com_Rollback *rb, uint64_t tick) {
    return rb->states + (size_t)(tick % rb->depth) * rb->sim->config.state_size;
}

static void Save(Com_Rollback *rb) {
    const size_t slot = (size_t)(rb->sim->tick % rb->depth);
    memcpy(Slot(rb, rb->sim->tick), rb->sim->current, rb->sim->config.state_size);
    rb->ticks[slot] = rb->sim->tick;
    rb->held[slot] = 1;
}

bool Com_RollbackInit(Com_Rollback *rb, Com_Sim *sim, size_t depth) {
    *rb = (Com_Rollback){0};
    if (!depth || !sim->current || !sim->config.state_size || depth > SIZE_MAX / sim->config.state_size)
        return false;
    rb->sim = sim;
    rb->depth = depth;
    rb->states = malloc(depth * sim->config.state_size);
    rb->ticks = calloc(depth, sizeof *rb->ticks);
    rb->held = calloc(depth, 1);
    if (!rb->states || !rb->ticks || !rb->held) {
        Com_RollbackClose(rb);
        return false;
    }
    Save(rb);
    return true;
}

void Com_RollbackClose(Com_Rollback *rb) {
    free(rb->states);
    free(rb->ticks);
    free(rb->held);
    *rb = (Com_Rollback){0};
}

void Com_RollbackStep(Com_Rollback *rb) {
    Com_SimStep(rb->sim);
    Save(rb);
}

bool Com_RollbackHas(const Com_Rollback *rb, uint64_t tick) {
    const size_t slot = (size_t)(tick % rb->depth);
    return rb->held[slot] && rb->ticks[slot] == tick;
}

bool Com_RollbackRestore(Com_Rollback *rb, uint64_t tick) {
    Com_Sim *sim = rb->sim;
    if (tick > sim->tick || !Com_RollbackHas(rb, tick))
        return false;
    const size_t size = sim->config.state_size;
    memcpy(sim->current, Slot(rb, tick), size);
    memcpy(sim->previous, tick && Com_RollbackHas(rb, tick - 1) ? Slot(rb, tick - 1) : Slot(rb, tick), size);
    for (size_t i = 0; i < rb->depth; ++i)
        if (rb->held[i] && rb->ticks[i] > tick)
            rb->held[i] = 0;
    sim->tick = tick;
    return true;
}

bool Com_RollbackAuthority(Com_Rollback *rb, uint64_t tick, const void *state) {
    Com_Sim *sim = rb->sim;
    if (!state)
        return false;
    const size_t size = sim->config.state_size;
    const bool has_before = tick && Com_RollbackHas(rb, tick - 1);
    if (has_before)
        memcpy(sim->previous, Slot(rb, tick - 1), size);
    else
        memcpy(sim->previous, state, size);
    memcpy(sim->current, state, size);
    for (size_t i = 0; i < rb->depth; ++i)
        if (rb->held[i] && rb->ticks[i] >= tick)
            rb->held[i] = 0;
    sim->tick = tick;
    Save(rb);
    return true;
}

uint64_t Com_RollbackResim(Com_Rollback *rb, uint64_t target) {
    uint64_t ran = 0;
    while (rb->sim->tick < target) {
        Com_RollbackStep(rb);
        ran++;
    }
    return ran;
}
