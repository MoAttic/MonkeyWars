/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The title, trials, results, cartridge text and Controller Pak screens, opened through the real
 * registry: the sweeps and the press prompt at odd picture rates, empty, full and broken game
 * states, and the cursor over a rebuild. Only the game side of the seam is faked. */
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "ui/mwui_theme.h"
#include "ui/screens/honors_screens.h"
#include "ui/screens/cover_screens.h"
#include "../test_menu_steps.h"
#include "../test_text.h"
#include "game/include/PORT/MENU_SEAM.H"
#include "test_check.h"
#include "test_matrix.h"
#include "ui/screens/player_select.h"
#include "ui/screens/results_screens.h"
#include "ui/screens/rom_text.h"
#include "ui/screens/support_state.h"
#include "ui/screens/title_state.h"
#include "ui/screens/trial_tree.h"
#include "ui/screens/trials_screens.h"
#include "../fake_trials.h"
#include "ui/ui_screen.h"


static ResultsView g_results;
static TrialsCatalog g_catalog;
static int g_catalog_status, g_badges_status;
static MwuiAction g_action; /* the last action the game was sent */

int G_MenuAction(int owner, const MwuiAction *action) {
    (void)owner;
    g_action = *action;
    return MOTECH_OK;
}

void G_MenuOpened(int owner) {
    (void)owner;
}

void G_MenuClosed(int owner) {
    (void)owner;
}

void G_ResultsSnapshot(ResultsView *view) {
    *view = g_results;
}

/** The fake trial snapshot screen 18 reads: the first player of the faked match. */
void G_ResultsTrialSnapshot(ResultsView *view) {
    G_ResultsSnapshot(view);
    if (view->seats > 1) {
        view->seats = 1;
    }
}

int G_TrialsCatalog(TrialsCatalog *catalog) {
    *catalog = g_catalog;
    return g_catalog_status;
}

const char *G_TrialsName(void) {
    return "";
}

const char *G_TrialsGoal(void) {
    return "ACQUIRE 5 FRAGS";
}

const char *G_TrialsMode(void) {
    return "BLOODLUST";
}

const char *G_TrialsHeading(void) {
    return "";
}

int G_BadgesPlayer(BadgesPlayer *out) {
    *out = (BadgesPlayer){.name = "PLAYER", .rank = ""};
    return g_badges_status;
}

const char *G_BadgesMedalName(int medal) {
    (void)medal;
    return "";
}

static int layer_of(int owner) {
    for (int layer = 0; layer < UI_LAYER_COUNT; ++layer)
        if (UI_ScreenTop(layer) == owner)
            return layer;
    return -1;
}

static int open_alone(int owner) {
    UI_ScreenReset();
    Test_Check(UI_ScreenOpen(owner) == MOTECH_OK, "the screen opens");
    const int layer = layer_of(owner);
    Test_Check(layer >= 0, "the screen tops its layer");
    return layer;
}

static void refused(int owner) {
    UI_ScreenReset();
    Test_Check(UI_ScreenOpen(owner) == MOTECH_ERR_CONTRACT && layer_of(owner) < 0,
               "a broken state is refused");
}

static int focusable_count(int layer) {
    UI_SceneRow rows[UI_SCENE_MAX_BOXES];
    const int count = UI_SceneRows(layer, rows, UI_SCENE_MAX_BOXES);
    Test_Check(count >= 0, "the tree solves");
    int kept = 0;
    for (int i = 0; i < count; ++i)
        kept += rows[i].focusable ? 1 : 0;
    return kept;
}

static bool on_a_row(int layer) {
    UI_SceneRow rows[UI_SCENE_MAX_BOXES];
    const int count = UI_SceneRows(layer, rows, UI_SCENE_MAX_BOXES);
    for (int i = 0; i < count; ++i)
        if (rows[i].focusable && rows[i].id == UI_SceneFocus(layer))
            return true;
    return false;
}

static void press(MwuiInput input) {
    Test_Check(UI_ScreenInput(input, 0, 0.5f, 0.5f) == MOTECH_OK, "the screen takes the input");
}

/* Every direction and accept and back with a rebuild after each. */
static void walk(int owner, bool keeps) {
    static const MwuiInput inputs[] = {MWUI_IN_DOWN, MWUI_IN_RIGHT, MWUI_IN_ACCEPT, MWUI_IN_LEFT,
                                       MWUI_IN_DOWN, MWUI_IN_UP,    MWUI_IN_BACK,   MWUI_IN_RIGHT};
    const int layer = open_alone(owner);
    for (size_t i = 0; i < 2 * sizeof inputs / sizeof inputs[0]; ++i) {
        press(inputs[i % (sizeof inputs / sizeof inputs[0])]);
        const int before = UI_SceneFocus(layer);
        Test_Check(UI_ScreenRefresh(owner) == MOTECH_OK, "the screen rebuilds");
        Test_Check(!keeps || UI_SceneFocus(layer) == before,
                   "a rebuild keeps the cursor on its row");
        Test_Check(focusable_count(layer) == 0 || on_a_row(layer),
                   "a rebuild leaves the cursor on a row");
    }
}

/* Every sweep over every cover stands black for half a second at every step rate and has no row to press. A step is the grain the
 * black can start and end on, so it is off by no more than one. */
static void sweeps_at_every_rate(void) {
    static const int owners[MENU_COVERS] = {TITLE_OWNER_MAIN, COVER_OWNER_MATCH, COVER_OWNER_RESULTS};
    for (int c = 0; c < MENU_COVERS; ++c) {
        const MenuCover cover = (MenuCover)c;
        for (int s = 0; s < MENU_SWEEP_KINDS; ++s) {
            const double takes = menu_sweep_seconds((MenuSweep)s);
            for (size_t r = 0; r < TEST_MATRIX_RATE_COUNT; ++r) {
                const double step = 1.0 / test_matrix_rates[r].hz;
                double black = 0.0, now = 0.0;
                menu_sweep_reset(cover);
                Test_Check(menu_sweep_start(cover, (MenuSweep)s), "a sweep starts");
                const int layer = open_alone(owners[c]);
                Test_Check(UI_SceneFocus(layer) == 0 && focusable_count(layer) == 0, "the sweep has no row");
                while (menu_sweep_stage(cover) == MENU_SWEEP_RUNS && now < 5.0) {
                    black += menu_sweep_shown(cover).picture == MENU_SWEEP_SOLID ? step : 0.0;
                    now += step;
                    (void)menu_sweep_step(cover, step);
                }
                Test_Check(fabs(black - 0.5) <= step + 1e-6, "the screen is black for half a second");
                Test_Check(now >= takes - 1e-5 && now < takes + step + 1e-5, "and changes as soon as it has been");
                menu_sweep_reset(cover);
            }
        }
    }
    const int layer = open_alone(TITLE_OWNER_MAIN);
    Test_Check(UI_SceneFocus(layer) == TITLE_ID_MAIN_TRIALS, "the menu returns on its first row");
}

static void title_prompt(void) {
    static const int rates[] = {1, 37, 984};
    static const double none[] = {0.0, -1.0, (double)NAN, -(double)INFINITY};
    enum { TICKS_PER_SECOND = 60 };
    const double tick = 1.0 / TICKS_PER_SECOND;
    TitlePrompt_Reset();
    for (int i = 0; i < 40; ++i)
        TitlePrompt_Step(tick);
    menu_lag_set(0.0);
    const float newest = TitlePrompt_Alpha();
    for (size_t i = 0; i < sizeof none / sizeof none[0]; ++i) {
        menu_lag_set(none[i]);
        Test_Check(TitlePrompt_Alpha() == newest, "a lag that is no time draws the newest step");
    }
    TitlePrompt_Step(tick);
    menu_lag_set(tick);
    Test_Check(fabsf(TitlePrompt_Alpha() - newest) < 1.0e-6f, "one tick ends where the next starts");
    menu_lag_set(1000.0);
    const float before = TitlePrompt_Alpha();
    TitlePrompt_Reset();
    Test_Check(before == TitlePrompt_Alpha(), "a render from before the page draws its first picture");

    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
        TitlePrompt_Reset();
        menu_lag_set(0.0);
        float last = TitlePrompt_Alpha();
        /* A tick moves the alpha by less than 0.035, so one frame moves it by less than that share of a tick. */
        const float most = 0.035f * (float)TICKS_PER_SECOND / (float)rates[r];
        int owed = 0;
        for (int frame = 0; frame < 2 * rates[r]; ++frame) {
            for (owed += TICKS_PER_SECOND; owed >= rates[r]; owed -= rates[r])
                TitlePrompt_Step(tick);
            menu_lag_set((1.0 - (double)owed / rates[r]) * tick);
            const float alpha = TitlePrompt_Alpha();
            Test_Check(alpha >= 0.0f && alpha <= 1.0f && fabsf(alpha - last) <= most, "the prompt fades evenly");
            last = alpha;
        }
    }
    menu_lag_set(0.0);
}

static void title_pages(void) {
    static const int owners[] = {TITLE_OWNER_BOOT,  TITLE_OWNER_MAIN, TITLE_OWNER_NEW_GAME,
                                 TITLE_OWNER_PRESS, TITLE_OWNER_PAIR};
    /* These rows are constant, and each build puts the cursor on the first choice of the page. */
    for (size_t i = 0; i < sizeof owners / sizeof owners[0]; ++i)
        walk(owners[i], false);
    Test_Check(focusable_count(open_alone(TITLE_OWNER_BACKDROP)) == 0, "the backdrop has no row");
    walk(TRIALS_OWNER_SUBMENU, false);
    walk(TRIALS_OWNER_NOTICE, false);
}

/** Keeps no address: the page only names the row to the game. */
static void no_link(const char *url) {
    (void)url;
}

/* The support screen opens on CONTINUE under its two links, which name where they lead, and draws no picture of any vendor. */
static void support_page(void) {
    MoTechSupportSplash splash = {.heading = "HEADING", .link_label = "LINK", .support_url = "https://one.invalid",
                                  .more_work_label = "WORK", .more_work_url = "https://two.invalid",
                                  .continue_label = "CONTINUE", .footer = "FOOTER"};
    Test_Check(Support_Follow(SUPPORT_ID_LINK) == MOTECH_ERR_INVALID, "a screen that was never armed has no link");
    Test_Check(Support_Arm(nullptr, no_link) == MOTECH_ERR_INVALID && Support_Arm(&splash, nullptr) == MOTECH_ERR_INVALID,
               "a missing argument is refused");
    static char far[SUPPORT_HELPER_CAP];
    memset(far, 'a', sizeof far - 1);
    MoTechSupportSplash refused_splash = splash;
    refused_splash.support_url = far;
    Test_Check(Support_Arm(&refused_splash, no_link) == MOTECH_ERR_INVALID, "an address with no room in its line is refused");
    refused_splash = splash;
    refused_splash.more_work_url = nullptr;
    Test_Check(Support_Arm(&refused_splash, no_link) == MOTECH_ERR_INVALID && !Support_Waits(), "and so is half a link");
    Test_Check(Support_Arm(&splash, no_link) == MOTECH_OK && Support_Waits(), "the screen waits");
    Test_Check(strcmp(Support_Copy()->link_helper, "Opens https://one.invalid") == 0 &&
                   strcmp(Support_Copy()->more_work_helper, "Opens https://two.invalid") == 0,
               "each link names where it leads");
    const int layer = open_alone(TITLE_OWNER_SUPPORT);
    Test_Check(UI_SceneFocus(layer) == SUPPORT_ID_CONTINUE && focusable_count(layer) == 3, "it opens on CONTINUE");
    static const struct {
        MwuiInput input;
        int focus;
    } steps[] = {{MWUI_IN_UP, SUPPORT_ID_MORE_WORK}, {MWUI_IN_UP, SUPPORT_ID_LINK},
                 {MWUI_IN_DOWN, SUPPORT_ID_MORE_WORK}, {MWUI_IN_DOWN, SUPPORT_ID_CONTINUE}};
    for (size_t i = 0; i < sizeof steps / sizeof steps[0]; ++i) {
        press(steps[i].input);
        Test_Check(UI_SceneFocus(layer) == steps[i].focus, "the cursor walks the three rows");
    }
    press(MWUI_IN_ACCEPT);
    Test_Check(g_action.kind == MWUI_ACT_ACTIVATE && g_action.id == SUPPORT_ID_CONTINUE, "CONTINUE is pressed");
    Support_Done();
    Test_Check(!Support_Waits(), "the screen does not come again");
    walk(TITLE_OWNER_SUPPORT, false);
}

/* Clicks the middle of a row through the registry. */
static void click(const UI_SceneRow *row) {
    static const MoTechPointerEventKind kinds[] = {MOTECH_POINTER_MOVE, MOTECH_POINTER_PRESS, MOTECH_POINTER_RELEASE};
    const float width = mwui_theme_shared()->design_w, height = mwui_theme_shared()->design_h; /* no bar beside the picture */
    static uint64_t serial;
    for (size_t i = 0; i < sizeof kinds / sizeof kinds[0]; ++i) {
        const MoTechPointerEvent event = {.serial = ++serial,
                                          .kind = kinds[i],
                                          .button = MOTECH_POINTER_PRIMARY,
                                          .point = {0.5f * (row->x0 + row->x1) * width, 0.5f * (row->y0 + row->y1) * height}};
        Test_Check(UI_ScreenPointer(&event, width, height) == MOTECH_OK, "the screen takes the pointer");
    }
}

/* The last of the eight Trials is disabled. The cursor walks the seven others and Go Back both ways, and a click finds them alone. */
static void disabled_trial(void) {
    enum { OPEN = 7, SHUT_ID = TRIALS_ID_LIST_FIRST + OPEN };
    const int layer = open_alone(TRIALS_OWNER_SUBMENU);
    for (int way = 0; way < 2; ++way) {
        for (int i = 0; i <= OPEN; ++i) {
            const int place = way ? OPEN - i : i;
            Test_Check(UI_SceneFocus(layer) == (place == OPEN ? TRIALS_ID_BACK : TRIALS_ID_LIST_FIRST + place),
                       "the cursor passes the disabled Trial alone");
            if (i < OPEN) {
                press(way ? MWUI_IN_UP : MWUI_IN_DOWN);
                Test_Check(UI_ScreenRefresh(TRIALS_OWNER_SUBMENU) == MOTECH_OK, "the list turns with the cursor");
            }
        }
    }
    for (int i = 0; i < OPEN; ++i) {
        press(MWUI_IN_DOWN);
        Test_Check(UI_ScreenRefresh(TRIALS_OWNER_SUBMENU) == MOTECH_OK, "the list turns with the cursor");
    }
    UI_SceneRow rows[UI_SCENE_MAX_BOXES];
    const int count = UI_SceneRows(layer, rows, UI_SCENE_MAX_BOXES);
    int shut = 0, open = 0;
    for (int i = 0; i < count; ++i) {
        const int before = UI_SceneFocus(layer);
        g_action = (MwuiAction){.kind = MWUI_ACT_NONE};
        if (rows[i].id == SHUT_ID) {
            click(&rows[i]);
            Test_Check(!rows[i].focusable && g_action.kind == MWUI_ACT_NONE && UI_SceneFocus(layer) == before,
                       "a click on the disabled Trial reaches nothing and moves no cursor");
            ++shut;
        } else if (rows[i].id >= TRIALS_ID_LIST_FIRST) {
            click(&rows[i]);
            Test_Check(rows[i].focusable && g_action.kind == MWUI_ACT_ACTIVATE && g_action.id == rows[i].id,
                       "a click on any other Trial chooses it");
            ++open;
        }
    }
    Test_Check(shut == 1 && open == TRIALS_LIST_ROWS - 1, "the page shows the disabled Trial among the others");
}

/* The lights behind the four bosses of an open tree: one for the cursor and one for the pointer each. */
enum { BOSS_LIGHTS = 2 * 4 };

static int pieces_of(TrialStage stage, int focus, int *rows) {
    g_catalog = (TrialsCatalog){.focus = focus, .fighters = 1};
    for (int i = 0; i < TRIALS_LEVEL_COUNT; ++i) {
        g_catalog.stage[i] = stage;
        /* Neighbours outside the tree, which lead nowhere. */
        g_catalog.next[i] = (TrialNeighbours){TRIALS_LEVEL_COUNT, -1, INT_MAX, INT_MIN};
    }
    MwuiNode pages[TRIAL_TREE_PAGES];
    TrialTree_Build(&g_catalog, pages);
    *rows = pages[2].child_count;
    return pages[0].child_count + pages[1].child_count;
}

static void trials(void) {
    int rows = 0;
    Test_Check(pieces_of(TRIAL_STAGE_HIDDEN, 0, &rows) == 0 && rows == 0,
               "a hidden tree draws nothing");
    const int shut = pieces_of(TRIAL_STAGE_SHUT, 0, &rows);
    Test_Check(shut > 0 && rows == 0, "a shut tree takes no cursor");
    Test_Check(pieces_of(TRIAL_STAGE_FINISHED, 0, &rows) == shut + BOSS_LIGHTS && rows == TRIALS_LEVEL_COUNT,
               "a finished tree is whole with a light for each boss, and every stage is a row");

    static const int owners[] = {TRIALS_OWNER_CATALOG, TRIALS_OWNER_OPTIONS};
    static const int focuses[] = {0, TRIALS_LEVEL_COUNT - 1, -5, TRIALS_LEVEL_COUNT, 10000};
    for (size_t o = 0; o < sizeof owners / sizeof owners[0]; ++o)
        for (int stage = TRIAL_STAGE_HIDDEN; stage <= TRIAL_STAGE_FINISHED; ++stage)
            for (size_t f = 0; f < sizeof focuses / sizeof focuses[0]; ++f) {
                (void)pieces_of((TrialStage)stage, focuses[f], &rows);
                g_catalog.fighters = 1 + (int)(f % TRIALS_FIGHTERS);
                g_catalog.loadout[0].badges = f % 2 ? INT_MAX : -1;
                if (focuses[f] < 0 || focuses[f] >= TRIALS_LEVEL_COUNT) {
                    refused(owners[o]);
                    continue;
                }
                const int layer = open_alone(owners[o]);
                press(MWUI_IN_DOWN);
                Test_Check(on_a_row(layer), "the cursor stays on a row");
                Test_Check(UI_ScreenRefresh(owners[o]) == MOTECH_OK, "the tree rebuilds");
            }
    g_catalog_status = MOTECH_ERR_NOT_FOUND;
    refused(TRIALS_OWNER_CATALOG);
    g_catalog_status = MOTECH_OK;

    g_badges_status = MOTECH_ERR_NOT_FOUND;
    refused(HONORS_OWNER_AWARDS);
    refused(HONORS_OWNER_CAREER);
    g_badges_status = MOTECH_OK;
}

static void full_results(int seats, ResultsGoal goal) {
    g_results = (ResultsView){.seats = seats, .goal = goal, .can_save = 1};
    for (int i = 0; i < seats; ++i) {
        ResultsSeat *seat = &g_results.seat[i];
        *seat = (ResultsSeat){.portrait = RESULTS_PORTRAIT_LAST,
                              .team = i % 2 ? RESULTS_TEAM_COUNT - 1 : RESULTS_TEAM_NONE,
                              .frags = INT_MIN,
                              .deaths = INT_MAX,
                              .medals = RESULTS_MAX_MEDALS,
                              .medal = {RESULTS_MEDAL_FIRST, RESULTS_MEDAL_LAST}};
        memset(seat->name, 'W', sizeof seat->name - 1);
        memset(seat->title, 'W', sizeof seat->title - 1);
    }
}

static void results(void) {
    for (int seats = 1; seats <= RESULTS_MAX_SEATS; ++seats)
        for (int goal = 0; goal < RESULTS_GOAL_COUNT; ++goal) {
            full_results(seats, (ResultsGoal)goal);
            Test_Check(focusable_count(open_alone(RESULTS_OWNER_RESULTS)) == 3,
                       "a full table has its three actions");
        }
    walk(RESULTS_OWNER_RESULTS, true);
    g_results.quick = 1;
    Test_Check(UI_SceneFocus(open_alone(RESULTS_OWNER_RESULTS)) == RESULTS_ROW_CONTINUE,
               "a quick match saves nothing");

    Test_Check(UI_SceneFocus(open_alone(RESULTS_OWNER_RESULTS)) == RESULTS_ROW_CONTINUE,
               "the table follows the sweep");

    for (int broken = 0; broken < 14; ++broken) {
        full_results(2, RESULTS_GOAL_FLAGS);
        ResultsSeat *seat = &g_results.seat[1];
        switch (broken) {
        case 0:
            g_results.seats = 0;
            break;
        case 1:
            g_results.seats = RESULTS_MAX_SEATS + 1;
            break;
        case 2:
            g_results.seats = INT_MIN;
            break;
        case 3:
            g_results.goal = RESULTS_GOAL_COUNT;
            break;
        case 4:
            seat->portrait = RESULTS_PORTRAIT_FIRST - 1;
            break;
        case 5:
            seat->team = RESULTS_TEAM_COUNT;
            break;
        case 6:
            seat->team = -2;
            break;
        case 7:
            seat->medals = -1;
            break;
        case 8:
            seat->medals = RESULTS_MAX_MEDALS + 1;
            break;
        case 9:
            seat->medal[1] = RESULTS_MEDAL_LAST + 1;
            break;
        case 10:
            memset(seat->name, 'W', sizeof seat->name);
            break;
        case 11:
            memset(seat->title, 'W', sizeof seat->title);
            break;
        case 12:
            memset(g_results.level, 'W', sizeof g_results.level);
            break;
        default:
            memset(g_results.save, 'W', sizeof g_results.save);
            break;
        }
        refused(RESULTS_OWNER_RESULTS);
    }
    refused(RESULTS_OWNER_PREVIEW); /* the last broken state left a save line that does not end */

    full_results(1, RESULTS_GOAL_FRAG_TAG);
    walk(RESULTS_OWNER_PREVIEW, true);
    Test_Text(g_results.save, sizeof g_results.save, "SAVED");
    Test_Check(focusable_count(open_alone(RESULTS_OWNER_PREVIEW)) == 3, "a save line adds no row");
}

static void cartridge_text(void) {
    static const int bad[] = {INT_MIN, -1, 0, 1, 9999, INT_MAX};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        Test_Check(!RomText(bad[i]), "an id the archive does not hold has no words");
    int held = 0;
    for (int id = 0; id <= 1024; ++id) {
        const char *words = RomText(id);
        if (!words)
            continue;
        ++held;
        Test_Check(words[0] != '\0', "a held string is not empty");
    }
    Test_Check(held > 0 && strcmp(RomText(ROM_TEXT_GO_BACK), "GO BACK") == 0,
               "the strings are found by their id");
}

/* Player Select at every count of players, picking and naming, with inputs of the player whose turn it is and of everyone who waits. */
static void pak(void) {
    PlayerSelectState *state = PlayerSelect_State();
    static const MwuiInput inputs[] = {MWUI_IN_DOWN, MWUI_IN_RIGHT, MWUI_IN_UP, MWUI_IN_LEFT, MWUI_IN_DOWN};
    for (int players = 1; players <= PLAYER_SELECT_MOST; ++players)
        for (int naming = 0; naming < 2; ++naming) {
            Test_Check(PlayerSelect_Begin(players, 0) == MOTECH_OK, "the players start");
            if (naming) {
                state->panel[0].phase = PLAYER_NAMING;
                memset(state->panel[0].name, 'W', COM_PAKNAME_LETTERS);
                state->panel[0].cursor = (int)COM_PAKNAME_LETTERS - 1;
            }
            const int layer = open_alone(PLAYER_SELECT_OWNER);
            Test_Check(on_a_row(layer), "the page starts on a row");
            for (size_t i = 0; i < sizeof inputs / sizeof inputs[0]; ++i)
                for (int player = 0; player < players; ++player)
                    Test_Check(UI_ScreenInput(inputs[i], player, 0.5f, 0.5f) == MOTECH_OK &&
                                   UI_ScreenRefresh(PLAYER_SELECT_OWNER) == MOTECH_OK && on_a_row(layer),
                               "the cursor stays on a row whoever moves");
        }
    Test_Check(PlayerSelect_Begin(1, 0) == MOTECH_OK, "one player starts");
    const PlayerSelectState good = *state;
    for (int broken = 0; broken < 5; ++broken) {
        *state = good;
        if (broken == 0)
            state->players = -1;
        else if (broken == 1)
            state->players = PLAYER_SELECT_MOST + 1;
        else if (broken == 2)
            state->panel[0].cursor = INT_MIN;
        else if (broken == 3)
            memset(state->panel[0].name, 'W', sizeof state->panel[0].name);
        else
            memset(state->panel[0].pak.name[PAK_PLAYERS - 1], 'W', sizeof state->panel[0].pak.name[0]);
        refused(PLAYER_SELECT_OWNER);
    }
    *state = good;
}

int main(void) {
    UI_ScreensRegisterAll();

    sweeps_at_every_rate();
    title_prompt();
    title_pages();
    support_page();
    disabled_trial();
    trials();
    results();
    cartridge_text();
    pak();

    UI_ScreenReset();
    return 0;
}
