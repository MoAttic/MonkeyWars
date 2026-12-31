/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_menu_transitions.c
 * @brief The rules of a menu change on the real registry, scene, screens and notice sweep: the Rumble Pak notice is a
 *        screen change of the menu that opens it, two screens of one console frame change in place while the basic panel of
 *        the Main Menu closes and opens, and Options opens from the pause bay and leaves for it behind the menu
 *        whoosh. CONTINUE leaves the match results behind the same whoosh as a quit. A change within one frame sounds nothing
 *        for the frame and a change between frames sounds the old page going and the new one coming, for every pair of frames.
 *        The notice arrives as its frame does and leaves with the whoosh.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../../tests/test_menu_steps.h"
#include "../../../tests/test_check.h"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/PAUSE_STATE.H"
#include "audio/s_events.h"
#include "motech/cvar.h"
#include "motech/engine.h"
#include "motech/status.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "../screens/console_page.h"
#include "../screens/headcount.h"
#include "../screens/match_ids.h"
#include "../screens/pause_ids.h"
#include "../screens/results_screens.h"
#include "../screens/select_state.h"
#include "../screens/title_state.h"
#include "../screens/trials_screens.h"
#include "../mwui_flicker.h"
#include "../ui_scene.h"
#include "../ui_screen.h"
#include <math.h>


Shared_Game g_gameSettings;
GameSession g_gameSession;

enum { MOST_TICKS = 64 };

static int s_notice, s_whooshes;

/** The cues that sounded, in order, and the menu tick each one sounded on. */
static struct {
    uint32_t cue[MOST_TICKS];
    int tick[MOST_TICKS];
    int count, now;
} s_heard;

/** The menu ticks a dip of static crackled on. */
static struct {
    int tick[MOST_TICKS];
    int count;
} s_static;

/* ---- the game behind the screens --------------------------------------------------------------------------------- */

/** How often the sweeps turned the music of the pause each way. */
static struct {
    int options, fades, matches;
} s_music;

void G_PauseMusicOptions(void) {
    s_music.options++;
}

void G_PauseMusicFade(void) {
    s_music.fades++;
}

void G_PauseMusicMatch(void) {
    s_music.matches++;
}

/** Tells whether the music turned exactly so often each way. */
static bool music_turned(int options, int fades, int matches) {
    return s_music.options == options && s_music.fades == fades && s_music.matches == matches;
}

void G_PauseSnapshot(PauseView *view) {
    memset(view, 0, sizeof *view);
    view->notice = s_notice;
    view->fighters = 1;
    view->notice_leaves = G_PauseNoticeLeaves();
    view->skip_row = PAUSE_SKIP_HIDDEN;
}

void G_SelectSnapshot(int owner, UI_SelectState *state) {
    (void)owner;
    memset(state, 0, sizeof *state);
}

/** No level is loaded, so every arena has one name here. */
const char *G_MatchArenaName(int place) {
    (void)place;
    return "PROVING GROUNDS";
}

int Setup_Prepare(void) {
    *Match_StateGet() = (MatchState){.mode = {.type = 2, .title = "mode_blood_lust", .goal = "mode_blood_lust"}, .mode_count = 7, .arenas = 36};
    return MOTECH_OK;
}

int G_MenuAction(int owner, const MwuiAction *action) {
    (void)owner, (void)action;
    return MOTECH_OK;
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
    if (cue == MENU_SOUND_STATIC) { /* it comes by chance, so the walks count it apart from what they name */
        if (s_static.count < MOST_TICKS) {
            s_static.tick[s_static.count++] = s_heard.now;
        }
        return MOTECH_OK;
    }
    s_whooshes += cue == MENU_SOUND_WHOOSH;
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

/* ---- the trial catalogue's console, and one page of every frame for the sound table ------------------------------ */

static const MwuiNode k_setup_root = PAGE_SETUP_ROOT(MWUI_CHILDREN(k_option_rows));
static const MwuiNode k_racks_root = {.kind = MWUI_PAGE, .chrome = PAGE_CHROME_RACKS, MWUI_CHILDREN(k_option_rows)};

static const MwuiNode *build_page(void *state, int *focus_id) {
    *focus_id = 1;
    return state;
}

/** The frames a page of the table stands in: glass, the two sets of steel consoles and the panel of a pause. */
typedef enum { FRAME_GLASS = 0, FRAME_SETUP, FRAME_RACKS, FRAME_STILL, FRAME_PAGES } FramePage;

/** Two pages of each frame, so a change within a frame has another page to go to. */
enum { OWNER_FRAME = 200, FRAME_TWINS = 2, OWNER_SUBPAGE = OWNER_FRAME + FRAME_PAGES * FRAME_TWINS, OWNER_LOCKS = OWNER_SUBPAGE + 1 };

static int frame_owner(FramePage frame, int twin) {
    return OWNER_FRAME + (int)frame * FRAME_TWINS + twin;
}

static void register_frame_pages(void) {
    static const MwuiNode *const roots[FRAME_PAGES] = {&k_option_root, &k_setup_root, &k_racks_root, &k_option_root};
    static const UI_ScreenType *const types[FRAME_PAGES] = {&UI_SCREEN_MENU, &UI_SCREEN_CONSOLE, &UI_SCREEN_CONSOLE, &UI_SCREEN_PAUSE};
    for (int frame = 0; frame < FRAME_PAGES; frame++) {
        for (int twin = 0; twin < FRAME_TWINS; twin++) {
            const UI_ScreenDef def = {.owner = frame_owner((FramePage)frame, twin),
                                      .backdrop = frame == FRAME_STILL ? UI_BACKDROP_PAUSE : UI_BACKDROP_ROCK,
                                      .layer = UI_LAYER_MENU, .name = "frame page", .build = build_page,
                                      .text = no_text, .state = (void *)roots[frame], .type = types[frame]};
            Test_Check(UI_ScreenRegister(&def) == MOTECH_OK, "a page of the table registers");
        }
    }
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
        UI_SceneStep(MENU_STEP, &events);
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
    return change.ticks >= STEPS_OUT + STEPS_BARE + STEPS_IN && change.closes == 1 &&
           change.opens == 1;
}

static void check_rumble_notice_change(void) {
    /* Quickmatch: the players and bots close back to the Multiplayer menu and the notice opens in the same tick. */
    s_notice = PAUSE_NOTICE_BOX;
    stand(MATCH_SCREEN_MULTIPLAYER);
    Test_Check(UI_ScreenOpen(HEADCOUNT_SCREEN) == MOTECH_OK, "the player panel opens");
    (void)run_change();
    Test_Check(UI_ScreenClose(HEADCOUNT_SCREEN) == MOTECH_OK && UI_ScreenOpen(PAUSE_SCREEN_START) == MOTECH_OK,
               "the players are chosen");
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == PAUSE_SCREEN_START && UI_ScreenTop(UI_LAYER_NOTICE) == -1 &&
                   !UI_SceneSettled(UI_LAYER_MENU),
               "the notice is a change of the menu and waits for the panel to close");
    const Change quickmatch = run_change();
    Test_Check(quickmatch.ticks >= STEPS_DOORS_OUT + STEPS_BARE + STEPS_IN,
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

/** Ticks the menus until they have long settled and tells whether exactly these cues sounded, in this order. */
static bool heard(const uint32_t *cues, int count) {
    for (int tick = 0; tick < MOST_TICKS / 2; tick++) {
        s_heard.now = tick;
        Test_Check(UI_ScreenStep(MENU_STEP, play_cue) == MOTECH_OK, "the menus tick");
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
    memset(&s_static, 0, sizeof s_static);
}

/** Opens one screen over what stands and ticks it until nothing is left to sound. */
static void stand_on(int owner) {
    Test_Check(UI_ScreenOpen(owner) == MOTECH_OK, "the screen opens");
    (void)run_change();
    (void)UI_SceneTakeSounds();
}

/** Stands a screen up alone, with nothing left to hear. */
static void stand_quiet(int owner) {
    stand(owner);
    (void)UI_SceneTakeSounds();
    listen();
}

/** A way into the notice before a match, and what the change into it and the Back out of it sound. */
typedef struct Entry {
    const char *name;
    int under;  /* the screen that stays beneath the one a press closes, -1 for none */
    int from;   /* the screen that stands on top before the press, -1 for an empty menu layer */
    bool closes; /* the press closes it before the notice opens */
    int notice; /* PAUSE_NOTICE_* */
    uint32_t in[3], out[4]; /* the cues in order, ended by 0 when fewer */
} Entry;

static int cue_count(const uint32_t *cues, int most) {
    int count = 0;
    while (count < most && cues[count] != 0) {
        count++;
    }
    return count;
}

/** The notice arrives as its frame does, and Back leaves it with the whoosh before the page beneath comes. */
static void check_notice_entries(void) {
    Test_Check(motech_cvar_set(motech_engine_cvars(Sys_Engine()), "g_rumbleNotice", "1") == MOTECH_OK, "the notice is on");
    static const Entry entries[] = {
        {"Quickmatch player panel", MATCH_SCREEN_MULTIPLAYER, HEADCOUNT_SCREEN, true, PAUSE_NOTICE_BOX,
         {3704, 3703}, {3715, 3703}},
        {"runner request on the Main Menu", -1, TITLE_OWNER_MAIN, false, PAUSE_NOTICE_BOX, {3702, 3703}, {3715, 3703}},
        {"empty menu layer", -1, -1, false, PAUSE_NOTICE_BOX, {3703}, {3715}},
        {"match results", -1, RESULTS_OWNER_RESULTS, false, PAUSE_NOTICE_BOX, {3702, 3703}, {3715, 3703}},
        {"Create Match arena", -1, MATCH_SCREEN_OPTIONS, false, PAUSE_NOTICE_ARENA, {0}, {3715}},
        {"Create Match Gauntlet", -1, MATCH_SCREEN_OPTIONS, false, PAUSE_NOTICE_GAUNTLET, {0}, {3715}},
        {"Trials map", -1, TRIALS_OWNER_CATALOG, false, PAUSE_NOTICE_TRIAL, {0}, {3715}},
        {"Trials map options", -1, TRIALS_OWNER_OPTIONS, false, PAUSE_NOTICE_TRIAL, {0}, {3715}},
        {"a console notice from a pane of glass", -1, TITLE_OWNER_MAIN, false, PAUSE_NOTICE_ARENA, {3702, 3704, 3705},
         {3715, 3703}},
    };
    for (size_t i = 0; i < sizeof entries / sizeof entries[0]; i++) {
        const Entry *entry = &entries[i];
        s_notice = entry->notice;
        UI_ScreenReset();
        UI_SceneClearAll();
        const int stack[] = {entry->under, entry->from};
        for (size_t page = 0; page < sizeof stack / sizeof stack[0]; page++) {
            if (stack[page] >= 0) {
                stand_on(stack[page]);
            }
        }
        listen();
        if (entry->closes) {
            Test_Check(UI_ScreenClose(entry->from) == MOTECH_OK, entry->name);
        }
        Test_Check(G_PauseOpenMatchStart() == MOTECH_OK && s_heard.count == 0, entry->name);
        Test_Check(heard(entry->in, cue_count(entry->in, 3)) && UI_ScreenTop(UI_LAYER_MENU) == PAUSE_SCREEN_START &&
                       UI_SceneSettled(UI_LAYER_MENU),
                   entry->name);

        const MwuiAction back = {.kind = MWUI_ACT_BACK};
        listen();
        Test_Check(G_PauseStartAction(&back) == MOTECH_OK && heard(entry->out, cue_count(entry->out, 4)), entry->name);
    }
}

/** With the notice off the page that chose the match stands under the one whoosh until the sweep is black, from every way in. */
static void check_start_without_notice(void) {
    static const int pages[] = {HEADCOUNT_SCREEN, MATCH_SCREEN_OPTIONS, TRIALS_OWNER_CATALOG, TITLE_OWNER_MAIN};
    Test_Check(motech_cvar_set(motech_engine_cvars(Sys_Engine()), "g_rumbleNotice", "0") == MOTECH_OK, "the notice is off");
    for (size_t i = 0; i < sizeof pages / sizeof pages[0]; i++) {
        stand_quiet(pages[i]);
        Test_Check(G_PauseOpenMatchStart() == MOTECH_OK && UI_SceneTopLayer() == UI_LAYER_COVER, "the sweep starts at once");
        for (int tick = 0; menu_sweep_stage(MENU_COVER_MATCH) == MENU_SWEEP_RUNS; tick++) {
            Test_Check(tick < 4 * MOST_TICKS && UI_ScreenTop(UI_LAYER_MENU) == pages[i] && UI_SceneSettled(UI_LAYER_MENU),
                       "the page stands under it");
            G_PauseStartTick(MENU_STEP);
            Test_Check(UI_ScreenStep(MENU_STEP, play_cue) == MOTECH_OK, "the menus tick");
        }
        Test_Check(s_heard.count == 1 && s_heard.cue[0] == MENU_SOUND_WHOOSH && G_PauseStartBlack(), "one whoosh leads to the match");
        g_gameSession.mode = 1; /* the match runs on: the held black is let go */
        G_PauseStartTick(MENU_STEP);
        g_gameSession.mode = 0;
    }
}

/** Tells whether the menu layer holds the prompt of the notice. */
static bool prompt_stands(void) {
    UI_SceneRow rows[UI_SCENE_MAX_BOXES];
    const int count = UI_SceneRows(UI_LAYER_MENU, rows, UI_SCENE_MAX_BOXES);
    for (int i = 0; i < count; i++) {
        if (rows[i].id == PAUSE_ROW_NOTICE_START) {
            return true;
        }
    }
    return false;
}

/** The start of a match leaves the notice with the one whoosh of its sweep and nothing from behind the black. The box of a
 * Quickmatch folds away while the sweep still runs, and a notice in a console stands under it. */
static void check_notice_start_whoosh(void) {
    static const int notices[] = {PAUSE_NOTICE_BOX, PAUSE_NOTICE_ARENA};
    for (size_t i = 0; i < sizeof notices / sizeof notices[0]; i++) {
        s_notice = notices[i];
        const bool box = notices[i] == PAUSE_NOTICE_BOX;
        Menu_SetQuickmatchOptionsTransition(box);
        stand_quiet(PAUSE_SCREEN_START);
        const MwuiAction start = {.kind = MWUI_ACT_ACTIVATE, .id = PAUSE_ROW_NOTICE_START};
        Test_Check(G_PauseStartAction(&start) == MOTECH_OK, "the start is taken");
        Test_Check(UI_SceneSettled(UI_LAYER_MENU) == !box && prompt_stands(), "the box of a Quickmatch starts to fold");
        for (int tick = 0; tick < MOST_TICKS * 2; tick++) {
            if (tick == STEPS_OUT + STEPS_BARE + 1) {
                Test_Check(menu_sweep_shown(MENU_COVER_MATCH).picture < MENU_SWEEP_SOLID && prompt_stands() == !box &&
                               UI_ScreenTop(UI_LAYER_MENU) == PAUSE_SCREEN_START,
                           "it is gone before the sweep is black, and the notice is still the screen on top");
            }
            G_PauseStartTick(MENU_STEP);
            Test_Check(UI_ScreenStep(MENU_STEP, play_cue) == MOTECH_OK, "the menus tick");
        }
        Test_Check(s_heard.count == 1 && s_heard.cue[0] == 3715 && UI_ScreenTop(UI_LAYER_MENU) != PAUSE_SCREEN_START,
                   "the start whooshes once");
        g_gameSession.mode = 1; /* the match runs on: the held black is let go */
        G_PauseStartTick(MENU_STEP);
        g_gameSession.mode = 0;
    }
}

/** What a change from a page of one frame to a page of another sounds, for every pair. */
static void check_frame_table(void) {
    static const struct {
        uint32_t cues[4];
    } table[FRAME_PAGES][FRAME_PAGES] = {
        [FRAME_GLASS] = {{{3702, 3703}}, {{3702, 3704, 3705}}, {{3702, 3704, 3705}}, {{3702}}},
        [FRAME_SETUP] = {{{3704, 3703}}, {{0}}, {{3704, 3704, 3705}}, {{3704}}},
        [FRAME_RACKS] = {{{3704, 3703}}, {{3704, 3704, 3705}}, {{0}}, {{3704}}},
        [FRAME_STILL] = {{{3703}}, {{3704, 3705}}, {{3704, 3705}}, {{0}}},
    };
    for (int from = 0; from < FRAME_PAGES; from++) {
        for (int to = 0; to < FRAME_PAGES; to++) {
            char name[48];
            Test_Check(snprintf(name, sizeof name, "frame %d to frame %d", from, to) < (int)sizeof name, "the pair is named");
            stand_quiet(frame_owner((FramePage)from, 0));
            Test_Check(UI_ScreenOpen(frame_owner((FramePage)to, 1)) == MOTECH_OK &&
                           heard(table[from][to].cues, cue_count(table[from][to].cues, 4)),
                       name);
        }
    }
}

/** The stone thud: the panels of a console slide in with one cue and land with another, and slide away with the first. */
static void check_steel_lands(void) {
    UI_ScreenReset();
    UI_SceneClearAll();
    listen();
    Test_Check(UI_ScreenOpen(MATCH_SCREEN_MAPS) == MOTECH_OK && HEARD(3704, 3705), "the map page slides in and lands");
    Test_Check(s_heard.tick[0] == 0 && s_heard.tick[1] == STEPS_DOORS_IN - 1 && s_heard.tick[1] == 4,
               "it lands on the tick its doors shut, four ticks after they start");
    Test_Check(s_static.count == MWUI_FLICKER_LAND_DIPS - 1 && s_static.tick[0] > s_heard.tick[1] &&
                   s_static.tick[2] <= s_heard.tick[1] + (MWUI_FLICKER_LAND_DIPS - 1) * MWUI_FLICKER_SPACING_MOST + 1,
               "three crackles of static follow the thud, and standing steel is silent after them");
    listen();
    Test_Check(UI_ScreenOpen(TITLE_OWNER_MAIN) == MOTECH_OK && HEARD(3704, 3703), "it slides away and the glass unfolds");
    listen();
    Test_Check(UI_ScreenClose(TITLE_OWNER_MAIN) == MOTECH_OK && HEARD(3702, 3704, 3705), "the glass folds and it slides in again");
    Test_Check(s_heard.tick[1] == STEPS_OUT - 1 && s_heard.tick[2] == s_heard.tick[1] + 4,
               "the slide starts on the tick the glass is gone");
    listen();
    Test_Check(UI_ScreenOpen(frame_owner(FRAME_RACKS, 0)) == MOTECH_OK && HEARD(3704, 3704, 3705),
               "one console leaves for another");
    Test_Check(s_heard.tick[1] == STEPS_DOORS_OUT - 1 && s_heard.tick[2] == s_heard.tick[1] + 4 &&
                   s_static.count == MWUI_FLICKER_LAND_DIPS - 1,
               "each slide, the thud and its static sound once and apart");
}

/** The consoles of character select and of weapon select slide in and crackle, and keep the thud for a lock. Each step on the way to it
 * has a cue of its own. */
static void check_locks_thud(void) {
    static const UI_ScreenType *const types[] = {&UI_SCREEN_FIGHTERS, &UI_SCREEN_RACKS};
    static const struct {
        int event;
        uint32_t cue;
    } steps[] = {{MWUI_EVENT_FIGHTER, 3710}, {MWUI_EVENT_SKILL, 3709}, {MWUI_EVENT_SKIN, 3708}, {MWUI_EVENT_TEAM, 3700}, {MWUI_EVENT_CHOICE, 3705}};
    for (size_t i = 0; i < sizeof types / sizeof types[0]; i++) {
        const UI_ScreenDef page = {.owner = OWNER_LOCKS + (int)i, .backdrop = UI_BACKDROP_ROCK, .layer = UI_LAYER_MENU,
                                   .name = "locks", .build = build_page, .text = no_text, .state = (void *)&k_setup_root, .type = types[i]};
        Test_Check(UI_ScreenRegister(&page) == MOTECH_OK, "the page registers");
        UI_ScreenReset();
        UI_SceneClearAll();
        listen();
        Test_Check(UI_ScreenOpen(page.owner) == MOTECH_OK && HEARD(3704) && s_static.count > 0, "its steel lands with a crackle and no thud");
        for (size_t k = 0; k < sizeof steps / sizeof steps[0]; k++) {
            listen();
            UI_SceneRaise(UI_LAYER_MENU, steps[k].event);
            Test_Check(heard(&steps[k].cue, 1), "a step and a lock have one cue each, and only the lock thuds");
        }
    }
    UI_ScreenReset();
    UI_SceneClearAll();
}

/** The bots of a match light up under its humans with the static of a landing, while the steel stands. */
static void check_bots_crackle(void) {
    UI_ScreenReset();
    UI_SceneClearAll();
    stand_quiet(HEADCOUNT_SCREEN);
    listen();
    UI_SceneCrackle(UI_LAYER_MENU);
    const bool alone = heard(nullptr, 0);
    /* The second dip may come within the tick of the first, and a tick sounds the static once. */
    const bool all = s_static.count == MWUI_FLICKER_LAND_DIPS || s_static.count == MWUI_FLICKER_LAND_DIPS - 1;
    Test_Check(alone && all && s_static.tick[0] == 0, "the burst crackles from the first tick on and nothing else sounds");
    listen();
    Test_Check(heard(nullptr, 0) && s_static.count == 0 && UI_SceneSettled(UI_LAYER_MENU), "and the steel is silent after it");
}

/** The Options of a paused match in steel sound as every console: a slide, a thud and its static, and a slide away. */
static void check_options_steel(void) {
    static const UI_ScreenDef subpage = {.owner = OWNER_SUBPAGE, .backdrop = UI_BACKDROP_ROCK, .layer = UI_LAYER_MENU,
                                         .name = "options subpage", .state = (void *)&k_setup_root, .build = build_page,
                                         .text = no_text, .type = &UI_SCREEN_OPTIONS_STEEL};
    Test_Check(UI_ScreenRegister(&subpage) == MOTECH_OK, "the page registers");
    UI_ScreenReset();
    UI_SceneClearAll();
    listen();
    Test_Check(UI_ScreenOpen(PAUSE_PAGE_OPTIONS) == MOTECH_OK && HEARD(3704, 3705), "the Options slide in and land");
    Test_Check(s_heard.tick[0] == 0 && s_heard.tick[1] == STEPS_DOORS_IN - 1, "the thud comes as the doors shut");
    Test_Check(s_static.count == MWUI_FLICKER_LAND_DIPS - 1 && s_static.tick[0] > s_heard.tick[1], "and its static follows");
    listen();
    Test_Check(UI_ScreenOpen(OWNER_SUBPAGE) == MOTECH_OK && UI_SceneSettled(UI_LAYER_MENU) && heard(nullptr, 0),
               "a page under Options changes in place, so nothing moves and nothing sounds");
    Test_Check(UI_ScreenClose(OWNER_SUBPAGE) == MOTECH_OK && UI_SceneSettled(UI_LAYER_MENU) && heard(nullptr, 0),
               "and so does the way back");
    Test_Check(UI_ScreenOpen(TITLE_OWNER_MAIN) == MOTECH_OK && HEARD(3704, 3703), "with no sweep over them they slide away aloud");
    UI_ScreenReset();
    UI_SceneClearAll();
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
    stand_quiet(MATCH_SCREEN_MAPS);
    UI_SceneRaise(UI_LAYER_MENU, MWUI_EVENT_STRAP);
    Test_Check(HEARD(3708), "so has the strap");
    listen();
    UI_SceneRaise(UI_LAYER_MENU, MWUI_EVENT_MOVE_SOUND);
    Test_Check(HEARD(3709), "and the cursor of the map");
    listen();
    stand_quiet(MATCH_SCREEN_MODE);
    Test_Check(UI_ScreenOpen(MATCH_SCREEN_OPTIONS) == MOTECH_OK && heard(nullptr, 0), "a page in the same console slides nothing");
    Test_Check(UI_ScreenClose(MATCH_SCREEN_OPTIONS) == MOTECH_OK && heard(nullptr, 0), "and gives its frame back in silence");
}

/** CONTINUE on the mode page parts the doors and shuts them over the arenas, and the way back does the same: both slides and the thud are
 * heard, every render between two steps shows another place of the doors, and no input is taken on the way. */
static void check_mode_to_maps(void) {
    static const int ways[][2] = {{MATCH_SCREEN_MODE, MATCH_SCREEN_MAPS}, {MATCH_SCREEN_MAPS, MATCH_SCREEN_MODE}};
    enum { RENDERS = 4 };
    for (size_t i = 0; i < sizeof ways / sizeof ways[0]; i++) {
        stand_quiet(ways[i][0]);
        Test_Check(UI_ScreenClose(ways[i][0]) == MOTECH_OK && UI_ScreenOpen(ways[i][1]) == MOTECH_OK && !UI_SceneSettled(UI_LAYER_MENU) &&
                       UI_ScreenTop(UI_LAYER_MENU) == ways[i][1],
                   "the doors part before the next page comes");
        Test_Check(HEARD(3704, 3704, 3705) && UI_SceneSettled(UI_LAYER_MENU), "they slide away, slide in and land");
        Test_Check(s_heard.tick[1] == STEPS_DOORS_OUT - 1 && s_heard.tick[2] == s_heard.tick[1] + 4, "each sound on the step of its motion");

        stand_quiet(ways[i][0]);
        Test_Check(UI_ScreenClose(ways[i][0]) == MOTECH_OK && UI_ScreenOpen(ways[i][1]) == MOTECH_OK, "once more, render by render");
        float before = 0.0f;
        int moves = 0;
        for (int tick = 0; tick < STEPS_DOORS_OUT; tick++) {
            UI_SceneStep(MENU_STEP, nullptr);
            for (int render = RENDERS - 1; tick + 1 < STEPS_DOORS_OUT && render >= 0; render--) {
                menu_lag_set(MENU_STEP * (double)render / RENDERS);
                const float shift = fabsf(UI_SceneDoorShift(UI_LAYER_MENU, 1920.0f, 1080.0f));
                Test_Check(shift >= before, "the doors never turn back");
                moves += shift > before;
                before = shift;
            }
        }
        menu_lag_set(0.0);
        Test_Check(moves > STEPS_DOORS_OUT, "and move between the steps too");
        (void)run_change();
        (void)UI_SceneTakeSounds();
    }
}

static void check_same_frame(void) {
    stand(MATCH_SCREEN_MODE);
    Test_Check(UI_ScreenOpen(MATCH_SCREEN_OPTIONS) == MOTECH_OK && UI_SceneSettled(UI_LAYER_MENU),
               "a page opened over a page of the same console stands at once");
    Test_Check(UI_ScreenClose(MATCH_SCREEN_OPTIONS) == MOTECH_OK && UI_SceneSettled(UI_LAYER_MENU),
               "and going back stands at once");

    stand(MATCH_SCREEN_MODE);
    Test_Check(UI_ScreenClose(MATCH_SCREEN_MODE) == MOTECH_OK && UI_ScreenOpen(MATCH_SCREEN_OPTIONS) == MOTECH_OK &&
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
    memset(&s_music, 0, sizeof s_music);
    Test_Check(G_PauseSweepTo(PAUSE_PAGE_OPTIONS) == MOTECH_OK && s_whooshes == 1, "Options sounds the menu whoosh");
    Test_Check(music_turned(1, 0, 0), "the menu music starts with the whoosh");
    Test_Check(G_PauseSweepTo(PAUSE_PAGE_OPTIONS) == MOTECH_OK && s_whooshes == 1, "one whoosh for one sweep");
    Test_Check(UI_SceneTopLayer() == UI_LAYER_COVER && UI_ScreenTop(UI_LAYER_MENU) == PAUSE_SCREEN_ROOT,
               "the sweep covers the pause bay");
    for (int frame = 1; frame < SWEEP_STEPS(MENU_SWEEP_PAUSE); frame++) {
        UI_SceneStep(MENU_STEP, nullptr);
        G_PauseStartTick(MENU_STEP);
        Test_Check(menu_sweep_stage(MENU_COVER_MATCH) == MENU_SWEEP_RUNS && UI_ScreenTop(UI_LAYER_MENU) == PAUSE_SCREEN_ROOT,
                   "the sweep takes every built frame");
    }
    G_PauseStartTick(MENU_STEP);
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == PAUSE_PAGE_OPTIONS && UI_ScreenTop(UI_LAYER_COVER) != -1 &&
                   !G_PauseStartBlack(),
               "the Options page opens under the sweep, and the match is not held black");
    for (int tick = 0; tick < MOST_TICKS && UI_ScreenTop(UI_LAYER_COVER) != -1; tick++) {
        Test_Check(UI_SceneTopLayer() == UI_LAYER_COVER && UI_SceneChanging(UI_LAYER_MENU),
                   "the sweep stays black until the pause bay is gone");
        UI_SceneStep(MENU_STEP, nullptr);
        G_PauseStartTick(MENU_STEP); /* the game steps the sweep before the menus in every built frame */
    }
    Test_Check(UI_ScreenTop(UI_LAYER_COVER) == -1 && UI_SceneTopLayer() == UI_LAYER_MENU && !UI_SceneChanging(UI_LAYER_MENU) &&
                   !UI_SceneSettled(UI_LAYER_MENU),
               "the sweep lifts at once when the pause bay is gone");
    listen();
    Test_Check(run_change().opens == 1, "the page takes its first step after the black is gone, so the whole opening is in view");
    Test_Check(HEARD(3704, 3705), "its slide and its thud sound in full, with no other from behind the black");
    Test_Check(music_turned(1, 0, 0), "and the music turned once");
}

/** Leaving Options for the pause bay sounds the same whoosh, and the page closes only behind the black. */
static void check_pause_return_whoosh(void) {
    s_notice = PAUSE_NOTICE_BOX;
    stand(PAUSE_SCREEN_ROOT);
    Test_Check(UI_ScreenOpen(PAUSE_PAGE_OPTIONS) == MOTECH_OK, "the Options page opens");
    (void)run_change();
    (void)UI_SceneTakeSounds(); /* its opening has sounded, so only what the way back raises is heard below */
    s_whooshes = 0;
    memset(&s_music, 0, sizeof s_music);
    Test_Check(G_PauseSweepBack(PAUSE_PAGE_OPTIONS) == MOTECH_OK && s_whooshes == 1, "leaving Options sounds the menu whoosh");
    Test_Check(G_PauseSweepBack(PAUSE_PAGE_OPTIONS) == MOTECH_OK && s_whooshes == 1, "one whoosh for one sweep back");
    for (int frame = 1; frame < SWEEP_STEPS(MENU_SWEEP_PAUSE); frame++) {
        UI_SceneStep(MENU_STEP, nullptr);
        G_PauseStartTick(MENU_STEP);
        Test_Check(menu_sweep_stage(MENU_COVER_MATCH) == MENU_SWEEP_RUNS && UI_ScreenTop(UI_LAYER_MENU) == PAUSE_PAGE_OPTIONS,
                   "the page stands until the screen is black");
        Test_Check(music_turned(0, 1, 0), "the menu music fades under the sweep and the match's track waits");
    }
    G_PauseStartTick(MENU_STEP);
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == PAUSE_SCREEN_ROOT && UI_ScreenTop(UI_LAYER_COVER) != -1 && !G_PauseStartBlack(),
               "the pause bay stands under the sweep, and the match is not held black");
    Test_Check(music_turned(0, 1, 1), "the track of the match returns behind the black");
    int ticks = 0;
    for (; ticks < MOST_TICKS && UI_ScreenTop(UI_LAYER_COVER) != -1; ticks++) {
        UI_SceneStep(MENU_STEP, nullptr);
        G_PauseStartTick(MENU_STEP);
    }
    Test_Check(ticks < MOST_TICKS && UI_SceneTopLayer() == UI_LAYER_MENU && s_whooshes == 1, "and the black lifts on the bay");
    listen();
    Test_Check(heard(nullptr, 0), "the page that left behind the black is not heard");
}

enum { EXIT_WHOOSHES = 1 };
static int s_exit, s_exits;

/** Leaves the match as the game does: the screens over it close and the exit screen opens. */
static int arrive_outside(void) {
    s_exits++;
    for (int top = UI_ScreenTop(UI_LAYER_MENU); top != -1; top = UI_ScreenTop(UI_LAYER_MENU)) {
        Test_Check(UI_ScreenClose(top) == MOTECH_OK, "the screens over the match close");
    }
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

/** A quit from the pause and CONTINUE on the match results sweep to the screen that follows under black, to the Main Menu of a
 * Quickmatch as to any other. The screen that is left is not heard, and the one that follows sounds as it comes into view. */
static void check_exit_whoosh(void) {
    static const struct {
        int under, from, exit;
        uint32_t in[2];
    } ways[] = {
        {PAUSE_SCREEN_ROOT, PAUSE_SCREEN_QUIT, TITLE_OWNER_MAIN, {3703}},
        {PAUSE_SCREEN_ROOT, PAUSE_SCREEN_QUIT, MATCH_SCREEN_MODE, {3704, 3705}},
        {RESULTS_OWNER_RESULTS, -1, PAUSE_SCREEN_START, {3703}},
        {RESULTS_OWNER_RESULTS, -1, MATCH_SCREEN_MODE, {3704, 3705}},
    };
    s_notice = PAUSE_NOTICE_BOX;
    for (size_t i = 0; i < sizeof ways / sizeof ways[0]; i++) {
        s_exit = ways[i].exit;
        s_exits = s_whooshes = 0;
        stand(ways[i].under);
        if (ways[i].from != -1) {
            stand_on(ways[i].from);
        }
        const int left = UI_ScreenTop(UI_LAYER_MENU);
        (void)UI_SceneTakeSounds();
        Test_Check(G_PauseSweep(MENU_SWEEP_MATCH, arrive_outside) == MOTECH_OK && s_whooshes == EXIT_WHOOSHES, "the way out whooshes");
        Test_Check(G_PauseSweep(MENU_SWEEP_MATCH, arrive_outside) == MOTECH_OK && s_whooshes == EXIT_WHOOSHES, "once for one sweep");
        for (int frame = 1; frame < SWEEP_STEPS(MENU_SWEEP_MATCH); frame++) {
            UI_SceneStep(MENU_STEP, nullptr);
            G_PauseStartTick(MENU_STEP);
            Test_Check(s_exits == 0 && UI_ScreenTop(UI_LAYER_MENU) == left, "the screen stands until the sweep is black");
        }
        G_PauseStartTick(MENU_STEP);
        Test_Check(s_exits == 1 && UI_ScreenTop(UI_LAYER_MENU) == s_exit && UI_ScreenTop(UI_LAYER_COVER) != -1,
                   "the exit screen opens under the black");
        int ticks = 0;
        for (; ticks < MOST_TICKS && UI_ScreenTop(UI_LAYER_COVER) != -1; ticks++) {
            UI_SceneStep(MENU_STEP, nullptr);
            G_PauseStartTick(MENU_STEP);
        }
        Test_Check(ticks < MOST_TICKS && !G_PauseStartBlack() && s_exits == 1, "and the black lifts");
        listen();
        Test_Check(heard(ways[i].in, cue_count(ways[i].in, 2)), "the exit screen sounds in view and nothing else does");
        Test_Check(UI_SceneSettled(UI_LAYER_MENU) && UI_SceneTopLayer() == UI_LAYER_MENU, "the exit screen takes the input");
    }
}

/** The pause bay and its questions are simply there: they come and go without a sound, and only their cursor ticks. */
static void check_silent_pause(void) {
    UI_ScreenReset();
    UI_SceneClearAll();
    s_whooshes = 0;
    Test_Check(UI_ScreenOpen(PAUSE_SCREEN_ROOT) == MOTECH_OK && s_whooshes == 0, "the pause opens");
    listen();
    Test_Check(heard(nullptr, 0), "in silence");
    Test_Check(UI_ScreenOpen(PAUSE_SCREEN_QUIT) == MOTECH_OK && heard(nullptr, 0), "and so does the question over it");
    Test_Check(UI_ScreenInput(MWUI_IN_DOWN, 0, 0.0f, 0.0f) == MOTECH_OK && HEARD(MENU_SOUND_TICK), "its cursor ticks");
    listen();
    Test_Check(UI_ScreenClose(PAUSE_SCREEN_QUIT) == MOTECH_OK && heard(nullptr, 0), "and it goes");
    listen();
    Test_Check(UI_ScreenClose(PAUSE_SCREEN_ROOT) == MOTECH_OK && heard(nullptr, 0), "the match goes on in silence");
    Test_Check(s_static.count == 0, "and its panels never crackle");
}

int main(void) {
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine != nullptr && Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK, "the options the start reads");
    Sys_EngineBind(engine);
    UI_ScreensPause();
    UI_ScreensTitle();
    UI_ScreensCovers();
    UI_ScreensMatch();
    UI_ScreensHeadcount();
    const UI_ScreenDef options = {.owner = PAUSE_PAGE_OPTIONS, .backdrop = UI_BACKDROP_ROCK, .layer = UI_LAYER_MENU,
                                  .name = "options", .build = build_page, .text = no_text,
                                  .state = (void *)&k_setup_root, .type = &UI_SCREEN_OPTIONS_STEEL};
    Test_Check(UI_ScreenRegister(&options) == MOTECH_OK, "the Options page registers");
    /* Stand ins for the pages of other slices the notice opens over: the catalogue's two consoles and the results. */
    static const int catalogs[] = {TRIALS_OWNER_CATALOG, TRIALS_OWNER_OPTIONS};
    for (size_t i = 0; i < sizeof catalogs / sizeof catalogs[0]; i++) {
        const UI_ScreenDef page = {.owner = catalogs[i], .backdrop = UI_BACKDROP_ROCK, .layer = UI_LAYER_MENU,
                                   .name = "catalogue", .build = build_page, .text = no_text,
                                   .state = (void *)&k_setup_root, .type = &UI_SCREEN_CONSOLE};
        Test_Check(UI_ScreenRegister(&page) == MOTECH_OK, "a catalogue page registers");
    }
    UI_ScreenDef results = options;
    results.owner = RESULTS_OWNER_RESULTS;
    results.build = build_options;
    results.state = nullptr;
    results.type = &UI_SCREEN_RESULTS;
    Test_Check(UI_ScreenRegister(&results) == MOTECH_OK, "the results register");
    register_frame_pages();
    check_rumble_notice_change();
    check_notice_entries();
    check_start_without_notice();
    check_notice_start_whoosh();
    check_frame_table();
    check_steel_lands();
    check_locks_thud();
    check_bots_crackle();
    check_options_steel();
    check_glass_folds();
    check_rows_sound_apart();
    check_mode_to_maps();
    check_same_frame();
    check_pause_options_whoosh();
    check_pause_return_whoosh();
    check_exit_whoosh();
    check_title_layout();
    check_silent_pause();
    UI_ScreenReset();
    UI_SceneClearAll();
    puts("menu transitions: ok");
    return 0;
}
