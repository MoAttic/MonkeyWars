/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "net/net_channel.h"

#include <string.h>

#include "motech/status.h"

enum { PEER_PLACES = sizeof((NetChannel *)nullptr)->peers / sizeof((NetChannel *)nullptr)->peers[0] };

static int channel_open(void *self, const MoTechNetConfig *config) {
    NetChannel *channel = self;
    return channel->inner.open(channel->inner.self, config);
}

static void channel_close(void *self) {
    NetChannel *channel = self;
    memset(channel->peers, 0, sizeof channel->peers);
    channel->inner.close(channel->inner.self);
}

static int channel_connect(void *self, const MoTechNetAddress *address, MoTechNetPeerId *out) {
    NetChannel *channel = self;
    return channel->inner.connect(channel->inner.self, address, out);
}

static void forget(NetChannel *channel, MoTechNetPeerId peer) {
    for (int i = 0; i < PEER_PLACES; ++i)
        if (channel->peers[i] == peer)
            channel->peers[i] = 0;
}

static int channel_disconnect(void *self, MoTechNetPeerId peer, uint32_t code) {
    NetChannel *channel = self;
    forget(channel, peer);
    return channel->inner.disconnect(channel->inner.self, peer, code);
}

static int channel_send(void *self, MoTechNetPeerId peer, uint32_t delivery, const void *data, size_t size) {
    NetChannel *channel = self;
    return channel->inner.send(channel->inner.self, peer, delivery, data, size);
}

static int channel_send_unconnected(void *self, const MoTechNetAddress *to, const void *data, size_t size) {
    NetChannel *channel = self;
    return channel->inner.send_unconnected(channel->inner.self, to, data, size);
}

/** Keeps a new connection. A connection past the table gets no title packet, the session still refuses or serves it. */
static void remember(NetChannel *channel, MoTechNetPeerId peer) {
    for (int i = 0; i < PEER_PLACES; ++i)
        if (channel->peers[i] == 0) {
            channel->peers[i] = peer;
            return;
        }
}

/**
 * Takes the events that are not for the session.
 * @param channel The channel.
 * @param event The event.
 * @return True when the session must not see it.
 */
static bool keeps(NetChannel *channel, const MoTechNetEvent *event) {
    switch (event->kind) {
    case MOTECH_NET_EVENT_CONNECT:
        if (channel->local_only && !Net_AddressLocal(&event->address)) {
            (void)channel->inner.disconnect(channel->inner.self, event->peer, MOTECH_SESSION_REASON_CLOSED);
            return true;
        }
        remember(channel, event->peer);
        return false;
    case MOTECH_NET_EVENT_DISCONNECT:
        forget(channel, event->peer);
        return false;
    case MOTECH_NET_EVENT_PACKET: {
        const uint8_t *data = event->data;
        if (!data || event->size < 1 || data[0] != NET_CHANNEL_KIND)
            return false;
        if (event->size > 1 && event->size <= NET_CHANNEL_BODY_MAX + 1)
            channel->take(channel->user, event->peer, data + 1, event->size - 1);
        return true;
    }
    default:
        return false;
    }
}

static int channel_poll(void *self, MoTechNetEvent *out) {
    NetChannel *channel = self;
    for (;;) {
        const int status = channel->inner.poll(channel->inner.self, out);
        if (status != 1 || !keeps(channel, out))
            return status;
        *out = (MoTechNetEvent){0};
    }
}

static int channel_stats(void *self, MoTechNetStats *out) {
    NetChannel *channel = self;
    return channel->inner.stats(channel->inner.self, out);
}

static int channel_peer_stats(void *self, MoTechNetPeerId peer, MoTechNetPeerStats *out) {
    NetChannel *channel = self;
    return channel->inner.peer_stats(channel->inner.self, peer, out);
}

static int channel_local_address(void *self, uint32_t family, MoTechNetAddress *out) {
    NetChannel *channel = self;
    return channel->inner.local_address(channel->inner.self, family, out);
}

static uint64_t channel_clock_ns(void *self) {
    NetChannel *channel = self;
    return channel->inner.clock_ns(channel->inner.self);
}

MoTechNetApi Net_ChannelWrap(NetChannel *channel, const MoTechNetApi *inner, NetChannelTake take, void *user) {
    *channel = (NetChannel){.inner = *inner, .take = take, .user = user};
    return (MoTechNetApi){
        .table = inner->table,
        .self = channel,
        .capabilities = inner->capabilities,
        .open = channel_open,
        .close = channel_close,
        .connect = channel_connect,
        .disconnect = channel_disconnect,
        .send = channel_send,
        .send_unconnected = channel_send_unconnected,
        .poll = channel_poll,
        .stats = channel_stats,
        .peer_stats = channel_peer_stats,
        .local_address = channel_local_address,
        .clock_ns = channel_clock_ns,
    };
}

int Net_ChannelSend(NetChannel *channel, MoTechNetPeerId peer, uint32_t delivery, const void *body, size_t size) {
    uint8_t packet[NET_CHANNEL_BODY_MAX + 1];
    if (!body || size < 1 || size > NET_CHANNEL_BODY_MAX)
        return MOTECH_ERR_INVALID;
    packet[0] = NET_CHANNEL_KIND;
    memcpy(packet + 1, body, size);
    int status = MOTECH_OK;
    for (int i = 0; i < PEER_PLACES; ++i) {
        if (channel->peers[i] == 0 || (peer != 0 && channel->peers[i] != peer))
            continue;
        const int sent = channel->inner.send(channel->inner.self, channel->peers[i], delivery, packet, size + 1);
        status = status == MOTECH_OK ? sent : status;
    }
    return status;
}

MoTechNetPeerId Net_ChannelPeerOf(const NetChannel *channel, const MoTechNetPeerStats *stats) {
    for (int i = 0; i < PEER_PLACES; ++i) {
        MoTechNetPeerStats own = {.table = stats->table};
        if (channel->peers[i] == 0 ||
            channel->inner.peer_stats(channel->inner.self, channel->peers[i], &own) != MOTECH_OK)
            continue;
        /* The session read the same counters of the same connection a moment ago, and no call since moved them. */
        if (own.bytes_sent == stats->bytes_sent && own.bytes_received == stats->bytes_received &&
            own.last_receive_ns == stats->last_receive_ns)
            return channel->peers[i];
    }
    return 0;
}

bool Net_AddressLocal(const MoTechNetAddress *address) {
    const uint8_t *b = address->bytes;
    if (address->family == MOTECH_NET_FAMILY_LOOPBACK)
        return true;
    if (address->family == MOTECH_NET_FAMILY_IPV4)
        return b[0] == 127 || b[0] == 10 || (b[0] == 172 && b[1] >= 16 && b[1] < 32) || (b[0] == 192 && b[1] == 168) ||
               (b[0] == 169 && b[1] == 254) || (b[0] == 100 && b[1] >= 64 && b[1] < 128);
    if (address->family != MOTECH_NET_FAMILY_IPV6)
        return false;
    static const uint8_t self[16] = {[15] = 1};
    return memcmp(b, self, sizeof self) == 0 || (b[0] & 0xFEu) == 0xFCu || (b[0] == 0xFE && (b[1] & 0xC0u) == 0x80u);
}
