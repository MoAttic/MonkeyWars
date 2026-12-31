/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Netherscape: a climb without end, made from a seed. docs/TrialsGenerator.md states every draw.
 *
 * The rooms and the links of a page come from the seed alone. What a room holds comes from the theme of its block of three
 * floors: the cartridge or one of the installed packs. So a pack that comes or goes changes what the rooms hold and never where
 * they stand, and a saved climb goes on. The bosses are drawn from everyone there is, whatever the theme of their floor.
 */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "assets/pack_additive.h"
#include "assets/pack_cast.h"
#include "motech/rng.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "trials/trials_boss.h"
#include "trials/trials_graph.h"

/** The floor of the gates, the doors a page after the first opens with and the lives of a climb. */
enum { GATE_ROW = TRIALS_FLOORS - 1, DOORS_FEWEST = 3, DOORS_MOST = 5, LIVES = 3 };
/** The most rooms the start node leads to, and the columns to either side of it they stand in. */
enum { BRANCHES_MOST = 3, BRANCH_REACH = 2 };
/** The floors of a block, and a cell with no room. */
enum { BLOCK_ROWS = 3, NO_KIND = -1 };
/** The gates of a page, the bosses between its doors and its gates, and the fighters of the cartridge that are bots. */
enum { GATES_MOST = 2, WARDENS_MOST = 3, FIGHTERS = 13 };
/** The most a room may be drawn from: the fighters of the cartridge and those of a pack, and the arenas of a pack. */
enum { POOL_MOST = 128 };

/** The rooms and links of a page. */
typedef struct Layout {
    int kind[TRIALS_CELLS]; /* a TrialsKind, or NO_KIND */
    int door[DOORS_MOST], doors; /* the first page has one, the start node */
    int base; /* the row the routes start on: 1 over the start node, else 0 */
    int gate[GATES_MOST], gates; /* the cells of the bosses that lead on, from the left */
    int from[TRIALS_PAGE_LINKS], to[TRIALS_PAGE_LINKS], links;
} Layout;

/** A way out of a room: the floors up, the columns across and how often it is taken. */
typedef struct Way {
    int up, across, weight;
} Way;

/** Numbers to draw from without giving one twice. */
typedef struct Pool {
    int value[POOL_MOST], count;
} Pool;

/** The arenas of the cartridge by the TrialsMode they play. */
static const uint8_t k_tags[] = {6, 15, 21, 26, 29, 34};
static const uint8_t k_frags[] = {0, 1, 2, 3, 5, 11, 12, 14, 17, 18, 19, 24, 27};
static const uint8_t k_teams[] = {8, 10, 13, 20, 25, 28, 30, 31, 32};

/* ---- draws ------------------------------------------------------------------------------------------------------- */

/**
 * Starts a stream of its own for one question.
 * @param seed The seed of the climb.
 * @param label The question.
 * @param number What it is asked for.
 * @return The stream.
 */
static MoTechRng stream(uint64_t seed, const char *label, uint64_t number) {
    MoTechRng rng;
    motech_rng_seed(&rng, seed, motech_rng_key(label) + number);
    return rng;
}

/**
 * Draws a number.
 * @param rng The stream.
 * @param low The least one.
 * @param end One past the greatest one, above low.
 * @return The number.
 */
static int draw(MoTechRng *rng, int low, int end) {
    uint32_t out = 0;
    (void)motech_rng_range_u32(rng, 0, (uint32_t)(end - low), &out); /* refuses an empty range alone */
    return low + (int)out;
}

/**
 * Answers a question with odds.
 * @param rng The stream.
 * @param yes How often the answer is yes.
 * @param of Out of how many.
 * @return The answer.
 */
static bool chance(MoTechRng *rng, int yes, int of) {
    return draw(rng, 0, of) < yes;
}

/**
 * Takes a number out of a pool. The others keep their order.
 * @param rng The stream.
 * @param pool The pool, not empty.
 * @return The number.
 */
static int take(MoTechRng *rng, Pool *pool) {
    const int at = draw(rng, 0, pool->count);
    const int value = pool->value[at];
    pool->count--;
    memmove(&pool->value[at], &pool->value[at + 1], (size_t)(pool->count - at) * sizeof pool->value[0]);
    return value;
}

/**
 * Reads a card of a deck, which starts over past its end.
 * @param deck The deck, never empty.
 * @param at The place.
 * @return The number.
 */
static int card(const Pool *deck, int64_t at) {
    return deck->count > 0 ? deck->value[at % deck->count] : 0;
}

/**
 * Shuffles numbers.
 * @param rng The stream.
 * @param value The numbers.
 * @param count How many there are, no more than a pool holds.
 */
static void shuffle(MoTechRng *rng, int *value, int count) {
    if (count < 2) {
        return;
    }
    const int held = count < POOL_MOST ? count : POOL_MOST;
    for (int i = held - 1; i > 0; i--) {
        const int j = draw(rng, 0, i + 1), kept = value[i];
        if (j >= i) {
            continue; /* it stays in its place */
        }
        value[i] = value[j];
        value[j] = kept;
    }
}

/* ---- the layout -------------------------------------------------------------------------------------------------- */

/**
 * Finds the row of a cell.
 * @param cell The cell.
 * @return The row.
 */
static int row_of(int cell) {
    return cell / TRIALS_COLUMNS;
}

/**
 * Finds the column of a cell.
 * @param cell The cell.
 * @return The column.
 */
static int column_of(int cell) {
    return cell % TRIALS_COLUMNS;
}

/**
 * Tells on which side of the line through two cells a third one lies: below 0, above 0 or 0 for on it.
 * @param a One cell.
 * @param b Another cell.
 * @param cell The cell.
 * @return The side.
 */
static int side_of(int a, int b, int cell) {
    return (column_of(b) - column_of(a)) * (row_of(cell) - row_of(a)) - (row_of(b) - row_of(a)) * (column_of(cell) - column_of(a));
}

/**
 * Tells whether a cell lies on the line between two others.
 * @param a One cell.
 * @param b Another cell.
 * @param cell The cell.
 * @return True when it is so.
 */
static bool lies_between(int a, int b, int cell) {
    if (cell == a || cell == b || side_of(a, b, cell) != 0) {
        return false;
    }
    const int across = (column_of(cell) - column_of(a)) * (column_of(cell) - column_of(b));
    const int up = (row_of(cell) - row_of(a)) * (row_of(cell) - row_of(b));
    return across <= 0 && up <= 0;
}

/**
 * Tells whether two links cross. Links that share a room do not.
 * @param a The start of one link.
 * @param b Its end.
 * @param c The start of the other link.
 * @param d Its end.
 * @return True when it is so.
 */
static bool cross(int a, int b, int c, int d) {
    const bool same_start = a == c || a == d, same_end = b == c || b == d;
    if (same_start || same_end) {
        return false;
    }
    return side_of(a, b, c) * side_of(a, b, d) < 0 && side_of(c, d, a) * side_of(c, d, b) < 0;
}

/**
 * Tells whether a link can be drawn: it is new, crosses no other one and runs through no room, and no link runs through its end.
 * @param out The layout.
 * @param from The room it starts at.
 * @param to The cell it leads to.
 * @return True for a free line.
 */
static bool is_free(const Layout *out, int from, int to) {
    for (int i = 0; i < out->links; i++) {
        const int a = out->from[i], b = out->to[i];
        const bool same = a == from && b == to, turned = a == to && b == from;
        const bool meets = cross(a, b, from, to) || lies_between(a, b, to);
        if (same || turned || meets) {
            return false;
        }
    }
    for (int cell = 0; cell < TRIALS_CELLS; cell++) {
        if (out->kind[cell] != NO_KIND && lies_between(from, to, cell)) {
            return false;
        }
    }
    return true;
}

/**
 * Adds a link.
 * @param out The layout.
 * @param from The room it starts at.
 * @param to The room it opens.
 * @return False for a page with no room for one more.
 */
static bool link_rooms(Layout *out, int from, int to) {
    if (out->links == TRIALS_PAGE_LINKS) {
        return false;
    }
    out->from[out->links] = from;
    out->to[out->links++] = to;
    return true;
}

/**
 * Finds the cell a way leads to.
 * @param from The room.
 * @param way The way.
 * @return The cell, or -1 for one off the grid or on the floor of the gates.
 */
static int cell_of(int from, const Way *way) {
    const int row = row_of(from) + way->up, column = column_of(from) + way->across;
    return row < GATE_ROW && column >= 0 && column < TRIALS_COLUMNS ? row * TRIALS_COLUMNS + column : -1;
}

/**
 * Draws the next room of a route. Most ways lead up on a slant.
 * @param rng The stream of the layout.
 * @param out The layout.
 * @param here The room the route stands on.
 * @param turned The route starts here or came from the side, so this step goes up.
 * @return The cell, or -1 when no way is free.
 */
static int next_cell(MoTechRng *rng, const Layout *out, int here, bool turned) {
    static const Way ways[] = {{1, -1, 5}, {1, 1, 5}, {1, 0, 2}, {1, -2, 2}, {1, 2, 2}, {2, -1, 1}, {2, 1, 1}, {2, 0, 1}, {0, -1, 2}, {0, 1, 2}};
    enum { WAYS = sizeof ways / sizeof ways[0] };
    int cell[WAYS], total = 0;

    for (int i = 0; i < WAYS; i++) {
        cell[i] = cell_of(here, &ways[i]);
        const bool shut = turned && ways[i].up == 0;
        if (cell[i] < 0 || shut || !is_free(out, here, cell[i])) {
            cell[i] = -1;
        }
        total += cell[i] >= 0 ? ways[i].weight : 0;
    }
    if (total == 0) {
        return -1;
    }
    int roll = draw(rng, 0, total);
    for (int i = 0; i < WAYS; i++) {
        roll -= cell[i] >= 0 ? ways[i].weight : 0;
        if (roll < 0) {
            return cell[i];
        }
    }
    return -1;
}

/**
 * Links a room of the last floor under the gates to the nearest gate it has a free line to.
 * @param out The layout.
 * @param here The room.
 * @return False when there is none.
 */
static bool link_gate(Layout *out, int here) {
    int best = -1, least = TRIALS_COLUMNS;
    for (int i = 0; i < out->gates; i++) {
        const int away = abs(column_of(out->gate[i]) - column_of(here));
        if (away < least && is_free(out, here, out->gate[i])) {
            best = out->gate[i];
            least = away;
        }
    }
    return best >= 0 && link_rooms(out, here, best);
}

/**
 * Climbs one route from its first room to a gate, to a route before it or to a dead end.
 * @param rng The stream of the layout.
 * @param out The layout.
 * @param first The cell of its first room, a door or a branch of the start node.
 * @param may_end The route may end in a hard room, but not in its first one.
 * @return False for a route that finds no way on.
 */
static bool climb(MoTechRng *rng, Layout *out, int first, bool may_end) {
    int here = first;
    bool turned = true; /* the first step goes up */

    while (row_of(here) < GATE_ROW - 1) {
        if (may_end && here != first && chance(rng, 1, 5)) {
            out->kind[here] = TRIALS_CHALLENGE;
            return true;
        }
        const int next = next_cell(rng, out, here, turned);
        if (next < 0 || !link_rooms(out, here, next)) {
            return false;
        }
        if (out->kind[next] != NO_KIND) {
            return true;
        }
        out->kind[next] = TRIALS_MATCH;
        turned = row_of(next) == row_of(here);
        here = next;
    }
    return link_gate(out, here);
}

/**
 * Draws one more link: from a room of a route to another room, which closes a ring of the web, or to a new room that hangs
 * beside the route, a bonus or a hard one. None hangs on the floor of the branches, so the start node alone leads there.
 * @param rng The stream of the layout.
 * @param out The layout.
 * @param hang True for a new room.
 * @return False when no line is free.
 */
static bool add_link(MoTechRng *rng, Layout *out, bool hang) {
    static const Way ways[] = {{0, -1, 1}, {0, 1, 1}, {1, -1, 1}, {1, 0, 1}, {1, 1, 1}, {1, -2, 1}, {1, 2, 1}};
    enum { WAYS = sizeof ways / sizeof ways[0], MOST = TRIALS_CELLS * WAYS };
    int from[MOST], to[MOST], count = 0;

    for (int cell = TRIALS_COLUMNS; cell < GATE_ROW * TRIALS_COLUMNS; cell++) {
        for (int i = 0; i < WAYS && out->kind[cell] == TRIALS_MATCH; i++) {
            const int next = cell_of(cell, &ways[i]);
            const bool beside_branch = hang && next >= 0 && row_of(next) == out->base;
            const bool allowed = next >= 0 && !beside_branch;
            if (allowed && (out->kind[next] == NO_KIND) == hang && is_free(out, cell, next)) {
                from[count] = cell;
                to[count++] = next;
            }
        }
    }
    if (count == 0) {
        return false;
    }
    const int at = draw(rng, 0, count);
    if (!link_rooms(out, from[at], to[at])) {
        return false;
    }
    if (hang) {
        out->kind[to[at]] = chance(rng, 3, 5) ? TRIALS_BONUS : TRIALS_CHALLENGE;
    }
    return true;
}

/**
 * Tells whether a boss stands on a cell beside another, on a slant too, where their pictures would touch.
 * @param out The layout.
 * @param cell The cell.
 * @return True for one or more.
 */
static bool has_boss_beside(const Layout *out, int cell) {
    for (int other = 0; other < TRIALS_CELLS; other++) {
        if (out->kind[other] >= TRIALS_BOSS && abs(row_of(other) - row_of(cell)) <= 1 && abs(column_of(other) - column_of(cell)) <= 1) {
            return true;
        }
    }
    return false;
}

/**
 * Puts bosses on rooms between the doors and the gates: one mini-boss on the first page, then one to three, of which some are
 * bosses of a story.
 * @param rng The stream of the layout.
 * @param out The layout.
 * @param number The page.
 */
static void add_wardens(MoTechRng *rng, Layout *out, int number) {
    Pool pool = {.count = 0};
    for (int cell = TRIALS_COLUMNS; cell < GATE_ROW * TRIALS_COLUMNS; cell++) {
        if (out->kind[cell] == TRIALS_MATCH || out->kind[cell] == TRIALS_CHALLENGE) {
            pool.value[pool.count++] = cell;
        }
    }
    int left = number > 0 ? draw(rng, 1, WARDENS_MOST + 1) : 1;
    while (left > 0 && pool.count > 0) {
        const int cell = take(rng, &pool);
        if (!has_boss_beside(out, cell)) {
            out->kind[cell] = number > 0 && chance(rng, 1, 3) ? TRIALS_BOSS : TRIALS_MINI_BOSS;
            left--;
        }
    }
}

/**
 * Tells whether a gate has a link, and gives one without any the nearest room under it that has a free line.
 * @param out The layout.
 * @param gate The cell of the gate.
 * @return False for a gate that stays out of reach.
 */
static bool reach_gate(Layout *out, int gate) {
    int best = -1, least = TRIALS_COLUMNS;
    for (int k = 0; k < out->links; k++) {
        if (out->to[k] == gate) {
            return true;
        }
    }
    for (int here = (GATE_ROW - 1) * TRIALS_COLUMNS; here < GATE_ROW * TRIALS_COLUMNS; here++) {
        const int away = abs(column_of(gate) - column_of(here));
        if (out->kind[here] != NO_KIND && away < least && is_free(out, here, gate)) {
            best = here;
            least = away;
        }
    }
    return best >= 0 && link_rooms(out, best, gate);
}

/**
 * Drops each gate that stays out of reach. The first route always reaches one.
 * @param out The layout.
 */
static void drop_gates(Layout *out) {
    int kept = 0;
    for (int i = 0; i < out->gates; i++) {
        if (reach_gate(out, out->gate[i])) {
            out->gate[kept++] = out->gate[i];
        } else {
            out->kind[out->gate[i]] = NO_KIND;
        }
    }
    out->gates = kept;
}

/**
 * Draws the doors of a page after the first, in any columns.
 * @param rng The stream of the layout.
 * @param out The layout, which receives them.
 * @param first Receives the first room of each route: the doors, from the left.
 * @return How many routes there are.
 */
static int add_doors(MoTechRng *rng, Layout *out, int first[TRIALS_COLUMNS]) {
    static_assert(TRIALS_COLUMNS == 7, "every column may hold a door");
    Pool doors = {.value = {0, 1, 2, 3, 4, 5, 6}, .count = TRIALS_COLUMNS};
    for (int shut = TRIALS_COLUMNS - draw(rng, DOORS_FEWEST, DOORS_MOST + 1); shut > 0; shut--) {
        (void)take(rng, &doors);
    }
    for (int i = 0; i < doors.count; i++) {
        out->door[out->doors++] = first[i] = doors.value[i];
        out->kind[doors.value[i]] = TRIALS_MATCH;
    }
    return doors.count;
}

/**
 * Draws the start of the climb: one start node, and one to three branches on the floor over it.
 * @param rng The stream of the layout.
 * @param out The layout, which receives them and their links.
 * @param first Receives the first room of each route: the branches, from the left.
 * @return How many routes there are.
 */
static int add_start(MoTechRng *rng, Layout *out, int first[TRIALS_COLUMNS]) {
    const int start = draw(rng, BRANCH_REACH, TRIALS_COLUMNS - BRANCH_REACH);
    Pool branches = {.count = 0};
    for (int across = -BRANCH_REACH; across <= BRANCH_REACH; across++) {
        branches.value[branches.count++] = TRIALS_COLUMNS + start + across;
    }
    for (int shut = branches.count - draw(rng, 1, BRANCHES_MOST + 1); shut > 0; shut--) {
        (void)take(rng, &branches);
    }
    out->base = 1;
    out->door[out->doors++] = start;
    out->kind[start] = TRIALS_MATCH;
    for (int i = 0; i < branches.count; i++) {
        first[i] = branches.value[i];
        out->kind[first[i]] = TRIALS_MATCH;
        (void)link_rooms(out, start, first[i]); /* a page with no link yet has room for three */
    }
    return branches.count;
}

/**
 * Lays out a page once.
 * @param rng The stream of the layout, which goes on from one try to the next.
 * @param number The page.
 * @param out Receives the rooms and the links.
 * @return False for a page with a route that found no way on.
 */
static bool try_layout(MoTechRng *rng, int number, Layout *out) {
    int order[TRIALS_COLUMNS];

    *out = (Layout){0};
    for (int i = 0; i < TRIALS_CELLS; i++) {
        out->kind[i] = NO_KIND;
    }
    const int routes = number == 0 ? add_start(rng, out, order) : add_doors(rng, out, order);
    /* One gate anywhere but in a corner, or two of them, one on each side. The climb starts with one. */
    if (number > 0 && chance(rng, 1, 3)) {
        out->gate[out->gates++] = GATE_ROW * TRIALS_COLUMNS + draw(rng, 0, 3);
        out->gate[out->gates++] = GATE_ROW * TRIALS_COLUMNS + draw(rng, 4, TRIALS_COLUMNS);
    } else {
        out->gate[out->gates++] = GATE_ROW * TRIALS_COLUMNS + draw(rng, 1, TRIALS_COLUMNS - 1);
    }
    for (int i = 0; i < out->gates; i++) {
        out->kind[out->gate[i]] = TRIALS_BOSS;
    }
    /* The first route always reaches a gate, and it is a drawn one, so nobody knows which one is safe. */
    shuffle(rng, order, routes);
    for (int i = 0; i < routes; i++) {
        if (!climb(rng, out, order[i], i > 0)) {
            return false;
        }
    }
    drop_gates(out);
    for (int left = draw(rng, 2, 5); left > 0 && add_link(rng, out, true); left--) {
    }
    for (int left = draw(rng, 1, 4); left > 0 && add_link(rng, out, false); left--) {
    }
    add_wardens(rng, out, number);
    return true;
}

/**
 * Lays out a page. Now and then the web leaves a route no way on, and the page is drawn again with the next numbers of its stream.
 * @param seed The seed of the climb.
 * @param number The page.
 * @param out Receives the rooms and the links.
 */
static void lay_out(uint64_t seed, int number, Layout *out) {
    MoTechRng rng = stream(seed, "monkeywars.trials.section.1", (uint64_t)number);
    while (!try_layout(&rng, number, out)) {
    }
}

/**
 * Tells whether a gate opens a door of the next page: each door belongs to the nearest gate, and a gate with none opens the one
 * nearest to it.
 * @param out The layout with the gates.
 * @param next The layout of the next page.
 * @param gate The place of the gate.
 * @param door The place of the door.
 * @return True for a door it opens.
 */
static bool opens_door(const Layout *out, const Layout *next, int gate, int door) {
    int away[GATES_MOST][DOORS_MOST], own = 0, nearest = 0;
    for (int g = 0; g < out->gates; g++) {
        for (int d = 0; d < next->doors; d++) {
            away[g][d] = abs(column_of(out->gate[g]) - next->door[d]);
        }
    }
    const int other = out->gates > 1 ? 1 - gate : gate;
    for (int d = 0; d < next->doors; d++) {
        own += away[gate][d] <= away[other][d];
        nearest = away[gate][d] < away[gate][nearest] ? d : nearest;
    }
    return own > 0 ? away[gate][door] <= away[other][door] : door == nearest;
}

/* ---- the themes -------------------------------------------------------------------------------------------------- */

/**
 * Lists the arenas a pack gives to rooms with no boss.
 * @param pack The pack.
 * @param out Receives the levels, or nullptr to count them alone.
 * @return How many there are.
 */
static int pack_arenas(const Pack_Additive *pack, Pool *out) {
    int count = 0;
    for (size_t i = 0; i < pack->arena_count && count < POOL_MOST; i++) {
        const int level = (int)pack->arenas[i].level;
        if (!pack->arenas[i].hidden && !TrialsBoss_OwnsLevel(level)) {
            if (out != nullptr) {
                out->value[count] = level;
            }
            count++;
        }
    }
    if (out != nullptr) {
        out->count = count;
    }
    return count;
}

/**
 * Finds the pack a block of floors is themed after.
 * @param seed The seed of the climb.
 * @param number The page.
 * @param row The floor on the page, from 0.
 * @return The pack, or nullptr for the cartridge.
 */
static const Pack_Additive *theme_of(uint64_t seed, int number, int row) {
    MoTechRng rng = stream(seed, "monkeywars.trials.theme.1", (uint64_t)number << 1U | (unsigned)(row / BLOCK_ROWS));
    int packs = 0;

    for (size_t i = 0; i < Pack_AdditiveCount(); i++) {
        packs += pack_arenas(Pack_AdditiveAt(i), nullptr) > 0;
    }
    int at = draw(&rng, 0, packs + 1);
    for (size_t i = 0; at > 0 && i < Pack_AdditiveCount(); i++) {
        const Pack_Additive *pack = Pack_AdditiveAt(i);
        at -= pack_arenas(pack, nullptr) > 0;
        if (at == 0) {
            return pack;
        }
    }
    return nullptr;
}

/* ---- the rooms --------------------------------------------------------------------------------------------------- */

/**
 * Fills a pool with the fighters a room draws its bots from.
 * @param pack The theme, or nullptr for the cartridge.
 * @param wanted The bots of the room.
 * @param out Receives them: those of the pack when it has enough, else those of the cartridge and the pack together.
 */
static void fighters_of(const Pack_Additive *pack, int wanted, Pool *out) {
    out->count = 0;
    for (size_t i = 0; pack != nullptr && i < Pack_CastCount() && out->count < POOL_MOST - FIGHTERS; i++) {
        const Pack_Character *character = Pack_CastAt(i);
        if (Pack_CharacterOffered(character) && strcmp(character->pack, pack->id) == 0) {
            out->value[out->count++] = PACK_CHARACTER_FIRST + (int)i;
        }
    }
    if (out->count > 0 && out->count >= wanted) {
        return;
    }
    static const uint8_t fighters[FIGHTERS] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 17, 18};
    for (int i = 0; i < FIGHTERS; i++) {
        out->value[out->count++] = fighters[i];
    }
}

/**
 * Seats the bots of a room.
 * @param rng The stream of the room.
 * @param pack The theme, or nullptr.
 * @param count How many there are.
 * @param tier Their tier.
 * @param room Receives them. Its boss is none of them.
 */
static void add_bots(MoTechRng *rng, const Pack_Additive *pack, int count, int tier, TrialsRoom *room) {
    Pool pool = {.count = 0};
    fighters_of(pack, count + 1, &pool);
    for (int i = 0; i < pool.count; i++) {
        if (pool.value[i] == TrialsBoss_Champion(room->boss)) {
            pool.value[i] = pool.value[--pool.count];
        }
    }
    for (int i = 0; i < count; i++) {
        room->bot[room->bots++] = (TrialsBot){.character = (int16_t)take(rng, &pool), .tier = (uint8_t)tier};
    }
}

/**
 * Fills a pool with the bosses of the stories by their place in TrialsBoss_At.
 * @param out Receives them.
 */
static void story_bosses(Pool *out) {
    out->count = 0;
    for (int i = 0; TrialsBoss_At(i) != nullptr && out->count < POOL_MOST; i++) {
        out->value[out->count++] = i;
    }
}

/**
 * Picks the boss of a gate. The bosses come from a shuffled deck, so all of them come before one comes again.
 * @param seed The seed of the climb.
 * @param number The page.
 * @param gate The place of the gate on its page.
 * @return The place of the boss in TrialsBoss_At.
 */
static int gate_boss(uint64_t seed, int number, int gate) {
    Pool deck = {.count = 0};
    story_bosses(&deck);
    const int64_t turn = (int64_t)number * GATES_MOST + gate;
    const int64_t used = deck.count > 0 ? turn / deck.count : 0; /* the cartridge has bosses, so the deck is never empty */
    MoTechRng rng = stream(seed, "monkeywars.trials.boss.1", (uint64_t)used);
    shuffle(&rng, deck.value, deck.count);
    /* Where one deck ends between the two gates of a page, the next one may start with the same boss. */
    if (gate > 0 && card(&deck, turn) == gate_boss(seed, number, 0)) {
        return card(&deck, turn + 1);
    }
    return card(&deck, turn);
}

/**
 * Names the boss of a story that stands between the doors and the gates, none of those at the gates.
 * @param seed The seed of the climb.
 * @param room The room, which receives the boss and its arena.
 * @param place The place of the room among those of its page with a boss that is no gate, moved on by each reroll.
 */
static void add_story_boss(uint64_t seed, TrialsRoom *room, int place) {
    const int number = TrialsRoom_Page(room->id);
    Pool deck = {.count = 0}, kept = {.count = 0};
    MoTechRng rng = stream(seed, "monkeywars.trials.warden.1", (uint64_t)number);
    story_bosses(&deck);
    for (int i = 0; i < deck.count; i++) {
        if (deck.value[i] != gate_boss(seed, number, 0) && deck.value[i] != gate_boss(seed, number, 1)) {
            kept.value[kept.count++] = deck.value[i];
        }
    }
    shuffle(&rng, kept.value, kept.count);
    Com_Text(room->boss, sizeof room->boss, "%s", TrialsBoss_At(card(&kept, place)));
}

/**
 * Names the mini-boss of a room: a champion of the cartridge, or as often one of the packs.
 * @param rng The stream of the room.
 * @param seed The seed of the climb.
 * @param room The room, which receives the mini-boss.
 * @param place The place of the room among those of its page with a boss that is no gate, moved on by each reroll.
 */
static void add_mini_boss(MoTechRng *rng, uint64_t seed, TrialsRoom *room, int place) {
    const char *names[2][POOL_MOST] = {{nullptr}}, *name;
    Pool side[2] = {{.count = 0}, {.count = 0}};
    MoTechRng order = stream(seed, "monkeywars.trials.mini.1", (uint64_t)TrialsRoom_Page(room->id));

    for (int i = 0; (name = TrialsBoss_ChampionAt(i)) != nullptr; i++) {
        const int mod = TrialsBoss_IsPack(name);
        if (TrialsBoss_Champion(name) >= 0 && side[mod].count < POOL_MOST) {
            names[mod][side[mod].count] = name;
            side[mod].count++;
        }
    }
    for (int mod = 0; mod < 2; mod++) {
        for (int i = 0; i < side[mod].count; i++) {
            side[mod].value[i] = i;
        }
        shuffle(&order, side[mod].value, side[mod].count);
    }
    const int mod = side[1].count > 0 && chance(rng, 1, 2);
    name = names[mod][card(&side[mod], place)];
    Com_Text(room->boss, sizeof room->boss, "%s", name != nullptr ? name : ""); /* the cartridge has champions, so there is one */
}

/**
 * Picks the arena of a room from the shuffled deck of its block, so neighbours play in different ones.
 * @param seed The seed of the climb.
 * @param pack The theme, or nullptr.
 * @param room The room, with its number and its mode.
 * @param place The place of the room on its page.
 * @param rerolls How often the room was rerolled.
 * @return The level.
 */
static int pick_arena(uint64_t seed, const Pack_Additive *pack, const TrialsRoom *room, int place, int rerolls) {
    /* The decks of the cartridge in the order of their stream numbers. */
    static const struct {
        const uint8_t *level;
        int count, number;
    } decks[] = {[TRIALS_FRAG_TAG] = {k_tags, sizeof k_tags, 1},
                 [TRIALS_BLOODLUST] = {k_frags, sizeof k_frags, 0},
                 [TRIALS_TEAM] = {k_teams, sizeof k_teams, 2}};
    const uint64_t number = (uint64_t)TrialsRoom_Page(room->id) << 8U;
    Pool deck = {.count = 0};
    MoTechRng rng;

    if (pack != nullptr) {
        const int block = TrialsRoom_Cell(room->id) / TRIALS_COLUMNS / BLOCK_ROWS;
        (void)pack_arenas(pack, &deck);
        rng = stream(seed, "monkeywars.trials.packdeck.1", number | (unsigned)block);
    } else {
        deck.count = decks[room->mode].count;
        for (int i = 0; i < deck.count; i++) {
            deck.value[i] = decks[room->mode].level[i];
        }
        rng = stream(seed, "monkeywars.trials.deck.1", number | (unsigned)decks[room->mode].number);
    }
    shuffle(&rng, deck.value, deck.count);
    return card(&deck, place + rerolls * 5);
}

/**
 * Draws the mode of a room of the cartridge.
 * @param kind The kind of the room.
 * @param roll A number from 0 to 9.
 * @return The mode.
 */
static TrialsMode pick_mode(TrialsKind kind, int roll) {
    if (kind == TRIALS_BONUS) {
        return roll < 5 ? TRIALS_BLOODLUST : TRIALS_FRAG_TAG;
    }
    const int frags = kind == TRIALS_MATCH ? 6 : 7;
    if (roll < frags) {
        return TRIALS_BLOODLUST;
    }
    return kind == TRIALS_CHALLENGE || roll < 8 ? TRIALS_TEAM : TRIALS_FRAG_TAG;
}

/**
 * Draws the reward of a room with no boss.
 * @param kind The kind of the room.
 * @param roll A number from 0 to 19.
 * @return The reward.
 */
static TrialsReward pick_reward(TrialsKind kind, int roll) {
    if (kind == TRIALS_BONUS) {
        return roll < 12 ? TRIALS_REWARD_LIFELINE : TRIALS_REWARD_WEAPON;
    }
    if (kind == TRIALS_CHALLENGE && roll < 10) {
        return TRIALS_REWARD_LIFELINE;
    }
    return kind == TRIALS_CHALLENGE && roll >= 16 ? TRIALS_REWARD_LIFE : TRIALS_REWARD_WEAPON;
}

/**
 * The smaller of two numbers.
 * @param a One number.
 * @param b The other.
 * @return The smaller one.
 */
static int least(int a, int b) {
    return a < b ? a : b;
}

/**
 * The TrialsTier of the bots of a plain room of a page.
 * @param number The number of the page.
 * @return The tier.
 */
static int tier_of(int number) {
    if (number == 0) {
        return TRIALS_EASY;
    }
    return number < 3 ? TRIALS_MEDIUM : TRIALS_HARD;
}

/**
 * Fills a room with a boss.
 * @param seed The seed of the climb.
 * @param layout The layout of the page.
 * @param rng The stream of the room.
 * @param pack The theme, or nullptr.
 * @param room The room, with its number, its kind and its links.
 * @param place The place of the room on its page.
 * @param rerolls How often the room was rerolled. A gate keeps its boss.
 */
static void fill_boss_room(uint64_t seed, const Layout *layout, MoTechRng *rng, const Pack_Additive *pack, TrialsRoom *room, int place,
                           int rerolls) {
    const int number = TrialsRoom_Page(room->id), cell = TrialsRoom_Cell(room->id);
    const int tier = tier_of(number);
    int before = 0;

    room->mode = TRIALS_TEAM;
    room->minutes = 10;
    room->respawns = 3;
    room->tier = (uint8_t)tier;
    for (int i = 0; i < cell; i++) {
        before += layout->kind[i] >= TRIALS_BOSS && row_of(i) < GATE_ROW;
    }
    before += rerolls * WARDENS_MOST;
    if (room->kind == TRIALS_MINI_BOSS) {
        add_mini_boss(rng, seed, room, before);
        const bool champion = TrialsBoss_Champion(room->boss) >= 0;
        room->tier = (uint8_t)least(TRIALS_HARD, tier + 1);
        room->level = champion ? pick_arena(seed, pack, room, place, rerolls) : TrialsBoss_Level(room->boss);
        room->reward = pick_reward(TRIALS_CHALLENGE, draw(rng, 0, 20));
        add_bots(rng, pack, champion + least(number, 2), tier, room);
        return;
    }
    if (row_of(cell) == GATE_ROW) {
        const int gate = layout->gates > 1 && layout->gate[1] == cell;
        Com_Text(room->boss, sizeof room->boss, "%s", TrialsBoss_At(gate_boss(seed, number, gate)));
        room->reward = TRIALS_REWARD_LIFE;
    } else {
        add_story_boss(seed, room, before);
        room->reward = TRIALS_REWARD_LIFELINE;
    }
    room->level = TrialsBoss_Level(room->boss);
    add_bots(rng, pack, number < 4 ? 0 : least(2, number / 4), tier, room);
}

/**
 * Fills a room. It draws from a stream of its own, so a reroll changes no other room.
 * @param seed The seed of the climb.
 * @param layout The layout of the page.
 * @param room The room, with its number, its kind and its links.
 * @param place The place of the room on its page.
 * @param rerolls How often the room was rerolled.
 */
static void fill_room(uint64_t seed, const Layout *layout, TrialsRoom *room, int place, int rerolls) {
    const int number = TrialsRoom_Page(room->id), cell = TrialsRoom_Cell(room->id);
    const Pack_Additive *pack = theme_of(seed, number, row_of(cell));
    MoTechRng rng = stream(seed, "monkeywars.trials.room.1", (uint64_t)room->id << 8U | (unsigned)rerolls);
    const bool hard = room->kind == TRIALS_CHALLENGE;

    Com_Text(room->theme, sizeof room->theme, "%s", pack != nullptr ? pack->id : "");
    if (TrialsKind_HasBoss(room->kind)) {
        fill_boss_room(seed, layout, &rng, pack, room, place, rerolls);
        return;
    }
    const int roll = draw(&rng, 0, 10);
    const bool first = number == 0 && cell < TRIALS_COLUMNS;
    /* A pack arena plays Bloodlust alone, and so does the start node of the climb. */
    room->mode = pack != nullptr || first ? TRIALS_BLOODLUST : pick_mode(room->kind, roll);
    room->level = pick_arena(seed, pack, room, place, rerolls);
    int bots = 2;
    if (room->kind == TRIALS_MATCH) {
        bots += least(number, 2);
    } else if (hard) {
        bots += 1 + least(number, 3);
    }
    add_bots(&rng, pack, bots, least(TRIALS_HARD, tier_of(number) + hard), room);
    room->minutes = 5;
    const int tags = 3 + least(number, 3), frags = 6 + 2 * least(number, 4) + 4 * hard;
    room->goal = (uint8_t)(room->mode == TRIALS_FRAG_TAG ? tags : frags);
    room->reward = pick_reward(room->kind, draw(&rng, 0, 20));
}

/**
 * Gives a page of the climb.
 * @param self Unused.
 * @param seed The seed of the climb.
 * @param number The page.
 * @param rerolls How often each cell was rerolled, or nullptr for never.
 * @param out Receives the page.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND for a page below the first or past the last number a room can have.
 */
static int give_page(void *self, uint64_t seed, int number, const TrialsRerolls *rerolls, TrialsPage *out) {
    static constexpr int PAGES = INT32_MAX / TRIALS_PAGE_STRIDE - 1;
    Layout layout, next;
    (void)self;

    if (number < 0 || number >= PAGES) {
        return MOTECH_ERR_NOT_FOUND;
    }
    lay_out(seed, number, &layout);
    lay_out(seed, number + 1, &next);
    *out = (TrialsPage){.number = number};
    for (int i = 0; number == 0 && i < layout.doors; i++) {
        out->start[out->starts++] = layout.door[i];
    }
    for (int cell = 0; cell < TRIALS_CELLS; cell++) {
        if (layout.kind[cell] == NO_KIND) {
            continue;
        }
        TrialsRoom *room = &out->room[out->rooms];
        room->id = number * TRIALS_PAGE_STRIDE + cell;
        room->kind = (TrialsKind)layout.kind[cell];
        for (int i = 0; i < layout.links; i++) {
            if (layout.from[i] == cell && room->opens < TRIALS_ROOM_OPENS) {
                room->open[room->opens++] = number * TRIALS_PAGE_STRIDE + layout.to[i];
            }
        }
        for (int g = 0; g < layout.gates; g++) {
            for (int i = 0; layout.gate[g] == cell && i < next.doors; i++) {
                if (opens_door(&layout, &next, g, i)) {
                    room->open[room->opens++] = (number + 1) * TRIALS_PAGE_STRIDE + next.door[i];
                }
            }
        }
        fill_room(seed, &layout, room, out->rooms, rerolls != nullptr ? rerolls->count[cell] : 0);
        out->rooms++;
    }
    return MOTECH_OK;
}

/**
 * The Netherscape, the endless climb. docs/TrialsGenerator.md states every draw and code/trials/tests/endless_vectors.json holds
 * nine of its pages with no pack installed. Every gate of a page opens every door of the next one, so its links name rooms of
 * that page.
 * @return The provider, which lives as long as the program.
 */
const TrialsProvider *Trials_Endless(void) {
    static const TrialsProvider provider = {
        .key = TRIALS_ENDLESS_KEY, .title = "THE NETHERSCAPE", .lives = LIVES, .rerolls = true, .endless = true, .page = give_page};
    return &provider;
}
