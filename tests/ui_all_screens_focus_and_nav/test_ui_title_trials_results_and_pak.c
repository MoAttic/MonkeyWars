/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The title, trials, results, cartridge text and Controller Pak screens, opened through the real
 * registry: the sweeps and the press prompt at odd picture rates, empty, full and broken game
 * states, and the cursor over a rebuild. Only the game side of the seam is faked. */
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../test_text.h"
#include "game/include/PORT/MENU_SEAM.H"
#include "test_check.h"
#include "test_matrix.h"
#include "ui/screens/pak_boot.h"
#include "ui/screens/pak_pages.h"
#include "ui/screens/results_screens.h"
#include "ui/screens/rom_text.h"
#include "ui/screens/title_state.h"
#include "ui/screens/trial_tree.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_screen.h"

/* The length of one built frame of the game, thirty a second. */
#define SWEEP_FRAME (1.0 / 30.0)
/* The built frame on which a sweep's screen changes: its darkening and its half second of black. */
#define SWEEP_STEPS(sweep) ((int)lround(menu_sweep_seconds(sweep) * 30.0))

static ResultsView g_results;
static TrialsCatalog g_catalog;
static int g_catalog_status, g_badges_status;

int G_MenuAction(int owner, const MwuiAction *action) {
    (void)owner;
    (void)action;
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

TrialsSaving G_TrialsSaving(void) {
    return (TrialsSaving){.can_save = true, .line = "SAVES"};
}

const char *G_TrialsHeading(void) {
    return "";
}

int G_BadgesChoices(int *player) {
    *player = 0;
    return g_badges_status;
}

int G_BadgesPlayer(int player, BadgesPlayer *out) {
    (void)player;
    *out = (BadgesPlayer){.name = "PLAYER", .rank = ""};
    return g_badges_status;
}

int G_BadgesStat(int player, int stat, int *value) {
    (void)player;
    (void)stat;
    *value = 0;
    return MOTECH_OK;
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

/* The seconds a sweep stands solid black before it ends, at one step length. A null step function is the wipe's. */
static double black_seconds(MenuSweep sweep, unsigned hz, double *ended) {
    double black = 0.0, now = 0.0;
    int done = 0;
    if (sweep == MENU_SWEEP_KINDS) {
        ResultsSweep_Start();
    } else {
        MatchWipe_Start(sweep);
    }
    while (!done && now < 5.0) {
        const int solid = sweep == MENU_SWEEP_KINDS
                              ? menu_sweep_picture(MENU_SWEEP_MATCH, ResultsSweep_Seconds()) == MENU_SWEEP_SOLID
                              : MatchWipe_Picture() == MENU_SWEEP_SOLID;
        black += solid ? 1.0 / hz : 0.0;
        now += 1.0 / hz;
        done = sweep == MENU_SWEEP_KINDS ? !ResultsSweep_Step(1.0 / hz) : MatchWipe_Step(1.0 / hz);
    }
    Test_Check(done, "the sweep ends");
    *ended = now;
    return black;
}

/* Every sweep kind, the results sweep too, stands black for half a second at every step rate. A step is the grain the
 * black can start and end on, so it is off by no more than one. */
static void black_hold_at_every_rate(void) {
    for (int s = 0; s <= MENU_SWEEP_KINDS; ++s) {
        const MenuSweep sweep = (MenuSweep)s;
        const double total = menu_sweep_seconds(sweep == MENU_SWEEP_KINDS ? MENU_SWEEP_MATCH : sweep);
        for (size_t r = 0; r < TEST_MATRIX_RATE_COUNT; ++r) {
            const unsigned hz = test_matrix_rates[r].hz;
            double ended = 0.0;
            const double black = black_seconds(sweep, hz, &ended);
            Test_Check(fabs(black - 0.5) <= 1.0 / hz + 1e-6, "the screen is black for half a second");
            Test_Check(ended >= total - 1e-6 && ended < total + 1.0 / hz, "and changes as soon as it has been");
        }
    }
}

/* The sweeps step once a game tick, so the picture rate only decides how often a page is rebuilt
 * between two ticks. */
static void title_sweeps(void) {
    static const int rates[] = {1, 37, 984};
    Test_Check(!TitleWhoosh_Start(TITLE_EXIT_NONE) && TitleWhoosh_Step(SWEEP_FRAME, 0) == TITLE_EXIT_NONE &&
                   TitleWhoosh_Phase() == TITLE_WHOOSH_IDLE,
               "no exit starts no sweep");
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
        TitleWhoosh_Reset();
        const int layer = open_alone(TITLE_OWNER_MAIN);
        Test_Check(TitleWhoosh_Start(TITLE_EXIT_TITLE) && !TitleWhoosh_Start(TITLE_EXIT_QUIT),
                   "one sweep at a time");
        int ticks = 0, exits = 0, owed = 0;
        for (int frame = 0; frame < 2 * rates[r]; ++frame) {
            for (owed += 60; owed >= rates[r]; owed -= rates[r]) {
                ++ticks;
                if (TitleWhoosh_Step(1.0 / 60.0, 0) != TITLE_EXIT_NONE) {
                    ++exits;
                    Test_Check(ticks == (int)lround(menu_sweep_seconds(MENU_SWEEP_MATCH) * 60.0),
                               "the sweep leaves after its black hold");
                }
            }
            Test_Check(UI_ScreenRefresh(TITLE_OWNER_MAIN) == MOTECH_OK &&
                           UI_SceneFocus(layer) == TITLE_ID_NONE && focusable_count(layer) == 0,
                       "the sweep has no row");
        }
        Test_Check(ticks == 120 && exits == 1 && menu_sweep_done(MENU_SWEEP_MATCH, TitleWhoosh_Seconds()),
                   "the sweep ends once and stays covered");
        TitleWhoosh_Reset();
        Test_Check(UI_ScreenRefresh(TITLE_OWNER_MAIN) == MOTECH_OK &&
                       UI_SceneFocus(layer) == TITLE_ID_MAIN_TRIALS,
                   "the menu returns on its first row");
    }
    Test_Check(TitleWhoosh_Start(TITLE_EXIT_QUIT), "quit sweeps");
    for (int i = 0; i < 100; ++i)
        Test_Check(TitleWhoosh_Step(SWEEP_FRAME, 1) == TITLE_EXIT_NONE, "quit waits for its cue");
    Test_Check(TitleWhoosh_Step(SWEEP_FRAME, 0) == TITLE_EXIT_QUIT && TitleWhoosh_Step(SWEEP_FRAME, 0) == TITLE_EXIT_NONE,
               "quit leaves once");
    TitleWhoosh_Retry();
    Test_Check(TitleWhoosh_Step(SWEEP_FRAME, 0) == TITLE_EXIT_QUIT, "a refused exit is offered again");
    TitleWhoosh_Reset();

    MatchWipe_Start(MENU_SWEEP_MATCH);
    (void)open_alone(TITLE_OWNER_MATCH_WIPE);
    for (int i = 0; i < SWEEP_STEPS(MENU_SWEEP_MATCH) - 1; ++i)
        Test_Check(MatchWipe_Step(SWEEP_FRAME) == 0 && UI_ScreenRefresh(TITLE_OWNER_MATCH_WIPE) == MOTECH_OK,
                   "the wipe moves");
    Test_Check(MatchWipe_Step(SWEEP_FRAME) == 1 && MatchWipe_Step(SWEEP_FRAME) == 0 && !MatchWipe_Active(),
               "the wipe ends once");
}

static void title_prompt(void) {
    static const int rates[] = {1, 37, 984};
    static const double odd[] = {0.0, -1.0, (double)NAN, -(double)INFINITY};
    static const double full[] = {1.0, 7.0, (double)INFINITY};
    TitlePrompt_Reset();
    for (int i = 0; i < 40; ++i)
        (void)TitlePrompt_Tick();
    TitlePrompt_PhaseSet(0.0);
    const float low = TitlePrompt_Alpha();
    for (size_t i = 0; i < sizeof odd / sizeof odd[0]; ++i) {
        TitlePrompt_PhaseSet(odd[i]);
        UI_ScenePhaseSet(odd[i]);
        Test_Check(TitlePrompt_Alpha() == low, "a phase below the tick draws the tick before");
    }
    TitlePrompt_PhaseSet(1.0);
    const float high = TitlePrompt_Alpha();
    for (size_t i = 0; i < sizeof full / sizeof full[0]; ++i) {
        TitlePrompt_PhaseSet(full[i]);
        UI_ScenePhaseSet(full[i]);
        Test_Check(TitlePrompt_Alpha() == high, "a phase past the tick draws the newest tick");
    }
    (void)TitlePrompt_Tick();
    TitlePrompt_PhaseSet(0.0);
    Test_Check(fabsf(TitlePrompt_Alpha() - high) < 1.0e-6f, "one tick ends where the next starts");

    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
        TitlePrompt_Reset();
        (void)TitlePrompt_Tick();
        TitlePrompt_PhaseSet(0.0);
        float last = TitlePrompt_Alpha();
        /* One tick moves the alpha by less than 0.07, so one frame moves it by less than that share
         * of a tick. */
        const float most = 0.07f * 60.0f / (float)rates[r];
        int owed = 0;
        for (int frame = 0; frame < 2 * rates[r]; ++frame) {
            for (owed += 60; owed >= rates[r]; owed -= rates[r])
                (void)TitlePrompt_Tick();
            TitlePrompt_PhaseSet((double)owed / rates[r]);
            const float alpha = TitlePrompt_Alpha();
            Test_Check(alpha >= 0.0f && alpha <= 1.0f && fabsf(alpha - last) <= most,
                       "the prompt fades evenly");
            last = alpha;
        }
    }
    TitlePrompt_PhaseSet(1.0);
    UI_ScenePhaseSet(1.0);
}

static void title_pages(void) {
    static const int owners[] = {TITLE_OWNER_BOOT,  TITLE_OWNER_MAIN, TITLE_OWNER_NEW_GAME,
                                 TITLE_OWNER_PRESS, TITLE_OWNER_SIX,  TITLE_OWNER_PAIR};
    /* These rows are constant, and each build puts the cursor on the first choice of the page. */
    for (size_t i = 0; i < sizeof owners / sizeof owners[0]; ++i)
        walk(owners[i], false);
    Test_Check(focusable_count(open_alone(TITLE_OWNER_BACKDROP)) == 0, "the backdrop has no row");
    walk(TRIALS_OWNER_SUBMENU, false);
    walk(TRIALS_OWNER_NOTICE, false);
    walk(TRIALS_OWNER_MENU, false);
}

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
    Test_Check(pieces_of(TRIAL_STAGE_FINISHED, 0, &rows) == shut && rows == TRIALS_LEVEL_COUNT,
               "a finished tree is whole and every stage is a row");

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

    const int layer = open_alone(BADGES_OWNER);
    for (int i = 0; i < 12; ++i) {
        press(i % 3 ? MWUI_IN_RIGHT : MWUI_IN_DOWN);
        const int before = UI_SceneFocus(layer);
        Test_Check(before >= BADGES_ID_MEDAL_FIRST && UI_ScreenRefresh(BADGES_OWNER) == MOTECH_OK &&
                       UI_SceneFocus(layer) == before,
                   "the badges cursor stays on its medal");
    }
    g_badges_status = MOTECH_ERR_NOT_FOUND;
    refused(BADGES_OWNER);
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

    /* The sweep is a screen of its own over the match, and the table opens once it ends. */
    ResultsSweep_Start();
    const int cover = open_alone(RESULTS_OWNER_WIPE);
    int frames = 0;
    while (ResultsSweep_Step(SWEEP_FRAME)) {
        ++frames;
        Test_Check(UI_ScreenRefresh(RESULTS_OWNER_WIPE) == MOTECH_OK && UI_SceneFocus(cover) == 0 &&
                       focusable_count(cover) == 0,
                   "the sweep has no row");
    }
    Test_Check(frames == SWEEP_STEPS(MENU_SWEEP_MATCH) - 1 && ResultsSweep_Seconds() == 0.0 &&
                   !ResultsSweep_Active(),
               "the sweep ends");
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

static void pak(void) {
    PakState *state = Pak_State();
    static const PakPage pages[] = {PAK_PAGE_MENU,  PAK_PAGE_LIST,   PAK_PAGE_NAME, PAK_PAGE_TARGET, PAK_PAGE_MANAGE,
                                    PAK_PAGE_SHELF, PAK_PAGE_NOTICE, PAK_PAGE_ASK,  PAK_PAGE_RESULT};
    for (size_t p = 0; p < sizeof pages / sizeof pages[0]; ++p)
        for (int slot = 0; slot < PAK_SLOTS; ++slot)
            for (int variant = 0; variant < 2; ++variant) {
                *state = (PakState){.page = pages[p], .slot = slot, .trials = variant != 0, .unusable = variant == 0};
                if (variant) {
                    memset(state->name, 'W', PAK_NAME_CHARS);
                    state->cursor = PAK_NAME_CHARS - 1;
                    Test_Text(state->message, sizeof state->message,
                              "A MESSAGE OF MORE THAN ONE LINE");
                }
                const int owner = Pak_PageOwner(pages[p]);
                const int layer = open_alone(owner);
                Test_Check(on_a_row(layer), "a page with no kept row starts on its first");
                /* The game records the row the cursor moves to, and the next build stands on it. */
                for (int i = 0; i < 6; ++i) {
                    press(i % 2 ? MWUI_IN_RIGHT : MWUI_IN_DOWN);
                    Pak_Focus(UI_SceneFocus(layer));
                    Test_Check(UI_ScreenRefresh(owner) == MOTECH_OK &&
                                   UI_SceneFocus(layer) == state->focus,
                               "a rebuild keeps the recorded row");
                }
                state->focus = INT_MAX;
                Test_Check(UI_ScreenRefresh(owner) == MOTECH_OK && on_a_row(layer),
                           "a row of no page is not kept");
            }
    for (int broken = 0; broken < 7; ++broken) {
        *state = (PakState){0};
        switch (broken) {
        case 0:
            state->slot = -1;
            break;
        case 1:
            state->slot = PAK_SLOTS;
            break;
        case 2:
            state->profile = -1;
            break;
        case 3:
            state->profile = PAK_PROFILES;
            break;
        case 4:
            state->cursor = PAK_NAME_CHARS;
            break;
        case 5:
            state->cursor = INT_MIN;
            break;
        default:
            state->page = PAK_PAGE_COUNT;
            break;
        }
        refused(PAK_OWNER_PAGES);
    }
    for (int text = 0; text < 3; ++text) {
        *state = (PakState){0};
        if (text == 0)
            memset(state->name, 'W', sizeof state->name);
        else if (text == 1)
            memset(state->message, 'W', sizeof state->message);
        else
            memset(state->profile_names[PAK_PROFILES - 1], 'W', sizeof state->profile_names[0]);
        refused(PAK_OWNER_PAGES);
    }
    *state = (PakState){0};

    PakBoot_Begin();
    Test_Check(focusable_count(open_alone(PAK_BOOT_OWNER)) == 0, "the boot probe has no row");
    Test_Check(PakBoot_Result(-1) == PAK_BOOT_PENDING &&
                   PakBoot_Result(PAK_BOOT_PORTS) == PAK_BOOT_PENDING,
               "a port outside the machine is pending");
}

int main(void) {
    UI_ScreensRegisterAll();

    title_sweeps();
    black_hold_at_every_rate();
    title_prompt();
    title_pages();
    trials();
    results();
    cartridge_text();
    pak();

    UI_ScreenReset();
    return 0;
}
