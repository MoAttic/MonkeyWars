/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COM_SNAPSHOT_H
#define COM_SNAPSHOT_H
#include "com_public.h"

/* Server snapshots (Quake 3 style): the whole simulation state of one tick, sent as the bytes that changed since the last
 * snapshot the client acknowledged.
 *
 * The state is an opaque block of bytes whose size may differ from one tick to the next, so no player, entity or state
 * size limit is built in. The sender keeps the states it sent. It codes each new one against the newest state the client
 * acknowledged, or whole while none was. The receiver keeps the states it holds, applies a delta only to a baseline it
 * holds and answers with the tick of the newest state it has. A lost packet, a lost ack, a reordered or a duplicated
 * packet costs bandwidth, never correctness: a delta against a baseline the receiver lacks is refused and the next one is
 * coded against what the sender knows was acknowledged. Bytes past the end of a shorter baseline count as zero.
 *
 * `keep` is the most states either side holds besides what it needs, a value the caller sets for the match, so a client
 * that never acknowledges cannot make the server's memory grow.
 *
 * Packet: u8 kind (0 whole, 1 delta), u64 tick, for a delta u64 baseline tick, varint state size, then for a whole state
 * the bytes and for a delta pairs of varints (bytes equal to the baseline, bytes that differ) each followed by the
 * differing bytes. Integers are low byte first. Ack: u64 tick. */

typedef struct {
    uint64_t tick;
    uint8_t *data;
    size_t size;
} Com_SnapState;

typedef struct {
    Com_SnapState *items; /* oldest first */
    size_t count, cap;
} Com_SnapSet;

typedef struct {
    Com_SnapSet sent;
    size_t keep;
    bool has_acked;
    uint64_t acked;
    uint8_t *packet;
    size_t packet_size, packet_cap;
} Com_SnapSender;

typedef struct {
    Com_SnapSet held;
    size_t keep;
    bool has_newest;
    uint64_t newest;
} Com_SnapReceiver;

/* False (nothing held) for a zero keep. */
bool Com_SnapSenderInit(Com_SnapSender *sender, size_t keep);
void Com_SnapSenderClose(Com_SnapSender *sender);
/* Codes the state of `tick` and keeps it. Returns the packet, valid until the next call, and its size in *size. NULL, and
 * nothing kept, on no memory. A tick already sent is replaced. */
const uint8_t *Com_SnapSenderPack(Com_SnapSender *sender, uint64_t tick, const void *state, size_t size, size_t *packet_size);
/* The client holds the state of `tick`. False for a tick that was not sent or is older than the newest acknowledged. */
bool Com_SnapSenderAck(Com_SnapSender *sender, uint64_t tick);
/* False for a packet that is not an acknowledgement. */
bool Com_SnapSenderReadAck(Com_SnapSender *sender, const void *packet, size_t size);

/* False (nothing held) for a zero keep. */
bool Com_SnapReceiverInit(Com_SnapReceiver *receiver, size_t keep);
void Com_SnapReceiverClose(Com_SnapReceiver *receiver);
/* Applies a packet. False, and nothing changed, for a packet that is malformed, a delta against a baseline not held, or on
 * no memory. A snapshot older than the newest held is accepted and ignored. */
bool Com_SnapReceiverApply(Com_SnapReceiver *receiver, const void *packet, size_t size);
/* The newest state and its tick, NULL while none arrived. */
const uint8_t *Com_SnapReceiverNewest(const Com_SnapReceiver *receiver, uint64_t *tick, size_t *size);
size_t Com_SnapReceiverWriteAck(const Com_SnapReceiver *receiver, void *packet, size_t cap);

#define COM_SNAP_ACK_SIZE 8u
#endif
