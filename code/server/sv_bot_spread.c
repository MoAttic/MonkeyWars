/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "server/sv_bot_spread.h"

#include <math.h>

static constexpr float METRE = 50.0F;    /* game units */
static constexpr float LINKED = 300.0F;  /* six metres join two fighters to one cluster */
static constexpr float TOUCHES = 100.0F; /* two metres, a little more than two bodies side by side */
static constexpr float ZONE = 500.0F;    /* the edge of a zone, ten metres */

/** The fighters alive at one tick. */
typedef struct Crowd {
    int count;
    const float *at[COM_SEAT_MAX];
} Crowd;

/**
 * Gives the distance of two places.
 *
 * @param a One place.
 * @param b The other.
 * @return The distance in game units.
 */
static float apart(const float *a, const float *b) {
    return hypotf(hypotf(a[0] - b[0], a[1] - b[1]), a[2] - b[2]);
}

/**
 * Gives the fighter that stands for the cluster of another.
 *
 * @param parents The fighter each one is joined to, itself for the one that stands for a cluster.
 * @param fighter The fighter.
 * @return The one that stands for its cluster.
 */
static int root_of(const int *parents, int fighter) {
    while (parents[fighter] != fighter)
        fighter = parents[fighter];
    return fighter;
}

/**
 * Adds the clusters of one tick. Fighters near one another form one, also over others between them.
 *
 * @param spread The sums.
 * @param crowd The fighters.
 */
static void take_clusters(Sv_BotSpread *spread, const Crowd *crowd) {
    int parents[COM_SEAT_MAX];
    uint32_t sizes[COM_SEAT_MAX] = {0};
    for (int i = 0; i < crowd->count; ++i)
        parents[i] = i;
    for (int i = 0; i < crowd->count; ++i)
        for (int j = 0; j < i; ++j)
            if (apart(crowd->at[i], crowd->at[j]) < LINKED)
                parents[root_of(parents, i)] = root_of(parents, j);
    for (int i = 0; i < crowd->count; ++i)
        ++sizes[root_of(parents, i)];
    uint32_t largest = 0;
    for (int i = 0; i < crowd->count; ++i) {
        if (sizes[i] > largest)
            largest = sizes[i];
        if (sizes[i] >= SV_SPREAD_PACK)
            spread->packed += sizes[i];
    }
    spread->largest += largest;
}

/**
 * Tells whether two places lie in one zone.
 *
 * @param a One place.
 * @param b The other.
 * @return True for one zone.
 */
static bool same_zone(const float *a, const float *b) {
    for (int axis = 0; axis < 3; ++axis)
        if (floorf(a[axis] / ZONE) != floorf(b[axis] / ZONE))
            return false;
    return true;
}

/**
 * Adds the zones that hold a fighter.
 *
 * @param spread The sums.
 * @param crowd The fighters.
 */
static void take_zones(Sv_BotSpread *spread, const Crowd *crowd) {
    for (int i = 0; i < crowd->count; ++i) {
        bool first = true;
        for (int j = 0; j < i; ++j)
            first = first && !same_zone(crowd->at[i], crowd->at[j]);
        spread->zones += first;
    }
}

/**
 * Adds the distance of each fighter to the nearest other one.
 *
 * @param spread The sums.
 * @param crowd The fighters, two or more.
 */
static void take_nearest(Sv_BotSpread *spread, const Crowd *crowd) {
    for (int i = 0; i < crowd->count; ++i) {
        float nearest = INFINITY;
        for (int j = 0; j < crowd->count; ++j)
            if (j != i)
                nearest = fminf(nearest, apart(crowd->at[i], crowd->at[j]));
        spread->nearest += (double)nearest;
    }
}

/**
 * Counts how long each pair is in touch. A block counts once, when it gets long enough.
 *
 * @param spread The sums.
 * @param places The places of all seats.
 */
static void take_touch(Sv_BotSpread *spread, const Sv_BotPlace *places) {
    for (int i = 0; i < COM_SEAT_MAX; ++i) {
        for (int j = 0; j < i; ++j) {
            const bool both = places[i].alive && places[j].alive;
            if (!both || apart(places[i].at, places[j].at) >= TOUCHES) {
                spread->touch[i][j] = 0;
                continue;
            }
            ++spread->contact;
            spread->blocks += ++spread->touch[i][j] == SV_SPREAD_BLOCK;
        }
    }
}

void Sv_BotSpreadStep(Sv_BotSpread *spread, const Sv_BotPlace places[COM_SEAT_MAX]) {
    Crowd crowd = {0};
    for (int i = 0; i < COM_SEAT_MAX; ++i) {
        spread->deaths += spread->lived[i] && !places[i].alive;
        spread->lived[i] = places[i].alive;
        if (!places[i].alive)
            continue;
        crowd.at[crowd.count++] = places[i].at;
    }
    take_touch(spread, places);
    if (crowd.count < 2)
        return;
    ++spread->ticks;
    spread->fighters += (uint64_t)crowd.count;
    take_clusters(spread, &crowd);
    take_zones(spread, &crowd);
    take_nearest(spread, &crowd);
}

Sv_BotSpreadMeans Sv_BotSpreadRead(const Sv_BotSpread *spread) {
    if (spread->ticks == 0)
        return (Sv_BotSpreadMeans){0};
    const double ticks = (double)spread->ticks;
    const double fighters = (double)spread->fighters;
    return (Sv_BotSpreadMeans){.fighters = fighters / ticks,
                               .nearest = spread->nearest / fighters / (double)METRE,
                               .largest = (double)spread->largest / ticks,
                               .packed = (double)spread->packed / fighters,
                               .zones = (double)spread->zones / ticks};
}
