/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "server/sv_botwatch.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "AI/NAV/BEHAVIOR_STATE.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "PORT/RUNNER_MATCH.H"
#include "assets/pack_additive.h"
#include "qcommon/com_format.h"
#include "qcommon/com_matchspec.h"
#include "qcommon/com_seat.h"
#include "server/sv_bot_arms.h"
#include "server/sv_bot_spread.h"
#include "server/sv_bot_track.h"
#include "server/sv_nav_file.h"
#include "sys/sys_frame.h"

#define COMMAND "botwatch"

enum {
    TICKS_A_SECOND = 60,
    LEAST_STALL = 2 * TICKS_A_SECOND,
    MOST_SECONDS = 36000,
    ASK_AGAIN = 5 * TICKS_A_SECOND, /* the menus may still open when the match is asked for */
    MOST_WAIT = 120 * TICKS_A_SECOND, /* a match that does not begin until then never does */
    LINK_KINDS = 10,
    LINK_LIFT = 5,
    STATE_CLIMB = 15,
    STATE_DEAD = 18,
    MOTION_CLIMB_OR_SWIM = 0x3000,
    MOTION_ON_GROUND = 7
};

extern CNavData g_navigationGraph;
extern int g_playerCountedShots[];

static const char *const DEED_NAMES[SV_BOT_DEEDS] = {"walks", "waits", "fights", "idles"};
/** The link kinds of the game by number. */
static const char *const LINK_NAMES[LINK_KINDS] = {
    "none", "walk", "wade", "fall", "climb", "lift", "six", "swim", "leap", "teleporter"};

/** The sum over all stalls of one deed. */
typedef struct Sum {
    uint32_t stalls, longest, hops;
    uint64_t ticks;
} Sum;

static struct Watch {
    MoTechConsole *console;
    MoTechVfs *vfs;
    bool runs, failed;
    char demo[PACK_NAME_BYTES + 32]; /* the command that starts the match */
    char arena[PACK_NAME_BYTES];
    uint32_t wanted, seen; /* ticks of play to watch and ticks watched */
    uint32_t pause;        /* ticks until it asks for the match again */
    uint32_t waited;       /* ticks since it first asked */
    uint64_t alive;        /* ticks of all bots */
    Sum sums[SV_BOT_DEEDS];
    Sv_BotTrack tracks[COM_SEAT_MAX];
    Sv_BotSpread spread;
    Sv_BotArms arms;
    int32_t last[COM_SEAT_MAX]; /* the point each bot was at */
    uint64_t crossed[LINK_KINDS];
    bool *visited; /* one for each point of the graph */
    int32_t points;
    MoTechNavMesh *nav; /* null for an arena of the cartridge */
} watch;

/**
 * Gives the place of a point of the graph.
 *
 * @param index Its index.
 * @param out Receives the place in metres, zero for an index the graph lacks.
 * @return True for a point of the graph.
 */
static bool point_at(int32_t index, MoTechVec3 *out) {
    *out = motech_vec3(0.0F, 0.0F, 0.0F);
    if (index < 0 || index >= g_navigationGraph.m_nNavNodes)
        return false;
    const NavigationPoint *point = navigationRecord(g_navigationGraph.points, index);
    *out = Sv_NavMetres(point->position);
    return true;
}

/**
 * The distance of two places.
 *
 * @param a One place.
 * @param b The other.
 * @return The distance.
 */
static float apart(MoTechVec3 a, MoTechVec3 b) {
    return hypotf(hypotf(a.x - b.x, a.y - b.y), a.z - b.z);
}

/**
 * Finds the off mesh link of the file that joins two points of the graph.
 *
 * @param from The index of one point.
 * @param to The index of the other.
 * @return The index of the link, -1 for points that no off mesh link joins.
 */
static int mesh_link(int32_t from, int32_t to) {
    static constexpr float SNAPPED = 3.0F; /* metres that both ends together may lie off */
    MoTechVec3 a, b;
    if (!watch.nav || !point_at(from, &a) || !point_at(to, &b))
        return -1;
    const MoTechNavLink *link;
    int best = -1;
    float nearest = SNAPPED;
    for (int i = 0; (link = motech_nav_link(watch.nav, i)) != nullptr; ++i) {
        const float away = fminf(apart(link->start, a) + apart(link->end, b),
                                 apart(link->start, b) + apart(link->end, a));
        if (away < nearest) {
            nearest = away;
            best = i;
        }
    }
    return best;
}

/**
 * Finds the kind of the link between two points.
 *
 * @param from The point it is taken from.
 * @param to The point it leads to.
 * @return The kind, 0 for no link.
 */
static int32_t link_kind(int32_t from, int32_t to) {
    int32_t back = 0;
    for (int32_t i = 0; i < g_navigationGraph.m_nNavLinks; ++i) {
        const NavigationPortal *link = navigationRecord(g_navigationGraph.m_pusNavLinks, i);
        if (link->first == from && link->second == to)
            return link->kind % LINK_KINDS;
        if (link->second == from && link->first == to)
            back = link->kind % LINK_KINDS;
    }
    return back;
}

/**
 * Prints one stall and adds it to the sum.
 *
 * @param bot The seat of the bot.
 * @param stall The stall.
 */
static void take_stall(int bot, const Sv_BotStall *stall) {
    const Sv_BotDeed deed = Sv_BotStallDeed(stall);
    Sum *sum = &watch.sums[deed];
    ++sum->stalls;
    sum->ticks += stall->ticks;
    sum->hops += stall->hops;
    if (stall->ticks > sum->longest)
        sum->longest = stall->ticks;
    const MoTechVec3 at = Sv_NavMetres((CVector3){stall->at[0], stall->at[1], stall->at[2]});
    MoTechVec3 from, to;
    (void)point_at(stall->from, &from);
    (void)point_at(stall->to, &to);
    char line[MOTECH_CONSOLE_LINE_MAX];
    Com_Text(line, sizeof line,
             "stall: %.1f s, %u hops, bot %d %s at %.2f %.2f %.2f, polygon %d, point %d (%.2f %.2f %.2f) to "
             "%d (%.2f %.2f %.2f), %s, off mesh link %d, goal %d",
             (double)stall->ticks / (double)TICKS_A_SECOND, stall->hops, bot, DEED_NAMES[deed], (double)at.x,
             (double)at.y, (double)at.z, Sv_NavPolygon(watch.nav, at), stall->from, (double)from.x,
             (double)from.y, (double)from.z, stall->to, (double)to.x, (double)to.y, (double)to.z,
             LINK_NAMES[stall->link], mesh_link(stall->from, stall->to), stall->goal);
    motech_console_print(watch.console, line);
}

/**
 * Tells whether a bot dodges before a target that it sees. It follows no route then, and leaves the marks of its last one.
 *
 * @param brain The bot.
 * @return True in a fight.
 */
static bool fights(const AiController *brain) {
    static const uint32_t states = 1U << (uint32_t)BEHAVIOR_PURSUIT_STRAFE | 1U << (uint32_t)BEHAVIOR_RANGED_COMBAT |
                                   1U << (uint32_t)BEHAVIOR_CLOSE_COMBAT | 1U << (uint32_t)BEHAVIOR_VISIBLE_PURSUIT;
    if (!brain->target || !brain->visible)
        return false;
    return brain->state >= 0 && (states >> (uint32_t)brain->state & 1U) != 0U;
}

/**
 * Reads one bot.
 *
 * @param player The bot.
 * @return Its sample.
 */
static Sv_BotSample sample_of(const SharedPlayer *player) {
    const AiController *brain = player->aiController;
    const CVector3 *at = &player->actor.position0;
    const int32_t to = brain->queue[0];
    const int32_t from = brain->current == to ? brain->previous : brain->current;
    Sv_BotSample out = {.alive = player->health > 0 && player->actionState != STATE_DEAD,
                        .at = {at->x, at->y, at->z},
                        .from = from,
                        .to = to,
                        .goal = brain->mode,
                        .link = to < 0 ? 0 : link_kind(from, to)};
    const uint32_t motion = (uint32_t)player->actor.motionState;
    out.rises = (motion & (uint32_t)MOTION_CLIMB_OR_SWIM) != 0U ||
                player->actionState == STATE_CLIMB || out.link == LINK_LIFT;
    out.airborne = !out.rises && (motion & (uint32_t)MOTION_ON_GROUND) == 0U;
    if (fights(brain))
        out.deed = SV_BOT_FIGHTS;
    else if (brain->routeComplete != 0)
        out.deed = SV_BOT_IDLES;
    else
        out.deed = brain->holdMovement ? SV_BOT_WAITS : SV_BOT_WALKS;
    return out;
}

/**
 * Prints how far the fighters kept apart and how many of them fell.
 */
static void print_spread(void) {
    char line[MOTECH_CONSOLE_LINE_MAX];
    const Sv_BotSpreadMeans means = Sv_BotSpreadRead(&watch.spread);
    Com_Text(line, sizeof line,
             "botwatch: spread: %.2f fighters, nearest %.2f m, largest cluster %.2f, in a pack %.2f%%, zones %.2f",
             means.fighters, means.nearest, means.largest, 100.0 * means.packed, means.zones);
    motech_console_print(watch.console, line);
    Com_Text(line, sizeof line, "botwatch: bodies: %llu blocks, %.1f s in touch, %llu deaths",
             (unsigned long long)watch.spread.blocks, (double)watch.spread.contact / (double)TICKS_A_SECOND,
             (unsigned long long)watch.spread.deaths);
    motech_console_print(watch.console, line);
}

/**
 * Prints how often the bots swapped their weapons and fired.
 */
static void print_arms(void) {
    char line[MOTECH_CONSOLE_LINE_MAX];
    const Sv_BotArms *arms = &watch.arms;
    const double minutes = (double)arms->alive / (60.0 * (double)TICKS_A_SECOND);
    const double share = minutes > 0.0 ? 1.0 / minutes : 0.0;
    Com_Text(line, sizeof line,
             "botwatch: weapons: %.2f swaps a minute alive, %.2f of them within two seconds, %.1f shots",
             share * (double)arms->swaps, share * (double)arms->quick, share * (double)arms->shots);
    motech_console_print(watch.console, line);
}

/**
 * Prints the sum of the watch.
 */
static void print_sums(void) {
    char line[MOTECH_CONSOLE_LINE_MAX];
    int32_t visited = 0;
    for (int32_t i = 0; i < watch.points; ++i)
        visited += watch.visited[i];
    const double alive = (double)watch.alive / (double)TICKS_A_SECOND;
    Com_Text(line, sizeof line,
             "botwatch: %s, %.0f s of play, bots alive %.0f s, points visited %d of %d",
             watch.arena, (double)watch.seen / (double)TICKS_A_SECOND, alive, visited, watch.points);
    motech_console_print(watch.console, line);
    for (Sv_BotDeed i = SV_BOT_WALKS; i < SV_BOT_DEEDS; ++i) {
        const Sum *sum = &watch.sums[i];
        const double seconds = (double)sum->ticks / (double)TICKS_A_SECOND;
        Com_Text(line, sizeof line,
                 "botwatch: %s: %u stalls, %u hops, %.1f s, longest %.1f s, %.2f%% of the time alive",
                 DEED_NAMES[i], sum->stalls, sum->hops, seconds, (double)sum->longest / (double)TICKS_A_SECOND,
                 alive > 0.0 ? 100.0 * seconds / alive : 0.0);
        motech_console_print(watch.console, line);
    }
    for (int i = 1; i < LINK_KINDS; ++i) {
        if (!watch.crossed[i])
            continue;
        Com_Text(line, sizeof line, "botwatch: links crossed by %s: %llu", LINK_NAMES[i],
                 (unsigned long long)watch.crossed[i]);
        motech_console_print(watch.console, line);
    }
    print_spread();
    print_arms();
}

/**
 * Ends the watch. A stall that still stands counts up to now.
 */
static void end_watch(void) {
    static const Sv_BotSample gone = {0};
    for (int i = 0; i < COM_SEAT_MAX; ++i) {
        Sv_BotStall stall;
        if (Sv_BotTrackStep(&watch.tracks[i], &gone, LEAST_STALL, &stall))
            take_stall(i, &stall);
    }
    print_sums();
    watch.runs = false;
    Sys_FrameRequestQuit();
}

/**
 * Notes the points and the links that a bot passes.
 *
 * @param seat The seat of the bot.
 * @param now The point it is at.
 */
static void take_point(int seat, int32_t now) {
    if (now < 0 || now >= watch.points)
        return;
    watch.visited[now] = true;
    if (watch.last[seat] >= 0 && watch.last[seat] != now)
        ++watch.crossed[link_kind(watch.last[seat], now)];
    watch.last[seat] = now;
}

/**
 * Takes the graph and the navmesh of the first match. Every later match is on the same arena.
 */
static void take_graph(void) {
    if (watch.visited)
        return;
    watch.visited = calloc((size_t)g_navigationGraph.m_nNavNodes + 1, sizeof *watch.visited);
    watch.points = watch.visited ? g_navigationGraph.m_nNavNodes : 0;
    watch.nav = Sv_NavFileLoad(watch.vfs);
}

/**
 * Reads where a fighter is.
 *
 * @param player The fighter, a bot or a human.
 * @return Its place.
 */
static Sv_BotPlace place_of(const SharedPlayer *player) {
    const CVector3 *at = &player->actor.position0;
    return (Sv_BotPlace){.alive = player->health > 0 && player->actionState != STATE_DEAD,
                         .at = {at->x, at->y, at->z}};
}

/**
 * Looks at every bot of the match and at how far all fighters keep apart.
 */
static void watch_bots(void) {
    Sv_BotPlace places[COM_SEAT_MAX] = {0};
    for (const SharedPlayer *player = g_transientPlayerList; player; player = player->next) {
        const int seat = player->playerIndex;
        const bool driven = player->computerControlled && player->aiController;
        const bool seated = seat >= 0 && seat < COM_SEAT_MAX;
        if (seated)
            places[seat] = place_of(player);
        if (!driven || !seated)
            continue;
        const Sv_BotSample sample = sample_of(player);
        Sv_BotStall stall;
        if (Sv_BotTrackStep(&watch.tracks[seat], &sample, LEAST_STALL, &stall))
            take_stall(seat, &stall);
        watch.alive += sample.alive;
        Sv_BotArmsStep(&watch.arms, seat, (Sv_BotArmsSample){.alive = sample.alive, .weapon = player->selectedWeapon,
                                                             .shots = g_playerCountedShots[seat]});
        if (sample.alive)
            take_point(seat, player->aiController->current);
        else
            watch.last[seat] = -1;
    }
    Sv_BotSpreadStep(&watch.spread, places);
}

/**
 * Asks for the match, and again while none begins. After a while it gives up.
 */
static void ask_for_match(void) {
    if (++watch.waited > MOST_WAIT) {
        motech_console_print(watch.console, "botwatch: no match begins");
        watch.failed = true;
        watch.runs = false;
        Sys_FrameRequestQuit();
        return;
    }
    if (watch.pause == 0) {
        (void)motech_console_exec(watch.console, watch.demo);
        watch.pause = ASK_AGAIN;
    }
    --watch.pause;
}

bool Sv_BotWatchRuns(void) {
    return watch.runs;
}

bool Sv_BotWatchFailed(void) {
    return watch.failed;
}

void Sv_BotWatchTick(void) {
    if (!watch.runs)
        return;
    if (!Runner_MatchInPlay()) {
        ask_for_match();
        return;
    }
    watch.waited = 0;
    take_graph();
    watch_bots();
    if (++watch.seen >= watch.wanted)
        end_watch();
}

/**
 * Drops what a watch holds.
 */
static void forget(void) {
    free(watch.visited);
    motech_nav_destroy(watch.nav);
    watch = (struct Watch){.console = watch.console, .vfs = watch.vfs};
    memset(watch.last, -1, sizeof watch.last);
}

/**
 * The botwatch command.
 *
 * @param console Console that ran it.
 * @param user Unused.
 * @param argc Argument count.
 * @param argv Seconds, bots, arena and mode, Blood Lust without one.
 */
static void botwatch_command(MoTechConsole *console, void *user, int argc,
                             const char *const *argv) {
    (void)user;
    int seconds = 0, bots = 0;
    const bool counted = argc == 4 || argc == 5;
    const bool timed = counted && Com_MatchParseInt(argv[1], 1, MOST_SECONDS, &seconds);
    const bool manned = timed && Com_MatchParseInt(argv[2], 2, COM_SEAT_MAX, &bots);
    const int mode = argc == 5 ? Com_MatchModeFind(argv[4]) : COM_MATCH_MODE_INDIVIDUAL;
    if (!manned || Com_MatchLevelFind(argv[3]) < 0 || mode == 0) {
        motech_console_print(console, "usage: botwatch SECONDS BOTS ARENA [MODE]");
        return;
    }
    forget();
    Com_Text(watch.arena, sizeof watch.arena, "%s", argv[3]);
    Com_Text(watch.demo, sizeof watch.demo, "demo %d 1 \"%s\" %d", bots, argv[3], mode);
    watch.wanted = (uint32_t)seconds * TICKS_A_SECOND;
    watch.runs = true;
}

int Sv_BotWatchOpen(MoTechConsole *console, MoTechVfs *vfs) {
    watch.console = console;
    watch.vfs = vfs;
    return motech_console_register(
        console, COMMAND, botwatch_command, nullptr,
        "botwatch SECONDS BOTS ARENA [MODE] : log every stall of the bots, then end the server");
}

void Sv_BotWatchClose(void) {
    forget();
    if (watch.console && motech_console_has_command(watch.console, COMMAND))
        (void)motech_console_unregister(watch.console, COMMAND);
    watch.console = nullptr;
}
