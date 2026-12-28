/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "net/net_channel.h"

#include <string.h>

#include "motech/status.h"

/* The packet that ends a connection: its kind and the code in little endian. */
enum { END_KIND = 0xC9, END_BYTES = 5, END_COPIES = 8 };

enum { PEER_PLACES = sizeof((NetChannel *)nullptr)->peers / sizeof((NetChannel *)nullptr)->peers[0] };

static int channel_open(void *self, const MoTechNetConfig *config) {
    NetChannel *channel = self;
    channel->host = config->role == MOTECH_NET_HOST;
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

static NetChannelPeer *place_of(NetChannel *channel, MoTechNetPeerId peer) {
    for (int i = 0; i < PEER_PLACES; ++i)
        if (channel->peers[i].id == peer)
            return &channel->peers[i];
    return nullptr;
}

static void forget(NetChannel *channel, MoTechNetPeerId peer) {
    NetChannelPeer *place = place_of(channel, peer);
    if (place)
        *place = (NetChannelPeer){0};
}

static int channel_disconnect(void *self, MoTechNetPeerId peer, uint32_t code) {
    NetChannel *channel = self;
    NetChannelPeer *place = place_of(channel, peer);
    if (channel->host && peer != 0 && place && !place->heard) {
        place->refused = true;
        place->code = code;
        return MOTECH_OK;
    }
    forget(channel, peer);
    const uint8_t last[END_BYTES] = {END_KIND, (uint8_t)code, (uint8_t)(code >> 8u), (uint8_t)(code >> 16u),
                                     (uint8_t)(code >> 24u)};
    /* A connection that is not up yet takes none, and the transport ends it by itself. */
    for (int i = 0; i < END_COPIES; ++i)
        (void)channel->inner.send(channel->inner.self, peer, MOTECH_NET_UNRELIABLE, last, sizeof last);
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

/** Keeps a new connection. One past the table gets no title packet and is refused at once. */
static void remember(NetChannel *channel, MoTechNetPeerId peer) {
    NetChannelPeer *place = place_of(channel, 0);
    if (place)
        *place = (NetChannelPeer){.id = peer};
}

/** Notes a packet of a connection, and sends the connection away when a refusal waited for it. */
static bool heard_refused(NetChannel *channel, MoTechNetPeerId peer) {
    NetChannelPeer *place = place_of(channel, peer);
    if (!place)
        return false;
    place->heard = true;
    if (!place->refused)
        return false;
    (void)channel_disconnect(channel, peer, place->code);
    return true;
}

/** Ends a connection by the last packet of the other side: the session gets the end with its code. */
static void end_by_packet(NetChannel *channel, MoTechNetEvent *event) {
    const uint8_t *data = event->data;
    const uint32_t code = (uint32_t)data[1] | (uint32_t)data[2] << 8u | (uint32_t)data[3] << 16u | (uint32_t)data[4] << 24u;
    forget(channel, event->peer);
    /* The session does not know the connection any more when the event of this call arrives. */
    (void)channel->inner.disconnect(channel->inner.self, event->peer, code);
    *event = (MoTechNetEvent){.kind = MOTECH_NET_EVENT_DISCONNECT, .peer = event->peer, .reason = MOTECH_NET_REASON_REMOTE,
                              .code = code, .receive_ns = event->receive_ns, .address = event->address};
}

/**
 * Takes the events that are not for the session.
 * @param channel The channel.
 * @param event The event. The last packet of a machine becomes the end of its connection.
 * @return True when the session must not see it.
 */
static bool keeps(NetChannel *channel, MoTechNetEvent *event) {
    switch (event->kind) {
    case MOTECH_NET_EVENT_CONNECT:
        remember(channel, event->peer);
        if (!channel->local_only || Net_AddressLocal(&event->address))
            return false;
        (void)channel_disconnect(channel, event->peer, MOTECH_SESSION_REASON_CLOSED);
        return true;
    case MOTECH_NET_EVENT_DISCONNECT:
        forget(channel, event->peer);
        return false;
    case MOTECH_NET_EVENT_PACKET: {
        const uint8_t *data = event->data;
        if (heard_refused(channel, event->peer))
            return true;
        if (data && event->size == END_BYTES && data[0] == END_KIND) {
            end_by_packet(channel, event);
            return false;
        }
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
        const NetChannelPeer *place = &channel->peers[i];
        if (place->id == 0 || place->refused || (peer != 0 && place->id != peer))
            continue;
        const int sent = channel->inner.send(channel->inner.self, place->id, delivery, packet, size + 1);
        status = status == MOTECH_OK ? sent : status;
    }
    return status;
}

MoTechNetPeerId Net_ChannelPeerOf(const NetChannel *channel, const MoTechNetPeerStats *stats) {
    for (int i = 0; i < PEER_PLACES; ++i) {
        MoTechNetPeerStats own = {.table = stats->table};
        if (channel->peers[i].id == 0 ||
            channel->inner.peer_stats(channel->inner.self, channel->peers[i].id, &own) != MOTECH_OK)
            continue;
        /* The session read the same counters of the same connection a moment ago, and no call since moved them. */
        if (own.bytes_sent == stats->bytes_sent && own.bytes_received == stats->bytes_received &&
            own.last_receive_ns == stats->last_receive_ns)
            return channel->peers[i].id;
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
