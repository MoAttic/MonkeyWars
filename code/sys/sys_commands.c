/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys_commands.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "assets/pack_manifest.h"
#include "motech/net.h"
#include "net/net_service.h"
#include "qcommon/com_opaque.h"
#include "qcommon/com_seat.h"
#include "sys_cvars.h"
#include "sys_frame.h"
#include "sys_options.h"
#include "sys_public.h"

static_assert(SYS_DEMO_ARGS == COM_MATCH_DEMO_ARGS, "+demo takes the words the demo command takes");

enum { LINE = 256 };

static Com_MatchConsole match_console;
static Com_AwardConsole award_console;
static SysCheatOps cheat_ops;
static const SysPackOps *pack_ops;
static SysViewFn step_view, show_slot;
static void *view_context;
static bool commands_live;
static MoTechCvarRegistry *engine_cvars; /* of the engine whose console holds the commands */

[[gnu::format(printf, 2, 3)]] static void say(MoTechConsole *console, const char *format, ...);

/**
 * Prints one formatted line on the console.
 *
 * @param console Console that ran the command.
 * @param format printf format.
 */
static void say(MoTechConsole *console, const char *format, ...) {
    char line[LINE];
    va_list args;
    va_start(args, format);
    const int length = vsnprintf(line, sizeof line, format, args);
    va_end(args);
    if (length < 0)
        return;
    motech_console_print(console, line);
}

/**
 * The quit command: ends the frame loop after the current frame, so the run unwinds and saves the config.
 *
 * @param console Console that ran it.
 * @param user Unused.
 * @param argc Argument count.
 * @param argv Arguments.
 */
static void quit_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)user;
    (void)argv;
    if (argc != 1) {
        say(console, "usage: quit");
        return;
    }
    Sys_FrameRequestQuit();
}

/**
 * Hands a view command to the game and prints its refusal.
 *
 * @param console Console that ran the command.
 * @param name Name of the command.
 * @param pass The game's call, or nullptr with no game.
 * @param value What the call takes.
 */
static void pass_view(MoTechConsole *console, const char *name, SysViewFn pass, int value) {
    char error[LINE] = "";
    if (!pass)
        say(console, "%s: no game is running", name);
    else if (!pass(view_context, value, error, sizeof error))
        say(console, "%s: %s", name, error[0] ? error : "the game refused");
}

/**
 * The view_next and view_prev commands: the camera of a bot match goes to the next or the previous bot.
 *
 * @param console Console that ran it.
 * @param user The bots to go on, an int.
 * @param argc Argument count.
 * @param argv Arguments.
 */
static void view_step_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    const int *steps = user;
    if (argc != 1) {
        say(console, "usage: %s", argv[0]);
        return;
    }
    pass_view(console, argv[0], step_view, *steps);
}

/**
 * The view_slot command: the camera of a bot match goes to the bot of a player slot.
 *
 * @param console Console that ran it.
 * @param user Unused.
 * @param argc Argument count.
 * @param argv Arguments.
 */
static void view_slot_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)user;
    int slot = 0;
    if (argc != 2 || !Com_MatchParseInt(argv[1], 1, COM_SEAT_MAX, &slot)) {
        say(console, "usage: view_slot <1-%d>", COM_SEAT_MAX);
        return;
    }
    pass_view(console, argv[0], show_slot, slot - 1);
}

/**
 * The dynamic_light command: switches all dynamic light between the light of the original and ours.
 *
 * @param console Console that ran it.
 * @param user Unused.
 * @param argc Argument count.
 * @param argv Unused.
 */
static void dynamic_light_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)user;
    (void)argv;
    if (argc != 1) {
        say(console, "usage: dynamic_light");
        return;
    }
    const MoTechCvar *level = motech_cvar_find(engine_cvars, SYS_LIGHTING_CVARS[0]);
    const bool dynamic = level && level->integer == 0;
    const int status = level ? Sys_LightingSet(engine_cvars, dynamic) : MOTECH_ERR_NOT_FOUND;
    if (status != MOTECH_OK)
        say(console, "dynamic_light: the settings refused: %s", motech_status_name(status));
    else
        say(console, "dynamic light %s", dynamic ? "on" : "off");
}

/**
 * The content command: prints the versions of this build and the digests of every mounted pack, which are what a server
 * and a recorded match compare.
 *
 * @param console Console that ran it.
 * @param user Unused.
 * @param argc Argument count.
 * @param argv Unused.
 */
static void content_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)user;
    (void)argv;
    if (argc != 1) {
        say(console, "usage: content");
        return;
    }
    Com_ContentManifest content;
    char why[LINE] = "";
    if (Pack_ContentManifest(&content, why, sizeof why) != MOTECH_OK) {
        say(console, "content: %s", why);
        return;
    }
    say(console, "engine_version %s, net_protocol %u, sim_abi %.16s", content.engine_version,
        (unsigned)content.net_protocol, content.sim_abi);
    for (size_t i = 0; i < content.pack_count; ++i) {
        const Com_ContentPack *pack = &content.packs[i];
        say(console, "%s %s: gameplay %.16s, cosmetic %.16s", Com_ContentKindName(pack->kind), pack->id, pack->gameplay,
            pack->cosmetic);
    }
    Com_ContentFree(&content);
}

/**
 * Prints the state of one cheat.
 *
 * @param console Console that ran the command.
 * @param index Cheat number.
 */
static void describe(MoTechConsole *console, int index) {
    if (cheat_ops.locked(index))
        say(console, "cheat %d: %s, locked until %d unlocks (have %d)", index, cheat_ops.is_on(index) ? "on" : "off",
            cheat_ops.need(index), cheat_ops.total());
    else
        say(console, "cheat %d: %s", index, cheat_ops.is_on(index) ? "on" : "off");
}

/**
 * Sets a cheat to want (1 on, 0 off, -1 flip) and reports. A locked cheat is left alone and said so.
 *
 * @param console Console that ran the command.
 * @param index Cheat number.
 * @param want 1 on, 0 off, -1 flip.
 */
static void apply(MoTechConsole *console, int index, int want) {
    if (cheat_ops.locked(index)) {
        say(console, "cheat %d: locked until %d unlocks (have %d)", index, cheat_ops.need(index), cheat_ops.total());
        return;
    }
    cheat_ops.set(index, want < 0 ? !cheat_ops.is_on(index) : want);
    describe(console, index);
}

/**
 * Switches one cheat or all of them on, off or over.
 *
 * @param console Console that ran the command.
 * @param verb on, off or toggle.
 * @param argc Argument count with the command name.
 * @param argv Arguments with the command name first.
 */
static void cheat_switch(MoTechConsole *console, const char *verb, int argc, const char *const *argv) {
    const int want = verb[0] == 'o' ? verb[1] == 'n' : -1;
    int which = -1;
    bool usage = argc != 3;
    if (!usage && strcmp(argv[2], "all") != 0)
        usage = !Com_MatchParseInt(argv[2], 0, cheat_ops.count - 1, &which);
    if (usage) {
        say(console, "usage: cheat %s <0-%d|all>", verb, cheat_ops.count - 1);
        return;
    }
    if (which >= 0) {
        apply(console, which, want);
        return;
    }
    for (int i = 0; i < cheat_ops.count; ++i)
        if (!cheat_ops.locked(i))
            apply(console, i, want);
        else if (want == 0 && cheat_ops.is_on(i))
            apply(console, i, 0); /* reports the lock: the game keeps a locked cheat as it is */
}

/**
 * The cheat command: list, on, off, toggle and unlock over the cartridge cheats.
 *
 * @param console Console that ran it.
 * @param user Unused.
 * @param argc Argument count with the command name.
 * @param argv Arguments with the command name first.
 */
static void cheat_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)user;
    const char *verb = argc > 1 ? argv[1] : "list";
    const bool takes_no_more = !strcmp(verb, "list") || !strcmp(verb, "unlock");
    if (argc > 2 && takes_no_more) {
        say(console, "usage: cheat %s", verb);
        return;
    }
    if (!strcmp(verb, "list")) {
        for (int i = 0; i < cheat_ops.count; ++i)
            describe(console, i);
        say(console, "%d cheats, %d unlocks earned", cheat_ops.count, cheat_ops.total());
        return;
    }
    if (!strcmp(verb, "unlock")) {
        cheat_ops.unlock_all();
        say(console, "all cheats unlocked");
        return;
    }
    if (!strcmp(verb, "on") || !strcmp(verb, "off") || !strcmp(verb, "toggle")) {
        cheat_switch(console, verb, argc, argv);
        return;
    }
    say(console, "usage: cheat <list|on|off|toggle|unlock> [n|all]");
}

/* ---- the net commands: the whole network play, with no menu ---- */

static NetService *net_service; /* lent by the program */

/** Room for a digest as 16 hex digits and its end. */
enum { NET_WORDS_MAX = 5 };

/**
 * Prints why a net command was refused.
 *
 * @param console Console that ran the command.
 * @param name Name of the command.
 * @param error The reason, or an empty text.
 */
static void net_refused(MoTechConsole *console, const char *name, const char *error) {
    say(console, "%s: %s", name, error[0] ? error : "refused");
}

/**
 * Gives the match of the program and says so when there is none.
 *
 * @param console Console that ran the command.
 * @param name Name of the command.
 * @return The match, or nullptr after the line.
 */
static NetMatch *net_match(MoTechConsole *console, const char *name) {
    NetMatch *match = net_service ? Net_ServiceMatch(net_service) : nullptr;
    if (!match)
        say(console, "%s: no network match is running", name);
    return match;
}

/**
 * Reads a cvar that Sys_CvarsRegister made as a whole number.
 *
 * @param name Cvar name.
 * @return The number.
 */
static uint32_t net_setting(const char *name) {
    int value = 0;
    /* The registration above refuses to run without the cvar, and its check keeps the number in range. */
    if (Sys_CvarInt(engine_cvars, name, &value) != MOTECH_OK)
        return 0;
    return (uint32_t)value;
}

/**
 * Reads the numbers after the map of net_host over their defaults.
 *
 * @param argc Argument count with the command name.
 * @param argv Arguments.
 * @param options Holds the defaults and receives the numbers.
 * @return True when every number is in its range.
 */
static bool net_host_numbers(int argc, const char *const *argv, NetHostOptions *options) {
    const struct {
        int lowest, highest;
        uint32_t *out;
    } rows[] = {{0, NET_LOCAL_SEATS_MAX, &options->local_seats},
                {1, NET_PEERS_MAX, &options->max_peers},
                {2, NET_PLAYERS_MAX, &options->max_players}};
    for (int i = 0; i + 3 < argc; ++i) {
        int value = 0;
        if (!Com_MatchParseInt(argv[i + 3], rows[i].lowest, rows[i].highest, &value))
            return false;
        *rows[i].out = (uint32_t)value;
    }
    return true;
}

/**
 * The net_host command: starts a match that other machines may join, on the pending match spec and the given arena.
 *
 * @param console Console that ran it.
 * @param user Unused.
 * @param argc Argument count.
 * @param argv Arguments: [port] [map] [local_seats] [max_peers] [max_players].
 */
static void net_host_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)user;
    if (!net_service) {
        net_refused(console, argv[0], "no game is running");
        return;
    }
    int port = (int)net_setting(SYS_CVAR_NET_PORT);
    NetHostOptions options = {
        .spec = match_console.spec,
        .seed = Sys_Nanoseconds(),
        .name = Sys_CvarText(engine_cvars, SYS_CVAR_NET_NAME),
        .local_only = strcmp(Sys_CvarText(engine_cvars, SYS_CVAR_NET_SCOPE), "direct") != 0,
        .local_seats = 1,
        .max_peers = net_setting(SYS_CVAR_NET_MAX_PEERS),
        .max_players = net_setting(SYS_CVAR_NET_MAX_PLAYERS),
        .snapshot_rate = net_setting(SYS_CVAR_NET_RATE),
    };
    bool usage = argc > NET_WORDS_MAX + 1;
    if (!usage && argc > 1)
        usage = !Com_MatchParseInt(argv[1], 1, UINT16_MAX, &port);
    if (usage || !net_host_numbers(argc, argv, &options)) {
        say(console, "usage: net_host [port] [map] [local_seats 0-%d] [max_peers 1-%d] [max_players 2-%d]", NET_LOCAL_SEATS_MAX,
            NET_PEERS_MAX, NET_PLAYERS_MAX);
        return;
    }
    if (argc > 2) {
        options.spec.map = Com_MatchLevelFind(argv[2]);
        if (options.spec.map < 0) {
            say(console, "net_host: no arena is named %s", argv[2]);
            return;
        }
    }
    options.port = (uint16_t)port;
    char error[NET_ERROR_BYTES] = "";
    if (!Net_ServiceHost(net_service, &options, error, sizeof error)) {
        net_refused(console, argv[0], error);
        return;
    }
    say(console, "hosting on port %d: %u local seats, up to %u other machines, %u players", port, options.local_seats,
        options.max_peers, options.max_players);
}

/**
 * The net_connect command: joins a match with the players of this machine.
 *
 * @param console Console that ran it.
 * @param user Unused.
 * @param argc Argument count.
 * @param argv Arguments: <addr[:port]> [local_seats] [passphrase].
 */
static void net_connect_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)user;
    if (!net_service) {
        net_refused(console, argv[0], "no game is running");
        return;
    }
    int seats = 1;
    NetJoinOptions options = {
        .name = Sys_CvarText(engine_cvars, SYS_CVAR_NET_NAME),
        .passphrase = argc > 3 ? argv[3] : "",
        .predict = net_setting(SYS_CVAR_NET_PREDICT) != 0,
    };
    bool usage = argc < 2 || argc > 4;
    if (!usage && argc > 2)
        usage = !Com_MatchParseInt(argv[2], 1, NET_LOCAL_SEATS_MAX, &seats);
    if (usage ||
        motech_net_address_parse(argv[1], (uint16_t)net_setting(SYS_CVAR_NET_PORT), &options.address) != MOTECH_OK) {
        say(console, "usage: net_connect <addr[:port]> [local_seats 1-%d] [passphrase], with a numeric address such as 192.0.2.1:27960",
            NET_LOCAL_SEATS_MAX);
        return;
    }
    options.local_seats = (uint32_t)seats;
    char error[NET_ERROR_BYTES] = "";
    if (!Net_ServiceJoin(net_service, &options, error, sizeof error))
        net_refused(console, argv[0], error);
    else
        say(console, "connecting to %s with %d player%s", argv[1], seats, seats == 1 ? "" : "s");
}

/**
 * The net_disconnect command: leaves the match, or closes it for everyone on its host.
 *
 * @param console Console that ran it.
 * @param user Unused.
 * @param argc Argument count.
 * @param argv Arguments.
 */
static void net_disconnect_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)user;
    if (argc != 1) {
        say(console, "usage: net_disconnect");
        return;
    }
    if (net_match(console, argv[0]) && Net_ServiceLeave(net_service))
        say(console, "left the match");
}

/**
 * The net_passphrase command: sets what others must type to join the next match hosted here.
 *
 * @param console Console that ran it.
 * @param user Unused.
 * @param argc Argument count.
 * @param argv Arguments: [passphrase].
 */
static void net_passphrase_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)user;
    if (argc > 2 || !net_service || !Net_ServicePassphrase(net_service, argc > 1 ? argv[1] : ""))
        say(console, "usage: net_passphrase [%u to %u characters], with none anyone may join", MOTECH_NET_PASSPHRASE_MIN_BYTES,
            MOTECH_NET_PASSPHRASE_MAX_BYTES);
    else
        say(console, "%s", argc > 1 ? "the next match asks for the passphrase" : "the next match is open to anyone");
}

/**
 * The net_status command: the role, the state, the step, the seats, the link of every machine and the digest of the world.
 *
 * @param console Console that ran it.
 * @param user Unused.
 * @param argc Argument count.
 * @param argv Arguments.
 */
static void net_status_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)user;
    static const char *const states[] = {[NET_STATE_HOSTING] = "hosting", [NET_STATE_CONNECTING] = "connecting",
                                         [NET_STATE_JOINED] = "joined", [NET_STATE_ENDED] = "ended"};
    if (argc != 1) {
        say(console, "usage: net_status");
        return;
    }
    const NetMatch *match = net_match(console, argv[0]);
    if (!match)
        return;
    NetStatus status;
    Net_MatchStatus(match, &status);
    say(console, "%s, step %llu, local seats %u, local views %u", states[status.state], (unsigned long long)status.tick,
        status.local_seats, status.local_views);
    say(console, "players %u of %u, people %u, snapshots %.0f a second", status.players, status.max_players, status.people,
        (double)status.snapshot_rate);
    if (status.max_peers)
        say(console, "port %u, other machines %u of %u", status.port, status.peer_count, status.max_peers);
    for (uint32_t i = 0; i < status.peer_count; ++i)
        say(console, "peer %u %s: ping %.0f ms, loss %.1f percent", status.peers[i].slot, status.peers[i].name,
            (double)status.peers[i].ping_ms, 100.0 * (double)status.peers[i].loss);
    say(console, "digest %016llx at step %llu", (unsigned long long)status.digest, (unsigned long long)status.digest_tick);
    if (status.digest_checks)
        say(console, "digests equal to the host: %llu of %llu", (unsigned long long)status.digest_matches,
            (unsigned long long)status.digest_checks);
}

/**
 * The net_players command: every fighter with who drives it.
 *
 * @param console Console that ran it.
 * @param user Unused.
 * @param argc Argument count.
 * @param argv Arguments.
 */
static void net_players_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)user;
    if (argc != 1) {
        say(console, "usage: net_players");
        return;
    }
    const NetMatch *match = net_match(console, argv[0]);
    if (!match)
        return;
    NetPlayer players[NET_PLAYERS_MAX];
    const int count = Net_MatchPlayers(match, players);
    for (int i = 0; i < count; ++i) {
        const NetPlayer *player = &players[i];
        if (player->controller == MOTECH_CONTROLLER_BOT_AI)
            say(console, "slot %u: %s, bot", player->fighter, player->name);
        else
            say(console, "slot %u: %s, %s, peer %u seat %u", player->fighter, player->name, player->local ? "local" : "remote",
                player->peer, player->seat);
    }
}

/**
 * The net_kick command: the host sends a machine away, named by one of its players or by its peer number.
 *
 * @param console Console that ran it.
 * @param user Unused.
 * @param argc Argument count.
 * @param argv Arguments: <slot|peer>, such as 5 or peer2.
 */
static void net_kick_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)user;
    int number = -1;
    const bool by_peer = argc == 2 && !strncmp(argv[1], "peer", 4);
    const size_t digits = by_peer ? 4 : 0;
    const int most = by_peer ? MOTECH_SESSION_PEERS_MAX : NET_PLAYERS_MAX - 1;
    if (argc != 2 || !Com_MatchParseInt(argv[1] + digits, 0, most, &number)) {
        say(console, "usage: net_kick <slot of net_players | peer and its number, such as peer2>");
        return;
    }
    NetMatch *match = net_match(console, argv[0]);
    if (!match)
        return;
    uint32_t peer = by_peer ? (uint32_t)number : MOTECH_PEER_SLOT_NONE;
    if (!by_peer) {
        NetPlayer players[NET_PLAYERS_MAX];
        const int count = Net_MatchPlayers(match, players);
        for (int i = 0; i < count; ++i)
            if (players[i].fighter == number)
                peer = players[i].peer;
        if (peer == MOTECH_PEER_SLOT_NONE) {
            say(console, "net_kick: nobody plays in slot %d", number);
            return;
        }
    }
    char error[NET_ERROR_BYTES] = "";
    if (!Net_MatchKick(match, peer, error, sizeof error))
        net_refused(console, argv[0], error);
}

/**
 * The say command: a text to everyone in the match.
 *
 * @param console Console that ran it.
 * @param user Unused.
 * @param argc Argument count.
 * @param argv The words of the text.
 */
static void say_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)user;
    char text[NET_TEXT_BYTES] = "";
    size_t length = 0;
    if (argc < 2) {
        say(console, "usage: say <text>");
        return;
    }
    for (int i = 1; i < argc && length < sizeof text; ++i) {
        const int added = snprintf(text + length, sizeof text - length, "%s%s", i > 1 ? " " : "", argv[i]);
        if (added < 0)
            break;
        length += (size_t)added;
    }
    NetMatch *match = net_match(console, argv[0]);
    char error[NET_ERROR_BYTES] = "";
    if (match && !Net_MatchSay(match, text, error, sizeof error))
        net_refused(console, argv[0], error);
}

/** Prints every pack with its id, its title and the counts of its three parts. */
static void pack_list(MoTechConsole *console) {
    const size_t count = pack_ops->count();
    if (count == 0)
        say(console, "pack: no packs installed");
    for (size_t i = 0; i < count; ++i) {
        const Pack_Additive *pack = pack_ops->at(i);
        say(console, "%s  %s  %zu characters, %zu weapons, %zu levels%s", pack->id, pack->title,
            Pack_PartCount(pack, PACK_PART_CHARACTERS), Pack_PartCount(pack, PACK_PART_WEAPONS),
            Pack_PartCount(pack, PACK_PART_LEVELS), pack->off ? "  (off)" : "");
    }
}

/**
 * Finds the pack a command names and says why it cannot be opened.
 *
 * @param console Console that ran the command.
 * @param id The id, exact.
 * @return The pack, nullptr for one that is unknown or off.
 */
static const Pack_Additive *pack_named(MoTechConsole *console, const char *id) {
    for (size_t i = 0; i < pack_ops->count(); ++i) {
        const Pack_Additive *pack = pack_ops->at(i);
        if (strcmp(pack->id, id) != 0)
            continue;
        if (!pack->off)
            return pack;
        say(console, "pack: %s is off. Turn it on in Content Options", pack->id);
        return nullptr;
    }
    say(console, "pack: no pack \"%s\". Type pack for the list", id);
    return nullptr;
}

/**
 * Finds the part a command names, the first one for none, and says why the pack cannot open on it.
 *
 * @param console Console that ran the command.
 * @param pack The pack.
 * @param word The word of the part, nullptr for none.
 * @param part Receives the part, PACK_PART_COUNT for none.
 * @return False after a refusal.
 */
static bool pack_part(MoTechConsole *console, const Pack_Additive *pack, const char *word,
                      Pack_Part *part) {
    *part = PACK_PART_COUNT;
    if (!word) {
        if (Pack_HasShowcase(pack))
            return true;
        say(console, "pack: %s has nothing to show", pack->id);
        return false;
    }
    for (int i = 0; i < PACK_PART_COUNT; ++i)
        if (!strcmp(word, Pack_PartName((Pack_Part)i)))
            *part = (Pack_Part)i;
    if (*part == PACK_PART_COUNT) {
        say(console, "pack: \"%s\" is not characters, weapons or levels", word);
        return false;
    }
    if (Pack_PartCount(pack, *part) == 0) {
        say(console, "pack: %s has no %s", pack->id, Pack_PartName(*part));
        return false;
    }
    return true;
}

/**
 * Opens the showcase of a pack on the part and the entry a command names.
 *
 * @param console Console that ran the command.
 * @param argc Argument count, at least 2.
 * @param argv Arguments: <id> [characters|weapons|levels] [entry].
 */
static void pack_show(MoTechConsole *console, int argc, const char *const *argv) {
    static const char *const one[PACK_PART_COUNT] = {"character", "weapon", "level"};
    const Pack_Additive *pack = pack_named(console, argv[1]);
    Pack_Part part = PACK_PART_COUNT;
    if (!pack || !pack_part(console, pack, argc > 2 ? argv[2] : nullptr, &part))
        return;
    const char *entry = argc > 3 ? argv[3] : nullptr;
    if (entry && part < PACK_PART_COUNT && Pack_PartFind(pack, part, entry) < 0) {
        say(console, "pack: %s has no %s \"%s\"", pack->id, one[part], entry);
        return;
    }
    if (!pack_ops->at_menu()) {
        say(console, "pack: go to the main menu first");
        return;
    }
    const int status = pack_ops->open(pack->id, part, entry);
    if (status != MOTECH_OK)
        say(console, "pack: the screen did not open: %s", motech_status_name(status));
}

/**
 * The pack command: lists the mod packs, or opens the showcase of one at a part and an entry. It takes
 * exact ids alone.
 *
 * @param console Console that ran it.
 * @param user Unused.
 * @param argc Argument count.
 * @param argv Arguments: [<id> [characters|weapons|levels] [entry]].
 */
static void pack_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)user;
    if (argc > 4)
        say(console, "usage: pack [<id> [characters|weapons|levels] [entry]]");
    else if (!pack_ops)
        say(console, "pack: no game is running");
    else if (pack_ops->match_in_play())
        say(console, "pack: leave the match first");
    else if (argc == 1)
        pack_list(console);
    else
        pack_show(console, argc, argv);
}

static const struct {
    const char *name;
    bool boss;
} launch_cvars[] = {{SYS_CVAR_TRIAL, false}, {SYS_CVAR_BOSS, true}};
#define LAUNCH_CVARS (sizeof launch_cvars / sizeof launch_cvars[0])

/**
 * The check of a launch cvar: empty, or a target the command of the same name takes.
 *
 * @param user The launch_cvars row.
 * @param value Offered text.
 * @return True when the cvar may take the value.
 */
static bool launch_valid(void *user, const char *value) {
    const bool *boss = user;
    Com_TrialSpec spec;
    return !value[0] || Com_TrialSpecParse(&spec, *boss, value, nullptr, nullptr, 0);
}

/**
 * Launches the trial a launch cvar names, then empties it so the same value can launch again.
 *
 * @param user The cvar registry.
 * @param cvar The cvar that changed.
 * @param old_value Unused.
 */
static void launch_changed(void *user, const MoTechCvar *cvar, const char *old_value) {
    (void)old_value;
    if (!cvar || !cvar->string[0])
        return;
    MoTechCvarRegistry *cvars = user;
    for (size_t i = 0; i < LAUNCH_CVARS; ++i) {
        if (strcmp(cvar->name, launch_cvars[i].name) != 0)
            continue;
        char err[LINE] = "";
        const char *const argv[] = {cvar->string};
        if (!Com_MatchConsoleTrial(&match_console, launch_cvars[i].boss, 1, argv, err, sizeof err))
            say(match_console.console, "%s: %s", launch_cvars[i].name, err[0] ? err : "couldn't start the trial");
        (void)motech_cvar_set(cvars, launch_cvars[i].name, "");
        return;
    }
}

/**
 * Registers the launch cvars, which are never archived.
 *
 * @param registry Registry owned by the engine.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID when a cvar or its check is refused.
 */
int Sys_CommandCvarsRegister(MoTechCvarRegistry *registry) {
    if (!registry)
        return MOTECH_ERR_INVALID;
    for (size_t i = 0; i < LAUNCH_CVARS; ++i)
        if (!motech_cvar_register(registry, launch_cvars[i].name, "", 0) ||
            motech_cvar_set_validator(registry, launch_cvars[i].name, launch_valid,
                                      Com_Opaque(&launch_cvars[i].boss)) != MOTECH_OK) {
            (void)fprintf(stderr, "cvars: cannot register %s\n", launch_cvars[i].name);
            return MOTECH_ERR_INVALID;
        }
    return MOTECH_OK;
}

static int view_ahead = 1, view_back = -1;

/** The commands of this file, in the order they register. */
static const struct {
    const char *name;
    MoTechCmdFn function;
    int *user; /* passed to the function */
    const char *help;
} own_commands[] = {
    {"quit", quit_command, nullptr, "quit : leave the game and save the settings"},
    {"view_next", view_step_command, &view_ahead, "view_next : follow the next bot of a bot match"},
    {"view_prev", view_step_command, &view_back, "view_prev : follow the previous bot of a bot match"},
    {"view_slot", view_slot_command, nullptr, "view_slot <1-" COM_SEAT_MAX_TEXT "> : follow the bot of a player slot"},
    {"dynamic_light", dynamic_light_command, nullptr, "dynamic_light : switch between the original light and all dynamic light"},
    {"content", content_command, nullptr, "content : the versions of this build and the digests of the mounted packs"},
    {"cheat", cheat_command, nullptr, "cheat <list|on|off|toggle|unlock> [n|all] : the cartridge cheats"},
    {"net_host", net_host_command, nullptr,
     "net_host [port] [map] [local_seats] [max_peers] [max_players] : open a match that other machines can join"},
    {"net_connect", net_connect_command, nullptr,
     "net_connect <addr[:port]> [local_seats] [passphrase] : join a match with the players of this machine"},
    {"net_disconnect", net_disconnect_command, nullptr, "net_disconnect : leave the match, or close it on its host"},
    {"net_passphrase", net_passphrase_command, nullptr, "net_passphrase [text] : what others type to join the next match here"},
    {"net_status", net_status_command, nullptr, "net_status : the state, the links and the world digest of the match"},
    {"net_players", net_players_command, nullptr, "net_players : every fighter and who drives it"},
    {"net_kick", net_kick_command, nullptr, "net_kick <slot|peer> : send a machine out of the match"},
    {"say", say_command, nullptr, "say <text> : talk to everyone in the match"},
    {"pack", pack_command, nullptr, "pack [<id> [characters|weapons|levels] [entry]] : list the mod packs or open one"},
};
#define OWN_COMMANDS (sizeof own_commands / sizeof own_commands[0])

/**
 * Removes the first commands of this file.
 *
 * @param console Console that took them.
 * @param count Commands to remove.
 */
static void remove_own(MoTechConsole *console, size_t count) {
    while (count--)
        (void)motech_console_unregister(console, own_commands[count].name);
}

/**
 * Registers the commands of this file.
 *
 * @param console Console that takes them.
 * @return True when every command registered, false with none left otherwise.
 */
static bool register_own(MoTechConsole *console) {
    for (size_t i = 0; i < OWN_COMMANDS; ++i)
        if (motech_console_register(console, own_commands[i].name, own_commands[i].function, own_commands[i].user,
                                    own_commands[i].help) != MOTECH_OK) {
            remove_own(console, i);
            return false;
        }
    return true;
}

/**
 * Tells whether the game lends every call the cheat command makes.
 *
 * @param cheats The calls, or nullptr.
 * @return True when none is missing and there is a cheat.
 */
static bool cheats_ok(const SysCheatOps *cheats) {
    if (!cheats || cheats->count <= 0)
        return false;
    if (!cheats->is_on || !cheats->set || !cheats->need)
        return false;
    return cheats->total && cheats->locked && cheats->unlock_all;
}

/**
 * Registers the engine commands.
 *
 * @param engine Engine whose console takes the commands.
 * @param hooks What the game lends them.
 * @return MOTECH_OK, or a negative MoTechStatus with no command left.
 */
int Sys_CommandsRegister(MoTechEngine *engine, const SysCommandHooks *hooks) {
    if (!engine)
        return MOTECH_ERR_CONTRACT;
    MoTechConsole *console = motech_engine_console(engine);
    const bool unwanted = commands_live || !hooks;
    if (unwanted || !hooks->awards || !cheats_ok(hooks->cheats))
        return MOTECH_ERR_CONTRACT;
    if (!register_own(console))
        return MOTECH_ERR_EXISTS;
    cheat_ops = *hooks->cheats;
    engine_cvars = motech_engine_cvars(engine);
    step_view = hooks->step_view;
    show_slot = hooks->show_slot;
    view_context = hooks->match_context;
    net_service = hooks->net;
    pack_ops = hooks->packs;
    if (!Com_MatchConsoleInit(&match_console, console, hooks->start_match, hooks->end_match, hooks->start_trial,
                              hooks->match_context)) {
        remove_own(console, OWN_COMMANDS);
        return MOTECH_ERR_EXISTS;
    }
    if (!Com_AwardConsoleInit(&award_console, console, hooks->awards, hooks->award_context)) {
        Com_MatchConsoleShutdown(&match_console);
        remove_own(console, OWN_COMMANDS);
        return MOTECH_ERR_EXISTS;
    }
    commands_live = true;
    MoTechCvarRegistry *cvars = motech_engine_cvars(engine);
    for (size_t i = 0; i < LAUNCH_CVARS; ++i) {
        const int status = motech_cvar_observe(cvars, launch_cvars[i].name, launch_changed, cvars);
        if (status != MOTECH_OK) {
            Sys_CommandsUnregister(engine);
            return status;
        }
    }
    /* A +set or a script gave a value before the commands were there to see it change. */
    for (size_t i = 0; i < LAUNCH_CVARS; ++i)
        launch_changed(cvars, motech_cvar_find(cvars, launch_cvars[i].name), "");
    return MOTECH_OK;
}

/**
 * Starts the AI demo the +demo command line option asked for.
 *
 * @param argc Words after +demo.
 * @param argv The words.
 * @param error Receives the reason of a refusal.
 * @param capacity Size of the error buffer.
 * @return True when the demo is queued. False without a word when there is no room for the reason.
 */
bool Sys_CommandsDemo(int argc, const char *const *argv, char *error, size_t capacity) {
    if (!error || !capacity)
        return false;
    if (!commands_live) {
        if (snprintf(error, capacity, "the console commands are not registered") < 0)
            error[0] = '\0';
        return false;
    }
    const bool counted = argc >= 0 && argc <= SYS_DEMO_ARGS;
    const bool wordless = argc && !argv;
    if (!counted || wordless) {
        if (snprintf(error, capacity, "+demo takes 0 to %d words", SYS_DEMO_ARGS) < 0)
            error[0] = '\0';
        return false;
    }
    error[0] = '\0';
    if (!Com_MatchConsoleDemo(&match_console, argc, argv, error, capacity)) {
        if (!error[0])
            if (snprintf(error, capacity, "couldn't start the demo") < 0)
                error[0] = '\0';
        return false;
    }
    return true;
}

/**
 * Removes every command Sys_CommandsRegister added.
 *
 * @param engine Engine whose console took them.
 */
void Sys_CommandsUnregister(MoTechEngine *engine) {
    if (!commands_live || !engine)
        return;
    MoTechConsole *console = motech_engine_console(engine);
    MoTechCvarRegistry *cvars = motech_engine_cvars(engine);
    for (size_t i = 0; i < LAUNCH_CVARS; ++i)
        (void)motech_cvar_unobserve(cvars, launch_cvars[i].name, launch_changed, cvars);
    Com_AwardConsoleShutdown(&award_console);
    Com_MatchConsoleShutdown(&match_console);
    remove_own(console, OWN_COMMANDS);
    net_service = nullptr;
    pack_ops = nullptr;
    commands_live = false;
}
