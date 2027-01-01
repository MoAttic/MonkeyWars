/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The rules that the match types of the cartridge share. See mode_cartridge.h.
 */
#include "modes/mode_cartridge.h"

#include "motech/state.h"

/** The places of the four numbers that a table of the cartridge keeps in its match. The last two have a bit for each seat. */
enum { AT_JUDGED = 0, AT_SIDES = 4, AT_PEOPLE = 8, AT_TOGETHER = AT_PEOPLE + sizeof(Com_SeatMask) };

/**
 * Tells whether teams play the match. The people choose theirs after the start, so the table says it and not the seats.
 * @param match The match.
 * @return True for a team match.
 */
static bool by_teams(const MoTechGameMatch *match) {
    return (match->mode->traits & MOTECH_GAME_TRAIT_TEAMS) != 0;
}

/**
 * Tells whether a seat takes part.
 * @param match The match.
 * @param seat The seat.
 * @return True when it does.
 */
static bool present(const MoTechGameMatch *match, uint32_t seat) {
    return (match->seats[seat].flags & MOTECH_GAME_SEAT_PRESENT) != 0;
}

/**
 * Counts the places a side can have.
 * @param match The match.
 * @return The teams or the seats.
 */
static uint32_t side_count(const MoTechGameMatch *match) {
    return by_teams(match) ? match->team_count : match->seat_count;
}

/**
 * Tells whether a seat counts together with others.
 * @param match The match.
 * @param seat The seat.
 * @return True when it does.
 */
static bool together(const MoTechGameMatch *match, uint32_t seat) {
    return Com_SeatIn(motech_state_get_u64(&match->bytes[AT_TOGETHER]), (int)seat);
}

/**
 * Tells whether a side has anybody in it. The first of the seats that count together stands for all of them.
 * @param match The match.
 * @param side The team or the seat.
 * @return True when it does.
 */
static bool side_plays(const MoTechGameMatch *match, uint32_t side) {
    if (!by_teams(match)) {
        for (uint32_t i = 0; together(match, side) && i < side; i++) {
            if (together(match, i) && present(match, i)) {
                return false;
            }
        }
        return present(match, side);
    }
    for (uint32_t i = 0; i < match->seat_count; i++) {
        if (present(match, i) && match->seats[i].team == side) {
            return true;
        }
    }
    return false;
}

/**
 * Reads what a side has of the goal of the mode.
 * @param match The match.
 * @param side The team or the seat, which brings all that count together with it.
 * @return Its frags, or its tags or captures.
 */
static int32_t total_of(const MoTechGameMatch *match, uint32_t side) {
    const bool frags = match->mode->rules[0].kind == MOTECH_GAME_RULE_SCORE;
    if (by_teams(match)) {
        return frags ? match->teams[side].score : match->teams[side].objective;
    }
    int32_t total = 0;
    for (uint32_t i = 0; i < match->seat_count; i++) {
        if (present(match, i) && Cartridge_AreTogether(match, side, i)) {
            total += frags ? match->seats[i].score : match->seats[i].objective;
        }
    }
    return total;
}

/**
 * Tells whether a side is the one of the people.
 * @param match The match.
 * @param side The team or the seat.
 * @return True for a seat of the people, and for the team of the first seat that takes part.
 */
static bool is_people(const MoTechGameMatch *match, uint32_t side) {
    if (!by_teams(match)) {
        return Com_SeatIn(motech_state_get_u64(&match->bytes[AT_PEOPLE]), (int)side);
    }
    uint32_t first = 0;
    while (first < match->seat_count && !present(match, first)) {
        first++;
    }
    return first < match->seat_count && match->seats[first].team == side;
}

/**
 * Finds the first side at the goal that may end the match.
 * @param match The match.
 * @return The side, or MOTECH_GAME_SEAT_NONE.
 */
static uint32_t first_at_goal(const MoTechGameMatch *match) {
    const int32_t goal = match->rules[0];
    const bool people_alone = motech_state_get_u32(&match->bytes[AT_SIDES]) == CARTRIDGE_PEOPLE_ALONE;
    const uint32_t count = side_count(match);
    for (uint32_t i = 0; goal > 0 && i < count; i++) {
        /* A team's total is one read and who plays in it a walk over the seats, and this runs each tick. */
        const bool there = by_teams(match) ? total_of(match, i) >= goal && side_plays(match, i)
                                           : side_plays(match, i) && total_of(match, i) >= goal;
        const bool may_end = !people_alone || is_people(match, i);
        if (there && may_end) {
            return i;
        }
    }
    return MOTECH_GAME_SEAT_NONE;
}

/**
 * Finds the side with the most of the goal.
 * @param match The match.
 * @return The side, or MOTECH_GAME_SEAT_NONE when two share the first place.
 */
static uint32_t highest(const MoTechGameMatch *match) {
    const uint32_t count = side_count(match);
    int64_t best = INT64_MIN;
    uint32_t side = MOTECH_GAME_SEAT_NONE;
    for (uint32_t i = 0; i < count; i++) {
        if (!side_plays(match, i)) {
            continue;
        }
        const int32_t total = total_of(match, i);
        if (total > best) {
            best = total;
            side = i;
        } else if (total == best) {
            side = MOTECH_GAME_SEAT_NONE;
        }
    }
    return side;
}

/**
 * Ends the match.
 * @param match The match.
 * @param side The side that won, or MOTECH_GAME_SEAT_NONE.
 * @param rule The rule that ended it.
 */
static void end_match(MoTechGameMatch *match, uint32_t side, uint32_t rule) {
    const bool teams = by_teams(match);
    match->phase = MOTECH_GAME_PHASE_MATCH_OVER;
    match->result = (MoTechGameResult){.seat = MOTECH_GAME_SEAT_NONE, .team = MOTECH_GAME_TEAM_NONE, .rule = rule};
    if (teams) {
        match->result.team = side;
    } else {
        match->result.seat = side;
    }
}

/**
 * Sets who may end the match.
 * @param match The match.
 * @param sides Who may.
 * @param people The seats of the people.
 */
void Cartridge_SetSides(MoTechGameMatch *match, CartridgeSides sides, Com_SeatMask people) {
    motech_state_put_u32(&match->bytes[AT_SIDES], sides);
    motech_state_put_u64(&match->bytes[AT_PEOPLE], people);
}

/**
 * Sets the seats that count as one side in a match without teams.
 * @param match The match.
 * @param seats One bit for each seat.
 */
void Cartridge_SetTogether(MoTechGameMatch *match, Com_SeatMask seats) {
    motech_state_put_u64(&match->bytes[AT_TOGETHER], seats);
}

/**
 * Tells whether two seats are one, or count as one side in a match without teams.
 * @param match The match.
 * @param one A seat.
 * @param other Another seat, or the same.
 * @return True when it is so.
 */
bool Cartridge_AreTogether(const MoTechGameMatch *match, uint32_t one, uint32_t other) {
    if (one == other) {
        return true;
    }
    return together(match, one) && together(match, other);
}

/**
 * Tells whether a side is at the goal.
 * @param match The match.
 * @return True when one that may end the match is.
 */
bool Cartridge_Reached(const MoTechGameMatch *match) {
    return first_at_goal(match) != MOTECH_GAME_SEAT_NONE;
}

/**
 * Tells whether the people won.
 * @param match The match.
 * @return True when the winner is their side.
 */
bool Cartridge_PeopleWon(const MoTechGameMatch *match) {
    const uint32_t side = by_teams(match) ? match->result.team : match->result.seat;
    return side != MOTECH_GAME_SEAT_NONE && is_people(match, side);
}

/**
 * Starts the match.
 * @param step The step of the match.
 * @return MOTECH_OK.
 */
int Cartridge_Start(MoTechGameStep *step) {
    (void)step;
    return MOTECH_OK;
}

/**
 * Lets the decision after this callback judge the match.
 * @param step The step of the match.
 * @return MOTECH_OK.
 */
int Cartridge_Tick(MoTechGameStep *step) {
    motech_state_put_u32(&step->match->bytes[AT_JUDGED], 1);
    return MOTECH_OK;
}

/**
 * Ends the match at the goal, or by time. The goal counts first when both come in one tick.
 * @param step The step of the match.
 * @return MOTECH_OK.
 */
int Cartridge_Decide(MoTechGameStep *step) {
    MoTechGameMatch *match = step->match;
    if (motech_state_get_u32(&match->bytes[AT_JUDGED]) == 0) {
        return MOTECH_OK; /* a fall or a touch, which the next tick judges */
    }
    motech_state_put_u32(&match->bytes[AT_JUDGED], 0);
    const uint32_t first = first_at_goal(match);
    const int32_t time = motech_game_rule(match, MOTECH_GAME_RULE_SECONDS);
    if (first != MOTECH_GAME_SEAT_NONE) {
        const bool anyone = motech_state_get_u32(&match->bytes[AT_SIDES]) == CARTRIDGE_ANYONE;
        end_match(match, anyone ? highest(match) : first, match->mode->rules[0].kind);
    } else if (time > 0 && match->round_ticks >= (uint32_t)time) {
        end_match(match, highest(match), MOTECH_GAME_RULE_SECONDS);
    }
    return MOTECH_OK;
}

/**
 * Counts a fall in a match without teams.
 * @param step The step of the match.
 * @param victim The seat that fell.
 * @param credited The seat that caused it.
 * @return MOTECH_OK or the refusal of MoTech.
 */
int Cartridge_FallAlone(MoTechGameStep *step, uint32_t victim, uint32_t credited) {
    if (credited == MOTECH_GAME_SEAT_NONE) {
        return MOTECH_OK;
    }
    return motech_game_score(step, credited, Cartridge_AreTogether(step->match, credited, victim) ? -1 : 1, 0);
}

/**
 * Counts a fall in a team match. Two people who chose no team yet count as teammates, as the cartridge has it.
 * @param step The step of the match.
 * @param victim The seat that fell.
 * @param credited The seat that caused it.
 * @return MOTECH_OK or the refusal of MoTech.
 */
int Cartridge_FallOfTeams(MoTechGameStep *step, uint32_t victim, uint32_t credited) {
    if (credited == MOTECH_GAME_SEAT_NONE) {
        return MOTECH_OK;
    }
    const MoTechGameSeat *seats = step->match->seats;
    return motech_game_score(step, credited, seats[credited].team == seats[victim].team ? -1 : 1, 0);
}
