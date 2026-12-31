/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "net/net_match.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "motech/plugin.h"
#include "motech/rollback.h"
#include "motech/status.h"
#include "motech_netudp.h"
#include "net/net_channel.h"
#include "qcommon/com_content.h"
#include "qcommon/com_format.h"

/** The title packets, by the byte after the kind. Numbers are little endian and texts have no end byte. */
enum {
    TITLE_NAME = 1,  /* client: the name of its people. host: u8 slot, the name of that machine */
    TITLE_CHAT = 2,  /* client: a text */
    TITLE_LINE = 3,  /* host: a line for every console */
    TITLE_DIGEST = 4 /* host: u64 step, u64 digest of the world after it */
};

/** The kinds of the world log. */
enum { LOG_MATCH = 1 /* "<fighters> <match spec>", a newline and the content header of the host */ };

enum {
    TRANSPORTS = 2,
    LOOPBACK_ENDS = 2, /* the host and the seats of this machine */
    LOOPBACK_PORT = 1,
    LOCAL_JOIN_ROUNDS = 64,
    DIGESTS = 1024,       /* the steps whose digests are kept, over 4 seconds of them at 240 a second */
    CATCH_UP_STEPS = 4,   /* a frame sends at most this many commands a seat */
    CHAT_BURST = 5,       /* texts of one machine in one window */
    FIGHTERS_BYTES = 8 /* the number of fighters with its blank */
};

static constexpr double CHAT_WINDOW_SECONDS = 3.0;
static constexpr double RATE_WINDOW_SECONDS = 1.0;
static constexpr double NANOSECONDS = 1.0e9;

/** The digest of one step. */
typedef struct StepDigest {
    uint64_t tick;
    uint64_t digest;
    bool known;
} StepDigest;

/** What a host keeps of a machine. */
typedef struct Guest {
    char name[NET_NAME_BYTES];
    double chat_window;
    int chats;
} Guest;

/** The session of the seats of a listen host: it submits commands and owns no world. */
typedef struct LocalSeats {
    MoTechNetLoopback *network;
    MoTechNetApi ends[LOOPBACK_ENDS];
    const MoTechNetApi *transport;
    MoTechSession *session;
    double advanced; /* the clock when the loopback last moved */
} LocalSeats;

struct NetMatch {
    NetMachine machine;
    MoTechReplicationOps replication; /* that of the world with the log of the match */
    MoTechNetUdp *udp;
    NetChannel channel;
    MoTechNetApi wire; /* the wrapped UDP transport */
    const MoTechNetApi *transports[TRANSPORTS];
    MoTechSession *session;
    LocalSeats local;
    MoTechMatchInfo info;    /* a client's after the join, that of the local seats on a host */
    MoTechParticipant people[MOTECH_PARTICIPANT_MAX];
    uint64_t seated;         /* the fighters people drive */
    Guest guests[MOTECH_SESSION_PEERS_MAX + 1];
    char name[NET_NAME_BYTES];
    bool host;
    bool in_world;           /* world.start or world.enter ran */
    bool failed;             /* the world or the session refused to go on */
    NetState state;
    uint32_t reason, reason_detail;
    uint32_t local_seats, max_peers, max_players, snapshot_rate;
    uint16_t port;
    uint64_t tick;
    StepDigest own[DIGESTS], theirs[DIGESTS];
    uint64_t newest;         /* the newest step this machine holds whole */
    bool has_newest;
    uint64_t checks, matches;
    char *described;         /* what the log carries */
    Com_MatchSpec spec;      /* the match with its people, bots and views */
    /* host */
    MoTechParticipants *drivers;
    /* client */
    MoTechRollback *ahead;   /* the prediction of the own fighters, nullptr without or when the world predicts */
    bool predicts;
    double origin;           /* the steered clock at the first command */
    uint64_t first_tick;
    double rate_window;
    uint32_t rate_count;
    float rate;
};

/** The table header of a MoTech record. */
#define NET_TABLE(type) {(uint32_t)sizeof(type), (MOTECH_ABI_MAJOR << 16U) | MOTECH_ABI_MINOR}

[[gnu::format(printf, 3, 4)]] static bool refuse(char *error, size_t size, const char *format, ...) {
    va_list args;
    va_start(args, format);
    if (vsnprintf(error, size, format, args) < 0)
        error[0] = '\0';
    va_end(args);
    return false;
}

[[gnu::format(printf, 2, 3)]] static void print(const NetMatch *match, const char *format, ...) {
    char line[NET_TEXT_BYTES + NET_NAME_BYTES + 32];
    va_list args;
    va_start(args, format);
    const int length = vsnprintf(line, sizeof line, format, args);
    va_end(args);
    if (length >= 0)
        match->machine.print(match->machine.print_user, line);
}

/** Why the connection itself ended. */
static const char *transport_reason(uint32_t detail) {
    switch (detail) {
    case MOTECH_NET_REASON_TIMEOUT: return "no answer, check the address and the port";
    case MOTECH_NET_REASON_PASSPHRASE: return "the passphrase is wrong";
    case MOTECH_NET_REASON_LIMITED: return "too many wrong tries, wait a minute";
    case MOTECH_NET_REASON_FULL: return "the match is full";
    case MOTECH_NET_REASON_VERSION: return "the versions differ";
    default: return "the connection broke";
    }
}

const char *Net_ReasonText(uint32_t reason, uint32_t detail) {
    switch (reason) {
    case MOTECH_SESSION_REASON_QUIT: return "it left";
    case MOTECH_SESSION_REASON_KICKED: return "the host sent it away";
    case MOTECH_SESSION_REASON_CLOSED: return "the host closed the match";
    case MOTECH_SESSION_REASON_VERSION: return "the versions differ";
    case MOTECH_SESSION_REASON_PACKS: return "the game packs differ, compare the lines of the content command";
    case MOTECH_SESSION_REASON_RULES: return "the builds or their sim_hz differ, compare both and the lines of the content command";
    case MOTECH_SESSION_REASON_FULL: return "the match is full";
    case MOTECH_SESSION_REASON_PROTOCOL: return "it sent what no match sends";
    case MOTECH_SESSION_REASON_DESYNC: return "the worlds differ";
    case MOTECH_SESSION_REASON_STARTED: return "the match has started";
    case MOTECH_SESSION_REASON_TRANSPORT: return transport_reason(detail);
    default: return "no reason was given";
    }
}

/* ---- texts ---- */

/**
 * Copies printable text.
 * @param out Receives the text with its end.
 * @param capacity Bytes of out.
 * @param text The bytes.
 * @param size Their number.
 * @return The length.
 */
static size_t copy_text(char *out, size_t capacity, const void *text, size_t size) {
    const unsigned char *in = text;
    size_t length = 0;
    for (size_t i = 0; i < size && in[i] != 0 && length + 1 < capacity; ++i)
        if (in[i] >= 0x20 && in[i] != 0x7F)
            out[length++] = (char)in[i];
    out[length] = '\0';
    return length;
}

static void put_u64(uint8_t *out, uint64_t value) {
    for (unsigned i = 0; i < 8; ++i)
        out[i] = (uint8_t)(value >> (8u * i));
}

static uint64_t get_u64(const uint8_t *in) {
    uint64_t value = 0;
    for (unsigned i = 0; i < 8; ++i)
        value |= (uint64_t)in[i] << (8u * i);
    return value;
}

/** Sends a title packet of a sub kind, an optional number and a text. */
static void send_text(NetMatch *match, MoTechNetPeerId peer, uint8_t kind, const uint8_t *number, const char *text) {
    uint8_t body[NET_CHANNEL_BODY_MAX];
    size_t size = 0;
    body[size++] = kind;
    if (number)
        body[size++] = *number;
    for (const char *at = text; *at != '\0' && size < sizeof body; ++at)
        body[size++] = (uint8_t)*at;
    /* A machine whose connection just broke gets nothing, and the session reports that it left. */
    (void)Net_ChannelSend(&match->channel, peer, MOTECH_NET_RELIABLE, body, size);
}

/** Prints a line here and on every other machine. */
[[gnu::format(printf, 2, 3)]] static void tell_all(NetMatch *match, const char *format, ...) {
    char line[NET_TEXT_BYTES + NET_NAME_BYTES + 32];
    va_list args;
    va_start(args, format);
    const int length = vsnprintf(line, sizeof line, format, args);
    va_end(args);
    if (length < 0)
        return;
    print(match, "%s", line);
    send_text(match, 0, TITLE_LINE, nullptr, line);
}

/* ---- digests ---- */

static void note_digest(NetMatch *match, bool own, uint64_t tick, uint64_t digest) {
    StepDigest *mine = &(own ? match->own : match->theirs)[tick % DIGESTS];
    const StepDigest *other = &(own ? match->theirs : match->own)[tick % DIGESTS];
    if (mine->known && mine->tick == tick)
        return;
    *mine = (StepDigest){.tick = tick, .digest = digest, .known = true};
    if (!match->host && other->known && other->tick == tick) {
        match->checks++;
        match->matches += other->digest == digest;
    }
}

/* ---- the machines of a host ---- */

/** The slot of a connection, 0 when the session does not know it. */
static uint32_t slot_of(const NetMatch *match, MoTechNetPeerId peer) {
    for (uint32_t slot = 1; slot <= MOTECH_SESSION_PEERS_MAX; ++slot) {
        MoTechNetPeerStats stats = {.table = NET_TABLE(MoTechNetPeerStats)};
        if (slot != match->info.peer && motech_session_peer_stats(match->session, slot, &stats) == MOTECH_OK &&
            Net_ChannelPeerOf(&match->channel, &stats) == peer)
            return slot;
    }
    return 0;
}

/** Whether a machine may say another text now. */
static bool may_chat(NetMatch *match, Guest *guest) {
    const double now = match->machine.clock(match->machine.clock_user);
    if (now - guest->chat_window > CHAT_WINDOW_SECONDS || now < guest->chat_window) {
        guest->chat_window = now;
        guest->chats = 0;
    }
    return guest->chats++ < CHAT_BURST;
}

/** Tells every machine the names of all, so that a late one knows them too. */
static void send_names(NetMatch *match) {
    for (uint32_t slot = 1; slot <= MOTECH_SESSION_PEERS_MAX; ++slot) {
        const uint8_t number = (uint8_t)slot;
        if (match->guests[slot].name[0])
            send_text(match, 0, TITLE_NAME, &number, match->guests[slot].name);
    }
}

static void host_takes(NetMatch *match, MoTechNetPeerId peer, const uint8_t *body, size_t size) {
    const uint32_t slot = slot_of(match, peer);
    if (slot == 0)
        return;
    Guest *guest = &match->guests[slot];
    if (body[0] == TITLE_NAME) {
        const bool known = guest->name[0] != '\0';
        char name[NET_NAME_BYTES];
        if (known || copy_text(name, sizeof name, body + 1, size - 1) == 0)
            return;
        memcpy(guest->name, name, sizeof name);
        send_names(match);
        tell_all(match, "%s joined", guest->name);
    } else if (body[0] == TITLE_CHAT) {
        char text[NET_TEXT_BYTES];
        if (copy_text(text, sizeof text, body + 1, size - 1) > 0 && may_chat(match, guest))
            tell_all(match, "%s: %s", guest->name[0] ? guest->name : "?", text);
    }
}

static void client_takes(NetMatch *match, const uint8_t *body, size_t size) {
    if (body[0] == TITLE_LINE) {
        char line[NET_TEXT_BYTES + NET_NAME_BYTES + 32];
        if (copy_text(line, sizeof line, body + 1, size - 1) > 0)
            print(match, "%s", line);
    } else if (body[0] == TITLE_NAME && size > 2 && body[1] <= MOTECH_SESSION_PEERS_MAX) {
        (void)copy_text(match->guests[body[1]].name, NET_NAME_BYTES, body + 2, size - 2);
    } else if (body[0] == TITLE_DIGEST && size == 1 + 2 * sizeof(uint64_t)) {
        note_digest(match, false, get_u64(body + 1), get_u64(body + 1 + sizeof(uint64_t)));
    }
}

static void take_title(void *user, MoTechNetPeerId peer, const uint8_t *body, size_t size) {
    NetMatch *match = user;
    if (match->host)
        host_takes(match, peer, body, size);
    else
        client_takes(match, body, size);
}

/* ---- the world log: it names the match to every machine that joins ---- */

static int log_apply(void *self, uint32_t kind, const void *data, size_t size) {
    NetMatch *match = self;
    if (kind != LOG_MATCH || size < 1 || size > MOTECH_LOG_ENTRY_MAX_BYTES)
        return MOTECH_ERR_FORMAT;
    if (memchr(data, 0, size))
        return MOTECH_ERR_FORMAT;
    char *text = malloc(size + 1);
    if (!text)
        return MOTECH_ERR_NOMEM;
    memcpy(text, data, size);
    text[size] = '\0';
    free(match->described);
    match->described = text;
    return MOTECH_OK;
}

static int baseline_save(void *self, void *data, size_t capacity, size_t *size) {
    const NetMatch *match = self;
    const size_t length = match->described ? strlen(match->described) : 0;
    if (length > capacity)
        return MOTECH_ERR_FULL;
    if (length)
        memcpy(data, match->described, length);
    *size = length;
    return MOTECH_OK;
}

static int baseline_load(void *self, const void *data, size_t size) {
    return size == 0 ? MOTECH_OK : log_apply(self, LOG_MATCH, data, size);
}

/* The world callbacks take the world, the log callbacks take the match. One table has one self. */
static int gather(void *self, MoTechEntityRef *out, uint32_t capacity) {
    const NetMatch *match = self;
    const MoTechReplicationOps *world = match->machine.world.replication;
    return world->gather(world->self, out, capacity);
}

static int read_entity(void *self, const MoTechEntityRef *entity, void *state) {
    const NetMatch *match = self;
    const MoTechReplicationOps *world = match->machine.world.replication;
    return world->read(world->self, entity, state);
}

static uint8_t priority(void *self, const MoTechEntityRef *entity, MoTechParticipantId viewer) {
    const NetMatch *match = self;
    const MoTechReplicationOps *world = match->machine.world.replication;
    return world->priority(world->self, entity, viewer);
}

/* ---- opening and closing ---- */

/** True when the program hands over everything a match of either role needs. */
static bool machine_complete(const NetMachine *machine) {
    const NetWorld *world = &machine->world;
    const bool program = machine->clock && machine->print;
    const bool state = world->sim && world->replication && world->read_seat;
    const bool roster = world->leave && world->fighters && world->views;
    return program && state && roster;
}

static NetMatch *match_new(const NetMachine *machine, const char *name, char *error, size_t size) {
    const NetWorld *world = &machine->world;
    if (!machine_complete(machine)) {
        refuse(error, size, "no game is running");
        return nullptr;
    }
    NetMatch *match = calloc(1, sizeof *match);
    if (!match) {
        refuse(error, size, "no memory is left");
        return nullptr;
    }
    match->machine = *machine;
    match->replication = *world->replication;
    match->replication.self = match;
    match->replication.gather = gather;
    match->replication.read = read_entity;
    match->replication.priority = priority;
    match->replication.log_apply = log_apply;
    match->replication.baseline_save = baseline_save;
    match->replication.baseline_load = baseline_load;
    match->info = (MoTechMatchInfo){.table = NET_TABLE(MoTechMatchInfo)};
    const char *given = name ? name : "";
    (void)copy_text(match->name, sizeof match->name, given, strlen(given));
    if (!match->name[0])
        Com_Text(match->name, sizeof match->name, "Player");
    return match;
}

/** Opens the UDP transport for a role. A machine without IPv6 gets the IPv4 socket alone. */
static bool open_udp(NetMatch *match, uint32_t role, uint16_t port, uint32_t peers, const char *passphrase, char *error,
                     size_t size) {
    MoTechNetApi udp;
    const size_t length = passphrase ? strlen(passphrase) : 0;
    const bool wrong = length < MOTECH_NET_PASSPHRASE_MIN_BYTES || length > MOTECH_NET_PASSPHRASE_MAX_BYTES;
    if (length && wrong)
        return refuse(error, size, "a passphrase has %u to %u characters", MOTECH_NET_PASSPHRASE_MIN_BYTES,
                      MOTECH_NET_PASSPHRASE_MAX_BYTES);
    if (motech_netudp_create(&match->udp) != MOTECH_OK || motech_netudp_api(match->udp, &udp) != MOTECH_OK)
        return refuse(error, size, "no memory is left for the connection");
    match->wire = Net_ChannelWrap(&match->channel, &udp, take_title, match);
    const uint32_t open_match = length ? 0u : (uint32_t)MOTECH_NET_OPTION_OPEN_MATCH;
    MoTechNetConfig config = {
        .table = NET_TABLE(MoTechNetConfig),
        .role = role,
        .options = MOTECH_NET_OPTION_IPV4 | MOTECH_NET_OPTION_IPV6 | open_match,
        .max_peers = peers,
        .port = port,
        .passphrase_size = (uint16_t)length,
        .passphrase = length ? passphrase : nullptr,
    };
    int status = match->wire.open(match->wire.self, &config);
    if (status != MOTECH_OK) {
        config.options &= ~(uint32_t)MOTECH_NET_OPTION_IPV6;
        status = match->wire.open(match->wire.self, &config);
        if (status == MOTECH_OK)
            print(match, "net: this machine has no IPv6, so only IPv4 is open");
    }
    if (status != MOTECH_OK)
        return refuse(error, size, "port %u does not open: %s", port, motech_status_name(status));
    MoTechNetAddress bound;
    if (match->wire.local_address(match->wire.self, MOTECH_NET_FAMILY_IPV4, &bound) == MOTECH_OK)
        match->port = bound.port;
    return true;
}

static MoTechSessionConfig session_config(NetMatch *match, uint32_t role) {
    return (MoTechSessionConfig){
        .table = NET_TABLE(MoTechSessionConfig),
        .role = role,
        .transports = match->transports,
        .sim = match->machine.world.sim,
        .replication = &match->replication,
        .clock = match->machine.clock,
        .clock_user = match->machine.clock_user,
        .name = match->name,
        .rules = {.tick_rate = match->machine.step_rate, .tier = MOTECH_SIM_TIER_PREDICT},
    };
}

static void set_rules(const NetMatch *match, MoTechSessionConfig *config) {
    memcpy(config->rules.pack_digest, match->machine.pack_digest, sizeof config->rules.pack_digest);
    memcpy(config->rules.title_digest, match->machine.title_digest, sizeof config->rules.title_digest);
}

/** The driver of every person on a host: what the session received for the step. */
static int read_driver(void *self, MoTechParticipantId fighter, uint64_t tick, MoTechMoveCmd *out) {
    const NetMatch *match = self;
    return motech_session_command(match->session, fighter, tick, out);
}

/** Notes a person who takes a fighter over or gives it back. */
static void seat_person(NetMatch *match, const MoTechParticipant *record, bool removed) {
    const NetWorld *world = &match->machine.world;
    const uint64_t bit = UINT64_C(1) << record->id;
    if (((match->seated & bit) != 0) == !removed)
        return;
    if (removed)
        match->seated &= ~bit;
    else
        match->seated |= bit;
    match->people[record->id] = *record;
    if (!match->host) {
        /* The prediction knows who takes part, also those who come later. */
        if (match->ahead && match->state == NET_STATE_JOINED &&
            motech_rollback_set_participants(match->ahead, match->seated, match->info.local_participants) != MOTECH_OK)
            match->failed = true;
        return;
    }
    world->drive(world->self, record->id, !removed);
    const MoTechController driver = {.table = NET_TABLE(MoTechController),
                                     .self = match,
                                     .kind = MOTECH_CONTROLLER_REMOTE_NET,
                                     .fill = read_driver};
    const int status = removed ? motech_participants_remove(match->drivers, record->id)
                               : motech_participants_add(match->drivers, record, &driver);
    if (status != MOTECH_OK) {
        print(match, "net: fighter %u has no driver: %s", record->id, motech_status_name(status));
        match->failed = true;
    }
}

static void end(NetMatch *match, uint32_t reason, uint32_t detail) {
    match->state = NET_STATE_ENDED;
    match->reason = reason;
    match->reason_detail = detail;
}

/** Takes the events of the seats of a listen host. */
static bool local_joined(LocalSeats *local, uint32_t *reason) {
    MoTechSessionEvent event;
    bool joined = false;
    while (motech_session_poll(local->session, &event) == 1) {
        joined = joined || event.kind == MOTECH_SESSION_EVENT_JOINED;
        if (event.kind == MOTECH_SESSION_EVENT_REFUSED || event.kind == MOTECH_SESSION_EVENT_PEER_LEFT)
            *reason = event.reason;
    }
    return joined;
}

/** Moves the packets between a host and its own seats. */
static int pump_local(NetMatch *match) {
    LocalSeats *local = &match->local;
    if (!local->session)
        return MOTECH_OK;
    const double now = match->machine.clock(match->machine.clock_user);
    const double passed = fmin(fmax(now - local->advanced, 0.0), 1.0);
    motech_net_loopback_advance(local->network, (uint64_t)(passed * NANOSECONDS) + 1);
    local->advanced = now;
    return motech_session_pump(local->session);
}

static void take_events(NetMatch *match);

/** Joins the seats of a listen host over the loopback transport, before any other machine can take the slot. */
static bool seat_local(NetMatch *match, char *error, size_t size) {
    LocalSeats *local = &match->local;
    MoTechSessionConfig config = session_config(match, MOTECH_NET_CLIENT);
    set_rules(match, &config);
    config.transports = &local->transport;
    config.transport_count = 1;
    config.seat_mask = (1u << match->local_seats) - 1u;
    MoTechNetAddress address;
    if (motech_session_create(&config, &local->session) != MOTECH_OK ||
        local->ends[0].local_address(local->ends[0].self, MOTECH_NET_FAMILY_LOOPBACK, &address) != MOTECH_OK ||
        motech_session_join(local->session, 0, &address) != MOTECH_OK)
        return refuse(error, size, "the seats of this machine cannot join");
    local->advanced = match->machine.clock(match->machine.clock_user);
    uint32_t reason = MOTECH_SESSION_REASON_NONE;
    bool joined = false;
    for (int round = 0; round < LOCAL_JOIN_ROUNDS && !joined && reason == MOTECH_SESSION_REASON_NONE; ++round) {
        if (motech_session_pump(match->session) != MOTECH_OK || pump_local(match) != MOTECH_OK)
            break;
        joined = local_joined(local, &reason);
    }
    if (!joined || motech_session_match(local->session, &match->info) != MOTECH_OK)
        return refuse(error, size, "the seats of this machine were refused: %s", Net_ReasonText(reason, 0));
    /* The host hears that they are ready one round later. */
    if (motech_session_pump(match->session) != MOTECH_OK)
        return refuse(error, size, "the seats of this machine were lost");
    take_events(match);
    memcpy(match->guests[match->info.peer].name, match->name, sizeof match->name);
    return true;
}

/** Opens the loopback network between a host and its own seats. */
static bool open_loopback(NetMatch *match, char *error, size_t size) {
    LocalSeats *local = &match->local;
    const MoTechNetLoopbackConfig link = {
        .table = NET_TABLE(MoTechNetLoopbackConfig), .seed = 1, .endpoint_count = LOOPBACK_ENDS};
    if (motech_net_loopback_create(&link, &local->network) != MOTECH_OK)
        return refuse(error, size, "no memory is left for the seats");
    for (uint32_t i = 0; i < LOOPBACK_ENDS; ++i) {
        const bool hosting = i == 0;
        const uint32_t role = hosting ? MOTECH_NET_HOST : MOTECH_NET_CLIENT;
        const MoTechNetConfig config = {
            .table = NET_TABLE(MoTechNetConfig),
            .role = role,
            .options = MOTECH_NET_OPTION_OPEN_MATCH,
            .max_peers = 1,
            .port = hosting ? LOOPBACK_PORT : 0,
        };
        if (motech_net_loopback_api(local->network, i, &local->ends[i]) != MOTECH_OK ||
            local->ends[i].open(local->ends[i].self, &config) != MOTECH_OK)
            return refuse(error, size, "the seats of this machine have no link");
    }
    local->transport = &local->ends[1];
    return true;
}

static bool host_options_ok(const NetHostOptions *options, uint32_t step_rate, char *error, size_t size) {
    if (options->local_seats > NET_LOCAL_SEATS_MAX)
        return refuse(error, size, "a machine seats 0 to %d players", NET_LOCAL_SEATS_MAX);
    if (options->max_peers < 1 || options->max_peers > NET_PEERS_MAX)
        return refuse(error, size, "1 to %d other machines may join", NET_PEERS_MAX);
    if (options->max_players < 2 || options->max_players > NET_PLAYERS_MAX)
        return refuse(error, size, "a match has 2 to %d players", NET_PLAYERS_MAX);
    if (options->max_players < options->local_seats)
        return refuse(error, size, "%u local seats do not fit in %u players", options->local_seats, options->max_players);
    if (options->port == 0)
        return refuse(error, size, "a host needs a port from 1 to 65535");
    if (options->snapshot_rate < 1 || options->snapshot_rate > step_rate)
        return refuse(error, size, "a host sends 1 to %u snapshots a second", step_rate);
    return true;
}

static uint32_t steps_a_second(const NetMachine *machine) {
    return (uint32_t)lround(motech_tick_rate_hz(machine->step_rate));
}

/** Writes the text of the log and hands it to the session, which gives it to every machine that joins. */
static bool describe(NetMatch *match, const NetHostOptions *options, char *error, size_t size) {
    const NetWorld *world = &match->machine.world;
    const char *content = world->content ? world->content(world->self, error, size) : "";
    if (!content)
        return false;
    const size_t room = FIGHTERS_BYTES + COM_MATCH_TEXT_BYTES + strlen(content) + 1;
    char spec[COM_MATCH_TEXT_BYTES];
    if (Com_MatchSpecFormat(&match->spec, spec, sizeof spec) == 0)
        return refuse(error, size, "the match has no text form");
    match->described = malloc(room);
    if (!match->described)
        return refuse(error, size, "no memory is left for the match");
    Com_Text(match->described, room, "%u %s\n%s", options->max_players, spec, content);
    if (motech_session_log_append(match->session, LOG_MATCH, match->described, strlen(match->described)) != MOTECH_OK)
        return refuse(error, size, "the match cannot be described");
    return true;
}

/** Opens everything of a host. The caller ends the match on a refusal. */
static bool host_open(NetMatch *match, const NetHostOptions *options, char *error, size_t size) {
    const NetWorld *world = &match->machine.world;
    match->host = true;
    match->state = NET_STATE_HOSTING;
    match->local_seats = options->local_seats;
    match->max_peers = options->max_peers;
    match->max_players = options->max_players;
    match->snapshot_rate = options->snapshot_rate;
    match->drivers = motech_participants_create();
    if (!match->drivers)
        return refuse(error, size, "no memory is left for the players");
    /* One connection more than may join, so the session itself tells a machine too many that the match is full. */
    if (!open_udp(match, MOTECH_NET_HOST, options->port, options->max_peers + 1, options->passphrase, error, size))
        return false;
    match->channel.local_only = options->local_only;
    if (options->local_seats && !open_loopback(match, error, size))
        return false;

    MoTechSessionConfig config = session_config(match, MOTECH_NET_HOST);
    set_rules(match, &config);
    match->transports[config.transport_count++] = &match->wire;
    if (options->local_seats)
        match->transports[config.transport_count++] = &match->local.ends[0];
    config.match_seed = options->seed;
    config.max_peers = options->max_peers + (options->local_seats ? 1u : 0u);
    config.max_participants = options->max_players;
    config.snapshot_ticks = steps_a_second(&match->machine) / options->snapshot_rate;
    config.bytes_per_second = MOTECH_SESSION_USUAL_BYTES_PER_SECOND;
    const int status = motech_session_create(&config, &match->session);
    if (status != MOTECH_OK)
        return refuse(error, size, "the session was refused: %s", motech_status_name(status));

    match->spec = options->spec;
    match->spec.players = (int)options->local_seats;
    match->spec.bots = (int)(options->max_players - options->local_seats);
    match->spec.viewports = (int)options->local_seats;
    if (!describe(match, options, error, size) ||
        !world->start(world->self, &match->spec, options->max_players, options->local_seats, options->seed, error, size))
        return false;
    match->in_world = true;
    return options->local_seats == 0 || seat_local(match, error, size);
}

bool Net_MatchHost(const NetMachine *machine, const NetHostOptions *options, NetMatch **out, char *error, size_t size) {
    *out = nullptr;
    error[0] = '\0';
    if (!host_options_ok(options, steps_a_second(machine), error, size))
        return false;
    NetMatch *match = match_new(machine, options->name, error, size);
    if (!match)
        return false;
    const bool starts = machine->world.start && machine->world.drive;
    const bool steps = machine->world.step && machine->world.digest;
    if (!starts || !steps)
        refuse(error, size, "no game is running");
    else if (host_open(match, options, error, size)) {
        *out = match;
        return true;
    }
    Net_MatchEnd(match);
    return false;
}

bool Net_MatchJoin(const NetMachine *machine, const NetJoinOptions *options, NetMatch **out, char *error, size_t size) {
    *out = nullptr;
    error[0] = '\0';
    if (options->local_seats < 1 || options->local_seats > NET_LOCAL_SEATS_MAX)
        return refuse(error, size, "a machine joins with 1 to %d players", NET_LOCAL_SEATS_MAX);
    NetMatch *match = match_new(machine, options->name, error, size);
    if (!match)
        return false;
    match->state = NET_STATE_CONNECTING;
    match->local_seats = options->local_seats;
    if (!machine->world.enter || !machine->world.show || !machine->world.digest_of) {
        refuse(error, size, "this program cannot join a match");
    } else if (open_udp(match, MOTECH_NET_CLIENT, 0, 1, options->passphrase, error, size)) {
        MoTechSessionConfig config = session_config(match, MOTECH_NET_CLIENT);
        set_rules(match, &config);
        match->transports[config.transport_count++] = &match->wire;
        config.seat_mask = (1u << options->local_seats) - 1u;
        int status = motech_session_create(&config, &match->session);
        match->predicts = options->predict;
        if (status == MOTECH_OK && options->predict && !machine->world.correct) {
            const MoTechRollbackConfig ahead = {
                .table = NET_TABLE(MoTechRollbackConfig),
                .tier = MOTECH_SIM_TIER_PREDICT,
                .tick_rate = machine->step_rate,
                .sim = machine->world.sim,
                .history_ticks = MOTECH_ROLLBACK_HISTORY_USUAL_TICKS,
                .blend_us = MOTECH_ROLLBACK_BLEND_USUAL_US,
            };
            status = motech_rollback_create(&ahead, &match->ahead);
        }
        if (status == MOTECH_OK)
            status = motech_session_join(match->session, 0, &options->address);
        if (status == MOTECH_OK) {
            *out = match;
            return true;
        }
        refuse(error, size, "the connection was refused: %s", motech_status_name(status));
    }
    Net_MatchEnd(match);
    return false;
}

void Net_MatchEnd(NetMatch *match) {
    if (!match)
        return;
    if (match->in_world)
        match->machine.world.leave(match->machine.world.self);
    motech_session_destroy(match->local.session);
    motech_session_destroy(match->session); /* tells the other machines */
    motech_rollback_destroy(match->ahead);
    motech_participants_destroy(match->drivers);
    motech_net_loopback_destroy(match->local.network);
    motech_netudp_destroy(match->udp);
    free(match->described);
    free(match);
}

/* ---- running ---- */

/**
 * Reads what the host plays from the log text: the players, the match and the content header.
 * @param match A client that joined.
 * @param content Receives the content header inside the log text.
 * @param error Receives why the match text does not parse.
 * @param size Size of error.
 * @return False for a match this build does not know.
 */
static bool read_description(NetMatch *match, char **content, char *error, size_t size) {
    char *text = match->described;
    const unsigned long players = text ? strtoul(text, &text, 10) : 0;
    *content = text ? strchr(text, '\n') : nullptr;
    if (*content)
        *(*content)++ = '\0';
    const bool joined = motech_session_match(match->session, &match->info) == MOTECH_OK;
    const bool seats = players >= 2 && players <= NET_PLAYERS_MAX;
    const bool known = joined && seats && *content;
    if (!known || !Com_MatchSpecParse(&match->spec, text + (*text == ' '), error, size))
        return false;
    match->max_players = (uint32_t)players;
    return true;
}

/** Enters the world of the host once the join is complete. */
static bool enter(NetMatch *match) {
    const NetWorld *world = &match->machine.world;
    char error[COM_CONTENT_MESSAGE_BYTES] = "";
    char *content = nullptr;
    MoTechParticipantId seats[NET_LOCAL_SEATS_MAX];
    uint32_t count = 0;
    if (!read_description(match, &content, error, sizeof error)) {
        print(match, "net: the host plays a match this build does not know. %s", error);
        return false;
    }
    for (uint32_t seat = 0; seat < match->local_seats; ++seat)
        if (match->info.seat_participants[seat] != MOTECH_PARTICIPANT_NONE)
            seats[count++] = match->info.seat_participants[seat];
    match->in_world = true; /* a world that fails half way is left too */
    if (!world->enter(world->self, &match->spec, content, match->max_players, match->info.match_seed, seats, count, error,
                      sizeof error)) {
        print(match, "net: %s", error[0] ? error : "the match does not start");
        return false;
    }
    if (match->ahead) {
        const bool reset = motech_rollback_reset(match->ahead, match->info.start_tick) == MOTECH_OK;
        if (!reset || motech_rollback_set_participants(match->ahead, match->info.participants,
                                                       match->info.local_participants) != MOTECH_OK)
            return false;
    }
    match->state = NET_STATE_JOINED;
    match->tick = match->first_tick = match->info.start_tick;
    match->origin = motech_session_clock(match->session);
    send_text(match, 0, TITLE_NAME, nullptr, match->name);
    print(match, "joined with %u player%s", count, count == 1 ? "" : "s");
    return true;
}

static void peer_left(NetMatch *match, const MoTechSessionEvent *event) {
    if (!match->host) {
        end(match, event->reason, event->detail);
        return;
    }
    Guest *guest = &match->guests[event->peer];
    /* A machine that never named itself was no player yet. */
    if (guest->name[0])
        tell_all(match, "%s left: %s", guest->name, Net_ReasonText(event->reason, event->detail));
    *guest = (Guest){0};
}

static void take_events(NetMatch *match) {
    MoTechSessionEvent event;
    while (match->state != NET_STATE_ENDED && motech_session_poll(match->session, &event) == 1) {
        switch (event.kind) {
        case MOTECH_SESSION_EVENT_PARTICIPANT:
            seat_person(match, &event.participant, event.removed != 0);
            break;
        case MOTECH_SESSION_EVENT_JOINED:
            if (!enter(match))
                end(match, MOTECH_SESSION_REASON_QUIT, 0);
            break;
        case MOTECH_SESSION_EVENT_REFUSED:
        case MOTECH_SESSION_EVENT_PEER_LEFT:
            peer_left(match, &event);
            break;
        default:
            break;
        }
    }
}

/** Sends the commands of all seats of a client for one step and moves its prediction. */
static int client_step(NetMatch *match) {
    const NetWorld *world = &match->machine.world;
    MoTechTickTime view = {0};
    if (motech_session_view_time(match->session, 0.0, &view) != MOTECH_OK)
        view = (MoTechTickTime){0};
    const uint64_t tick = match->tick;
    int status = MOTECH_OK;
    for (uint32_t seat = 0; status == MOTECH_OK && seat < match->local_seats; ++seat) {
        const MoTechParticipantId fighter = match->info.seat_participants[seat];
        MoTechMoveCmd command = {0};
        status = world->read_seat(world->self, seat, fighter, tick, &command);
        command.tick = (uint32_t)tick;
        if (status == MOTECH_OK && match->ahead)
            status = motech_rollback_store(match->ahead, fighter, tick, &command);
        if (status == MOTECH_OK)
            status = motech_session_submit(match->session, seat, tick, &command, &view);
    }
    if (status == MOTECH_OK)
        status = motech_session_flush(match->session, tick);
    if (status == MOTECH_OK && match->ahead && motech_rollback_advance(match->ahead) < 0)
        status = MOTECH_ERR_CONTRACT;
    match->tick++;
    return status;
}

/** Corrects the own fighters by the state of the host, or takes it as it is without a prediction. */
static int take_own_state(NetMatch *match, uint64_t *newest) {
    const NetWorld *world = &match->machine.world;
    const MoTechSimOps *sim = world->sim;
    int found = 0;
    for (uint32_t seat = 0; seat < match->local_seats; ++seat) {
        const MoTechParticipantId fighter = match->info.seat_participants[seat];
        alignas(8) uint8_t state[MOTECH_SIM_PARTICIPANT_STATE_MAX_BYTES];
        uint64_t tick = 0;
        if (motech_session_owner_state(match->session, fighter, &tick, state) != MOTECH_OK)
            continue;
        found = 1;
        *newest = tick;
        int status = MOTECH_OK;
        if (match->ahead)
            status = motech_rollback_reconcile(match->ahead, fighter, tick, state, sim->participant_state_bytes);
        else if (match->predicts)
            status = world->correct(world->self, fighter, tick, state);
        else
            status = sim->participant_load(sim->self, fighter, state);
        if (status < 0 && status != MOTECH_ERR_NOT_FOUND)
            return status;
    }
    return found;
}

/** Takes the newest snapshot: its digest, the rate at which they arrive and the picture. */
static int client_show(NetMatch *match, double now) {
    static MoTechEntityView views[MOTECH_ENTITY_MAX];
    const NetWorld *world = &match->machine.world;
    uint64_t newest = 0;
    const int own = take_own_state(match, &newest);
    if (own <= 0)
        return own;
    if (!match->has_newest || newest != match->newest) {
        const int count = motech_session_entities(match->session, &(MoTechTickTime){.tick = newest}, views, MOTECH_ENTITY_MAX);
        if (count < 0)
            return count;
        note_digest(match, true, newest, world->digest_of(views, count));
        match->has_newest = true;
        match->newest = newest;
        match->rate_count++;
    }
    if (now - match->rate_window >= RATE_WINDOW_SECONDS || now < match->rate_window) {
        match->rate = (float)((double)match->rate_count / fmax(now - match->rate_window, RATE_WINDOW_SECONDS));
        match->rate_window = now;
        match->rate_count = 0;
    }
    MoTechTickTime time;
    int status = motech_session_view_time(match->session, 0.0, &time);
    if (status == MOTECH_ERR_NOT_FOUND)
        return MOTECH_OK;
    if (status == MOTECH_OK)
        status = motech_session_entities(match->session, &time, views, MOTECH_ENTITY_MAX);
    return status < 0 ? status : world->show(world->self, &time, views, status);
}

static int client_frame(NetMatch *match) {
    const double now = motech_session_clock(match->session);
    const double hz = motech_tick_rate_hz(match->machine.step_rate);
    const uint64_t due = match->first_tick + (uint64_t)(fmax(now - match->origin, 0.0) * hz);
    int status = MOTECH_OK;
    for (int i = 0; status == MOTECH_OK && i < CATCH_UP_STEPS && match->tick <= due; ++i)
        status = client_step(match);
    return status == MOTECH_OK ? client_show(match, match->machine.clock(match->machine.clock_user)) : status;
}

bool Net_MatchFrame(NetMatch *match) {
    if (match->state == NET_STATE_ENDED)
        return false;
    int status = match->failed ? MOTECH_ERR_CONTRACT : motech_session_pump(match->session);
    if (status == MOTECH_OK && match->host)
        status = pump_local(match);
    take_events(match);
    if (status == MOTECH_OK && match->state == NET_STATE_JOINED)
        status = client_frame(match);
    if (status < 0) {
        print(match, "net: the match stops: %s", motech_status_name(status));
        end(match, MOTECH_SESSION_REASON_TRANSPORT, 0);
    }
    return match->state != NET_STATE_ENDED;
}

/** Hands the commands of the local seats to the host over the loopback, so they are there for this very step. */
static int submit_local(NetMatch *match) {
    LocalSeats *local = &match->local;
    const NetWorld *world = &match->machine.world;
    const MoTechTickTime view = {.tick = match->tick};
    int status = MOTECH_OK;
    if (!local->session)
        return MOTECH_OK;
    for (uint32_t seat = 0; status == MOTECH_OK && seat < match->local_seats; ++seat) {
        MoTechMoveCmd command = {0};
        status = world->read_seat(world->self, seat, match->info.seat_participants[seat], match->tick, &command);
        command.tick = (uint32_t)match->tick;
        if (status == MOTECH_OK)
            status = motech_session_submit(local->session, seat, match->tick, &command, &view);
    }
    if (status == MOTECH_OK)
        status = motech_session_flush(local->session, match->tick);
    if (status == MOTECH_OK) {
        motech_net_loopback_advance(local->network, 1);
        status = motech_session_pump(match->session);
        take_events(match);
    }
    return status;
}

int Net_MatchStep(NetMatch *match) {
    const NetWorld *world = &match->machine.world;
    if (!match->host || match->state == NET_STATE_ENDED || match->failed)
        return MOTECH_ERR_INVALID;
    MoTechMoveCmd commands[MOTECH_PARTICIPANT_MAX];
    uint64_t repeated = 0;
    int status = submit_local(match);
    if (status == MOTECH_OK)
        status = motech_participants_fill(match->drivers, match->tick, commands, &repeated);
    if (status == MOTECH_OK)
        status = world->step(world->self, &(MoTechSimInput){match->tick, match->seated, commands});
    if (status == MOTECH_OK)
        status = motech_session_publish(match->session, match->tick);
    if (status != MOTECH_OK) {
        match->failed = true;
        return status;
    }
    const uint64_t digest = world->digest(world->self);
    uint8_t body[1 + 2 * sizeof(uint64_t)] = {TITLE_DIGEST};
    put_u64(body + 1, match->tick);
    put_u64(body + 1 + sizeof(uint64_t), digest);
    note_digest(match, true, match->tick, digest);
    /* A lost digest leaves one step unchecked. */
    (void)Net_ChannelSend(&match->channel, 0, MOTECH_NET_UNRELIABLE, body, sizeof body);
    match->newest = match->tick++;
    match->has_newest = true;
    return MOTECH_OK;
}

/* ---- reading ---- */

bool Net_MatchHosts(const NetMatch *match) {
    return match->host;
}

static uint32_t count_bits(uint64_t mask) {
    uint32_t count = 0;
    for (; mask; mask &= mask - 1)
        ++count;
    return count;
}

/** The fighters of the match on this machine, none before it entered. */
static uint64_t fighters_of(const NetMatch *match) {
    const NetWorld *world = &match->machine.world;
    return match->in_world ? world->fighters(world->self) | match->seated : 0;
}

void Net_MatchStatus(const NetMatch *match, NetStatus *out) {
    const NetWorld *world = &match->machine.world;
    *out = (NetStatus){
        .state = match->state,
        .tick = match->tick,
        .local_seats = match->local_seats,
        .people = count_bits(match->seated),
        .players = count_bits(fighters_of(match)),
        .max_peers = match->max_peers,
        .max_players = match->max_players,
        .snapshot_rate = match->rate,
        .digest_checks = match->checks,
        .digest_matches = match->matches,
        .reason = match->reason,
        .reason_detail = match->reason_detail,
        .port = match->host ? match->port : 0,
    };
    if (match->in_world)
        out->local_views = world->views(world->self);
    if (match->host)
        out->snapshot_rate = (float)match->snapshot_rate;
    if (match->has_newest) {
        out->digest_tick = match->newest;
        out->digest = match->own[match->newest % DIGESTS].digest;
    }
    if (match->state == NET_STATE_ENDED)
        return;
    for (uint32_t slot = match->host ? 1 : 0; slot <= (match->host ? MOTECH_SESSION_PEERS_MAX : 0u); ++slot) {
        MoTechNetPeerStats stats = {.table = NET_TABLE(MoTechNetPeerStats)};
        const bool own_seats = match->host && match->local.session && slot == match->info.peer;
        if (own_seats ||
            motech_session_peer_stats(match->session, slot, &stats) != MOTECH_OK)
            continue;
        NetPeer *peer = &out->peers[out->peer_count++];
        *peer = (NetPeer){.slot = slot, .ping_ms = stats.rtt_ms, .loss = stats.packet_loss};
        memcpy(peer->name, match->guests[slot].name, sizeof peer->name);
        if (!peer->name[0])
            Com_Text(peer->name, sizeof peer->name, "%s", match->host ? "joining" : "host");
    }
}

int Net_MatchPlayers(const NetMatch *match, NetPlayer out[NET_PLAYERS_MAX]) {
    const uint64_t fighters = fighters_of(match);
    int count = 0;
    for (uint32_t id = 0; id < MOTECH_PARTICIPANT_MAX && count < NET_PLAYERS_MAX; ++id) {
        const uint64_t bit = UINT64_C(1) << id;
        if ((fighters & bit) == 0)
            continue;
        NetPlayer *player = &out[count++];
        *player = (NetPlayer){.fighter = (MoTechParticipantId)id, .controller = MOTECH_CONTROLLER_BOT_AI,
                              .peer = MOTECH_PEER_SLOT_NONE};
        if ((match->seated & bit) == 0) {
            Com_Text(player->name, sizeof player->name, "Bot %u", (unsigned)id + 1);
            continue;
        }
        const MoTechParticipant *record = &match->people[id];
        const bool seated_here = !match->host || match->local.session;
        const bool here = record->peer == match->info.peer && seated_here;
        const char *name = here ? match->name : match->guests[record->peer % (MOTECH_SESSION_PEERS_MAX + 1)].name;
        player->controller = here ? MOTECH_CONTROLLER_LOCAL_HUMAN : MOTECH_CONTROLLER_REMOTE_NET;
        player->peer = record->peer;
        player->seat = record->seat;
        player->local = here;
        const char *shown = name[0] ? name : "joining";
        if (record->seat == 0)
            Com_Text(player->name, sizeof player->name, "%s", shown);
        else if (snprintf(player->name, sizeof player->name, "%s %u", shown, record->seat + 1u) < 0)
            player->name[0] = '\0'; /* a long name is cut here on purpose, so only a failed format is one */
    }
    return count;
}

/* ---- commands of a player ---- */

bool Net_MatchKick(NetMatch *match, uint32_t peer, char *error, size_t size) {
    if (!match->host)
        return refuse(error, size, "only the host sends a player away");
    if (match->local.session && peer == match->info.peer)
        return refuse(error, size, "that is this machine");
    if (motech_session_drop(match->session, peer, MOTECH_SESSION_REASON_KICKED) != MOTECH_OK)
        return refuse(error, size, "no machine %u is in the match", peer);
    take_events(match);
    return true;
}

bool Net_MatchSay(NetMatch *match, const char *text, char *error, size_t size) {
    char clean[NET_TEXT_BYTES];
    if (copy_text(clean, sizeof clean, text, strlen(text)) == 0)
        return refuse(error, size, "there is nothing to say");
    if (match->host)
        tell_all(match, "%s: %s", match->name, clean);
    else if (match->state != NET_STATE_JOINED)
        return refuse(error, size, "the match is not joined yet");
    else
        send_text(match, 0, TITLE_CHAT, nullptr, clean);
    return true;
}
