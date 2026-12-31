/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Whether the falls of a human lose the match. They do in a one player trial, in the campaign and in a boss room of a Trials
 * run. Two humans of a run share one count.
 */
#ifndef PORT_TRIAL_FALLS_H
#define PORT_TRIAL_FALLS_H

#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "PORT/MATCH_ROLES.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/HUMAN_SEAT.H"
#include "PORT/TRIAL_PARTNER.H"

/** The play modes that count falls: always, and in a run (TRIALS/TRIALS_MATCH.H) for a boss alone. */
enum { FALLS_MODE_TRIAL = 1, FALLS_MODE_CAMPAIGN = 4, FALLS_MODE_RUN = 5 };

/**
 * Tells whether the match counts falls. A boss room has no goal to reach and no tags, which sets it apart from any other room.
 * @return True when it does.
 */
static inline bool Trial_CountsFalls(void) {
    const int mode = g_gameSettings.controllerMode;
    return mode == FALLS_MODE_TRIAL || mode == FALLS_MODE_CAMPAIGN ||
           (mode == FALLS_MODE_RUN && g_gameSettings.counters.mode == 0 && !G_FragTagRuns());
}

/**
 * Counts a fall of a human. The two humans of a run share their count, so each of them has one less.
 * @param pool The players of the match.
 * @param fallen The human who fell.
 */
static inline void Trial_TakeFall(CPlayerPool *pool, SharedPlayer *fallen) {
    SharedPlayer *const players = (SharedPlayer *)pool->m_Players;
    for (int i = 0; i < pool->count; i++) {
        SharedPlayer *player = &players[i];
        const bool shares = g_gameSettings.controllerMode == FALLS_MODE_RUN && player->record != nullptr && player->record->enabled == 1 &&
                            Player_IsHumanSeat(player);
        if ((player == fallen || shares) && player->laps > 0) {
            player->laps--;
        }
    }
}

/**
 * Finds whose falls the view of a player counts. A bot has no falls of its own to lose, so the view of a partner counts those of the
 * people it plays with.
 * @param pool The players of the match.
 * @param viewer The player of the view.
 * @return The person who holds the count, or nullptr when no fall of the side of this player loses the match.
 */
static inline const SharedPlayer *Trial_FallsHolder(const CPlayerPool *pool, const SharedPlayer *viewer) {
    if (!Trial_CountsFalls()) {
        return nullptr;
    }
    if (Player_IsHumanSeat(viewer)) {
        return viewer;
    }
    const SharedPlayer *const players = (const SharedPlayer *)pool->m_Players;
    for (int i = 0; Seat_CountsTogether(viewer->record) && i < pool->count; i++) {
        if (Seat_CountsTogether(players[i].record) && Player_IsHumanSeat(&players[i])) {
            return &players[i];
        }
    }
    return nullptr;
}

#endif
