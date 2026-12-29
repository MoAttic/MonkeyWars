/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The humans and the bots of a match and the turns that keep them inside the limits of a mode. See headcount.h. The
 * dedicated server links this unit too, so it holds no page and no words.
 */
#include "ui/screens/headcount.h"

#include "input/in_players.h"
#include "qcommon/com_seat.h"

/** The limits of a match: 0 to 8 humans, up to 16 bots and 2 to 16 fighters together. */
#define MATCH_LIMITS                                                                                                    \
    {.max_humans = HEADCOUNT_LOCAL_MAX, .max_bots = COM_SEAT_MAX, .min_total = 2, .max_total = COM_SEAT_MAX}

/** One human against three bots, as the cartridge seats a match, until the game opens Screen 1 for a mode. */
static HeadcountChoice s_choice = {.limits = MATCH_LIMITS, .count = {.humans = 1, .bots = 3}};

/**
 * The limits of Quickmatch and Create Match: 2 to 16 fighters, and a match of bots alone is one.
 * @return The limits.
 */
HeadcountLimits Headcount_MatchLimits(void) {
    return (HeadcountLimits)MATCH_LIMITS;
}

/**
 * The limits of a Trial, which has a human to keep its record.
 * @param seats The most fighters of the Trial, 1 or 2.
 * @return The limits.
 */
HeadcountLimits Headcount_TrialLimits(int seats) {
    return (HeadcountLimits){.min_humans = 1, .max_humans = seats, .max_bots = seats - 1, .min_total = 1, .max_total = seats};
}

/**
 * Gives what the two screens show.
 * @return Process wide state, never null.
 */
HeadcountChoice *Headcount_Choice(void) {
    return &s_choice;
}

/**
 * Clamps a value to a range.
 * @param value The value.
 * @param low The least.
 * @param high The most.
 * @return The value inside the range.
 */
static int clamped(int value, int low, int high) {
    if (value < low) {
        return low;
    }
    return value > high ? high : value;
}

/**
 * Tells whether a value is inside a range.
 * @param value The value.
 * @param low The least.
 * @param high The most.
 * @return True when it is.
 */
static bool within(int value, int low, int high) {
    return value >= low && value <= high;
}

/**
 * Finds the fewest humans a number of fighters has: the bots fill no more than their own places.
 * @param limits The limits.
 * @param total The fighters.
 * @return The humans.
 */
static int fewest_humans(const HeadcountLimits *limits, int total) {
    const int left = total - limits->max_bots;
    return left > limits->min_humans ? left : limits->min_humans;
}

/**
 * Finds the most humans a number of fighters has.
 * @param limits The limits.
 * @param total The fighters.
 * @return The humans.
 */
static int most_humans(const HeadcountLimits *limits, int total) {
    return total < limits->max_humans ? total : limits->max_humans;
}

/**
 * Tells whether a count is inside its limits.
 * @param limits The limits.
 * @param count The count.
 * @return True when it is.
 */
bool Headcount_Fits(const HeadcountLimits *limits, Headcount count) {
    const bool rows = within(count.humans, limits->min_humans, limits->max_humans) && within(count.bots, 0, limits->max_bots);
    return rows && within(count.humans + count.bots, limits->min_total, limits->max_total);
}

/**
 * Shares a number of fighters out between humans and bots.
 * @param limits The limits.
 * @param total The fighters, brought inside the limits.
 * @param humans The humans wanted, brought inside what the total leaves.
 * @return The humans, with bots in every other place.
 */
Headcount Headcount_Split(const HeadcountLimits *limits, int total, int humans) {
    const int fighters = clamped(total, limits->min_total, limits->max_total);
    const int seated = clamped(humans, fewest_humans(limits, fighters), most_humans(limits, fighters));
    return (Headcount){.humans = seated, .bots = fighters - seated};
}

/**
 * Tells whether the rows of Screen 2 have more than one way to share a count out.
 * @param limits The limits.
 * @param count The count.
 * @return True when a row turns.
 */
bool Headcount_Turns(const HeadcountLimits *limits, Headcount count) {
    const int total = count.humans + count.bots;
    return fewest_humans(limits, total) < most_humans(limits, total);
}

/**
 * Turns one row by one and the other the other way, so the fighters stay as many as they are.
 * @param limits The limits.
 * @param count The count, left alone by a turn that finds no room.
 * @param row The row.
 * @param delta Below zero turns down and above zero up, both held at the ends. Zero turns up and wraps, as an accept does.
 * @return True when the count changed.
 */
bool Headcount_Turn(const HeadcountLimits *limits, Headcount *count, HeadcountRow row, int delta) {
    const int total = count->humans + count->bots;
    const int fewest = fewest_humans(limits, total), most = most_humans(limits, total);
    const int up = row == HEADCOUNT_HUMANS ? 1 : -1; /* one more of the row, in humans */
    const int turned = count->humans + (delta < 0 ? -up : up);
    int humans = clamped(turned, fewest, most);
    if (delta == 0 && humans != turned) {
        humans = up > 0 ? fewest : most;
    }
    if (humans == count->humans) {
        return false;
    }
    *count = (Headcount){.humans = humans, .bots = total - humans};
    return true;
}

/**
 * Tells whether every human of a count has a pad of its own in this build.
 * @param count The count.
 * @return True when the match may start.
 */
bool Headcount_Seated(Headcount count) {
    return count.humans <= IN_PLAYERS;
}

/**
 * Applies an action of Screen 2 to a count.
 * @param limits The limits.
 * @param count The count.
 * @param action The solved action.
 * @return True for a turn of the HUMANS or the BOTS row, whether it found room or not.
 */
bool Headcount_Act(const HeadcountLimits *limits, Headcount *count, const MwuiAction *action) {
    const bool turns = action->kind == MWUI_ACT_ADJUST || action->kind == MWUI_ACT_ACTIVATE;
    const bool humans = action->id == HEADCOUNT_ID_HUMANS;
    const bool row = humans || action->id == HEADCOUNT_ID_BOTS;
    if (!turns || !row) {
        return false;
    }
    const int delta = action->kind == MWUI_ACT_ADJUST ? action->delta : 0;
    (void)Headcount_Turn(limits, count, humans ? HEADCOUNT_HUMANS : HEADCOUNT_BOTS, delta);
    return true;
}

/**
 * Reads the fighters a press on Screen 1 chose.
 * @param limits The limits.
 * @param action The solved action.
 * @return The fighters, or -1 for any other action or row.
 */
int Headcount_Chosen(const HeadcountLimits *limits, const MwuiAction *action) {
    if (action->kind != MWUI_ACT_ACTIVATE || action->id < HEADCOUNT_ID_TOTAL) {
        return -1; /* an id under the rows is none of them, however far under */
    }
    const int total = action->id - HEADCOUNT_ID_TOTAL;
    return within(total, limits->min_total, limits->max_total) ? total : -1;
}
