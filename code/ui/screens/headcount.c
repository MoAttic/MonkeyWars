/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The humans and the bots of a match and the turns that keep them inside the limits of a mode. See headcount.h. The
 * dedicated server links this unit too, so it holds no page and no words.
 */
#include "ui/screens/headcount.h"

#include "input/in_players.h"

/** The limits of a match of so many warriors at most. */
#define MATCH_LIMITS(most)                                                                                              \
    {.max_humans = (most) < IN_PLAYERS ? (most) : IN_PLAYERS, .max_bots = (most), .min_total = 2, .max_total = (most), .start_bots = 1}

/** One human against three bots, as the cartridge seats a match, until the game opens the screen for a mode. */
static HeadcountChoice s_choice = {.limits = MATCH_LIMITS(HEADCOUNT_MOST_DEFAULT), .count = {.humans = 1, .bots = 3}};

/**
 * The limits of Quickmatch and Create Match: two warriors at least, no more humans than pads, and a match of bots alone is one.
 * @param most The most warriors, 2 or more.
 * @return The limits.
 */
HeadcountLimits Headcount_MatchLimits(int most) {
    return (HeadcountLimits)MATCH_LIMITS(most);
}

/**
 * The limits of a Trial, which has a human to keep its record.
 * @param seats The most fighters of the Trial, 1 or 2.
 * @return The limits.
 */
HeadcountLimits Headcount_TrialLimits(int seats) {
    return (HeadcountLimits){.min_humans = 1, .max_humans = seats, .max_bots = seats - 1, .min_total = 1, .max_total = seats, .start_bots = 0};
}

/**
 * Gives what the screen shows.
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
 * Finds the fewest bots some humans need.
 * @param limits The limits.
 * @param humans The humans.
 * @return The bots.
 */
static int fewest_bots(const HeadcountLimits *limits, int humans) {
    const int needed = limits->min_total - humans;
    return needed > 0 ? needed : 0;
}

/**
 * Finds the most bots there is room for beside some humans.
 * @param limits The limits.
 * @param humans The humans.
 * @return The bots.
 */
static int most_bots(const HeadcountLimits *limits, int humans) {
    const int room = limits->max_total - humans;
    return room < limits->max_bots ? room : limits->max_bots;
}

/**
 * Brings a count inside limits that may have changed since it was chosen.
 * @param limits The limits.
 * @param count The count.
 * @return The nearest count inside them.
 */
Headcount Headcount_Keep(const HeadcountLimits *limits, Headcount count) {
    const int humans = clamped(count.humans, limits->min_humans, limits->max_humans);
    return (Headcount){.humans = humans, .bots = clamped(count.bots, fewest_bots(limits, humans), most_bots(limits, humans))};
}

/**
 * Tells whether a count is inside its limits.
 * @param limits The limits.
 * @param count The count.
 * @return True when it is.
 */
bool Headcount_Fits(const HeadcountLimits *limits, Headcount count) {
    const Headcount kept = Headcount_Keep(limits, count);
    return kept.humans == count.humans && kept.bots == count.bots;
}

/**
 * Starts the screen over: one human beside the bots the mode starts on.
 * @param choice The choice, its limits set.
 */
void Headcount_Start(HeadcountChoice *choice) {
    choice->count = Headcount_Keep(&choice->limits, (Headcount){.humans = 1, .bots = choice->limits.start_bots});
}

/**
 * Gives the row that leads on from the screen.
 * @param choice The choice.
 * @return HEADCOUNT_ID_ENTER for a screen that enters its match, HEADCOUNT_ID_CONTINUE for any other.
 */
int Headcount_WayOn(const HeadcountChoice *choice) {
    return choice->enters ? HEADCOUNT_ID_ENTER : HEADCOUNT_ID_CONTINUE;
}

/**
 * Finds how many warriors an action adds to the row it names: one for a press, and one more or less for a turn by its way.
 * @param action The solved action.
 * @return The warriors, 0 for an action that turns nothing.
 */
static int added_by(const MwuiAction *action) {
    if (action->kind == MWUI_ACT_ACTIVATE) {
        return 1;
    }
    return action->kind == MWUI_ACT_ADJUST ? clamped(action->delta, -1, 1) : 0;
}

/**
 * Applies a turn of the humans or of the bots, which takes one warrior away or adds one. A press on a row adds one. The bots make room
 * for a human more and fill in for one less, as far as the limits ask, and a turn of the bots leaves the humans alone.
 * @param choice The choice, its count inside the limits. A turn that finds no room leaves it alone.
 * @param action The solved action.
 * @return True for a turn of either row, whether it found room or not.
 */
bool Headcount_Act(HeadcountChoice *choice, const MwuiAction *action) {
    const int added = added_by(action);
    Headcount next = choice->count;
    if (added == 0) {
        return false;
    }
    if (action->id == HEADCOUNT_ID_HUMANS) {
        next.humans += added;
    } else if (action->id == HEADCOUNT_ID_BOTS) {
        next.bots += added;
    } else {
        return false;
    }
    choice->count = Headcount_Keep(&choice->limits, next);
    return true;
}
