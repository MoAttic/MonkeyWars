/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SIMLOOP_SCENE_H
#define SIMLOOP_SCENE_H
#include "qcommon/com_simloop.h"
#include <stdint.h>

/* A small deterministic game for the coordinator tests. Tick t adds 3t + 1 to a counter and folds it into a hash, so
 * the counter after t ticks is known in closed form. The builder writes the counter into a pass's clear colour, and
 * the presenter checks every packet against the closed form for the packet's tick, which catches a frame built from a
 * state the simulation was still writing, or a packet torn between the threads. */

typedef struct {
    uint64_t counter, hash;
} SceneState;

typedef struct {
    R_Pass pass;
    uint64_t presented, wrong, backwards, last_tick, work;
    bool refuse_build;
} SceneGame;

static inline uint64_t Scene_CounterAt(uint64_t tick) {
    return 3 * (tick * (tick - (tick ? 1 : 0)) / 2) + tick;
}

static inline void Scene_Command(void *context, uint64_t tick, void *command) {
    (void)context;
    *(uint64_t *)command = 3 * tick + 1;
}

static inline void Scene_Step(void *context, uint64_t tick, const void *command, void *state) {
    (void)context;
    (void)tick;
    SceneState *s = state;
    s->counter += *(const uint64_t *)command;
    s->hash = Com_HashU64(s->hash, s->counter);
}

static inline bool Scene_Build(void *context, const Com_Sim *sim, double alpha, R_FramePacket *packet) {
    SceneGame *game = context;
    (void)alpha;
    if (game->refuse_build)
        return false;
    const SceneState *state = sim->current;
    game->pass.clear_color[0] = (float)(state->counter % 1000003);
    game->pass.clear_depth = (float)(sim->tick % 1000003);
    const R_CommandList list = {.passes = &game->pass, .pass_count = 1, .pass_capacity = 1};
    return R_FramePacketCapture(packet, &list, R_TEXELS_BORROW);
}

static inline void Scene_Present(void *context, const R_FramePacket *packet) {
    SceneGame *game = context;
    const R_Pass *pass = &packet->list.passes[0];
    if (packet->list.pass_count != 1 || pass->clear_color[0] != (float)(Scene_CounterAt(packet->tick) % 1000003) ||
        pass->clear_depth != (float)(packet->tick % 1000003))
        game->wrong++;
    if (packet->tick < game->last_tick)
        game->backwards++;
    game->last_tick = packet->tick;
    for (int i = 0; i < 64; ++i)
        game->work += (uint64_t)i * packet->tick;
    game->presented++;
}

static inline uint64_t Scene_Clock(void *context) {
    return *(const uint64_t *)context;
}

static inline Com_SimLoopConfig Scene_Config(SceneGame *game, uint64_t *now, const SceneState *initial, bool smp,
                                             R_FrameQueuePolicy policy) {
    return (Com_SimLoopConfig){
        .sim = {.rate_num = 60, .rate_den = 1, .budget = 8, .state_size = sizeof(SceneState),
                .command_size = sizeof(uint64_t), .command = Scene_Command, .step = Scene_Step},
        .initial_state = initial,
        .build = Scene_Build,
        .present = Scene_Present,
        .context = game,
        .clock = Scene_Clock,
        .clock_context = now,
        .queue_depth = R_FRAMEQUEUE_TRIPLE,
        .policy = policy,
        .smp = smp,
    };
}
#endif
