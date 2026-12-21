/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Device registry and player assignment. See native_assign.h. */
#include "native_assign.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int live(const NativeAssignDevice *d) { return d->id[0] && d->connected; }

/* A connected device other than skip that plays this player. */
static int held_by(const NativeAssign *a, int player, int skip)
{
    for (int i = 0; i < NATIVE_ASSIGN_DEVICES; ++i)
        if (i != skip && live(&a->dev[i]) && a->dev[i].owner == player) return 1;
    return 0;
}

/* A disconnected device other than skip whose drop-out seat is this player inside a match. */
static int seat_reserved(const NativeAssign *a, int player, int skip)
{
    for (int i = 0; i < NATIVE_ASSIGN_DEVICES; ++i)
        if (i != skip && a->dev[i].id[0] && !a->dev[i].connected && a->dev[i].held == player) return 1;
    return 0;
}

/* The lowest player that holds no other device, 0 when all four do. */
static int lowest_free(const NativeAssign *a, int skip)
{
    for (int player = 1; player <= NATIVE_ASSIGN_PLAYERS; ++player)
        if (!held_by(a, player, skip)) return player;
    return 0;
}

/* R3: the players in use are 1 up to k. */
static int dense(const NativeAssign *a)
{
    unsigned used = 0;
    for (int i = 0; i < NATIVE_ASSIGN_DEVICES; ++i)
        if (live(&a->dev[i]) && a->dev[i].owner > 0) used |= 1u << a->dev[i].owner;
    int k = 0;
    while (used & (1u << (k + 1))) ++k;
    return used == ((1u << (k + 1)) - 2u);
}

/* R7: every player in use above an unused number moves down, order kept. */
static void compact(NativeAssign *a)
{
    unsigned used = 0;
    int map[NATIVE_ASSIGN_PLAYERS + 1] = {0}, next = 0;
    for (int i = 0; i < NATIVE_ASSIGN_DEVICES; ++i)
        if (live(&a->dev[i]) && a->dev[i].owner > 0) used |= 1u << a->dev[i].owner;
    for (int p = 1; p <= NATIVE_ASSIGN_PLAYERS; ++p)
        if (used & (1u << p)) map[p] = ++next;
    for (int i = 0; i < NATIVE_ASSIGN_DEVICES; ++i)
        if (live(&a->dev[i]) && a->dev[i].owner > 0) a->dev[i].owner = map[a->dev[i].owner];
}

/* The owners of every connected device (keyboard/mouse and gamepads as peers) from stored choices and the default.
 * Stored choices go first, lowest player first and oldest connection first. A device whose player another device holds
 * takes the lowest free player, or none when four are held. In auto mode with no stored choices, connected devices take
 * players sequentially from 1 in connect order up to 4. */
static void resolve(NativeAssign *a)
{
    unsigned placed = 0;
    for (int i = 0; i < NATIVE_ASSIGN_DEVICES; ++i) a->dev[i].owner = 0;
    for (int want = 1; want <= NATIVE_ASSIGN_PLAYERS; ++want) {
        for (;;) {
            int best = -1;
            for (int i = 0; i < NATIVE_ASSIGN_DEVICES; ++i) {
                const NativeAssignDevice *d = &a->dev[i];
                if (live(d) && d->stored == want && !(placed & (1u << i)) &&
                    (best < 0 || d->order < a->dev[best].order))
                    best = i;
            }
            if (best < 0) break;
            placed |= 1u << best;
            a->dev[best].owner = held_by(a, want, best) ? lowest_free(a, best) : want;
        }
    }
    if (a->auto_mode) {
        for (;;) {
            int best = -1;
            for (int i = 0; i < NATIVE_ASSIGN_DEVICES; ++i) {
                const NativeAssignDevice *d = &a->dev[i];
                if (live(d) && d->stored == NATIVE_ASSIGN_UNSET && !(placed & (1u << i)) &&
                    (best < 0 || d->order < a->dev[best].order))
                    best = i;
            }
            if (best < 0) break;
            placed |= 1u << best;
            a->dev[best].owner = lowest_free(a, best);
        }
    } else {
        int any_on = 0, first = -1;
        for (int i = 0; i < NATIVE_ASSIGN_DEVICES; ++i) {
            const NativeAssignDevice *d = &a->dev[i];
            if (!live(d)) continue;
            any_on |= d->owner > 0;
            if (d->stored == NATIVE_ASSIGN_UNSET && (first < 0 || d->order < a->dev[first].order)) first = i;
        }
        if (!any_on && first >= 0) a->dev[first].owner = lowest_free(a, first);
    }
    compact(a);
}

/* An edit keeps what every connected input plays right now, so only the edited one moves. */
static void freeze(NativeAssign *a)
{
    a->auto_mode = 0;
    for (int i = 0; i < NATIVE_ASSIGN_DEVICES; ++i)
        if (live(&a->dev[i])) a->dev[i].stored = a->dev[i].owner;
}

void native_assign_init(NativeAssign *a)
{
    memset(a, 0, sizeof *a);
    a->auto_mode = 1;
    snprintf(a->dev[0].id, sizeof a->dev[0].id, "%s", NATIVE_ASSIGN_KBM);
    a->dev[0].stored = NATIVE_ASSIGN_UNSET;
}

static int valid_player(int player) { return player >= 0 && player <= NATIVE_ASSIGN_PLAYERS; }

void native_assign_import(NativeAssign *a, const NativeAssignStore *store)
{
    native_assign_init(a);
    a->auto_mode = store->auto_assign != 0;
    if (!a->auto_mode) { /* auto_assign true means nothing was ever chosen: the default, whatever else the file holds */
        a->dev[0].stored = valid_player(store->kbm_player) ? store->kbm_player : NATIVE_ASSIGN_UNSET;
        int count = store->pad_count < NATIVE_ASSIGN_PADS ? store->pad_count : NATIVE_ASSIGN_PADS;
        for (int i = 0; i < count; ++i) {
            NativeAssignDevice *d = &a->dev[1 + i];
            snprintf(d->id, sizeof d->id, "%s", store->pad[i].id);
            d->stored = valid_player(store->pad[i].player) ? store->pad[i].player : NATIVE_ASSIGN_UNSET;
        }
    }
    resolve(a); /* a stored choice is made to fit as each device connects, the file keeps what it said */
}

void native_assign_set_kbm_present(NativeAssign *a, int present)
{
    if (present) (void)native_assign_connect(a, NATIVE_ASSIGN_KBM);
    else (void)native_assign_disconnect(a, NATIVE_ASSIGN_KBM);
}

void native_assign_export(const NativeAssign *a, NativeAssignStore *store)
{
    memset(store, 0, sizeof *store);
    store->auto_assign = a->auto_mode;
    store->kbm_player = a->dev[0].stored;
    for (int i = 1; i < NATIVE_ASSIGN_DEVICES; ++i) {
        const NativeAssignDevice *d = &a->dev[i];
        if (!d->id[0] || d->stored == NATIVE_ASSIGN_UNSET) continue;
        snprintf(store->pad[store->pad_count].id, NATIVE_ASSIGN_ID_MAX, "%s", d->id);
        store->pad[store->pad_count++].player = d->stored;
    }
}

void native_assign_pad_id(const NativeAssign *a, const char *guid, char *out, size_t cap)
{
    /* The table holds NATIVE_ASSIGN_PADS pads, so at most that many ids of one guid are connected and one of the first
     * NATIVE_ASSIGN_PADS + 1 numbers is free. */
    for (int n = 1; n <= NATIVE_ASSIGN_PADS + 1; ++n) {
        snprintf(out, cap, "pad:%s:%d", guid, n);
        const int i = native_assign_find(a, out);
        if (i < 0 || !a->dev[i].connected) return;
    }
    abort(); /* more connected pads than the table holds: the table is corrupt */
}

int native_assign_find(const NativeAssign *a, const char *id)
{
    if (!id || !id[0]) return -1;
    for (int i = 0; i < NATIVE_ASSIGN_DEVICES; ++i)
        if (a->dev[i].id[0] && !strcmp(a->dev[i].id, id)) return i;
    return -1;
}

/* A free table entry, or the oldest forgotten pad, or -1 when all sixteen are in use or kept by a choice. */
static int room_for_pad(NativeAssign *a)
{
    int oldest = -1;
    for (int i = 1; i < NATIVE_ASSIGN_DEVICES; ++i) {
        const NativeAssignDevice *d = &a->dev[i];
        if (!d->id[0]) return i;
        if (d->connected) continue;
        const int worse = oldest < 0 || (d->stored == NATIVE_ASSIGN_UNSET) > (a->dev[oldest].stored == NATIVE_ASSIGN_UNSET) ||
                          ((d->stored == NATIVE_ASSIGN_UNSET) == (a->dev[oldest].stored == NATIVE_ASSIGN_UNSET) &&
                           d->order < a->dev[oldest].order);
        if (worse) oldest = i;
    }
    if (oldest >= 0) memset(&a->dev[oldest], 0, sizeof a->dev[oldest]);
    return oldest;
}

int native_assign_connect(NativeAssign *a, const char *id)
{
    if (!id || !id[0] || strlen(id) >= NATIVE_ASSIGN_ID_MAX) return -1;
    int i = native_assign_find(a, id);
    if (i < 0) {
        i = room_for_pad(a);
        if (i < 0) return -1;
        memset(&a->dev[i], 0, sizeof a->dev[i]);
        snprintf(a->dev[i].id, sizeof a->dev[i].id, "%s", id);
        a->dev[i].stored = NATIVE_ASSIGN_UNSET;
    }
    NativeAssignDevice *d = &a->dev[i];
    if (d->connected) return i;
    d->connected = 1;
    /* A device reclaiming its match seat keeps its place when the roster unlocks. */
    if (!d->held) d->order = ++a->next_order;
    d->owner = 0;
    if (!a->locked) resolve(a);
    else {
        /* the roster is fixed, nothing moves: a device returns to the player its drop-out or choice left it, or takes
         * player 1 when the match started with no device assigned to player 1 at all */
        const int back = d->held > 0 ? d->held : d->stored;
        if (back > 0 && !held_by(a, back, i)) d->owner = back;
        else if (d->stored == NATIVE_ASSIGN_UNSET && !held_by(a, 1, i) && !seat_reserved(a, 1, i)) d->owner = 1;
    }
    d->held = 0;
    return i;
}

int native_assign_disconnect(NativeAssign *a, const char *id)
{
    const int i = native_assign_find(a, id);
    if (i < 0 || !a->dev[i].connected) return 0;
    const int was = a->dev[i].owner;
    a->dev[i].connected = 0;
    a->dev[i].owner = 0;
    if (a->locked) a->dev[i].held = was; /* keep its seat for the replug */
    else if (i > 0 && a->dev[i].stored == NATIVE_ASSIGN_UNSET) memset(&a->dev[i], 0, sizeof a->dev[i]); /* derived only, nothing to keep */
    else if (i == 0 && a->dev[0].stored == NATIVE_ASSIGN_UNSET) { a->dev[0].order = 0; a->dev[0].held = 0; }
    if (!a->locked) resolve(a); /* higher players move down, a waiting device takes its place */
    return 1;
}

/* What setting input i to player p (1..4) would leave, swapping with any device that holds p, or 0 when it breaks R3
 * or is not possible. An input that is off takes no number another input holds, it would turn that input off. */
static int try_set(const NativeAssign *in, int i, int player, NativeAssign *out)
{
    if (in->locked || i < 0 || !live(&in->dev[i]) || player < 1 || player > NATIVE_ASSIGN_PLAYERS) return 0;
    *out = *in;
    NativeAssignDevice *d = &out->dev[i];
    for (int k = 0; k < NATIVE_ASSIGN_DEVICES; ++k) {
        if (k == i || !live(&out->dev[k]) || out->dev[k].owner != player) continue;
        if (!d->owner) return 0;
        out->dev[k].owner = d->owner; /* the swap */
        break;
    }
    d->owner = player;
    return dense(out);
}

static void commit(NativeAssign *a, const NativeAssign *edited)
{
    *a = *edited;
    freeze(a);
}

int native_assign_choices(const NativeAssign *a, const char *id, int out[NATIVE_ASSIGN_PLAYERS])
{
    const int i = native_assign_find(a, id);
    int count = 0;
    NativeAssign tried;
    for (int p = 1; i >= 0 && p <= NATIVE_ASSIGN_PLAYERS; ++p)
        if (try_set(a, i, p, &tried)) out[count++] = p;
    return count;
}

int native_assign_plug(NativeAssign *a, const char *id, int on)
{
    const int i = native_assign_find(a, id);
    if (a->locked || i < 0 || !live(&a->dev[i])) return 0;
    NativeAssign edited = *a;
    if (!on) {
        if (!a->dev[i].owner) return 1;
        /* Player 1 is never unplugged: its input stops only when another input moves down to play it. */
        if (a->dev[i].owner == 1 && !held_by(a, 2, i)) return 0;
        edited.dev[i].owner = 0;
        compact(&edited);
    } else {
        if (a->dev[i].owner) return 1;
        const int target = lowest_free(a, i);
        if (!target || !try_set(a, i, target, &edited)) return 0;
    }
    commit(a, &edited);
    return 1;
}

int native_assign_set(NativeAssign *a, const char *id, int player)
{
    if (!valid_player(player)) return 0;
    if (player == 0) return native_assign_plug(a, id, 0);
    NativeAssign edited;
    if (!try_set(a, native_assign_find(a, id), player, &edited)) return 0;
    commit(a, &edited);
    return 1;
}

unsigned native_assign_plugged_players(const NativeAssign *a)
{
    unsigned plugged = 1u; /* Player 1 is always plugged in */
    for (int player = 2; player <= NATIVE_ASSIGN_PLAYERS; ++player)
        if (held_by(a, player, -1)) plugged |= 1u << (player - 1);
    return plugged;
}

int native_assign_player_selectable(unsigned plugged, int player)
{
    if (player < 1 || player > NATIVE_ASSIGN_PLAYERS) return 0;
    return player == 1 || (plugged & (1u << (player - 2))) != 0;
}

int native_assign_player_toggleable(unsigned plugged, int player)
{
    return player != 1 && native_assign_player_selectable(plugged, player);
}

int native_assign_player_device(const NativeAssign *a, int player)
{
    if (player < 1 || player > NATIVE_ASSIGN_PLAYERS) return -1;
    for (int i = 0; i < NATIVE_ASSIGN_DEVICES; ++i)
        if (live(&a->dev[i]) && a->dev[i].owner == player) return i;
    return -1;
}

/* The oldest connected input that plays nobody, or -1. */
static int spare_input(const NativeAssign *a)
{
    int best = -1;
    for (int i = 0; i < NATIVE_ASSIGN_DEVICES; ++i)
        if (live(&a->dev[i]) && !a->dev[i].owner && (best < 0 || a->dev[i].order < a->dev[best].order)) best = i;
    return best;
}

int native_assign_player_plug(NativeAssign *a, int player, int on)
{
    if (a->locked || player < 1 || player > NATIVE_ASSIGN_PLAYERS) return 0;
    const int holder = native_assign_player_device(a, player);
    if (on && (holder >= 0 || player == 1)) return 1; /* already plugged in */
    if (!on && player == 1) return 0;                 /* Player 1 is never unplugged */
    if (!on && holder < 0) return 1;                  /* already out */
    if (!native_assign_player_toggleable(native_assign_plugged_players(a), player)) return 0;
    NativeAssign edited = *a;
    if (!on) {
        edited.dev[holder].owner = 0;
        compact(&edited);
    } else {
        const int spare = spare_input(a);
        if (spare < 0 || !try_set(a, spare, player, &edited)) return 0;
    }
    commit(a, &edited);
    return 1;
}

int native_assign_player_give(NativeAssign *a, int player, const char *id)
{
    const int i = native_assign_find(a, id);
    if (a->locked || i < 0 || !live(&a->dev[i]) || player < 1 || player > NATIVE_ASSIGN_PLAYERS) return 0;
    if (!native_assign_player_selectable(native_assign_plugged_players(a), player)) return 0;
    if (a->dev[i].owner == player) return 1;
    NativeAssign edited = *a;
    const int holder = native_assign_player_device(a, player);
    if (a->dev[i].owner > 0) {
        if (!try_set(a, i, player, &edited)) return 0; /* a swap, or a move that keeps the players contiguous */
    } else if (holder >= 0) {
        edited.dev[holder].owner = 0; /* the player's input hands over and plays nobody */
        edited.dev[i].owner = player;
    } else if (!try_set(a, i, player, &edited)) {
        return 0;
    }
    if (!dense(&edited)) return 0;
    commit(a, &edited);
    return 1;
}

int native_assign_auto(NativeAssign *a)
{
    if (a->locked) return 0;
    a->auto_mode = 1;
    for (int i = 0; i < NATIVE_ASSIGN_DEVICES; ++i) a->dev[i].stored = NATIVE_ASSIGN_UNSET;
    for (int i = 1; i < NATIVE_ASSIGN_DEVICES; ++i)
        if (a->dev[i].id[0] && !a->dev[i].connected) memset(&a->dev[i], 0, sizeof a->dev[i]);
    resolve(a);
    return 1;
}

static int live_present(const NativeAssign *a, int port)
{
    if (port == 0) return 1;
    for (int i = 0; i < NATIVE_ASSIGN_DEVICES; ++i)
        if (a->dev[i].id[0] && a->dev[i].connected && a->dev[i].owner == port + 1) return 1;
    return 0;
}

void native_assign_lock(NativeAssign *a, int locked)
{
    locked = locked != 0;
    if (locked == a->locked) return;
    if (locked)
        for (int p = 0; p < NATIVE_ASSIGN_PLAYERS; ++p) a->roster[p] = live_present(a, p);
    a->locked = locked;
    if (!locked) {
        memset(a->roster, 0, sizeof a->roster);
        for (int i = 0; i < NATIVE_ASSIGN_DEVICES; ++i) {
            NativeAssignDevice *d = &a->dev[i];
            if (i > 0 && d->id[0] && !d->connected && d->stored == NATIVE_ASSIGN_UNSET) memset(d, 0, sizeof *d); /* seats kept in the match */
            else if (i == 0 && !d->connected && d->stored == NATIVE_ASSIGN_UNSET) d->order = 0;
            d->held = 0;
        }
        resolve(a);
    }
}

int native_assign_owner(const NativeAssign *a, const char *id)
{
    const int i = native_assign_find(a, id);
    return i >= 0 ? a->dev[i].owner : 0;
}

int native_assign_kbm_port(const NativeAssign *a) { return a->dev[0].connected ? a->dev[0].owner - 1 : -1; }

int native_assign_pad_for_port(const NativeAssign *a, int port)
{
    if (port < 0 || port >= NATIVE_ASSIGN_PLAYERS) return -1;
    for (int i = 1; i < NATIVE_ASSIGN_DEVICES; ++i)
        if (a->dev[i].id[0] && a->dev[i].connected && a->dev[i].owner == port + 1) return i;
    return -1;
}

int native_assign_port_present(const NativeAssign *a, int port)
{
    if (port < 0 || port >= NATIVE_ASSIGN_PLAYERS) return 0;
    if (port == 0) return 1;
    return live_present(a, port) && (!a->locked || a->roster[port]);
}
