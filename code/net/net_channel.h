/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module A transport with a second channel for the title. The MoTech session owns the packets of a match and carries no
 * chat and no player name from a client. This table stands between the session and a transport, passes everything through
 * and keeps the packets of the title for itself. They travel over the same encrypted connection as the match.
 *
 * A refusal waits for the first packet of the machine it is for. The last answer of the join can be lost, and a machine
 * that never got it would take the refusal for silence.
 *
 * A machine that leaves closes its socket at once, so the transport cannot send its last packet again. The end of a
 * connection therefore goes out in several small packets first, and any one of them ends it on the other side.
 */
#ifndef NET_CHANNEL_H
#define NET_CHANNEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "motech/net.h"
#include "motech/session.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    NET_CHANNEL_KIND = 0xC8, /* the first byte of every title packet, which no session packet starts with */
    NET_CHANNEL_BODY_MAX = 512
};

/**
 * Takes one title packet.
 * @param user The user of the channel.
 * @param peer The connection it came over.
 * @param body The bytes after the kind byte, valid during the call.
 * @param size Bytes, at least 1.
 */
typedef void (*NetChannelTake)(void *user, MoTechNetPeerId peer, const uint8_t *body, size_t size);

/** One live connection. */
typedef struct NetChannelPeer {
    MoTechNetPeerId id; /* 0 for a free place */
    bool heard;         /* a packet of it arrived, so the other side is up and hears an answer */
    bool refused;       /* it is sent away with the code as soon as it is heard */
    uint32_t code;
} NetChannelPeer;

/** One wrapped transport. The caller owns it and keeps it in place while the table is in use. */
typedef struct NetChannel {
    MoTechNetApi inner;
    NetChannelTake take;
    void *user;
    bool host;       /* the open transport takes connections */
    bool local_only; /* a host takes connections from local addresses alone */
    NetChannelPeer peers[MOTECH_SESSION_PEERS_MAX + 1];
} NetChannel;

/**
 * Wraps a transport.
 * @param channel Receives the state.
 * @param inner The table of the transport, copied.
 * @param take Takes the title packets.
 * @param user Passed to take.
 * @return The table to hand to a session. It works as long as the channel and the transport.
 */
MoTechNetApi Net_ChannelWrap(NetChannel *channel, const MoTechNetApi *inner, NetChannelTake take, void *user);

/**
 * Sends one title packet.
 * @param channel The channel.
 * @param peer A connection, or 0 for every live one.
 * @param delivery A MoTechNetChannel.
 * @param body The bytes.
 * @param size 1 to NET_CHANNEL_BODY_MAX.
 * @return MOTECH_OK, or the first refusal of the transport.
 */
[[nodiscard]] int Net_ChannelSend(NetChannel *channel, MoTechNetPeerId peer, uint32_t delivery, const void *body,
                                  size_t size);

/**
 * Finds the connection behind a peer slot of a session. A session names its peers by slot and a packet by connection.
 * @param channel The channel.
 * @param stats The statistics that the session gives for the slot.
 * @return The connection, or 0 when none has these counters.
 */
[[nodiscard]] MoTechNetPeerId Net_ChannelPeerOf(const NetChannel *channel, const MoTechNetPeerStats *stats);

/**
 * Tells whether an address is this machine, a private network or a link of its own.
 * @param address The address.
 * @return True for a local one.
 */
[[nodiscard]] bool Net_AddressLocal(const MoTechNetAddress *address);

#ifdef __cplusplus
}
#endif

#endif
