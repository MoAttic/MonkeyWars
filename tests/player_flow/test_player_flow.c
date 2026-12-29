/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The way through the three screens that choose the players, from the main menu for Quickmatch, Create Match and the Trials. The real
 * router, the real pages and the real Player Select run, and every page that opens is built. The screen stack, character select, the
 * match start and the controllers are faked. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/MENU_SEAM.H"
#include "PORT/PLAYER_FLOW.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "motech/engine.h"
#include "motech/status.h"
#include "qcommon/com_seat.h"
#include "sys/sys_engine.h"
#include "test_check.h"
#include "test_text.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/player_select.h"
#include "ui/screens/select_state.h"
#include "ui/screens/title_state.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_screen.h"

enum { DEPTH = 8, SCREENS = 96, NOBODY = -100 };

/* ---- the screen stack ----------------------------------------------------------------------------------------------- */

static UI_ScreenDef s_defs[SCREENS];
static int s_def_count;
static int s_stack[DEPTH], s_depth, s_focus;

int UI_ScreenRegister(const UI_ScreenDef *def) {
    Test_Check(s_def_count < SCREENS, "the registry has room");
    s_defs[s_def_count++] = *def;
    return MOTECH_OK;
}

/** Builds a page of the flow with the cursor where it is, and leaves the others to their own tests. */
static void build(int owner) {
    const bool flow = owner == HEADCOUNT_SCREEN_TOTAL || owner == HEADCOUNT_SCREEN_SPLIT || owner == PLAYER_SELECT_OWNER;
    for (int i = 0; flow && i < s_def_count; i++) {
        if (s_defs[i].owner == owner) {
            Test_Check(s_defs[i].build(s_defs[i].state, &s_focus) != nullptr && s_focus > 0, "the page builds with a cursor");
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

/* No engine runs, and every option the pages read is off. */
MoTechEngine *Sys_Engine(void) {
    return nullptr;
}
MoTechCvarRegistry *motech_engine_cvars(MoTechEngine *engine) {
    (void)engine;
    return nullptr;
}
int Sys_CvarInt(const MoTechCvarRegistry *registry, const char *name, int *value) {
    (void)registry;
    (void)name;
    *value = 0;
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
    s_depth = s_starts = 0;
    s_humans = s_bots = NOBODY;
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    Match_StateGet()->count = (Headcount){1, 3};
    UI_SelectStateGet()->trial = (UI_SelectTrial){0};
    (void)UI_ScreenOpen(TITLE_OWNER_MAIN);
}

/** Opens Screen 1 of a mode the way a player does. */
static void enter(PlayerFlowMode mode) {
    fresh();
    if (mode == PLAYER_FLOW_TRIAL) {
        TrialsList list;
        press(TITLE_ID_MAIN_TRIALS);
        Test_Check(top() == TRIALS_OWNER_SUBMENU && G_TrialsList(true, &list) == MOTECH_OK && list.count > 0, "the Trials list");
        press(TRIALS_ID_LIST_FIRST);
    } else {
        press(TITLE_ID_MAIN_ARCADE);
        press(mode == PLAYER_FLOW_QUICKMATCH ? MATCH_ROW_QUICKMATCH : MATCH_ROW_VERSUS);
    }
    Test_Check(top() == HEADCOUNT_SCREEN_TOTAL, "every mode asks how many play first");
}

/** Chooses a number on Screen 1 with the cursor, then shares it out on Screen 2. */
static void choose(int humans, int bots) {
    const Headcount *count = &Headcount_Choice()->count;
    act(MWUI_ACT_FOCUS, HEADCOUNT_ID_TOTAL + humans + bots, 0);
    Test_Check(s_focus == HEADCOUNT_ID_TOTAL + humans + bots, "the cursor stays on its number");
    press(HEADCOUNT_ID_TOTAL + humans + bots);
    Test_Check(top() == HEADCOUNT_SCREEN_SPLIT && count->humans + count->bots == humans + bots, "the number leads to its humans and bots");
    for (int turn = 0; turn < COM_SEAT_MAX && count->humans != humans; turn++) {
        act(MWUI_ACT_ADJUST, turn % 2 ? HEADCOUNT_ID_HUMANS : HEADCOUNT_ID_BOTS,
            (count->humans < humans) == (turn % 2 == 1) ? 1 : -1);
        Test_Check(count->humans + count->bots == humans + bots, "a turn never changes how many play");
    }
    Test_Check(count->humans == humans && count->bots == bots, "both rows turn to the count");
}

/** Lets every human on Player Select go on as a guest. */
static void everyone_picks(int humans) {
    Test_Check(top() == PLAYER_SELECT_OWNER && PlayerSelect_State()->players == humans, "every human loads a profile");
    for (int seat = 0; seat < humans; seat++) {
        Test_Check(top() == PLAYER_SELECT_OWNER, "the page waits for the last one");
        const MwuiAction guest = {.kind = MWUI_ACT_ACTIVATE, .id = PlayerSelect_Id(seat, PLAYER_ROW_GUEST), .seat = seat};
        Test_Check(G_MenuAction(PLAYER_SELECT_OWNER, &guest) == MOTECH_OK, "a guest is ready");
    }
}

/** Takes the map the page stands on, which every match of a player is asked for before the profiles. */
static void take_map(void) {
    Test_Check(top() == MATCH_SCREEN_SCENARIO && Setup_Prepare() == MOTECH_OK, "who plays leads to the maps");
    press(MATCH_ROW_CONFIRM);
}

/* ---- the three modes ------------------------------------------------------------------------------------------------ */

/** Quickmatch starts from Screen 2 for every count its pads allow, and no profile is ever asked for. */
static void quickmatch(void) {
    static const Headcount counts[] = {{0, 2}, {1, 1}, {2, 0}, {1, 3}, {2, 6}, {4, 0}, {4, 12}, {0, 16}};
    for (size_t i = 0; i < sizeof counts / sizeof counts[0]; i++) {
        enter(PLAYER_FLOW_QUICKMATCH);
        choose(counts[i].humans, counts[i].bots);
        press(HEADCOUNT_ID_CONTINUE);
        Test_Check(s_starts == 1 && s_humans == counts[i].humans && s_bots == counts[i].bots, "CONTINUE starts the match");
        Test_Check(top() == MATCH_SCREEN_MULTIPLAYER && s_depth == 2, "straight from Screen 2, with no profile page");
        press(MATCH_ROW_QUICKMATCH);
        Test_Check(s_focus == HEADCOUNT_ID_TOTAL + counts[i].humans + counts[i].bots, "the next one opens on as many players");
    }
    enter(PLAYER_FLOW_QUICKMATCH);
    choose(5, 3);
    press(HEADCOUNT_ID_CONTINUE);
    Test_Check(s_starts == 0 && top() == HEADCOUNT_SCREEN_SPLIT, "more humans than pads start nothing");
    back_to(HEADCOUNT_SCREEN_TOTAL, 3);
    Test_Check(s_focus == HEADCOUNT_ID_TOTAL + 8 && Headcount_Choice()->count.humans == 5, "and the count is kept");
    back_to(MATCH_SCREEN_MULTIPLAYER, 2);
    back_to(TITLE_OWNER_MAIN, 1);
    Test_Check(s_starts == 0, "no match started on the way back");
}

/** Create Match leads through all three screens and the map page to character select, and back from there through the same ones. */
static void create_match(void) {
    static const Headcount counts[] = {{1, 1}, {2, 6}, {4, 0}, {4, 12}, {1, 15}};
    for (size_t i = 0; i < sizeof counts / sizeof counts[0]; i++) {
        const int humans = counts[i].humans;
        enter(PLAYER_FLOW_MATCH);
        choose(humans, counts[i].bots);
        press(HEADCOUNT_ID_CONTINUE);
        take_map();
        everyone_picks(humans);
        Test_Check(top() == UI_SELECT_OWNER_CHARACTER && Match_StateGet()->count.humans == humans &&
                       Match_StateGet()->count.bots == counts[i].bots && s_starts == 0,
                   "the last pick opens character select with the count");
        back_to(PLAYER_SELECT_OWNER, 3);
        everyone_picks(humans);
        Test_Check(top() == UI_SELECT_OWNER_CHARACTER, "and the way on is open again");
        back_to(PLAYER_SELECT_OWNER, 3);
        back_to(MATCH_SCREEN_SCENARIO, 3);
        back_to(HEADCOUNT_SCREEN_SPLIT, 3);
        Test_Check(Headcount_Choice()->count.humans == humans && Headcount_Choice()->count.bots == counts[i].bots, "Screen 2 keeps it");
        back_to(HEADCOUNT_SCREEN_TOTAL, 3);
        back_to(MATCH_SCREEN_MULTIPLAYER, 2);
        back_to(TITLE_OWNER_MAIN, 1);
    }

    /* Bots alone have no profile to load, so character select follows the map page and leads back to it. */
    enter(PLAYER_FLOW_MATCH);
    choose(0, 9);
    press(HEADCOUNT_ID_CONTINUE);
    take_map();
    Test_Check(top() == UI_SELECT_OWNER_CHARACTER, "bots alone go on to their characters");
    back_to(MATCH_SCREEN_SCENARIO, 3);
    back_to(HEADCOUNT_SCREEN_SPLIT, 3);
    back_to(HEADCOUNT_SCREEN_TOTAL, 3);

    /* A match that ended leaves no page under character select. */
    enter(PLAYER_FLOW_MATCH);
    choose(2, 2);
    press(HEADCOUNT_ID_CONTINUE);
    s_depth = 0;
    (void)UI_ScreenOpen(UI_SELECT_OWNER_CHARACTER);
    static const int way[] = {PLAYER_SELECT_OWNER, MATCH_SCREEN_SCENARIO, HEADCOUNT_SCREEN_SPLIT, HEADCOUNT_SCREEN_TOTAL,
                              MATCH_SCREEN_MULTIPLAYER, TITLE_OWNER_MAIN};
    for (size_t i = 0; i < sizeof way / sizeof way[0]; i++) {
        back_to(way[i], 1);
    }
}

/** A Trial leads through the same three screens, in the play mode of its count. */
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
        back_to(HEADCOUNT_SCREEN_SPLIT, 2);
        Test_Check(Headcount_Choice()->count.humans == count.humans && Headcount_Choice()->count.bots == count.bots, "Screen 2 keeps it");
        back_to(HEADCOUNT_SCREEN_TOTAL, 2);
        back_to(TRIALS_OWNER_SUBMENU, 2);
    }

    /* The question of a saved player stands between Screen 3 and the map, and leads back to Screen 3. */
    enter(PLAYER_FLOW_TRIAL);
    choose(1, 0);
    press(HEADCOUNT_ID_CONTINUE);
    (void)UI_ScreenClose(PLAYER_SELECT_OWNER);
    (void)UI_ScreenOpen(TITLE_OWNER_NEW_GAME);
    back_to(PLAYER_SELECT_OWNER, 2);
}

/** The modes keep apart: what one chose is not what another opens on. */
static void modes_keep_apart(void) {
    enter(PLAYER_FLOW_MATCH);
    choose(3, 9);
    press(HEADCOUNT_ID_CONTINUE);
    Test_Check(top() == MATCH_SCREEN_SCENARIO, "a match is chosen");
    s_depth = 0;
    (void)UI_ScreenOpen(TRIALS_OWNER_SUBMENU);
    press(TRIALS_ID_LIST_FIRST);
    Test_Check(s_focus == HEADCOUNT_ID_TOTAL + 1 && Headcount_Choice()->limits.max_total == 2, "a Trial opens on its own count");
    s_depth = 0;
    (void)UI_ScreenOpen(MATCH_SCREEN_MULTIPLAYER);
    press(MATCH_ROW_VERSUS);
    Test_Check(s_focus == HEADCOUNT_ID_TOTAL + 12 && Headcount_Choice()->limits.max_total == COM_SEAT_MAX, "and a match on the last one");
}

/** A press on BACK is the back button, and a row neither screen has is refused. */
static void rows(void) {
    enter(PLAYER_FLOW_MATCH);
    press(HEADCOUNT_ID_TOTAL + 6);
    press(HEADCOUNT_ID_BACK);
    Test_Check(top() == HEADCOUNT_SCREEN_TOTAL, "BACK of Screen 2 leads to Screen 1");
    const MwuiAction strangers[] = {{.kind = MWUI_ACT_ACTIVATE, .id = HEADCOUNT_ID_TOTAL + 1},
                                    {.kind = MWUI_ACT_ACTIVATE, .id = HEADCOUNT_ID_TOTAL + COM_SEAT_MAX + 1}};
    for (size_t i = 0; i < sizeof strangers / sizeof strangers[0]; i++) {
        Test_Check(G_MenuAction(top(), &strangers[i]) == MOTECH_ERR_NOT_FOUND && top() == HEADCOUNT_SCREEN_TOTAL, "no such number");
    }
    press(HEADCOUNT_ID_BACK);
    Test_Check(top() == MATCH_SCREEN_MULTIPLAYER, "BACK of Screen 1 leads to the page that asked");
    static const int gone[] = {20027, 20045, 20050, 20052};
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
    create_match();
    trials();
    modes_keep_apart();
    rows();
    return 0;
}
