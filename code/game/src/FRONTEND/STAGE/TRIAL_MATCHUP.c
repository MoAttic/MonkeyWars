/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The fighters of a Trial while its matchup stands. See PORT/TRIAL_MATCHUP.H.
 */
#include "PORT/TRIAL_MATCHUP.H"

#include <ctype.h>

#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/RESULTS_HEADING_CHARACTER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "FRONTEND/STAGE_PLACESTAGEOPPONENTS.H"
#include "PORT/FIGHTER_ROSTER.H"
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/GAME_OPTIONS.H"
#include "PORT/RUNNER_MATCH.H"
#include "PORT/TRIAL_PARTNER.H"
#include "modes/modes.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "ui/screens/trial_matchup.h"

extern struct ResultsHeadingCharacter g_resultCharacterHeadings[]; /* by roster row */

/** The side of the people in a match with teams. */
enum { SIDE_PEOPLE = 0 };

static_assert(RUNNER_SLOTS == COM_SEAT_MAX, "every seat can be joined");

/** What stood before the matchup. */
static struct {
    bool stands;
    Shared_Game settings;
    Preset *preset;
} s_before;

/** Whether the match of the matchup was entered and has not taken its random numbers yet. */
static bool s_entered;

void Matchup_Seat(void) {
    Matchup_Leave();
    s_entered = false;
    s_before.settings = g_gameSettings;
    s_before.preset = g_currentStagePreset;
    s_before.stands = true;
    G_MatchReseed();
    Com_RngHold();
    Stage_SeatShown();
}

void Matchup_Enter(void) {
    s_entered = s_before.stands;
}

void Matchup_Leave(void) {
    if (!s_before.stands) {
        return;
    }
    s_before.stands = false;
    g_gameSettings = s_before.settings;
    g_currentStagePreset = s_before.preset;
    if (!s_entered) {
        Com_RngResume();
    }
}

void Matchup_TakeDraws(void) {
    if (s_entered) {
        s_entered = false;
        Com_RngResume();
    }
}

/** Tells whether a seat is a person or the bot chosen for Player 2, who both have a number. */
static bool is_player(const Shared_PlayerSettingsRecord *record) {
    const bool chosen = Seat_IsTrialPartner(record) && record->partner == PARTNER_CHOSEN;
    return record->locked == 0 || chosen;
}

/** Finds the side of a taken seat. A mate who is no partner is one only in a match with teams. */
static int side_of(const Shared_PlayerSettingsRecord *record) {
    const int kind = g_currentResultMode.kind;
    const bool teams = kind == MODES_KIND_CAPTURE_THE_FLAG || kind == MODES_KIND_TEAM_BLOOD_LUST;
    const bool mate = teams && record->rank == SIDE_PEOPLE;
    return is_player(record) || Seat_IsTrialPartner(record) || mate ? MATCHUP_OWN : MATCHUP_RIVALS;
}

/** Tells who of a side comes first, the lowest number first: the players before their mates, and a boss before his helpers. */
static int order_of(const Shared_PlayerSettingsRecord *record) {
    const bool leads = side_of(record) == MATCHUP_OWN ? is_player(record) : record->controlMode != 0;
    return leads ? 0 : 1;
}

/**
 * Lists the seats of a side in the order they are shown: the players by their seats, and all others in the order they joined, which is the
 * one the stage names them in.
 * @param side The side.
 * @param seats Receives them.
 * @return How many there are.
 */
static int seats_of(int side, const Shared_PlayerSettingsRecord *seats[MATCHUP_SIDE_MOST]) {
    int count = 0;
    for (int order = 0; order < 2; order++) {
        for (int i = 0; i < COM_SEAT_MAX && count < MATCHUP_SIDE_MOST; i++) {
            const bool players = side == MATCHUP_OWN && order == 0;
            const Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[players ? i : Runner_JoinSlot(i)];
            if (record->enabled == 1 && side_of(record) == side && order_of(record) == order) {
                seats[count++] = record;
            }
        }
    }
    return count;
}

/** Tells whether the game has a body for a seat: every pack character, and every character of the roster. */
static bool has_bust(const Shared_PlayerSettingsRecord *record) {
    return record->look != 0 || Fighter_OnRoster(record->character);
}

/** Names a seat: a player after the character, since the name of a profile comes with the match, and anybody else as the match does. */
static void name_seat(const Shared_PlayerSettingsRecord *record, MatchupFighter *out) {
    const bool character = is_player(record) && record->look == 0 && Fighter_OnRoster(record->character);
    const char *name = character ? *(const char *const *)g_resultCharacterHeadings[Fighter_RosterRow(record->character)].name : Fighter_Label(record);
    Com_Text(out->name, sizeof out->name, "%s", name);
    for (char *at = out->name; *at != '\0'; at++) {
        *at = (char)toupper((unsigned char)*at);
    }
}

int G_TrialMatchup(TrialMatchup *matchup) {
    *matchup = (TrialMatchup){0};
    if (!s_before.stands) {
        return MOTECH_ERR_NOT_FOUND;
    }
    for (int side = 0; side < MATCHUP_SIDES; side++) {
        const Shared_PlayerSettingsRecord *seats[MATCHUP_SIDE_MOST];
        MatchupSide *out = &matchup->side[side];
        out->count = seats_of(side, seats);
        for (int i = 0; i < out->count; i++) {
            out->fighter[i].portrait = Fighter_Portrait(seats[i]);
            out->fighter[i].number = is_player(seats[i]) ? i + 1 : 0;
            out->fighter[i].bust = has_bust(seats[i]);
            name_seat(seats[i], &out->fighter[i]);
        }
    }
    return MOTECH_OK;
}

const Shared_PlayerSettingsRecord *Matchup_Fighter(int corner) {
    const Shared_PlayerSettingsRecord *seats[MATCHUP_SIDE_MOST];
    if (!s_before.stands) {
        return nullptr;
    }
    const int count = seats_of(corner % 2 != 0 ? MATCHUP_RIVALS : MATCHUP_OWN, seats);
    const int alone = Matchup_Alone(count, corner >= 2);
    return alone >= 0 && has_bust(seats[alone]) ? seats[alone] : nullptr;
}
