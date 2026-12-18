/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COM_INPUTLATCH_H
#define COM_INPUTLATCH_H
#include "com_cmdstream.h"
#include "com_sim.h"

/* The host input latch: the host samples input whenever it likes (an event, a poll, once a frame at any frame rate), and
 * the simulation (com_sim.h) takes exactly one command per tick. The latch is the seam between the two. It keeps every
 * sample taken since the last tick, oldest first, and when a tick asks it folds them into that tick's command. Nothing is
 * lost between ticks (a press and its release that both land inside one tick are both seen by the fold) and a tick with no
 * new sample repeats the held state.
 *
 * A sample and a command are opaque blocks of command_size bytes. What a fold makes of the samples is the game's rule, so
 * the module holds no input knowledge: the default takes the last sample, a game's own fold ORs its buttons and keeps its
 * stick. The fold is a pure function of the samples and the held state, so the same samples at the same ticks give the same
 * commands on every byte order and pointer width. The commands then go by tick number to the stream (com_cmdstream.h) and
 * the simulation, and a recorded stream replays to the same state whatever the frame rate the host ran at.
 *
 * Samples between ticks are kept in a growing buffer: no count of them is limited. The latch hands out ticks in order,
 * once each. A replay of an earlier tick (rollback, com_rollback.h) reads the command stream's record, not the latch. */

/* Makes the command of one tick. `samples` is `count` samples of command_size bytes, oldest first, count may be 0.
 * `held` is the last sample taken before them (all zero before the first). */
typedef void (*Com_InputFoldFn)(void *context, const void *samples, size_t count, const void *held, void *command);

typedef struct {
    size_t command_size;
    Com_InputFoldFn fold; /* NULL: the last sample, else the held one */
    void *context;
    uint8_t *samples;     /* samples since the last tick */
    size_t count, cap;
    uint8_t *held;        /* the last sample seen */
    uint64_t next_tick;   /* the tick the next Take is for */
} Com_InputLatch;

/* False (nothing held) for a zero size or no memory. start_tick is the first tick Take hands out. */
bool Com_InputLatchInit(Com_InputLatch *latch, size_t command_size, Com_InputFoldFn fold, void *context,
                        uint64_t start_tick);
void Com_InputLatchClose(Com_InputLatch *latch);
/* Adds one sample. False on no memory (the sample is not kept). */
bool Com_InputLatchSample(Com_InputLatch *latch, const void *sample);
/* Makes the command of `tick`, which must be the next one, and starts a new tick. False for another tick (command is
 * zeroed, nothing consumed). */
bool Com_InputLatchTake(Com_InputLatch *latch, uint64_t tick, void *command);
/* Take, then Com_CmdOutPush of the same command at the same tick: the command goes to the stream the moment it is made.
 * `command` (command_size bytes) receives it too and may be NULL. False if the tick is not the next or the push fails,
 * and then nothing is consumed. */
bool Com_InputLatchFeed(Com_InputLatch *latch, Com_CmdOut *out, uint64_t tick, void *command);
#endif
