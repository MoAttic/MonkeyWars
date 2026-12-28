/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The way through Quickmatch: LOCAL PLAYERS, then HUMANS and BOTS, then the match. The real trees and words of the match
 * screens and the real game action of each row run. The screen registry, the cartridge text, the screen stack and the match
 * start are faked. */
#include <stdio.h>
#include <string.h>

#include "game/include/PORT/MENU_SEAM.H"
#include "input/in_players.h"
#include "motech/status.h"
#include "qcommon/com_seat.h"
#include "test_check.h"
#include "ui/screens/headcount.h"
#include "ui/screens/match_ids.h"
#include "ui/ui_screen.h"

enum { DEPTH = 8, NONE = -100 };

static UI_ScreenDef s_local, s_setup;
static int s_stack[DEPTH], s_depth, s_refreshes;
static int s_starts, s_humans = NONE, s_bots = NONE;

int UI_ScreenRegister(const UI_ScreenDef *def) {
    if (def->owner == MATCH_SCREEN_QUICKMATCH) {
        s_local = *def;
    }
    if (def->owner == MATCH_SCREEN_QUICKMATCH_SETUP) {
        s_setup = *def;
    }
    return MOTECH_OK;
}

int UI_ScreenOpen(int owner) {
    Test_Check(s_depth < DEPTH, "the stack does not grow without end");
    s_stack[s_depth++] = owner;
    return MOTECH_OK;
}

int UI_ScreenClose(int owner) {
    Test_Check(s_depth > 0 && s_stack[s_depth - 1] == owner, "only the page on top closes");
    s_depth--;
    return MOTECH_OK;
}

int UI_ScreenRefresh(int owner) {
    Test_Check(s_depth > 0 && s_stack[s_depth - 1] == owner, "only the page on top is built again");
    s_refreshes++;
    return MOTECH_OK;
}

int UI_ScreenTop(int layer) {
    (void)layer;
    return s_depth > 0 ? s_stack[s_depth - 1] : -1;
}

void Frontend_StartQuickmatchPlayers(int humans, int bots);
void Frontend_StartQuickmatchPlayers(int humans, int bots) {
    s_starts++;
    s_humans = humans;
    s_bots = bots;
}

/** Sends an action to the page on top. */
static int act(MwuiActionKind kind, int id, int delta) {
    const MwuiAction action = {.kind = kind, .id = id, .delta = delta};
    return G_MenuMatchAction(UI_ScreenTop(0), &action);
}

/** Opens Quickmatch from the multiplayer page. */
static void open_quickmatch(void) {
    s_depth = s_starts = 0;
    s_humans = s_bots = NONE;
    (void)UI_ScreenOpen(MATCH_SCREEN_MULTIPLAYER);
    Test_Check(act(MWUI_ACT_ACTIVATE, MATCH_ROW_QUICKMATCH, 0) == MOTECH_OK && UI_ScreenTop(0) == MATCH_SCREEN_QUICKMATCH,
               "Quickmatch asks for the local players first");
}

/** Every number leads to its humans and bots, and Start Game starts them or stays dim with no pad for a human. */
static void each_number_starts_its_match(void) {
    for (int humans = 0; humans <= HEADCOUNT_LOCAL_MAX; humans++) {
        open_quickmatch();
        Test_Check(act(MWUI_ACT_ACTIVATE, HEADCOUNT_ID_LOCAL + humans, 0) == MOTECH_OK &&
                       UI_ScreenTop(0) == MATCH_SCREEN_QUICKMATCH_SETUP && Match_StateGet()->count.humans == humans,
                   "a number leads to its humans and bots");
        const Headcount count = Match_StateGet()->count;
        Test_Check(act(MWUI_ACT_ACTIVATE, HEADCOUNT_ID_START, 0) == MOTECH_OK, "Start Game is taken");
        if (humans > IN_PLAYERS) {
            Test_Check(s_starts == 0 && UI_ScreenTop(0) == MATCH_SCREEN_QUICKMATCH_SETUP, "with no pad for a human nothing starts");
            continue;
        }
        Test_Check(s_starts == 1 && s_humans == humans && s_bots == count.bots && humans + s_bots >= 2 && s_depth == 1 &&
                       UI_ScreenTop(0) == MATCH_SCREEN_MULTIPLAYER,
                   "both pages close and one match starts with the count");
    }
}

/** Bots alone from two to a full match. */
static void bots_alone_start(void) {
    for (int bots = 2; bots <= COM_SEAT_MAX; bots++) {
        open_quickmatch();
        (void)act(MWUI_ACT_ACTIVATE, HEADCOUNT_ID_LOCAL, 0);
        for (int turn = 0; turn < COM_SEAT_MAX && Match_StateGet()->count.bots != bots; turn++) {
            s_refreshes = 0;
            Test_Check(act(MWUI_ACT_ADJUST, HEADCOUNT_ID_BOTS, Match_StateGet()->count.bots < bots ? 1 : -1) == MOTECH_OK &&
                           s_refreshes == 1,
                       "the bots turn and show");
        }
        Test_Check(act(MWUI_ACT_ACTIVATE, HEADCOUNT_ID_START, 0) == MOTECH_OK && s_starts == 1 && s_humans == 0 && s_bots == bots,
                   "a match of bots alone starts");
    }
}

static void turns_rebalance(void) {
    open_quickmatch();
    (void)act(MWUI_ACT_ACTIVATE, HEADCOUNT_ID_LOCAL + 3, 0);
    const Headcount *count = &Match_StateGet()->count;
    Match_StateGet()->count = (Headcount){3, 13};
    Test_Check(act(MWUI_ACT_ADJUST, HEADCOUNT_ID_HUMANS, 1) == MOTECH_OK && count->humans == 4 && count->bots == 12,
               "one more human takes the place of a bot in a full match");
    Match_StateGet()->count = (Headcount){1, 1};
    Test_Check(act(MWUI_ACT_ADJUST, HEADCOUNT_ID_HUMANS, -1) == MOTECH_OK && count->humans == 0 && count->bots == 2,
               "one less leaves two bots");
    int focus = 0;
    const MwuiNode *root = s_setup.build(s_setup.state, &focus);
    Test_Check(root && strcmp(s_setup.text(s_setup.state, root->children[0].value_key), "0") == 0 &&
                   strcmp(s_setup.text(s_setup.state, root->children[1].value_key), "2") == 0,
               "and the page shows both");
}

static void other_actions_start_nothing(void) {
    open_quickmatch();
    int focus = 0;
    const MwuiNode *root = s_local.build(s_local.state, &focus);
    Test_Check(root && root->child_count == HEADCOUNT_LOCAL_MAX + 3 && focus == HEADCOUNT_ID_LOCAL + 1,
               "the page has 0 to 8 and opens on one");
    Test_Check(act(MWUI_ACT_FOCUS, HEADCOUNT_ID_LOCAL, 0) == MOTECH_OK && s_depth == 2, "the cursor alone leads nowhere");
    Test_Check(act(MWUI_ACT_ACTIVATE, HEADCOUNT_ID_LOCAL + HEADCOUNT_LOCAL_MAX + 1, 0) == MOTECH_ERR_NOT_FOUND && s_depth == 2,
               "a row the page lacks is refused");
    (void)act(MWUI_ACT_ACTIVATE, HEADCOUNT_ID_LOCAL + 2, 0);
    Test_Check(act(MWUI_ACT_FOCUS, HEADCOUNT_ID_BOTS, 0) == MOTECH_OK &&
                   act(MWUI_ACT_ACTIVATE, HEADCOUNT_ID_START + 1, 0) == MOTECH_ERR_NOT_FOUND && s_depth == 3,
               "so is one the next page lacks");
    Test_Check(act(MWUI_ACT_ACTIVATE, HEADCOUNT_ID_BACK, 0) == MOTECH_OK && UI_ScreenTop(0) == MATCH_SCREEN_QUICKMATCH &&
                   act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && UI_ScreenTop(0) == MATCH_SCREEN_MULTIPLAYER,
               "back goes one page at a time");
    Test_Check(s_starts == 0, "no match started");
}

int main(void) {
    UI_ScreensMatch();
    Test_Check(s_local.build && s_local.text && s_setup.build && s_setup.text, "both Quickmatch pages register");
    each_number_starts_its_match();
    bots_alone_start();
    turns_rebalance();
    other_actions_start_nothing();
    return 0;
}
