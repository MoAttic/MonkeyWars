/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "com_inputlatch.h"
#include <stdlib.h>
#include <string.h>

bool Com_InputLatchInit(Com_InputLatch *latch, size_t command_size, Com_InputFoldFn fold, void *context,
                        uint64_t start_tick) {
    *latch = (Com_InputLatch){0};
    if (!command_size)
        return false;
    latch->held = calloc(1, command_size);
    if (!latch->held)
        return false;
    latch->command_size = command_size;
    latch->fold = fold;
    latch->context = context;
    latch->next_tick = start_tick;
    return true;
}

void Com_InputLatchClose(Com_InputLatch *latch) {
    free(latch->samples);
    free(latch->held);
    *latch = (Com_InputLatch){0};
}

bool Com_InputLatchSample(Com_InputLatch *latch, const void *sample) {
    if (latch->count == latch->cap) {
        const size_t cap = latch->cap ? latch->cap * 2 : 16;
        if (cap < latch->cap || cap > SIZE_MAX / latch->command_size)
            return false;
        uint8_t *grown = realloc(latch->samples, cap * latch->command_size);
        if (!grown)
            return false;
        latch->samples = grown;
        latch->cap = cap;
    }
    memcpy(latch->samples + latch->count * latch->command_size, sample, latch->command_size);
    latch->count++;
    return true;
}

/* The command of the next tick from the samples held, changing nothing. */
static void Make(const Com_InputLatch *latch, void *command) {
    memset(command, 0, latch->command_size);
    if (latch->fold)
        latch->fold(latch->context, latch->samples, latch->count, latch->held, command);
    else
        memcpy(command, latch->count ? latch->samples + (latch->count - 1) * latch->command_size : latch->held,
               latch->command_size);
}

/* Ends the tick: the last sample becomes the held state, the samples are spent, the next tick is due. */
static void Advance(Com_InputLatch *latch) {
    if (latch->count)
        memcpy(latch->held, latch->samples + (latch->count - 1) * latch->command_size, latch->command_size);
    latch->count = 0;
    latch->next_tick++;
}

bool Com_InputLatchTake(Com_InputLatch *latch, uint64_t tick, void *command) {
    if (tick != latch->next_tick) {
        memset(command, 0, latch->command_size);
        return false;
    }
    Make(latch, command);
    Advance(latch);
    return true;
}

bool Com_InputLatchFeed(Com_InputLatch *latch, Com_CmdOut *out, uint64_t tick, void *command) {
    if (tick != latch->next_tick || out->command_size != latch->command_size)
        return false;
    uint8_t *made = malloc(latch->command_size);
    if (!made)
        return false;
    Make(latch, made);
    const bool pushed = Com_CmdOutPush(out, tick, made);
    if (pushed) {
        if (command)
            memcpy(command, made, latch->command_size);
        Advance(latch);
    }
    free(made);
    return pushed;
}
