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
static HeadcountChoice s_choice = {.limits = MATCH_LIMITS(HEADCOUNT_MOST_DEFAULT), .count = {.humans = 1, .bots = 3},
                                   .step = HEADCOUNT_STEP_BOTS};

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
 * Starts the screen over: one human and no bot yet.
 * @param choice The choice, its limits set.
 */
void Headcount_Start(HeadcountChoice *choice) {
    choice->count = (Headcount){.humans = 1};
    choice->step = HEADCOUNT_STEP_HUMANS;
}

/**
 * Accepts the humans. The bots start at the start value of the mode, or at as many as the match needs.
 * @param choice The choice, on the step of the humans. Its step is that of the bots after this unless there is no place for one.
 * @return True when there is a bot to choose, false when the count stands as it is.
 */
bool Headcount_AcceptHumans(HeadcountChoice *choice) {
    const HeadcountLimits *limits = &choice->limits;
    choice->count = Headcount_Keep(limits, (Headcount){.humans = choice->count.humans, .bots = limits->start_bots});
    if (most_bots(limits, choice->count.humans) == 0) {
        return false;
    }
    choice->step = HEADCOUNT_STEP_BOTS;
    return true;
}

/**
 * Goes back to the humans. The bots go, because another number of humans changes how many fit.
 * @param choice The choice.
 */
void Headcount_FoldBots(HeadcountChoice *choice) {
    choice->count.bots = 0;
    choice->step = HEADCOUNT_STEP_HUMANS;
}

/**
 * Goes back to the row that was chosen last and keeps the count: the bots, or the humans when they leave no place for one.
 * @param choice The choice, its count inside the limits.
 */
void Headcount_Reopen(HeadcountChoice *choice) {
    choice->step = most_bots(&choice->limits, choice->count.humans) > 0 ? HEADCOUNT_STEP_BOTS : HEADCOUNT_STEP_HUMANS;
}

/**
 * Tells whether the row of the bots is on show: on its own step, and on the ready step when there was a place for one.
 * @param choice The choice.
 * @return True when it is.
 */
bool Headcount_ShowsBots(const HeadcountChoice *choice) {
    const bool locked = choice->step == HEADCOUNT_STEP_READY && most_bots(&choice->limits, choice->count.humans) > 0;
    return locked || choice->step == HEADCOUNT_STEP_BOTS;
}

/**
 * Gives the row in force, which the cursor starts on and a press confirms.
 * @param choice The choice.
 * @return HEADCOUNT_ID_HUMANS, HEADCOUNT_ID_BOTS or HEADCOUNT_ID_ENTER.
 */
int Headcount_Row(const HeadcountChoice *choice) {
    static const int rows[] = {
        [HEADCOUNT_STEP_HUMANS] = HEADCOUNT_ID_HUMANS, [HEADCOUNT_STEP_BOTS] = HEADCOUNT_ID_BOTS, [HEADCOUNT_STEP_READY] = HEADCOUNT_ID_ENTER};
    return rows[choice->step];
}

/**
 * Tells whether a turn of the row in force finds room.
 * @param choice The choice.
 * @param delta Below zero to take a warrior away, above zero to add one.
 * @return True when it does.
 */
bool Headcount_Turns(const HeadcountChoice *choice, int delta) {
    if (choice->step == HEADCOUNT_STEP_READY) {
        return false;
    }
    const HeadcountLimits *limits = &choice->limits;
    const int humans = choice->count.humans;
    const bool bots = choice->step == HEADCOUNT_STEP_BOTS;
    const int value = bots ? choice->count.bots : humans;
    if (delta < 0) {
        return value > (bots ? fewest_bots(limits, humans) : limits->min_humans);
    }
    return delta > 0 && value < (bots ? most_bots(limits, humans) : limits->max_humans);
}

/**
 * Applies a turn of the row in force, which takes one warrior away or adds one.
 * @param choice The choice, left alone by a turn that finds no room.
 * @param action The solved action.
 * @return True for a turn of that row, whether it found room or not. The ready step has none.
 */
bool Headcount_Act(HeadcountChoice *choice, const MwuiAction *action) {
    const bool turns = action->kind == MWUI_ACT_ADJUST && choice->step != HEADCOUNT_STEP_READY;
    if (!turns || action->id != Headcount_Row(choice)) {
        return false;
    }
    if (Headcount_Turns(choice, action->delta)) {
        int *turned = choice->step == HEADCOUNT_STEP_BOTS ? &choice->count.bots : &choice->count.humans;
        *turned += action->delta < 0 ? -1 : 1;
    }
    return true;
}
