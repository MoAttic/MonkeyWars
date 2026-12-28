/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_menu_transitions.c
 * @brief The three rules of a menu change on the real registry, scene, screens and notice sweep: the Rumble Pak notice is a
 *        screen change of the menu that opens it, two screens of one console frame change in place while the basic panel of
 *        the Main Menu closes and opens, and Options opens from the pause bay and leaves for it behind the menu
 *        whoosh. Every way into the notice before a match sounds no cue, and Back out of it sounds.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../../tests/test_check.h"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "audio/s_events.h"
#include "motech/status.h"
#include "../screens/match_ids.h"
#include "../screens/pause_ids.h"
#include "../screens/results_screens.h"
#include "../screens/select_state.h"
#include "../screens/team_select.h"
#include "../screens/title_state.h"
#include "../screens/trials_screens.h"
#include "../ui_scene.h"
#include "../ui_screen.h"
#include <math.h>

/* The length of one built frame of the game, thirty a second. */
#define SWEEP_FRAME (1.0 / 30.0)
/* The built frame on which a sweep's screen changes: its darkening and its half second of black. */
#define SWEEP_STEPS(sweep) ((int)lround(menu_sweep_seconds(sweep) * 30.0))
/* The built frames a sweep has stood for. */
#define SWEPT(seconds) ((int)lround((seconds) * 30.0))

Shared_Game g_gameSettings;
GameSession g_gameSession;

enum { MOST_TICKS = 64 };

static int s_notice, s_whooshes, s_cues;

/** The cues that sounded, in order, and the menu tick each one sounded on. */
static struct {
    uint32_t cue[MOST_TICKS];
    int tick[MOST_TICKS];
    int count, now;
} s_heard;

/* ---- the game behind the screens --------------------------------------------------------------------------------- */

void G_PauseSnapshot(PauseView *view) {
    memset(view, 0, sizeof *view);
    view->notice = s_notice;
    view->skip_row = PAUSE_SKIP_HIDDEN;
}

void G_SelectSnapshot(int owner, UI_SelectState *state) {
    (void)owner;
    memset(state, 0, sizeof *state);
}

int Setup_Prepare(void) {
    return MOTECH_OK;
}

int G_MenuAction(int owner, const MwuiAction *action) {
    (void)owner, (void)action;
    return MOTECH_OK;
}

/** No page here opens TEAMS. */
void G_TeamSelectSnapshot(TeamSelectView *view) {
    memset(view, 0, sizeof *view);
}

void G_MenuOpened(int owner) {
    (void)owner;
}

void G_MenuClosed(int owner) {
    (void)owner;
}

_Noreturn void G_Fatal(const char *format, ...) {
    va_list args;
    va_start(args, format);
    (void)vfprintf(stderr, format, args);
    va_end(args);
    exit(EXIT_FAILURE);
}

int S_EventPlay(uint32_t cue, const S_EventSource *source, uint32_t *voice) {
    (void)source, (void)voice;
    s_whooshes += cue == menu_cue(MENU_ACT_WHOOSH);
    s_cues++;
    if (s_heard.count < MOST_TICKS) {
        s_heard.cue[s_heard.count] = cue;
        s_heard.tick[s_heard.count++] = s_heard.now;
    }
    return MOTECH_OK;
}

/** The seam the menu tick plays its cues through. */
static int play_cue(uint32_t cue) {
    return S_EventPlay(cue, nullptr, nullptr);
}

void Stage_StartConfiguredMatch(void);
void Stage_StartConfiguredMatch(void) {}

void CL_QuickMatch_ClearIntroOverlay(void);
void CL_QuickMatch_ClearIntroOverlay(void) {}

void Setup_Release(void);
void Setup_Release(void) {}

void Menu_CloseArenaView(void);
void Menu_CloseArenaView(void) {}

void Control_SetControllerMode(s32 mode);
void Control_SetControllerMode(s32 mode) {
    (void)mode;
}

/* ---- the Options page of the paused match, declared as the options slice declares it ------------------------------ */

static const MwuiNode k_option_rows[] = {{.kind = MWUI_BUTTON, .id = 1, .text_key = "=SOUND OPTIONS"}};
static const MwuiNode k_option_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(k_option_rows)};

static const MwuiNode *build_options(void *state, int *focus_id) {
    (void)state;
    *focus_id = 1;
    return &k_option_root;
}

static const char *no_text(void *state, const char *key) {
    (void)state, (void)key;
    return nullptr;
}

/* ---- the checks -------------------------------------------------------------------------------------------------- */

/** What the ticks of one change raised. */
typedef struct Change {
    int ticks, closes, opens;
} Change;

/** Ticks until the menu layer stands open and counts the cues of the change. */
static Change run_change(void) {
    Change change = {0};
    do {
        int events = 0;
        UI_SceneTick(&events);
        change.ticks++;
        change.closes += ((unsigned)events & (unsigned)MWUI_EVENT_CLOSE_SOUND) != 0U;
        change.opens += ((unsigned)events & (unsigned)MWUI_EVENT_OPEN_SOUND) != 0U;
    } while (!UI_SceneSettled(UI_LAYER_MENU) && change.ticks < MOST_TICKS);
    return change;
}

/** Opens one screen alone and stands it open. */
static void stand(int owner) {
    UI_ScreenReset();
    UI_SceneClearAll();
    Test_Check(UI_ScreenOpen(owner) == MOTECH_OK, "the screen opens");
    (void)run_change();
}

/** A panel change: closed, held with no panel, then opened, with one cue for each half. */
static bool panel_change(Change change) {
    return change.ticks >= MWUI_CLOSE_TICKS + MWUI_SWITCH_HOLD_TICKS + MWUI_OPEN_TICKS && change.closes == 1 &&
           change.opens == 1;
}

static void check_rumble_notice_change(void) {
    /* Quickmatch: the player panel closes back to the Multiplayer menu and the notice opens in the same tick. */
    s_notice = PAUSE_NOTICE_BOX;
    stand(MATCH_SCREEN_MULTIPLAYER);
    Test_Check(UI_ScreenOpen(MATCH_SCREEN_QUICKMATCH) == MOTECH_OK, "the player panel opens");
    (void)run_change();
    Test_Check(UI_ScreenClose(MATCH_SCREEN_QUICKMATCH) == MOTECH_OK && UI_ScreenOpen(PAUSE_SCREEN_START) == MOTECH_OK,
               "the players are chosen");
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == PAUSE_SCREEN_START && UI_ScreenTop(UI_LAYER_NOTICE) == -1 &&
                   !UI_SceneSettled(UI_LAYER_MENU),
               "the notice is a change of the menu and waits for the panel to close");
    const Change quickmatch = run_change();
    Test_Check(quickmatch.ticks >= MWUI_CLOSE_TICKS + MWUI_SWITCH_HOLD_TICKS + MWUI_OPEN_TICKS,
               "the menu panel closes, holds and the Rumble Pak panel opens");

    /* Create Match: the notice stands in the console of the match options and takes the page's place in it. */
    static const int consoles[] = {PAUSE_NOTICE_ARENA, PAUSE_NOTICE_GAUNTLET, PAUSE_NOTICE_TRIAL};
    for (size_t i = 0; i < sizeof consoles / sizeof consoles[0]; i++) {
        s_notice = consoles[i];
        stand(MATCH_SCREEN_OPTIONS);
        Test_Check(UI_ScreenOpen(PAUSE_SCREEN_START) == MOTECH_OK && UI_SceneSettled(UI_LAYER_MENU),
                   "the notice of the console changes in place");
    }
}

/** A way into the notice before a match. */
typedef struct Entry {
    const char *name;
    int under;  /* the screen that stays beneath the one a press closes, -1 for none */
    int from;   /* the screen that stands on top before the press, -1 for an empty menu layer */
    bool closes; /* the press closes it before the notice opens */
    int notice; /* PAUSE_NOTICE_* */
} Entry;

/** Ticks the menus well past the longest change and counts every cue that sounds. */
static int cues_until_settled(void) {
    s_cues = 0;
    for (int tick = 0; tick < MOST_TICKS; tick++) {
        Test_Check(UI_ScreenTick(play_cue) == MOTECH_OK, "the menus tick");
    }
    return s_cues;
}

static void check_silent_notice_entries(void) {
    static const Entry entries[] = {
        {"Quickmatch player panel", MATCH_SCREEN_MULTIPLAYER, MATCH_SCREEN_QUICKMATCH, true, PAUSE_NOTICE_BOX},
        {"runner request on the Main Menu", -1, TITLE_OWNER_MAIN, false, PAUSE_NOTICE_BOX},
        {"empty menu layer", -1, -1, false, PAUSE_NOTICE_BOX},
        {"Quickmatch results Continue", -1, RESULTS_OWNER_RESULTS, false, PAUSE_NOTICE_BOX},
        {"Create Match arena", -1, MATCH_SCREEN_OPTIONS, false, PAUSE_NOTICE_ARENA},
        {"Create Match Gauntlet", -1, MATCH_SCREEN_OPTIONS, false, PAUSE_NOTICE_GAUNTLET},
        {"Trials map", -1, TRIALS_OWNER_CATALOG, false, PAUSE_NOTICE_TRIAL},
        {"Trials map options", -1, TRIALS_OWNER_OPTIONS, false, PAUSE_NOTICE_TRIAL},
    };
    for (size_t i = 0; i < sizeof entries / sizeof entries[0]; i++) {
        const Entry *entry = &entries[i];
        s_notice = entry->notice;
        UI_ScreenReset();
        UI_SceneClearAll();
        const int stack[] = {entry->under, entry->from};
        for (size_t page = 0; page < sizeof stack / sizeof stack[0]; page++) {
            if (stack[page] >= 0) {
                Test_Check(UI_ScreenOpen(stack[page]) == MOTECH_OK, entry->name);
                (void)cues_until_settled();
            }
        }
        s_cues = 0;
        if (entry->closes) {
            Test_Check(UI_ScreenClose(entry->from) == MOTECH_OK, entry->name);
        }
        Test_Check(G_PauseOpenMatchStart() == MOTECH_OK && s_cues == 0, entry->name);
        Test_Check(cues_until_settled() == 0 && UI_ScreenTop(UI_LAYER_MENU) == PAUSE_SCREEN_START &&
                       UI_SceneSettled(UI_LAYER_MENU),
                   entry->name);

        const MwuiAction back = {.kind = MWUI_ACT_BACK};
        Test_Check(G_PauseStartAction(&back) == MOTECH_OK && cues_until_settled() > 0, "Back out of the notice sounds");
    }
}

/** Ticks the menus until they have long settled and tells whether exactly these cues sounded, in this order. */
static bool heard(const uint32_t *cues, int count) {
    for (int tick = 0; tick < MOST_TICKS / 2; tick++) {
        s_heard.now = tick;
        Test_Check(UI_ScreenTick(play_cue) == MOTECH_OK, "the menus tick");
    }
    bool same = s_heard.count == count;
    for (int i = 0; i < count && same; i++) {
        same = s_heard.cue[i] == cues[i];
    }
    if (!same) {
        for (int i = 0; i < s_heard.count; i++) {
            (void)fprintf(stderr, "heard %u on tick %d\n", s_heard.cue[i], s_heard.tick[i]);
        }
    }
    return same;
}

#define HEARD(...) heard((const uint32_t[]){__VA_ARGS__}, (int)(sizeof((const uint32_t[]){__VA_ARGS__}) / sizeof(uint32_t)))

/** Forgets what sounded, so the next change is heard alone. */
static void listen(void) {
    memset(&s_heard, 0, sizeof s_heard);
}

/** Stands a screen up alone, with nothing left to hear. */
static void stand_quiet(int owner) {
    stand(owner);
    (void)UI_SceneTakeActs();
    listen();
}

/** The stone thud: the panels of a console slide in with one cue and land with another, and slide away with the first. */
static void check_steel_lands(void) {
    UI_ScreenReset();
    UI_SceneClearAll();
    listen();
    Test_Check(UI_ScreenOpen(MATCH_SCREEN_SCENARIO) == MOTECH_OK && HEARD(3704, 3705), "the arena page slides in and lands");
    Test_Check(s_heard.tick[0] == 0 && s_heard.tick[1] == MWUI_DOOR_OPEN_TICKS - 1, "it lands on the tick its doors shut");
    listen();
    Test_Check(UI_ScreenOpen(TITLE_OWNER_MAIN) == MOTECH_OK && HEARD(3704, 3703), "it slides away and the glass unfolds");
    listen();
    Test_Check(UI_ScreenClose(TITLE_OWNER_MAIN) == MOTECH_OK && HEARD(3702, 3704, 3705), "the glass folds and it slides in again");
}

/** A page of glass folds with one cue and the next one unfolds with another, and nothing else sounds. */
static void check_glass_folds(void) {
    stand_quiet(TITLE_OWNER_MAIN);
    Test_Check(UI_ScreenOpen(MATCH_SCREEN_MULTIPLAYER) == MOTECH_OK && HEARD(3702, 3703), "a page chosen from the main menu");
    listen();
    Test_Check(UI_ScreenClose(MATCH_SCREEN_MULTIPLAYER) == MOTECH_OK && HEARD(3702, 3703), "going back sounds the same");
}

/** The cursor, the values and the strap of a page sound apart. */
static void check_rows_sound_apart(void) {
    stand_quiet(MATCH_SCREEN_MULTIPLAYER);
    Test_Check(UI_ScreenInput(MWUI_IN_DOWN, 0, 0.0f, 0.0f) == MOTECH_OK && HEARD(3700), "the cursor ticks");
    listen();
    Test_Check(UI_ScreenInput(MWUI_IN_ACCEPT, 0, 0.0f, 0.0f) == MOTECH_OK && heard(nullptr, 0), "a press makes no sound of its own");
    stand_quiet(MATCH_SCREEN_OPTIONS);
    UI_SceneRaise(UI_LAYER_MENU, MWUI_EVENT_TURN);
    Test_Check(HEARD(3713), "a turned value has a sound of its own");
    stand_quiet(MATCH_SCREEN_SCENARIO);
    UI_SceneRaise(UI_LAYER_MENU, MWUI_EVENT_STRAP);
    Test_Check(HEARD(3708), "so has the strap");
    listen();
    UI_SceneRaise(UI_LAYER_MENU, MWUI_EVENT_MOVE_SOUND);
    Test_Check(HEARD(3709), "and the cursor of the map");
    listen();
    Test_Check(UI_ScreenOpen(MATCH_SCREEN_OPTIONS) == MOTECH_OK && heard(nullptr, 0), "a page in the same console slides nothing");
    Test_Check(UI_ScreenClose(MATCH_SCREEN_OPTIONS) == MOTECH_OK && HEARD(3700), "and gives its frame back with a tick");
}

static void check_same_frame(void) {
    stand(MATCH_SCREEN_SCENARIO);
    Test_Check(UI_ScreenOpen(MATCH_SCREEN_OPTIONS) == MOTECH_OK && UI_SceneSettled(UI_LAYER_MENU),
               "a page opened over a page of the same console stands at once");
    Test_Check(UI_ScreenClose(MATCH_SCREEN_OPTIONS) == MOTECH_OK && UI_SceneSettled(UI_LAYER_MENU),
               "and going back stands at once");

    stand(MATCH_SCREEN_SCENARIO);
    Test_Check(UI_ScreenClose(MATCH_SCREEN_SCENARIO) == MOTECH_OK && UI_ScreenOpen(MATCH_SCREEN_OPTIONS) == MOTECH_OK &&
                   UI_SceneSettled(UI_LAYER_MENU),
               "leaving one page of a console for another never parts its doors");

    /* The basic panel of the Main Menu is the exception. */
    stand(TITLE_OWNER_MAIN);
    Test_Check(UI_ScreenOpen(MATCH_SCREEN_MULTIPLAYER) == MOTECH_OK && !UI_SceneSettled(UI_LAYER_MENU),
               "the Main Menu panel leaves before the next one comes");
    Test_Check(panel_change(run_change()), "it closes, holds and opens");
}

static void check_pause_options_whoosh(void) {
    s_notice = PAUSE_NOTICE_BOX;
    stand(PAUSE_SCREEN_ROOT);
    s_whooshes = 0;
    Test_Check(G_PauseSweepTo(PAUSE_PAGE_OPTIONS) == MOTECH_OK && s_whooshes == 1, "Options sounds the menu whoosh");
    Test_Check(G_PauseSweepTo(PAUSE_PAGE_OPTIONS) == MOTECH_OK && s_whooshes == 1, "one whoosh for one sweep");
    Test_Check(UI_SceneTopLayer() == UI_LAYER_COVER && UI_ScreenTop(UI_LAYER_MENU) == PAUSE_SCREEN_ROOT,
               "the sweep covers the pause bay");
    for (int frame = 1; frame < SWEEP_STEPS(MENU_SWEEP_PAUSE); frame++) {
        UI_SceneTick(nullptr);
        G_PauseStartTick(SWEEP_FRAME);
        Test_Check(SWEPT(MatchWipe_Seconds()) == frame && UI_ScreenTop(UI_LAYER_MENU) == PAUSE_SCREEN_ROOT,
                   "the sweep takes every built frame");
    }
    G_PauseStartTick(SWEEP_FRAME);
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == PAUSE_PAGE_OPTIONS && UI_ScreenTop(UI_LAYER_COVER) != -1 &&
                   !G_PauseStartBlack(),
               "the Options page opens under the sweep, and the match is not held black");
    for (int tick = 0; tick < MOST_TICKS && UI_ScreenTop(UI_LAYER_COVER) != -1; tick++) {
        Test_Check(UI_SceneTopLayer() == UI_LAYER_COVER && UI_SceneChanging(UI_LAYER_MENU),
                   "the sweep stays black until the pause bay is gone");
        UI_SceneTick(nullptr);
        G_PauseStartTick(SWEEP_FRAME); /* the game steps the sweep before the menus in every built frame */
    }
    Test_Check(UI_ScreenTop(UI_LAYER_COVER) == -1 && UI_SceneTopLayer() == UI_LAYER_MENU && !UI_SceneChanging(UI_LAYER_MENU) &&
                   !UI_SceneSettled(UI_LAYER_MENU),
               "the sweep lifts at once when the pause bay is gone");
    listen();
    Test_Check(run_change().opens == 1, "the page takes its first step after the black is gone, so the whole opening is in view");
    Test_Check(HEARD(3703), "and unfolds with its cue, with no other from behind the black");
}

/** Leaving Options for the pause bay sounds the same whoosh, and the page closes only behind the black. */
static void check_pause_return_whoosh(void) {
    s_notice = PAUSE_NOTICE_BOX;
    stand(PAUSE_SCREEN_ROOT);
    Test_Check(UI_ScreenOpen(PAUSE_PAGE_OPTIONS) == MOTECH_OK, "the Options page opens");
    (void)run_change();
    (void)UI_SceneTakeActs(); /* its opening has sounded, so only what the way back raises is heard below */
    s_whooshes = 0;
    Test_Check(G_PauseSweepBack(PAUSE_PAGE_OPTIONS) == MOTECH_OK && s_whooshes == 1, "leaving Options sounds the menu whoosh");
    Test_Check(G_PauseSweepBack(PAUSE_PAGE_OPTIONS) == MOTECH_OK && s_whooshes == 1, "one whoosh for one sweep back");
    for (int frame = 1; frame < SWEEP_STEPS(MENU_SWEEP_PAUSE); frame++) {
        UI_SceneTick(nullptr);
        G_PauseStartTick(SWEEP_FRAME);
        Test_Check(SWEPT(MatchWipe_Seconds()) == frame && UI_ScreenTop(UI_LAYER_MENU) == PAUSE_PAGE_OPTIONS,
                   "the page stands until the screen is black");
    }
    G_PauseStartTick(SWEEP_FRAME);
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == PAUSE_SCREEN_ROOT && UI_ScreenTop(UI_LAYER_COVER) != -1 && !G_PauseStartBlack(),
               "the pause bay stands under the sweep, and the match is not held black");
    int ticks = 0;
    for (; ticks < MOST_TICKS && UI_ScreenTop(UI_LAYER_COVER) != -1; ticks++) {
        UI_SceneTick(nullptr);
        G_PauseStartTick(SWEEP_FRAME);
    }
    Test_Check(ticks < MOST_TICKS && UI_SceneTopLayer() == UI_LAYER_MENU && s_whooshes == 1, "and the black lifts on the bay");
    listen();
    Test_Check(heard(nullptr, 0), "the page that left behind the black is not heard");
}

enum { EXIT_WHOOSHES = 1 };
static int s_exit, s_exits;

/** Leaves the paused match as the game does: the pause screens close and the exit screen opens. */
static int arrive_outside(void) {
    s_exits++;
    const int quit = UI_ScreenClose(PAUSE_SCREEN_QUIT), root = UI_ScreenClose(PAUSE_SCREEN_ROOT);
    Test_Check(quit == MOTECH_OK && root == MOTECH_OK, "the pause screens close");
    return UI_ScreenOpen(s_exit);
}

/* The title picture is half the page high and stands in its middle, and both title trees fill the page. */
static void check_title_layout(void) {
    Test_Check(TITLE_LOGO_HEIGHT == 0.51f && TITLE_BACKDROP_HEIGHT == 0.456f, "the title picture stands tall");
    Test_Check(fabsf(TITLE_LOGO_TOP + TITLE_LOGO_HEIGHT + TITLE_LOGO_TO_PROMPT + TITLE_PROMPT_BOTTOM - 1.0f) < 1e-6f,
               "the press page weights fill the page");
    Test_Check(fabsf(TITLE_BACKDROP_TOP + TITLE_BACKDROP_HEIGHT + TITLE_BACKDROP_BOTTOM - 1.0f) < 1e-6f,
               "the backdrop weights fill the page");
    /* A page of 240 units. The press page shares 197.5 of them by weight, the backdrop 221, and each logo adds 15. */
    const float press_h = 15.0f + TITLE_LOGO_HEIGHT * 197.5f, back_h = 15.0f + TITLE_BACKDROP_HEIGHT * 221.0f;
    const float press_mid = TITLE_LOGO_TOP * 197.5f + 2.0f + press_h * 0.5f;
    const float back_mid = TITLE_BACKDROP_TOP * 221.0f + 2.0f + back_h * 0.5f;
    Test_Check(fabsf(press_h - back_h) < 0.5f && fabsf(press_mid - back_mid) < 0.5f, "both pages put the logo in one place");
    Test_Check(fabsf(press_mid - 120.0f) < 2.0f, "the logo stands in the middle of the page");
}

/** A quit from the pause sweeps to its exit screen under black, to the Main Menu of a Quickmatch as to any other. */
static void check_quit_whoosh(void) {
    static const int exits[] = {TITLE_OWNER_MAIN, MATCH_SCREEN_SCENARIO};
    for (size_t i = 0; i < sizeof exits / sizeof exits[0]; i++) {
        s_exit = exits[i];
        s_exits = s_whooshes = 0;
        stand(PAUSE_SCREEN_ROOT);
        Test_Check(UI_ScreenOpen(PAUSE_SCREEN_QUIT) == MOTECH_OK, "the question opens");
        (void)run_change();
        Test_Check(G_PauseSweep(MENU_GO_MATCH_QUIT, arrive_outside) == MOTECH_OK && s_whooshes == EXIT_WHOOSHES, "the quit whooshes");
        Test_Check(G_PauseSweep(MENU_GO_MATCH_QUIT, arrive_outside) == MOTECH_OK && s_whooshes == EXIT_WHOOSHES, "once for one sweep");
        for (int frame = 1; frame < SWEEP_STEPS(MENU_SWEEP_MATCH); frame++) {
            UI_SceneTick(nullptr);
            G_PauseStartTick(SWEEP_FRAME);
            Test_Check(s_exits == 0 && UI_ScreenTop(UI_LAYER_MENU) == PAUSE_SCREEN_QUIT, "the match stands until the screen is black");
        }
        G_PauseStartTick(SWEEP_FRAME);
        Test_Check(s_exits == 1 && UI_ScreenTop(UI_LAYER_MENU) == s_exit && UI_ScreenTop(UI_LAYER_COVER) != -1,
                   "the exit screen opens under the black");
        int ticks = 0;
        for (; ticks < MOST_TICKS && UI_ScreenTop(UI_LAYER_COVER) != -1; ticks++) {
            UI_SceneTick(nullptr);
            G_PauseStartTick(SWEEP_FRAME);
        }
        Test_Check(ticks < MOST_TICKS && !G_PauseStartBlack() && s_exits == 1, "and the black lifts");
        (void)run_change();
        Test_Check(UI_SceneSettled(UI_LAYER_MENU) && UI_SceneTopLayer() == UI_LAYER_MENU, "the exit screen takes the input");
    }
}

/** The pause bay and its questions are simply there: they come, move their cursor and go without a sound. */
static void check_silent_pause(void) {
    UI_ScreenReset();
    UI_SceneClearAll();
    s_whooshes = 0;
    Test_Check(UI_ScreenOpen(PAUSE_SCREEN_ROOT) == MOTECH_OK && s_whooshes == 0, "the pause opens");
    listen();
    Test_Check(heard(nullptr, 0), "in silence");
    Test_Check(UI_ScreenOpen(PAUSE_SCREEN_QUIT) == MOTECH_OK && heard(nullptr, 0), "and so does the question over it");
    Test_Check(UI_ScreenInput(MWUI_IN_DOWN, 0, 0.0f, 0.0f) == MOTECH_OK && heard(nullptr, 0), "its cursor moves in silence");
    Test_Check(UI_ScreenClose(PAUSE_SCREEN_QUIT) == MOTECH_OK && heard(nullptr, 0), "and it goes");
    listen();
    Test_Check(UI_ScreenClose(PAUSE_SCREEN_ROOT) == MOTECH_OK && heard(nullptr, 0), "the match goes on in silence");
}

int main(void) {
    UI_ScreensPause();
    UI_ScreensTitle();
    UI_ScreensMatch();
    const UI_ScreenDef options = {.owner = PAUSE_PAGE_OPTIONS, .backdrop = UI_BACKDROP_ROCK, .layer = UI_LAYER_MENU,
                                  .name = "options", .build = build_options, .text = no_text, .type = &UI_SCREEN_OPTIONS};
    Test_Check(UI_ScreenRegister(&options) == MOTECH_OK, "the Options page registers");
    /* Stand ins for the pages of other slices the notice opens over, each a console page. */
    static const int others[] = {TRIALS_OWNER_CATALOG, TRIALS_OWNER_OPTIONS, RESULTS_OWNER_RESULTS};
    for (size_t i = 0; i < sizeof others / sizeof others[0]; i++) {
        UI_ScreenDef page = options;
        page.owner = others[i];
        page.type = &UI_SCREEN_CONSOLE;
        Test_Check(UI_ScreenRegister(&page) == MOTECH_OK, "a page the notice opens over registers");
    }
    check_rumble_notice_change();
    check_silent_notice_entries();
    check_steel_lands();
    check_glass_folds();
    check_rows_sound_apart();
    check_same_frame();
    check_pause_options_whoosh();
    check_pause_return_whoosh();
    check_quit_whoosh();
    check_title_layout();
    check_silent_pause();
    UI_ScreenReset();
    UI_SceneClearAll();
    puts("menu transitions: ok");
    return 0;
}
