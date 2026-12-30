/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module One network match on one machine: a listen host, a host without seats, or a machine that joined.
 *
 * Three limits stay apart. max_peers counts the remote machines that may join. max_players counts the fighters of the match,
 * people and bots. local_seats counts the people on this machine. A machine claims all its seats in one handshake, sends one
 * command for each seat and step over one encrypted connection, and draws a view for its own seats alone.
 *
 * Every fighter exists from the start, driven by a bot. A person who joins takes a fighter over and a bot takes it back
 * when the person leaves, so a machine may come and go at any time.
 *
 * The match reads and writes the game only through a NetWorld, so the game, the headless server and a test share this code.
 */
#ifndef NET_MATCH_H
#define NET_MATCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "motech/net.h"
#include "motech/participant.h"
#include "motech/session.h"
#include "motech/sim.h"
#include "motech/tick.h"
#include "qcommon/com_matchspec.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    NET_LOCAL_SEATS_MAX = COM_SEAT_LOCAL_MAX,      /* the people of one machine */
    NET_PEERS_MAX = MOTECH_SESSION_PEERS_MAX - 1,  /* the seats of a listen host take one slot of the session */
    NET_PLAYERS_MAX = COM_SEAT_MAX,                /* the fighters of a match */
    NET_NAME_BYTES = MOTECH_SESSION_NAME_BYTES,
    NET_TEXT_BYTES = 200,                          /* one chat text with its end */
    NET_ERROR_BYTES = 160
};
_Static_assert(COM_SEAT_LOCAL_MAX <= MOTECH_PEER_SEATS_MAX, "a session seats every person of a machine");

/** What a match asks of the game. The members marked host or client are called on that side alone, all others on both. */
typedef struct NetWorld {
    void *self;
    const MoTechSimOps *sim;
    const MoTechReplicationOps *replication; /* its log slots are not used */
    /** Host: starts the match with this many fighters, all bots, and this many local views. */
    bool (*start)(void *self, const Com_MatchSpec *spec, uint32_t players, uint32_t views, uint64_t seed, char *error,
                  size_t size);
    /** Client: checks the content header of the host, then enters its match with a view for each named fighter. */
    bool (*enter)(void *self, const Com_MatchSpec *spec, const char *content, uint32_t players, uint64_t seed,
                  const MoTechParticipantId *seats, uint32_t views, char *error, size_t size);
    /** Ends the match on this machine. */
    void (*leave)(void *self);
    /** Host, optional: the content header a joining machine is compared with (qcommon/com_content.h), or nullptr after an
     * error. It stays valid until the next call. */
    const char *(*content)(void *self, char *error, size_t size);
    /** Host: a person takes a fighter over from its bot, or gives it back. */
    void (*drive)(void *self, MoTechParticipantId fighter, bool person);
    /** Reads the input of a local seat for its fighter. */
    int (*read_seat)(void *self, uint32_t seat, MoTechParticipantId fighter, uint64_t tick, MoTechMoveCmd *out);
    /** Host: steps the world once. The mask names the fighters that people drive. */
    int (*step)(void *self, const MoTechSimInput *input);
    /** Client: shows the world of the host at a time a little in the past. */
    int (*show)(void *self, const MoTechTickTime *time, const MoTechEntityView *views, int count);
    /** Client, optional: takes the state of the host for an own fighter after a step, for a world that moves its fighters
     * ahead by itself. Without it the match runs step_move ahead and corrects through participant_load. */
    int (*correct)(void *self, MoTechParticipantId fighter, uint64_t tick, const void *state);
    /** The fighters in the match, one bit each. */
    uint64_t (*fighters)(void *self);
    /** The views this machine draws. */
    uint32_t (*views)(void *self);
    /** Host: the digest of the world. */
    uint64_t (*digest)(void *self);
    /** Client: the digest of the same records as received, of the older state of each view. */
    uint64_t (*digest_of)(const MoTechEntityView *views, int count);
} NetWorld;

/** What every match of a machine shares. */
typedef struct NetMachine {
    NetWorld world;
    double (*clock)(void *user); /* monotonic seconds */
    void *clock_user;
    void (*print)(void *user, const char *line); /* a line for the console */
    void *print_user;
    MoTechTickRate step_rate; /* world steps a second */
    uint8_t pack_digest[MOTECH_SESSION_DIGEST_BYTES];
    uint8_t title_digest[MOTECH_SESSION_DIGEST_BYTES];
} NetMachine;

/** How to host. */
typedef struct NetHostOptions {
    Com_MatchSpec spec; /* its people, bots and views are set from the numbers below */
    uint64_t seed;
    const char *name;
    const char *passphrase; /* empty lets anyone in. Every packet is encrypted in both cases */
    uint16_t port;
    bool local_only;        /* take machines of the local network alone */
    uint32_t local_seats;   /* 0 to NET_LOCAL_SEATS_MAX */
    uint32_t max_peers;     /* 1 to NET_PEERS_MAX */
    uint32_t max_players;   /* 2 to NET_PLAYERS_MAX and at least local_seats */
    uint32_t snapshot_rate; /* snapshots a second, 1 to the step rate */
} NetHostOptions;

/** How to join. */
typedef struct NetJoinOptions {
    MoTechNetAddress address;
    const char *name;
    const char *passphrase;
    uint32_t local_seats; /* 1 to NET_LOCAL_SEATS_MAX */
    bool predict;         /* move the own fighters ahead of the host */
} NetJoinOptions;

/** The states of a match. */
typedef enum NetState {
    NET_STATE_HOSTING,
    NET_STATE_CONNECTING,
    NET_STATE_JOINED,
    NET_STATE_ENDED /* the host refused or closed it, or the connection broke */
} NetState;

/** One machine in the match. */
typedef struct NetPeer {
    uint32_t slot;
    char name[NET_NAME_BYTES];
    float ping_ms;
    float loss; /* 0 to 1 */
} NetPeer;

/** The facts of a match for net_status. */
typedef struct NetStatus {
    NetState state;
    uint64_t tick;          /* host: the next step. Client: the next command */
    uint32_t local_seats;
    uint32_t local_views;
    uint32_t people;
    uint32_t players;       /* people and bots */
    uint32_t max_peers;     /* 0 on a client, which is not told */
    uint32_t max_players;
    float snapshot_rate;    /* host: as set. Client: as received over the last second */
    uint64_t digest_tick;   /* the newest step whose records this machine holds whole */
    uint64_t digest;        /* World_SnapshotDigest of that step */
    uint64_t digest_checks; /* client: steps compared with the digest of the host */
    uint64_t digest_matches;
    uint32_t reason;        /* MoTechSessionReason once ended */
    uint32_t reason_detail;
    uint16_t port;          /* host: the bound port */
    uint32_t peer_count;
    NetPeer peers[MOTECH_SESSION_PEERS_MAX]; /* host: the remote machines. Client: the host */
} NetStatus;

/** One fighter for net_players. */
typedef struct NetPlayer {
    uint32_t controller; /* MoTechControllerKind */
    uint32_t peer;       /* MOTECH_PEER_SLOT_NONE for a bot */
    uint32_t seat;
    MoTechParticipantId fighter;
    bool local;
    char name[NET_NAME_BYTES + 4];
} NetPlayer;

typedef struct NetMatch NetMatch;

/**
 * Opens a match for others to join and seats the people of this machine.
 * @param machine What the match shares with others, copied.
 * @param options The options.
 * @param out Receives the match.
 * @param error Receives why it was refused.
 * @param size Bytes of error, at least 1.
 * @return True when the match runs. A refusal leaves nothing open.
 */
[[nodiscard]] bool Net_MatchHost(const NetMachine *machine, const NetHostOptions *options, NetMatch **out, char *error,
                                 size_t size);

/**
 * Starts to join a match. Net_MatchFrame reports the outcome.
 * @param machine What the match shares with others, copied.
 * @param options The options.
 * @param out Receives the match.
 * @param error Receives why it was refused.
 * @param size Bytes of error, at least 1.
 * @return True when the connection is on its way.
 */
[[nodiscard]] bool Net_MatchJoin(const NetMachine *machine, const NetJoinOptions *options, NetMatch **out, char *error,
                                 size_t size);

/**
 * Ends a match: tells the other machines, closes the connection and leaves the world.
 * @param match The match, or nullptr.
 */
void Net_MatchEnd(NetMatch *match);

/**
 * Reads the network and prints what happened. A machine that joined also sends its due commands and shows the world. Call it
 * once for each frame, before the world steps.
 * @param match The match.
 * @return False once the match has ended.
 */
[[nodiscard]] bool Net_MatchFrame(NetMatch *match);

/**
 * Steps a host once: reads its seats, collects the commands of all machines, steps the world and publishes it.
 * @param match A match this machine hosts.
 * @return MOTECH_OK, or the failure of the world or the session, which ends the match.
 */
[[nodiscard]] int Net_MatchStep(NetMatch *match);

/** Tells whether this machine hosts the match. */
[[nodiscard]] bool Net_MatchHosts(const NetMatch *match);

/** Writes the facts of a match. */
void Net_MatchStatus(const NetMatch *match, NetStatus *out);

/**
 * Lists the fighters in rising order.
 * @param match The match.
 * @param out Receives up to NET_PLAYERS_MAX rows.
 * @return The rows.
 */
[[nodiscard]] int Net_MatchPlayers(const NetMatch *match, NetPlayer out[NET_PLAYERS_MAX]);

/**
 * Sends a machine away. The fighters of its people go back to bots.
 * @param match A match this machine hosts.
 * @param peer The slot of the machine.
 * @param error Receives why it was refused.
 * @param size Bytes of error.
 * @return True when it left.
 */
[[nodiscard]] bool Net_MatchKick(NetMatch *match, uint32_t peer, char *error, size_t size);

/**
 * Says a text to everyone. The host prints and passes it on, so all machines see all texts in one order.
 * @param match The match.
 * @param text The text. Control characters are left out and a long one is cut.
 * @param error Receives why it was refused.
 * @param size Bytes of error.
 * @return True when it was sent.
 */
[[nodiscard]] bool Net_MatchSay(NetMatch *match, const char *text, char *error, size_t size);

/**
 * Says why a match ended or a join was refused, in words for a player.
 * @param reason A MoTechSessionReason.
 * @param detail The detail of the event, a MoTechNetReason for a broken connection.
 * @return The text.
 */
[[nodiscard]] const char *Net_ReasonText(uint32_t reason, uint32_t detail);

#ifdef __cplusplus
}
#endif

#endif
