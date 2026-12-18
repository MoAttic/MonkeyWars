/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "com_cmdstream.h"
#include <stdlib.h>
#include <string.h>

static void PutU32(uint8_t *to, uint32_t v) {
    for (int i = 0; i < 4; ++i)
        to[i] = (uint8_t)(v >> (8 * i));
}

static void PutU64(uint8_t *to, uint64_t v) {
    PutU32(to, (uint32_t)v);
    PutU32(to + 4, (uint32_t)(v >> 32));
}

static uint32_t GetU32(const uint8_t *from) {
    return (uint32_t)from[0] | (uint32_t)from[1] << 8 | (uint32_t)from[2] << 16 | (uint32_t)from[3] << 24;
}

static uint64_t GetU64(const uint8_t *from) {
    return (uint64_t)GetU32(from) | (uint64_t)GetU32(from + 4) << 32;
}

/* Grows a buffer to hold at least `need` slots of `slot` bytes, doubling, false if the size overflows or on no memory. */
static bool Grow(uint8_t **buffer, size_t *cap, size_t need, size_t slot) {
    if (need <= *cap)
        return true;
    size_t next = *cap ? *cap : 8;
    while (next < need) {
        if (next > SIZE_MAX / 2)
            return false;
        next *= 2;
    }
    if (next > SIZE_MAX / slot)
        return false;
    uint8_t *grown = realloc(*buffer, next * slot);
    if (!grown)
        return false;
    *buffer = grown;
    *cap = next;
    return true;
}

bool Com_CmdOutInit(Com_CmdOut *out, size_t command_size, uint64_t start_tick) {
    *out = (Com_CmdOut){0};
    if (!command_size)
        return false;
    out->command_size = command_size;
    out->base = start_tick;
    return true;
}

void Com_CmdOutClose(Com_CmdOut *out) {
    free(out->commands);
    *out = (Com_CmdOut){0};
}

bool Com_CmdOutPush(Com_CmdOut *out, uint64_t tick, const void *command) {
    if (tick != out->base + out->count || !Grow(&out->commands, &out->cap, out->count + 1, out->command_size))
        return false;
    memcpy(out->commands + out->count * out->command_size, command, out->command_size);
    out->count++;
    return true;
}

bool Com_CmdOutAck(Com_CmdOut *out, uint64_t next_tick) {
    if (next_tick > out->base + out->count)
        return false;
    if (next_tick <= out->base)
        return true;
    const size_t drop = (size_t)(next_tick - out->base);
    memmove(out->commands, out->commands + drop * out->command_size, (out->count - drop) * out->command_size);
    out->count -= drop;
    out->base = next_tick;
    return true;
}

size_t Com_CmdOutPacketSize(const Com_CmdOut *out) {
    return COM_CMD_HEADER_SIZE + out->count * out->command_size;
}

size_t Com_CmdOutWrite(const Com_CmdOut *out, void *packet, size_t cap) {
    const size_t size = Com_CmdOutPacketSize(out);
    if (cap < size || out->count > UINT32_MAX)
        return 0;
    uint8_t *to = packet;
    PutU64(to, out->base);
    PutU32(to + 8, (uint32_t)out->count);
    memcpy(to + COM_CMD_HEADER_SIZE, out->commands, out->count * out->command_size);
    return size;
}

bool Com_CmdInInit(Com_CmdIn *in, size_t command_size, uint64_t window, uint64_t start_tick) {
    *in = (Com_CmdIn){0};
    if (!command_size || !window)
        return false;
    in->command_size = command_size;
    in->window = window;
    in->next = start_tick;
    return true;
}

void Com_CmdInClose(Com_CmdIn *in) {
    free(in->commands);
    free(in->have);
    *in = (Com_CmdIn){0};
}

static bool InReserve(Com_CmdIn *in, size_t slots) {
    size_t cap = in->cap, have_cap = in->cap;
    if (!Grow(&in->commands, &cap, slots, in->command_size))
        return false;
    if (!Grow(&in->have, &have_cap, slots, 1))
        return false;
    /* Both buffers grow by the same doubling from the same start, so they stay the same size. */
    const size_t old = in->cap;
    in->cap = cap < have_cap ? cap : have_cap;
    memset(in->have + old, 0, in->cap - old);
    return true;
}

bool Com_CmdInRead(Com_CmdIn *in, const void *packet, size_t size) {
    const uint8_t *from = packet;
    if (size < COM_CMD_HEADER_SIZE)
        return false;
    const uint64_t first = GetU64(from);
    const uint32_t count = GetU32(from + 8);
    if ((size - COM_CMD_HEADER_SIZE) / in->command_size != count ||
        (size - COM_CMD_HEADER_SIZE) % in->command_size)
        return false;
    for (uint32_t i = 0; i < count; ++i) {
        const uint64_t tick = first + i;
        if (tick < first || tick < in->next || tick - in->next >= in->window)
            continue;
        const size_t slot = (size_t)(tick - in->next);
        if (slot < in->cap && in->have[slot])
            continue;
        if (!InReserve(in, slot + 1))
            return false;
        memcpy(in->commands + slot * in->command_size, from + COM_CMD_HEADER_SIZE + (size_t)i * in->command_size,
               in->command_size);
        in->have[slot] = 1;
    }
    return true;
}

uint64_t Com_CmdInNext(const Com_CmdIn *in) {
    return in->next;
}

bool Com_CmdInPop(Com_CmdIn *in, void *command) {
    if (!in->cap || !in->have[0])
        return false;
    memcpy(command, in->commands, in->command_size);
    memmove(in->commands, in->commands + in->command_size, (in->cap - 1) * in->command_size);
    memmove(in->have, in->have + 1, in->cap - 1);
    in->have[in->cap - 1] = 0;
    in->next++;
    return true;
}

size_t Com_CmdInWriteAck(const Com_CmdIn *in, void *packet, size_t cap) {
    if (cap < COM_CMD_ACK_SIZE)
        return 0;
    PutU64(packet, in->next);
    return COM_CMD_ACK_SIZE;
}

bool Com_CmdOutReadAck(Com_CmdOut *out, const void *packet, size_t size) {
    return size == COM_CMD_ACK_SIZE && Com_CmdOutAck(out, GetU64(packet));
}
