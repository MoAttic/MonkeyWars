/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The bot that plays Player 2 of a Trial. It is a bot in every way but these: the match start keeps its seat, it carries
 * the rack chosen for it, it is on the side of the human and a goal it reaches is a win of the human.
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
 * Tells whether two players are the human of a Trial and the partner, who never hunts that human.
 * @param a One player.
 * @param b The other.
 * @return True for the pair, in either order.
 */
static inline bool Player_AreTrialPair(const SharedPlayer *a, const SharedPlayer *b) {
    return (Seat_IsTrialPartner(a->record) && Player_IsHumanSeat(b)) || (Seat_IsTrialPartner(b->record) && Player_IsHumanSeat(a));
}

#endif
