/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COM_ROLLBACK_H
#define COM_ROLLBACK_H
#include "com_sim.h"

/* Rollback hooks for the fixed tick simulation (com_sim.h): keep the state before each recent tick, and when a command
 * that was predicted turns out different, go back to the state before that tick and run the ticks again.
 *
 * It holds no game knowledge. The state is the simulation's own opaque block, the replay runs the same step and the same
 * command source keyed by tick, so a replay with the corrected commands reaches exactly the state a run that had them
 * from the start reaches. The history is a ring of `depth` states, a value the caller sets for the match (the longest
 * rollback it needs, in ticks), not a constant of the module. */

typedef struct {
    Com_Sim *sim;
    size_t depth;
    uint8_t *states;    /* depth slots of sim->config.state_size bytes, slot = tick % depth */
    uint64_t *ticks;    /* the tick whose before-state each slot holds */
    uint8_t *held;      /* 1 while the slot is valid */
} Com_Rollback;

/* False (nothing held) for a zero depth, a sim that is not open or no memory. Saves the state before the sim's next
 * tick. */
bool Com_RollbackInit(Com_Rollback *rb, Com_Sim *sim, size_t depth);
void Com_RollbackClose(Com_Rollback *rb);
/* Runs one tick as Com_SimStep does and saves the state it reaches. Use it in place of Com_SimStep. */
void Com_RollbackStep(Com_Rollback *rb);
/* True while the state before `tick` is still held. */
bool Com_RollbackHas(const Com_Rollback *rb, uint64_t tick);
/* Puts the sim back at the state before `tick`, so tick is the next one it runs, and drops the saved states of later
 * ticks. The previous state, the one the presentation interpolates from, is the state before tick - 1 when it is held,
 * else the same state. False, and nothing changed, for a tick that is no longer held or was never reached. */
bool Com_RollbackRestore(Com_Rollback *rb, uint64_t tick);
/* Client prediction: the server's state before `tick` replaces what the sim predicted there. The sim is at `tick` with
 * that state, every saved state of that tick and later is dropped, and the replay (Com_RollbackResim) then runs the
 * ticks the client has already predicted on top of it. Works for a tick behind or ahead of the sim. False for a NULL
 * state. The state is state_size bytes. */
bool Com_RollbackAuthority(Com_Rollback *rb, uint64_t tick, const void *state);
/* Runs ticks until the sim is at `target` and saves each. Returns the ticks run, 0 for a target not ahead. */
uint64_t Com_RollbackResim(Com_Rollback *rb, uint64_t target);
#endif
