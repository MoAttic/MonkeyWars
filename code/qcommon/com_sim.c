/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "com_sim.h"
#include <stdlib.h>
#include <string.h>

bool Com_SimInit(Com_Sim *sim, const Com_SimConfig *config, const void *initial_state) {
    *sim = (Com_Sim){0};
    if (!config->state_size || !config->command_size || !config->budget || !config->command ||
        !config->step || !initial_state)
        return false;
    if (!Com_TickInitRational(&sim->clock, config->rate_num, config->rate_den))
        return false;
    sim->current = malloc(config->state_size);
    sim->previous = malloc(config->state_size);
    sim->command = calloc(1, config->command_size);
    if (!sim->current || !sim->previous || !sim->command) {
        Com_SimClose(sim);
        return false;
    }
    sim->config = *config;
    memcpy(sim->current, initial_state, config->state_size);
    memcpy(sim->previous, initial_state, config->state_size);
    return true;
}

void Com_SimClose(Com_Sim *sim) {
    free(sim->current);
    free(sim->previous);
    free(sim->command);
    *sim = (Com_Sim){0};
}

void Com_SimStep(Com_Sim *sim) {
    memcpy(sim->previous, sim->current, sim->config.state_size);
    memset(sim->command, 0, sim->config.command_size);
    sim->config.command(sim->config.context, sim->tick, sim->command);
    sim->config.step(sim->config.context, sim->tick, sim->command, sim->current);
    sim->tick++;
}

Com_SimFrame Com_SimAdvance(Com_Sim *sim, uint64_t elapsed_ns) {
    const Com_TickResult due = Com_TickAdvance(&sim->clock, elapsed_ns, sim->config.budget);
    for (uint32_t i = 0; i < due.steps; ++i)
        Com_SimStep(sim);
    sim->dropped_ns += due.dropped_ns;
    return (Com_SimFrame){.steps = due.steps, .alpha = due.alpha, .dropped_ns = due.dropped_ns};
}

uint64_t Com_HashBytes(uint64_t hash, const void *bytes, size_t size) {
    const unsigned char *byte = bytes;
    for (size_t i = 0; i < size; ++i) {
        hash ^= byte[i];
        hash *= UINT64_C(1099511628211);
    }
    return hash;
}

uint64_t Com_HashU32(uint64_t hash, uint32_t value) {
    const unsigned char bytes[4] = {(unsigned char)value, (unsigned char)(value >> 8),
                                    (unsigned char)(value >> 16), (unsigned char)(value >> 24)};
    return Com_HashBytes(hash, bytes, sizeof bytes);
}

uint64_t Com_HashU64(uint64_t hash, uint64_t value) {
    return Com_HashU32(Com_HashU32(hash, (uint32_t)value), (uint32_t)(value >> 32));
}
