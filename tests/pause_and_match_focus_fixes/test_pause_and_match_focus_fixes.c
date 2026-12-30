/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * A rebuild of the match menu, the rule toggles or the player count page
 * keeps the row under the cursor. The default row is taken only when there is no cursor yet or its
 * row is not one the cursor can stand on.
 */
#include <string.h>

#include "motech/status.h"

#include "../test_check.h"
#include "../test_text.h"
#include "ui/prompt_line.h"
#include "qcommon/com_seat.h"
#include "ui/screens/headcount.h"
#include "ui/screens/pause_ids.h"
#include "ui/ui_screen.h"

enum { MAX_DEFS = 16, STALE_ID = 9999 };

static UI_ScreenDef s_defs[MAX_DEFS];
static int s_def_count;
static PauseView s_view;

/**
 * Captures a registration instead of keeping a registry.
 * @param def The screen definition.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a full table.
 */
int UI_ScreenRegister(const UI_ScreenDef *def) {
    if (s_def_count >= MAX_DEFS) {
        return MOTECH_ERR_INVALID;
    }
    s_defs[s_def_count++] = *def;
    return MOTECH_OK;
}

/**
 * The fake game snapshot the pause trees read.
 * @param view Receives the snapshot.
 */
void G_PauseSnapshot(PauseView *view) {
    *view = s_view;
}

/**
 * The fake confirm line of the pause notice, which no case here reads.
 * @param out Receives an empty line.
 * @param capacity Size of out.
 * @return MOTECH_OK.
 */
int prompt_strap(const char *words, char *out, size_t capacity) {
    return snprintf(out, capacity, "%s", words) < (int)capacity ? MOTECH_OK : MOTECH_ERR_INVALID;
}
int prompt_press_confirm(char *out, size_t capacity) {
    Test_Text(out, capacity, "%s", "");
    return MOTECH_OK;
}

/**
 * The fake confirm input of the arena page, which no case here reads.
 * @param out Receives an empty line.
 * @param capacity Size of out.
 * @return MOTECH_OK.
 */
int prompt_confirm_input(char *out, size_t capacity) {
    Test_Text(out, capacity, "%s", "");
    return MOTECH_OK;
}

/**
 * The fake catalogue preparation of the scenario screen.
 * @return MOTECH_OK.
 */
int Setup_Prepare(void) {
    return MOTECH_OK;
}

/**
 * Builds a screen over the row the cursor stands on.
 * @param owner The screen owner id.
 * @param focus The row under the cursor, 0 for an opening.
 * @return The row the build focuses.
 */
static int focus_after(int owner, int focus) {
    for (int i = 0; i < s_def_count; i++) {
        if (s_defs[i].owner == owner) {
            Test_Check(s_defs[i].build(s_defs[i].state, &focus) != nullptr, "screen builds a tree");
            return focus;
        }
    }
    Test_Check(false, "screen is registered");
    return 0;
}

/**
 * Requires a screen to keep each of a run of rows, and to take its default with no row or a row it
 * does not hold.
 * @param owner The screen owner id.
 * @param first The first row id.
 * @param last The last row id.
 * @param fallback The default row.
 */
static void keeps(int owner, int first, int last, int fallback) {
    Test_Check(focus_after(owner, 0) == fallback, "an opening focuses the default row");
    for (int id = first; id <= last; id++) {
        Test_Check(focus_after(owner, id) == id, "a rebuild keeps the row under the cursor");
    }
    Test_Check(focus_after(owner, STALE_ID) == fallback,
               "a row the page does not hold gives the default row");
    Test_Check(focus_after(owner, first - 1) == fallback,
               "the id before the first row gives the default row");
    Test_Check(focus_after(owner, last + 1) == fallback,
               "the id after the last row gives the default row");
}

/** The match menu keeps the cursor, and a greyed row is not one the cursor can stand on. */
static void match(void) {
    keeps(PAUSE_SCREEN_MATCH, PAUSE_ROW_LAPS, PAUSE_ROW_MATCH_BACK, PAUSE_ROW_MATCH_START);
    s_view.match_row_off[1] = 1;
    Test_Check(focus_after(PAUSE_SCREEN_MATCH, PAUSE_ROW_PLAYERS) == PAUSE_ROW_MATCH_START,
               "a greyed row gives the default row");
    Test_Check(focus_after(PAUSE_SCREEN_MATCH, PAUSE_ROW_OTHER) == PAUSE_ROW_OTHER,
               "the row beside it is kept");
}

/** The rule toggles keep the cursor, and default to the first open cheat or to Go Back when none is
 * open. */
static void rules(void) {
    keeps(PAUSE_SCREEN_RULES, PAUSE_ROW_CHEAT0, PAUSE_ROW_RULES_BACK, PAUSE_ROW_CHEAT0);
    s_view.cheat_locked[0] = 1;
    Test_Check(focus_after(PAUSE_SCREEN_RULES, PAUSE_ROW_CHEAT0) == PAUSE_ROW_CHEAT1,
               "a locked cheat gives the first open one");
    for (int i = 0; i < PAUSE_CHEAT_COUNT; i++) {
        s_view.cheat_locked[i] = 1;
    }
    Test_Check(focus_after(PAUSE_SCREEN_RULES, 0) == PAUSE_ROW_RULES_BACK,
               "with every cheat locked Back is the default");
    Test_Check(focus_after(PAUSE_SCREEN_RULES, PAUSE_ROW_CHEAT2) == PAUSE_ROW_RULES_BACK,
               "a cheat that locked gives Back");
}

/** The pages that count the fighters keep the cursor on every row, Back included. */
static void players(void) {
    HeadcountChoice *choice = Headcount_Choice();
    *choice = (HeadcountChoice){.limits = Headcount_MatchLimits(COM_SEAT_MAX), .count = {1, 0}};
    Test_Check(focus_after(HEADCOUNT_SCREEN, 0) == HEADCOUNT_ID_HUMANS &&
                   focus_after(HEADCOUNT_SCREEN, HEADCOUNT_ID_BOTS) == HEADCOUNT_ID_HUMANS,
               "the humans come first");
    Test_Check(focus_after(HEADCOUNT_SCREEN, HEADCOUNT_ID_BACK) == HEADCOUNT_ID_BACK, "Back is kept");
    Test_Check(Headcount_AcceptHumans(choice) && focus_after(HEADCOUNT_SCREEN, HEADCOUNT_ID_CONTINUE) == HEADCOUNT_ID_BOTS,
               "bots that appear take the cursor from CONTINUE");
    keeps(HEADCOUNT_SCREEN, HEADCOUNT_ID_BOTS, HEADCOUNT_ID_CONTINUE, HEADCOUNT_ID_BOTS);
    Test_Check(focus_after(HEADCOUNT_SCREEN, HEADCOUNT_ID_BACK) == HEADCOUNT_ID_BACK, "Back is kept there too");
    Headcount_FoldBots(choice);
    Test_Check(focus_after(HEADCOUNT_SCREEN, HEADCOUNT_ID_BACK) == HEADCOUNT_ID_HUMANS, "and give it to the humans as they fold");
}

int main(int argc, char **argv) {
    static const struct {
        const char *name;
        void (*run)(void);
    } cases[] = {{"match", match}, {"rules", rules}, {"players", players}};
    Test_Check(argc == 2, "one case is named");
    UI_ScreensPause();
    UI_ScreensHeadcount();
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        if (strcmp(argv[1], cases[i].name) == 0) {
            cases[i].run();
            return 0;
        }
    }
    Test_Check(false, "the case exists");
    return 1;
}
