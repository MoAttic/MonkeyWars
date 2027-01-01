/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The way through the two screens that choose the players, from the main menu for Quickmatch, Create Match and the Trials. The real
 * router, the real pages and the real Player Select run, and every page that opens is built. The screen stack, character select, the
 * match start and the controllers are faked. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/MENU_SEAM.H"
#include "PORT/PLAYER_FLOW.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "input/in_players.h"
#include "motech/engine.h"
#include "motech/status.h"
#include "qcommon/com_seat.h"
#include "sys/sys_engine.h"
#include "test_check.h"
#include "test_text.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/options_rows.h"
#include "ui/screens/player_select.h"
#include "ui/screens/select_state.h"
#include "ui/screens/title_state.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

enum { DEPTH = 8, SCREENS = 96, NOBODY = -100 };

/* ---- the screen stack ----------------------------------------------------------------------------------------------- */

static UI_ScreenDef s_defs[SCREENS];
static int s_def_count;
static int s_stack[DEPTH], s_depth, s_focus;
static const MwuiNode *s_page; /* the newest build of a page of the flow */

int UI_ScreenRegister(const UI_ScreenDef *def) {
    Test_Check(s_def_count < SCREENS, "the registry has room");
    s_defs[s_def_count++] = *def;
    return MOTECH_OK;
}

/** Builds a page of the flow with the cursor where it is, and leaves the others to their own tests. */
static void build(int owner) {
    const bool flow = owner == HEADCOUNT_SCREEN || owner == PLAYER_SELECT_OWNER;
    for (int i = 0; flow && i < s_def_count; i++) {
        if (s_defs[i].owner == owner) {
            s_page = s_defs[i].build(s_defs[i].state, &s_focus);
            Test_Check(s_page != nullptr && s_focus > 0, "the page builds with a cursor");
            return;
        }
    }
    Test_Check(!flow, "every page of the flow is registered");
}

/** The place of a page on the stack, or -1. */
static int place_of(int owner) {
    for (int i = 0; i < s_depth; i++) {
        if (s_stack[i] == owner) {
            return i;
        }
    }
    return -1;
}

static bool top_is(int owner) {
    return s_depth > 0 && s_stack[s_depth - 1] == owner;
}

int UI_ScreenOpen(int owner) {
    Test_Check(place_of(owner) < 0 && s_depth < DEPTH, "no page opens twice");
    s_stack[s_depth++] = owner;
    s_focus = 0;
    build(owner);
    return MOTECH_OK;
}

int UI_ScreenClose(int owner) {
    Test_Check(top_is(owner), "only the page on top closes");
    s_depth--;
    s_focus = 0;
    return MOTECH_OK;
}

int UI_ScreenRefresh(int owner) {
    if (place_of(owner) < 0) {
        return MOTECH_ERR_NOT_FOUND; /* as the registry answers for a page that has left */
    }
    Test_Check(top_is(owner), "only the page on top is built again");
    build(owner);
    return MOTECH_OK;
}

int UI_ScreenTop(int layer) {
    return layer == UI_LAYER_MENU && s_depth > 0 ? s_stack[s_depth - 1] : -1;
}

/** The thuds of a lock and the bursts of static the flow raised on the page. */
static int s_thuds, s_bursts;

void UI_SceneRaise(int layer, int events) {
    Test_Check(layer == UI_LAYER_MENU, "the page on top sounds");
    s_thuds += events == MWUI_EVENT_CHOICE;
}

void UI_SceneCrackle(int layer) {
    Test_Check(layer == UI_LAYER_MENU, "the page on top crackles");
    s_bursts++;
}

/* ---- what lies around the flow -------------------------------------------------------------------------------------- */

static int s_starts, s_humans, s_bots;

void Frontend_StartQuickmatchPlayers(int humans, int bots);
void Frontend_StartQuickmatchPlayers(int humans, int bots) {
    s_starts++;
    s_humans = humans;
    s_bots = bots;
}

void Frontend_PrepareCustomGame(void);
void Frontend_PrepareCustomGame(void) {
    g_gameSettings.controllerMode = 0;
}

int G_MenuOpenCharacterSelect(void) {
    return UI_ScreenOpen(UI_SELECT_OWNER_CHARACTER);
}

uint8_t IN_PadPresence(void);
uint8_t IN_PadPresence(void) {
    return 0xF;
}

/* No level is loaded, so every map has the same name. */
void Scene_CopyLevelName(void *world, s32 level, void *name, s32 capacity);
void Scene_CopyLevelName(void *world, s32 level, void *name, s32 capacity) {
    (void)world;
    (void)level;
    Test_Text(name, (size_t)capacity, "map");
}
int Setup_Prepare(void);

s32 Graphu64_NextRandom(void);
s32 Graphu64_NextRandom(void) {
    static s32 next;
    return next++;
}

/* No engine runs. A match may seat as many warriors as the test says, and every other option the pages read is off. */
static int s_most = COM_SEAT_MAX;
MoTechEngine *Sys_Engine(void) {
    return nullptr;
}
MoTechCvarRegistry *motech_engine_cvars(MoTechEngine *engine) {
    (void)engine;
    return nullptr;
}
int Sys_CvarInt(const MoTechCvarRegistry *registry, const char *name, int *value) {
    (void)registry;
    *value = strcmp(name, HEADCOUNT_MOST_CVAR) == 0 ? s_most : 0;
    return MOTECH_OK;
}

/* ---- the player ----------------------------------------------------------------------------------------------------- */

static int top(void) {
    return UI_ScreenTop(UI_LAYER_MENU);
}

/** Sends an action to the page on top through the router. */
static void act(MwuiActionKind kind, int id, int delta) {
    const MwuiAction action = {.kind = kind, .id = id, .delta = delta};
    if (kind == MWUI_ACT_FOCUS) {
        s_focus = id;
    }
    Test_Check(G_MenuAction(top(), &action) == MOTECH_OK, "the page answers");
}

static void press(int id) {
    act(MWUI_ACT_ACTIVATE, id, 0);
}

/** Presses back and requires the page it leads to, over a stack that is as deep as said. */
static void back_to(int owner, int depth) {
    act(MWUI_ACT_BACK, 0, 0);
    if (top() != owner || s_depth != depth) {
        (void)fprintf(stderr, "back leads to %d at depth %d and not to %d at %d\n", top(), s_depth, owner, depth);
    }
    Test_Check(top() == owner && s_depth == depth, "back leads one page back");
}

/** A fresh game on the main menu. */
static void fresh(void) {
    s_depth = s_starts = s_thuds = s_bursts = 0;
    s_humans = s_bots = NOBODY;
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    Match_StateGet()->count = (Headcount){1, 3};
    UI_SelectStateGet()->trial = (UI_SelectTrial){0};
    (void)UI_ScreenOpen(TITLE_OWNER_MAIN);
}

/** Opens the screen that asks who plays the way a player does. */
static void enter(PlayerFlowMode mode) {
    fresh();
    if (mode == PLAYER_FLOW_TRIAL) {
        TrialsList list;
        press(TITLE_ID_MAIN_TRIALS);
        Test_Check(top() == TRIALS_OWNER_SUBMENU && G_TrialsList(&list) == MOTECH_OK && list.count == 2, "the Trials list");
        press(TRIALS_ID_LIST_FIRST);
    } else {
        press(TITLE_ID_MAIN_ARCADE);
        press(mode == PLAYER_FLOW_QUICKMATCH ? MATCH_ROW_QUICKMATCH : MATCH_ROW_VERSUS);
    }
    Test_Check(top() == HEADCOUNT_SCREEN, "every mode asks who plays first");
}

/** Tells whether the page on top has a row that takes the cursor. */
static bool has_row(int id) {
    for (int i = 0; i < s_page->child_count; i++) {
        const MwuiNode *node = &s_page->children[i];
        if (node->id == id && (node->kind == MWUI_BUTTON || node->kind == MWUI_CHOICE)) {
            return true;
        }
    }
    return false;
}

/** Turns the row in force until it holds so many. */
static void turn_to(int want) {
    const HeadcountChoice *choice = Headcount_Choice();
    const int *value = choice->step == HEADCOUNT_STEP_BOTS ? &choice->count.bots : &choice->count.humans;
    while (*value != want) {
        act(MWUI_ACT_ADJUST, Headcount_Row(choice), *value < want ? 1 : -1);
    }
}

/** Presses a row the screen does not have. */
static void refused(int id) {
    const MwuiAction action = {.kind = MWUI_ACT_ACTIVATE, .id = id};
    Test_Check(!has_row(id) && G_MenuAction(top(), &action) == MOTECH_ERR_NOT_FOUND && top() == HEADCOUNT_SCREEN, "no such row now");
}

/** The ways to step a second of the menu, in ticks. */
static const int k_rates[] = {15, 30, 60, 144};

/** Locks the row in force of a Quickmatch in: one thud, a wait of a quarter of a second in which nothing but back is heard, then the
 * next step with its cursor. The tick is that of the whole menu, so the router drives it. */
static void lock_in(int rate, HeadcountStep next) {
    const HeadcountChoice *choice = Headcount_Choice();
    const HeadcountStep before = choice->step;
    const Headcount count = choice->count;
    const int row = Headcount_Row(choice), thuds = s_thuds, bursts = s_bursts;
    Test_Check(has_row(HEADCOUNT_ID_BACK), "GO BACK stands under the row");
    refused(HEADCOUNT_ID_CONTINUE);
    refused(HEADCOUNT_ID_ENTER);
    press(row);
    Test_Check(s_thuds == thuds + 1 && choice->step == before, "a confirm thuds and the screen waits");
    press(row);
    act(MWUI_ACT_ADJUST, row, 1);
    act(MWUI_ACT_ADJUST, row, -1);
    Test_Check(s_thuds == thuds + 1 && choice->count.humans == count.humans && choice->count.bots == count.bots,
               "a second confirm and a turn are not heard");
    int ticks = 0;
    while (choice->step == before && ticks < rate) {
        Test_Check(s_bursts == bursts, "nothing lights up before its time");
        G_MenuFrameTick(1.0 / rate, false);
        ticks++;
    }
    const double waited = (double)ticks / rate;
    Test_Check(waited > 0.25 - 1e-5 && waited < 0.25 + 1.0 / rate + 1e-5, "the wait is a quarter of a second at every rate");
    Test_Check(choice->step == next && s_focus == Headcount_Row(choice) && s_bursts == bursts + 1 && s_thuds == thuds + 1 && s_starts == 0,
               "the next step lights up with the cursor on it");
}

/** Turns the humans and accepts them, then turns the bots that appear under them. */
static void choose(int humans, int bots) {
    const HeadcountChoice *choice = Headcount_Choice();
    Test_Check(choice->step == HEADCOUNT_STEP_HUMANS && choice->count.humans == 1 && choice->count.bots == 0 &&
                   s_focus == HEADCOUNT_ID_HUMANS,
               "the screen starts on one human");
    while (choice->count.humans != humans) {
        const int before = choice->count.humans, way = before < humans ? 1 : -1;
        act(MWUI_ACT_ADJUST, HEADCOUNT_ID_HUMANS, way);
        Test_Check(choice->count.humans == before + way, "a turn adds a human or takes one away");
    }
    if (humans == choice->limits.max_total) {
        return; /* no bot has a place, so CONTINUE leads straight on */
    }
    Test_Check(has_row(HEADCOUNT_ID_CONTINUE) && !has_row(HEADCOUNT_ID_ENTER), "CONTINUE leads on");
    act(MWUI_ACT_FOCUS, HEADCOUNT_ID_CONTINUE, 0);
    press(HEADCOUNT_ID_CONTINUE);
    const int needed = choice->limits.min_total - humans;
    Test_Check(top() == HEADCOUNT_SCREEN && choice->step == HEADCOUNT_STEP_BOTS && s_focus == HEADCOUNT_ID_BOTS &&
                   choice->count.humans == humans &&
                   choice->count.bots == (needed > choice->limits.start_bots ? needed : choice->limits.start_bots),
               "the bots appear under the humans on the same screen, with the cursor on them");
    Test_Check(has_row(HEADCOUNT_ID_CONTINUE) && !has_row(HEADCOUNT_ID_ENTER) && s_thuds == 0, "at once, with no thud and no wait");
    while (choice->count.bots != bots) {
        const int before = choice->count.bots, way = before < bots ? 1 : -1;
        act(MWUI_ACT_ADJUST, HEADCOUNT_ID_BOTS, way);
        Test_Check(choice->count.humans == humans && choice->count.bots == before + way, "a turn moves one bot and no human");
    }
}

/** Folds the bots away, if any were asked for, which leaves the humans as they are. */
static void fold(int humans, int depth) {
    const HeadcountChoice *choice = Headcount_Choice();
    if (choice->step == HEADCOUNT_STEP_BOTS) {
        back_to(HEADCOUNT_SCREEN, depth);
    }
    Test_Check(choice->step == HEADCOUNT_STEP_HUMANS && choice->count.humans == humans && choice->count.bots == 0 &&
                   s_focus == HEADCOUNT_ID_HUMANS,
               "back folds the bots away and keeps the humans");
}

/** Lets every human on Player Select go on as a guest, one after another. */
static void everyone_picks(int humans) {
    Test_Check(top() == PLAYER_SELECT_OWNER && PlayerSelect_State()->players == humans, "every human loads a profile");
    for (int seat = 0; seat < humans; seat++) {
        Test_Check(top() == PLAYER_SELECT_OWNER, "the page waits for the last one");
        const MwuiAction guest = {.kind = MWUI_ACT_ACTIVATE, .id = PlayerSelect_Id(seat, PLAYER_ROW_GUEST), .seat = seat};
        Test_Check(G_MenuAction(PLAYER_SELECT_OWNER, &guest) == MOTECH_OK, "a guest is ready");
    }
    if (humans > 1) {
        Test_Check(top() == PLAYER_SELECT_OWNER, "the page waits for CONTINUE");
        press(PlayerSelect_Id(humans - 1, PLAYER_ROW_CONTINUE));
    }
}

/** Takes the mode and the arena the pages stand on, which every match is asked for after the profiles. */
static void take_map(void) {
    Test_Check(top() == MATCH_SCREEN_MODE && Setup_Prepare() == MOTECH_OK, "the players are set before the mode");
    press(MATCH_ROW_CONTINUE);
    Test_Check(top() == MATCH_SCREEN_MAPS, "the mode leads to its arenas");
    press(MATCH_ROW_ENTRY + MATCH_ENTRY_ARENA);
}

/* ---- the three modes ------------------------------------------------------------------------------------------------ */

/** Quickmatch locks the humans in, then the bots, and enters its match from the ready count, with no page between. */
static void quickmatch(void) {
    static const Headcount counts[] = {{0, 2}, {1, 1}, {2, 0}, {1, 3}, {2, 6}, {4, 0}, {4, 12}, {5, 3}, {8, 0}, {8, 8}, {0, 16}};
    const HeadcountChoice *choice = Headcount_Choice();
    for (size_t i = 0; i < sizeof counts / sizeof counts[0]; i++) {
        const int rate = k_rates[i % (sizeof k_rates / sizeof k_rates[0])];
        enter(PLAYER_FLOW_QUICKMATCH);
        Test_Check(choice->count.humans == 1 && choice->count.bots == 0 && s_focus == HEADCOUNT_ID_HUMANS, "every one starts on one human");
        turn_to(counts[i].humans);
        lock_in(rate, HEADCOUNT_STEP_BOTS);
        turn_to(counts[i].bots);
        lock_in(rate, HEADCOUNT_STEP_READY);
        Test_Check(has_row(HEADCOUNT_ID_ENTER) && has_row(HEADCOUNT_ID_BACK) && !has_row(HEADCOUNT_ID_HUMANS) && !has_row(HEADCOUNT_ID_BOTS),
                   "ENTER MATCH stands over GO BACK and both rows are locked");
        refused(HEADCOUNT_ID_BOTS);
        press(HEADCOUNT_ID_ENTER);
        Test_Check(s_starts == 1 && s_humans == counts[i].humans && s_bots == counts[i].bots, "ENTER MATCH starts the match");
        Test_Check(top() == HEADCOUNT_SCREEN && s_depth == 3 && Match_StateGet()->count.humans == counts[i].humans &&
                       Match_StateGet()->count.bots == counts[i].bots && s_thuds == 2,
                   "from the screen itself, which stays for the sweep");
    }

    /* GO BACK opens the bots again as they were, then folds them away, then leaves. */
    enter(PLAYER_FLOW_QUICKMATCH);
    turn_to(5);
    lock_in(60, HEADCOUNT_STEP_BOTS);
    turn_to(3);
    lock_in(60, HEADCOUNT_STEP_READY);
    press(HEADCOUNT_ID_BACK);
    Test_Check(top() == HEADCOUNT_SCREEN && choice->step == HEADCOUNT_STEP_BOTS && choice->count.bots == 3 && s_focus == HEADCOUNT_ID_BOTS,
               "GO BACK leads from the ready count to the bots");
    lock_in(60, HEADCOUNT_STEP_READY);
    back_to(HEADCOUNT_SCREEN, 3);
    fold(5, 3);
    back_to(MATCH_SCREEN_MULTIPLAYER, 2);
    back_to(TITLE_OWNER_MAIN, 1);
    Test_Check(s_starts == 0, "no match started on the way back");

    /* Humans that fill the match leave no bot to ask for. */
    s_most = 4;
    enter(PLAYER_FLOW_QUICKMATCH);
    turn_to(4);
    lock_in(60, HEADCOUNT_STEP_READY);
    back_to(HEADCOUNT_SCREEN, 3);
    Test_Check(choice->step == HEADCOUNT_STEP_HUMANS && choice->count.humans == 4, "and back finds the four humans");
    lock_in(60, HEADCOUNT_STEP_READY);
    press(HEADCOUNT_ID_ENTER);
    Test_Check(s_starts == 1 && s_humans == 4 && s_bots == 0, "four humans of four play alone");
    s_most = COM_SEAT_MAX;
}

/** Steps a whole second of the menu. */
static void wait_long(void) {
    for (int tick = 0; tick < 60; tick++) {
        G_MenuFrameTick(1.0 / 60.0, false);
    }
}

/** Back is heard while a confirmed row waits, and what was confirmed comes no more. Neither does it once another page is on top. */
static void confirm_taken_back(void) {
    const HeadcountChoice *choice = Headcount_Choice();
    enter(PLAYER_FLOW_QUICKMATCH);
    press(HEADCOUNT_ID_HUMANS);
    back_to(MATCH_SCREEN_MULTIPLAYER, 2);
    wait_long();
    press(MATCH_ROW_QUICKMATCH);
    wait_long();
    Test_Check(choice->step == HEADCOUNT_STEP_HUMANS && s_bursts == 0, "the humans that were left do not come back confirmed");
    lock_in(60, HEADCOUNT_STEP_BOTS);
    press(HEADCOUNT_ID_BOTS);
    press(HEADCOUNT_ID_BACK);
    wait_long();
    Test_Check(choice->step == HEADCOUNT_STEP_HUMANS && choice->count.bots == 0 && s_bursts == 1, "and neither do the bots");
    press(HEADCOUNT_ID_HUMANS);
    (void)UI_ScreenOpen(MATCH_SCREEN_MODE);
    wait_long();
    (void)UI_ScreenClose(MATCH_SCREEN_MODE);
    wait_long();
    Test_Check(choice->step == HEADCOUNT_STEP_HUMANS && s_bursts == 1, "a page over the screen drops the confirm");
}

/** The option for the most warriors rules the match. */
static void most_warriors(void) {
    static const int mosts[] = {2, 4, 5, COM_SEAT_MAX};
    const HeadcountChoice *choice = Headcount_Choice();
    for (size_t i = 0; i < sizeof mosts / sizeof mosts[0]; i++) {
        s_most = mosts[i];
        enter(PLAYER_FLOW_MATCH);
        for (int turn = 0; turn < COM_SEAT_MAX + 8; turn++) {
            act(MWUI_ACT_ADJUST, HEADCOUNT_ID_HUMANS, 1);
        }
        const int most = mosts[i] < IN_PLAYERS ? mosts[i] : IN_PLAYERS;
        Test_Check(choice->count.humans == most, "the humans stop at the pads or at the most warriors");
        act(MWUI_ACT_ADJUST, HEADCOUNT_ID_HUMANS, -1);
        press(HEADCOUNT_ID_HUMANS);
        for (int turn = 0; turn < COM_SEAT_MAX + 8; turn++) {
            act(MWUI_ACT_ADJUST, HEADCOUNT_ID_BOTS, 1);
        }
        Test_Check(choice->count.bots == mosts[i] - most + 1, "and the bots fill the rest");
    }

    /* Humans that fill the match lead on at once, and their profiles lead back to them. */
    s_most = 4;
    enter(PLAYER_FLOW_MATCH);
    choose(4, 0);
    press(HEADCOUNT_ID_CONTINUE);
    Test_Check(top() == PLAYER_SELECT_OWNER, "four humans of four go straight to their profiles");
    back_to(HEADCOUNT_SCREEN, 3);
    Test_Check(choice->step == HEADCOUNT_STEP_HUMANS && choice->count.humans == 4, "and back to the four humans");

    /* A match of a larger limit fits the smaller one when Player Select leads back to its bots. */
    s_most = COM_SEAT_MAX;
    enter(PLAYER_FLOW_MATCH);
    choose(2, 9);
    press(HEADCOUNT_ID_CONTINUE);
    s_most = 4;
    back_to(HEADCOUNT_SCREEN, 3);
    Test_Check(choice->step == HEADCOUNT_STEP_BOTS && choice->count.humans == 2 && choice->count.bots == 2, "the bots give way");
    s_most = COM_SEAT_MAX;
}

/** Turns the row in force up more often than any match has seats, so that it stops where its limit is. */
static void turn_to_most(void) {
    for (int turn = 0; turn <= COM_SEAT_MAX; turn++) {
        act(MWUI_ACT_ADJUST, Headcount_Row(Headcount_Choice()), 1);
    }
}

/** Every number MAX PLAYERS of the Game options offers is the size of a full Quickmatch and of a full Create Match. */
static void offered_warriors(void) {
    static const int offered[] = {4, 8, 16};
    enum { OFFERED = sizeof offered / sizeof offered[0] };
    const OptRow *row = Options_RowFind(HEADCOUNT_MOST_CVAR);
    Test_Check(row && row->values, "the Game options offer the most warriors");
    int offers = 0;
    for (; row->values[offers]; offers++) {
        Test_Check(offers < OFFERED && atoi(row->values[offers]) == offered[offers], "it offers 4, 8 and 16");
    }
    Test_Check(offers == OFFERED, "and no other number");
    const HeadcountChoice *choice = Headcount_Choice();
    for (int i = 0; i < OFFERED; i++) {
        s_most = offered[i]; /* the option turns between two matches of one run */
        enter(PLAYER_FLOW_QUICKMATCH);
        lock_in(60, HEADCOUNT_STEP_BOTS);
        turn_to_most();
        Test_Check(choice->limits.max_total == offered[i] && choice->count.bots == offered[i] - 1, "Quickmatch fills it");
        lock_in(60, HEADCOUNT_STEP_READY);
        press(HEADCOUNT_ID_ENTER);
        Test_Check(s_starts == 1 && s_humans == 1 && s_bots == offered[i] - 1, "and its match starts full");

        enter(PLAYER_FLOW_MATCH);
        press(HEADCOUNT_ID_HUMANS);
        turn_to_most();
        Test_Check(choice->limits.max_total == offered[i] && choice->count.bots == offered[i] - 1, "Create Match fills it");
        press(HEADCOUNT_ID_CONTINUE);
        everyone_picks(1);
        take_map();
        Test_Check(top() == UI_SELECT_OWNER_CHARACTER && Match_StateGet()->count.bots == offered[i] - 1,
                   "and character select opens with every fighter");
    }
    s_most = COM_SEAT_MAX;
}

/** Create Match leads through both screens to the map page and on to character select, and back from there through the same ones. */
static void create_match(void) {
    static const Headcount counts[] = {{1, 1}, {2, 6}, {4, 0}, {4, 12}, {8, 8}, {1, 15}};
    for (size_t i = 0; i < sizeof counts / sizeof counts[0]; i++) {
        const int humans = counts[i].humans;
        enter(PLAYER_FLOW_MATCH);
        choose(humans, counts[i].bots);
        press(HEADCOUNT_ID_CONTINUE);
        everyone_picks(humans);
        take_map();
        Test_Check(top() == UI_SELECT_OWNER_CHARACTER && Match_StateGet()->count.humans == humans &&
                       Match_StateGet()->count.bots == counts[i].bots && s_starts == 0,
                   "the map opens character select with the count");
        back_to(MATCH_SCREEN_MAPS, 3);
        back_to(MATCH_SCREEN_MODE, 3);
        back_to(PLAYER_SELECT_OWNER, 3);
        everyone_picks(humans);
        take_map();
        Test_Check(top() == UI_SELECT_OWNER_CHARACTER, "and the way on is open again");
        back_to(MATCH_SCREEN_MAPS, 3);
        back_to(MATCH_SCREEN_MODE, 3);
        back_to(PLAYER_SELECT_OWNER, 3);
        back_to(HEADCOUNT_SCREEN, 3);
        Test_Check(Headcount_Choice()->count.humans == humans && Headcount_Choice()->count.bots == counts[i].bots, "the count is kept");
        fold(humans, 3);
        back_to(MATCH_SCREEN_MULTIPLAYER, 2);
        back_to(TITLE_OWNER_MAIN, 1);
    }

    /* Bots alone have no profile to load, so the mode page follows the bots and leads back to them. */
    enter(PLAYER_FLOW_MATCH);
    choose(0, 9);
    press(HEADCOUNT_ID_CONTINUE);
    take_map();
    Test_Check(top() == UI_SELECT_OWNER_CHARACTER, "bots alone go on to their characters");
    back_to(MATCH_SCREEN_MAPS, 3);
    back_to(MATCH_SCREEN_MODE, 3);
    back_to(HEADCOUNT_SCREEN, 3);
    Test_Check(Headcount_Choice()->count.bots == 9, "nine of them");
    fold(0, 3);

    /* A match that ended leaves no page under character select. */
    enter(PLAYER_FLOW_MATCH);
    choose(2, 2);
    press(HEADCOUNT_ID_CONTINUE);
    s_depth = 0;
    (void)UI_ScreenOpen(UI_SELECT_OWNER_CHARACTER);
    static const int way[] = {MATCH_SCREEN_MAPS, MATCH_SCREEN_MODE, PLAYER_SELECT_OWNER, HEADCOUNT_SCREEN,
                              /* the bots, then the humans */ HEADCOUNT_SCREEN, MATCH_SCREEN_MULTIPLAYER, TITLE_OWNER_MAIN};
    for (size_t i = 0; i < sizeof way / sizeof way[0]; i++) {
        back_to(way[i], 1);
    }
}

/** A Trial leads through the same two screens, in the play mode of its count. */
static void trials(void) {
    static const struct {
        Headcount count;
        int mode;
    } counts[] = {{{1, 0}, 1}, {{1, 1}, 2}, {{2, 0}, 2}};
    for (size_t i = 0; i < sizeof counts / sizeof counts[0]; i++) {
        const Headcount count = counts[i].count;
        enter(PLAYER_FLOW_TRIAL);
        Test_Check(Headcount_Choice()->limits.min_total == 1 && Headcount_Choice()->limits.max_total == 2, "one or two play a Trial");
        choose(count.humans, count.bots);
        press(HEADCOUNT_ID_CONTINUE);
        Test_Check(g_gameSettings.controllerMode == counts[i].mode, "the count picks the play mode");
        everyone_picks(count.humans);
        Test_Check(top() == UI_SELECT_OWNER_CHARACTER && UI_SelectStateGet()->trial.count.humans == count.humans &&
                       UI_SelectStateGet()->trial.count.bots == count.bots,
                   "the last pick opens character select with the count");
        back_to(PLAYER_SELECT_OWNER, 2);
        back_to(HEADCOUNT_SCREEN, 2);
        Test_Check(Headcount_Choice()->count.humans == count.humans && Headcount_Choice()->count.bots == count.bots, "the count is kept");
        fold(count.humans, 2);
        back_to(TRIALS_OWNER_SUBMENU, 2);
    }

    /* Two humans fill a Trial, so one press leads past the bots, and back finds the humans with no bots to fold. */
    enter(PLAYER_FLOW_TRIAL);
    act(MWUI_ACT_ADJUST, HEADCOUNT_ID_HUMANS, -1);
    Test_Check(Headcount_Choice()->count.humans == 1, "a Trial keeps one human");
    act(MWUI_ACT_ADJUST, HEADCOUNT_ID_HUMANS, 1);
    press(HEADCOUNT_ID_HUMANS);
    Test_Check(top() == PLAYER_SELECT_OWNER && UI_SelectStateGet()->trial.count.humans == 2 &&
                   UI_SelectStateGet()->trial.count.bots == 0,
               "two humans go straight to their profiles");
    back_to(HEADCOUNT_SCREEN, 2);
    back_to(TRIALS_OWNER_SUBMENU, 2);

    /* The question of a saved player stands between Player Select and the map, and GO BACK on it leads to the main menu. */
    enter(PLAYER_FLOW_TRIAL);
    choose(1, 0);
    press(HEADCOUNT_ID_CONTINUE);
    (void)UI_ScreenClose(PLAYER_SELECT_OWNER);
    (void)UI_ScreenOpen(TITLE_OWNER_NEW_GAME);
    back_to(TITLE_OWNER_MAIN, 1);
}

/** The modes keep apart: what one chose is not what another opens on. */
static void modes_keep_apart(void) {
    enter(PLAYER_FLOW_MATCH);
    choose(3, 9);
    press(HEADCOUNT_ID_CONTINUE);
    Test_Check(top() == PLAYER_SELECT_OWNER, "a match is chosen");
    s_depth = 0;
    (void)UI_ScreenOpen(TRIALS_OWNER_SUBMENU);
    press(TRIALS_ID_LIST_FIRST);
    Test_Check(Headcount_Choice()->count.humans == 1 && Headcount_Choice()->limits.max_total == 2, "a Trial has limits of its own");
    s_depth = 0;
    (void)UI_ScreenOpen(MATCH_SCREEN_MULTIPLAYER);
    press(MATCH_ROW_VERSUS);
    Test_Check(Headcount_Choice()->count.humans == 1 && Headcount_Choice()->limits.max_total == COM_SEAT_MAX, "and so has a match");
}

/** A press on GO BACK is the back button, and a row the screen does not have is refused. */
static void rows(void) {
    enter(PLAYER_FLOW_MATCH);
    press(HEADCOUNT_ID_HUMANS);
    press(HEADCOUNT_ID_BACK);
    Test_Check(top() == HEADCOUNT_SCREEN && Headcount_Choice()->step == HEADCOUNT_STEP_HUMANS, "GO BACK folds the bots away");
    const MwuiAction strangers[] = {{.kind = MWUI_ACT_ACTIVATE, .id = HEADCOUNT_ID_BOTS},
                                    {.kind = MWUI_ACT_ACTIVATE, .id = HEADCOUNT_ID_ENTER},
                                    {.kind = MWUI_ACT_ACTIVATE, .id = HEADCOUNT_ID_ENTER + 1}};
    for (size_t i = 0; i < sizeof strangers / sizeof strangers[0]; i++) {
        Test_Check(G_MenuAction(top(), &strangers[i]) == MOTECH_ERR_NOT_FOUND && top() == HEADCOUNT_SCREEN, "no such row now");
    }
    press(HEADCOUNT_ID_BACK);
    Test_Check(top() == MATCH_SCREEN_MULTIPLAYER, "and then leads to the page that asked");
    static const int gone[] = {20027, 20045, 20050, 20051};
    const MwuiAction action = {.kind = MWUI_ACT_ACTIVATE, .id = HEADCOUNT_ID_BACK};
    for (size_t i = 0; i < sizeof gone / sizeof gone[0]; i++) {
        bool registered = false;
        for (int d = 0; d < s_def_count; d++) {
            registered = registered || s_defs[d].owner == gone[i];
        }
        Test_Check(!registered && G_MenuAction(gone[i], &action) == MOTECH_ERR_NOT_FOUND, "no mode has a count page of its own");
    }
}

int main(void) {
    UI_ScreensRegisterAll();
    quickmatch();
    confirm_taken_back();
    most_warriors();
    offered_warriors();
    create_match();
    trials();
    modes_keep_apart();
    rows();
    return 0;
}
