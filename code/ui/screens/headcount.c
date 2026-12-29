/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The humans and the bots of a match and the turns that keep them inside the limits of a mode. See headcount.h. The
 * dedicated server links this unit too, so it holds no page and no words.
 */
#include "ui/screens/headcount.h"

#include "input/in_players.h"
#include "qcommon/com_seat.h"

/** The fighters a fresh match starts with, as the cartridge seats them. */
static constexpr int MATCH_FILL = 4;

/**
 * The limits of Quickmatch and Match Setup: 2 to 16 fighters, and a match of bots alone is one.
 * @return The limits.
 */
HeadcountLimits Headcount_MatchLimits(void) {
    return (HeadcountLimits){.max_humans = HEADCOUNT_LOCAL_MAX, .max_bots = COM_SEAT_MAX, .min_total = 2,
                             .max_total = COM_SEAT_MAX, .fill = MATCH_FILL};
}

/**
 * The limits of a Trial, which has a human to keep its record.
 * @param seats The most fighters of the Trial, 1 or 2.
 * @return The limits.
 */
HeadcountLimits Headcount_TrialLimits(int seats) {
    return (HeadcountLimits){.min_humans = 1, .max_humans = seats, .max_bots = seats - 1, .min_total = 1, .max_total = seats,
                             .fill = 1};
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
 * Gives the count the second page opens on.
 * @param limits The limits.
 * @param humans The local players chosen, brought inside the limits.
 * @return The humans with the bots that fill the match.
 */
Headcount Headcount_Start(const HeadcountLimits *limits, int humans) {
    const int seated = clamped(humans, limits->min_humans, limits->max_humans);
    const int fighters = clamped(limits->fill, limits->min_total, limits->max_total);
    return (Headcount){.humans = seated, .bots = clamped(fighters - seated, 0, limits->max_bots)};
}

/**
 * Turns one row by one and moves the other so that the sum stays inside the limits.
 * @param limits The limits.
 * @param count The count, left alone by a turn that finds no room.
 * @param row The row.
 * @param delta Below zero turns down and above zero up, both held at the ends. Zero turns up and wraps, as an accept does.
 * @return True when the count changed.
 */
bool Headcount_Turn(const HeadcountLimits *limits, Headcount *count, HeadcountRow row, int delta) {
    const bool humans = row == HEADCOUNT_HUMANS;
    const int low = humans ? limits->min_humans : 0;
    const int high = humans ? limits->max_humans : limits->max_bots;
    const int value = humans ? count->humans : count->bots;
    int turned = 0;
    if (delta == 0) {
        turned = value >= high ? low : value + 1;
    } else {
        turned = clamped(delta > 0 ? value + 1 : value - 1, low, high);
    }
    const int other = clamped(humans ? count->bots : count->humans, limits->min_total - turned, limits->max_total - turned);
    Headcount next = {.humans = other, .bots = turned};
    if (humans) {
        next = (Headcount){.humans = turned, .bots = other};
    }
    if (turned == value || !Headcount_Fits(limits, next)) {
        return false;
    }
    *count = next;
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
 * Applies an action of the second page to a count.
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
 * Reads the local players a press on the first page chose.
 * @param limits The limits.
 * @param action The solved action.
 * @return The local players, or -1 for any other action or row.
 */
int Headcount_Chosen(const HeadcountLimits *limits, const MwuiAction *action) {
    if (action->kind != MWUI_ACT_ACTIVATE || action->id < HEADCOUNT_ID_LOCAL) {
        return -1; /* an id under the rows is none of them, however far under */
    }
    const int humans = action->id - HEADCOUNT_ID_LOCAL;
    return within(humans, limits->min_humans, limits->max_humans) ? humans : -1;
}
