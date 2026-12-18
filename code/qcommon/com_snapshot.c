/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "com_snapshot.h"
#include <stdlib.h>
#include <string.h>

enum { KIND_WHOLE = 0, KIND_DELTA = 1, GAP_MERGE = 4 };

static void PutU64(uint8_t *to, uint64_t v) {
    for (int i = 0; i < 8; ++i)
        to[i] = (uint8_t)(v >> (8 * i));
}

static uint64_t GetU64(const uint8_t *from) {
    uint64_t v = 0;
    for (int i = 0; i < 8; ++i)
        v |= (uint64_t)from[i] << (8 * i);
    return v;
}

/* The saved states: oldest first, found by tick. */
static int SetFind(const Com_SnapSet *set, uint64_t tick) {
    for (size_t i = set->count; i-- > 0;)
        if (set->items[i].tick == tick)
            return (int)i;
    return -1;
}

static void SetDrop(Com_SnapSet *set, size_t index) {
    free(set->items[index].data);
    memmove(set->items + index, set->items + index + 1, (set->count - index - 1) * sizeof *set->items);
    set->count--;
}

/* Drops every state older than `tick`. */
static void DropOlder(Com_SnapSet *set, uint64_t tick) {
    size_t i = 0;
    while (i < set->count) {
        if (set->items[i].tick < tick)
            SetDrop(set, i);
        else
            ++i;
    }
}

static void SetFree(Com_SnapSet *set) {
    for (size_t i = 0; i < set->count; ++i)
        free(set->items[i].data);
    free(set->items);
    *set = (Com_SnapSet){0};
}

/* Takes the memory of data. False on no memory (data is not freed then). */
static bool SetAddOwned(Com_SnapSet *set, uint64_t tick, uint8_t *data, size_t size) {
    const int at = SetFind(set, tick);
    if (at >= 0) {
        free(set->items[at].data);
        set->items[at] = (Com_SnapState){tick, data, size};
        return true;
    }
    if (set->count == set->cap) {
        const size_t cap = set->cap ? set->cap * 2 : 8;
        Com_SnapState *grown = realloc(set->items, cap * sizeof *grown);
        if (!grown)
            return false;
        set->items = grown;
        set->cap = cap;
    }
    set->items[set->count++] = (Com_SnapState){tick, data, size};
    return true;
}

static uint8_t *Copy(const void *bytes, size_t size) {
    uint8_t *copy = malloc(size ? size : 1);
    if (copy && size)
        memcpy(copy, bytes, size);
    return copy;
}

/* Drops the oldest states past `keep`, never the one at `protect`. */
static void Trim(Com_SnapSet *set, size_t keep, bool has_protect, uint64_t protect) {
    while (set->count > keep) {
        size_t victim = 0;
        while (victim < set->count && has_protect && set->items[victim].tick == protect)
            victim++;
        if (victim >= set->count)
            return;
        SetDrop(set, victim);
    }
}

static bool Reserve(Com_SnapSender *s, size_t more) {
    if (more > SIZE_MAX - s->packet_size)
        return false;
    const size_t need = s->packet_size + more;
    if (need <= s->packet_cap)
        return true;
    size_t cap = s->packet_cap ? s->packet_cap : 64;
    while (cap < need) {
        if (cap > SIZE_MAX / 2)
            return false;
        cap *= 2;
    }
    uint8_t *grown = realloc(s->packet, cap);
    if (!grown)
        return false;
    s->packet = grown;
    s->packet_cap = cap;
    return true;
}

static bool Put(Com_SnapSender *s, const void *bytes, size_t n) {
    if (!Reserve(s, n))
        return false;
    if (n)
        memcpy(s->packet + s->packet_size, bytes, n);
    s->packet_size += n;
    return true;
}

static bool PutVar(Com_SnapSender *s, uint64_t v) {
    uint8_t bytes[10];
    size_t n = 0;
    do {
        bytes[n] = (uint8_t)(v & 0x7f);
        v >>= 7;
        if (v)
            bytes[n] |= 0x80;
        n++;
    } while (v);
    return Put(s, bytes, n);
}

static bool GetVar(const uint8_t **p, const uint8_t *end, uint64_t *v) {
    *v = 0;
    for (int shift = 0; shift < 70 && *p < end; shift += 7) {
        const uint8_t byte = *(*p)++;
        if (shift == 63 && byte > 1)
            return false;
        *v |= (uint64_t)(byte & 0x7f) << shift;
        if (!(byte & 0x80))
            return true;
    }
    return false;
}

static bool PutU64Bytes(Com_SnapSender *s, uint64_t v) {
    uint8_t bytes[8];
    PutU64(bytes, v);
    return Put(s, bytes, 8);
}

bool Com_SnapSenderInit(Com_SnapSender *sender, size_t keep) {
    *sender = (Com_SnapSender){0};
    if (!keep)
        return false;
    sender->keep = keep;
    return true;
}

void Com_SnapSenderClose(Com_SnapSender *sender) {
    SetFree(&sender->sent);
    free(sender->packet);
    *sender = (Com_SnapSender){0};
}

static bool Differs(const uint8_t *state, const Com_SnapState *base, size_t i) {
    return i >= base->size || state[i] != base->data[i];
}

static bool PackWhole(Com_SnapSender *s, uint64_t tick, const uint8_t *state, size_t size) {
    s->packet_size = 0;
    const uint8_t kind = KIND_WHOLE;
    return Put(s, &kind, 1) && PutU64Bytes(s, tick) && PutVar(s, size) && Put(s, state, size);
}

static bool PackDelta(Com_SnapSender *s, uint64_t tick, const uint8_t *state, size_t size, const Com_SnapState *base) {
    s->packet_size = 0;
    const uint8_t kind = KIND_DELTA;
    if (!Put(s, &kind, 1) || !PutU64Bytes(s, tick) || !PutU64Bytes(s, base->tick) || !PutVar(s, size))
        return false;
    size_t pos = 0;
    while (pos < size) {
        size_t start = pos;
        while (start < size && !Differs(state, base, start))
            start++;
        if (start == size)
            break;
        size_t end = start;
        for (;;) {
            while (end < size && Differs(state, base, end))
                end++;
            size_t gap = end;
            while (gap < size && !Differs(state, base, gap) && gap - end < GAP_MERGE)
                gap++;
            if (gap < size && gap - end < GAP_MERGE && Differs(state, base, gap))
                end = gap; /* a short equal gap costs more to skip than to send */
            else
                break;
        }
        if (!PutVar(s, start - pos) || !PutVar(s, end - start) || !Put(s, state + start, end - start))
            return false;
        pos = end;
    }
    return true;
}

const uint8_t *Com_SnapSenderPack(Com_SnapSender *sender, uint64_t tick, const void *state, size_t size, size_t *packet_size) {
    const int at = sender->has_acked ? SetFind(&sender->sent, sender->acked) : -1;
    bool packed = false;
    if (at >= 0 && PackDelta(sender, tick, state, size, &sender->sent.items[at])) {
        if (sender->packet_size > 1 + 8 + 10 + size) /* a delta larger than the whole state is sent whole instead */
            packed = PackWhole(sender, tick, state, size);
        else
            packed = true;
    } else
        packed = PackWhole(sender, tick, state, size);
    uint8_t *copy = packed ? Copy(state, size) : NULL;
    if (!copy || !SetAddOwned(&sender->sent, tick, copy, size)) {
        free(copy);
        return NULL;
    }
    Trim(&sender->sent, sender->keep, sender->has_acked, sender->acked);
    *packet_size = sender->packet_size;
    return sender->packet;
}

bool Com_SnapSenderAck(Com_SnapSender *sender, uint64_t tick) {
    if (SetFind(&sender->sent, tick) < 0 || (sender->has_acked && tick < sender->acked))
        return false;
    sender->has_acked = true;
    sender->acked = tick;
    DropOlder(&sender->sent, tick);
    return true;
}

bool Com_SnapSenderReadAck(Com_SnapSender *sender, const void *packet, size_t size) {
    return size == COM_SNAP_ACK_SIZE && Com_SnapSenderAck(sender, GetU64(packet));
}

bool Com_SnapReceiverInit(Com_SnapReceiver *receiver, size_t keep) {
    *receiver = (Com_SnapReceiver){0};
    if (!keep)
        return false;
    receiver->keep = keep;
    return true;
}

void Com_SnapReceiverClose(Com_SnapReceiver *receiver) {
    SetFree(&receiver->held);
    *receiver = (Com_SnapReceiver){0};
}

/* Decodes a delta into a new block. NULL for a malformed one or on no memory. */
static uint8_t *DecodeDelta(const uint8_t *p, const uint8_t *end, size_t size, const Com_SnapState *base) {
    if (size > base->size && size - base->size > (size_t)(end - p))
        return NULL; /* the bytes past the baseline are always sent, so a packet cannot claim more than it carries */
    uint8_t *out = malloc(size ? size : 1);
    if (!out)
        return NULL;
    memcpy(out, base->data, size < base->size ? size : base->size);
    if (size > base->size)
        memset(out + base->size, 0, size - base->size);
    size_t pos = 0;
    while (p < end) {
        uint64_t same, diff;
        if (!GetVar(&p, end, &same) || !GetVar(&p, end, &diff) || !diff || same > size - pos ||
            diff > size - pos - same || diff > (uint64_t)(end - p)) {
            free(out);
            return NULL;
        }
        pos += (size_t)same;
        memcpy(out + pos, p, (size_t)diff);
        pos += (size_t)diff;
        p += diff;
    }
    return out;
}

bool Com_SnapReceiverApply(Com_SnapReceiver *receiver, const void *packet, size_t packet_size) {
    const uint8_t *p = packet, *end = p + packet_size;
    if (packet_size < 9 || (p[0] != KIND_WHOLE && p[0] != KIND_DELTA))
        return false;
    const bool delta = p[0] == KIND_DELTA;
    const uint64_t tick = GetU64(p + 1);
    p += 9;
    uint64_t baseline_tick = 0;
    if (delta) {
        if (end - p < 8)
            return false;
        baseline_tick = GetU64(p);
        p += 8;
    }
    uint64_t size64;
    if (!GetVar(&p, end, &size64) || size64 > SIZE_MAX)
        return false;
    const size_t size = (size_t)size64;
    uint8_t *state;
    if (delta) {
        const int at = SetFind(&receiver->held, baseline_tick);
        if (at < 0)
            return false;
        state = DecodeDelta(p, end, size, &receiver->held.items[at]);
    } else {
        state = (uint64_t)(end - p) == size64 ? Copy(p, size) : NULL;
    }
    if (!state)
        return false;
    if (receiver->has_newest && tick <= receiver->newest) {
        free(state); /* an old snapshot that arrived late: valid, and nothing newer is lost */
        return true;
    }
    if (!SetAddOwned(&receiver->held, tick, state, size)) {
        free(state);
        return false;
    }
    receiver->has_newest = true;
    receiver->newest = tick;
    if (delta)
        DropOlder(&receiver->held, baseline_tick);
    Trim(&receiver->held, receiver->keep, true, tick);
    return true;
}

const uint8_t *Com_SnapReceiverNewest(const Com_SnapReceiver *receiver, uint64_t *tick, size_t *size) {
    if (!receiver->has_newest)
        return NULL;
    const int at = SetFind(&receiver->held, receiver->newest);
    if (at < 0)
        return NULL;
    *tick = receiver->newest;
    *size = receiver->held.items[at].size;
    return receiver->held.items[at].data;
}

size_t Com_SnapReceiverWriteAck(const Com_SnapReceiver *receiver, void *packet, size_t cap) {
    if (!receiver->has_newest || cap < COM_SNAP_ACK_SIZE)
        return 0;
    PutU64(packet, receiver->newest);
    return COM_SNAP_ACK_SIZE;
}
