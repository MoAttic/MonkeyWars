/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The bot that plays Player 2 of a Trial. It is a bot in every way but these: the match start keeps its seat, it carries
 * the rack chosen for it, it is on the side of the human and a goal it reaches is a win of the human. In a run all who play for the
 * people count together in every room. The Trials of the cartridge keep its rules: only a team or a flag match counts together.
 */
#ifndef PORT_TRIAL_PARTNER_H
#define PORT_TRIAL_PARTNER_H

#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/HUMAN_SEAT.H"

/** Who a partner is: none, the bot chosen for Player 2, or the ally a run brought along for one match. */
typedef enum TrialPartner { PARTNER_NONE, PARTNER_CHOSEN, PARTNER_ALLY } TrialPartner;

/** The play modes of a Trial with two players: the one of the cartridge and the one of a run (TRIALS/TRIALS_MATCH.H). */
enum { PARTNER_MODE_TWO_PLAYER = 2, PARTNER_MODE_RUN = 5 };

/**
 * Tells whether a seat holds the partner. The mark of an old Trial counts for nothing in another play mode.
 * @param record The seat.
 * @return True for the partner.
 */
static inline bool Seat_IsTrialPartner(const Shared_PlayerSettingsRecord *record) {
    const int mode = g_gameSettings.controllerMode;
    return record != nullptr && record->partner != 0 && record->enabled == 1 && record->locked == 1 &&
           (mode == PARTNER_MODE_TWO_PLAYER || mode == PARTNER_MODE_RUN);
}

/**
 * Tells whether a goal of a player is one of the humans.
 * @param player The player.
 * @return True for a human and for the partner.
 */
static inline bool Player_IsTrialSide(const SharedPlayer *player) {
    return Player_IsHumanSeat(player) || Seat_IsTrialPartner(player->record);
}

/**
 * Tells whether a seat counts together with the others who play for the people. It does in a run, whatever the mode of the room.
 * @param record The seat.
 * @return True for a person, the partner and the ally of a run.
 */
static inline bool Seat_CountsTogether(const Shared_PlayerSettingsRecord *record) {
    return record != nullptr && g_gameSettings.controllerMode == PARTNER_MODE_RUN && record->enabled == 1 &&
           (record->locked == 0 || record->partner != PARTNER_NONE);
}

/**
 * Gives the frags a player is shown in a match without teams.
 * @param record The seat.
 * @return Those of all who count together with it, or its own.
 */
static inline int Seat_SideFrags(const Shared_PlayerSettingsRecord *record) {
    int frags = 0;
    if (!Seat_CountsTogether(record)) {
        return record->score;
    }
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        const Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[i];
        frags += Seat_CountsTogether(seat) ? seat->score : 0;
    }
    return frags;
}

/**
 * Gives the tags a player is shown.
 * @param record The seat.
 * @return Those of all who count together with it, or its own.
 */
static inline int Seat_SideTags(const Shared_PlayerSettingsRecord *record) {
    int tags = 0;
    if (!Seat_CountsTogether(record)) {
        return record->resultScore;
    }
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        const Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[i];
        tags += Seat_CountsTogether(seat) ? seat->resultScore : 0;
    }
    return tags;
}

/**
 * Tells whether two players are the human of a Trial and the partner, who never hunts that human, or count together in a run.
 * @param a One player.
 * @param b The other.
 * @return True for the pair, in either order.
 */
static inline bool Player_AreTrialPair(const SharedPlayer *a, const SharedPlayer *b) {
    return (Seat_IsTrialPartner(a->record) && Player_IsHumanSeat(b)) || (Seat_IsTrialPartner(b->record) && Player_IsHumanSeat(a)) ||
           (Seat_CountsTogether(a->record) && Seat_CountsTogether(b->record));
}

#endif
