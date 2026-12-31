/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * Accepting the match start notice sounds the menu whoosh, sweeps the notice to black, holds it for half a second
 * and then starts the match. A match that starts at once is the defect this guards against: the menu panel folds
 * away in the open, the picture cuts to black part way through a fade and the whoosh never sounds.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ui/screens/cover_screens.h"
#include "../test_menu_steps.h"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/PAUSE_STATE.H"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "MENU/MENU_MODELS.H"
#include "audio/s_events.h"
#include "motech/status.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/title_state.h"
#include "ui/ui_fade.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

#include "../test_check.h"
#include "../test_matrix.h"
#include <math.h>


Shared_Game g_gameSettings;
GameSession g_gameSession;

enum { MENU_MODE = 8, TRANSITION_MODE = 20, WHOOSH_CUE = 3715 };

static int s_cues, s_cue_answer, s_cuts, s_starts, s_wipe_closed, s_notice_opened, s_notice_closed, s_black;
static int s_black_at_start;

/* No engine runs. g_rumbleNotice is the one option the notice reads. */
static bool s_shows_notice;
MoTechEngine *Sys_Engine(void) {
    return nullptr;
}
MoTechCvarRegistry *motech_engine_cvars(MoTechEngine *engine) {
    (void)engine;
    return nullptr;
}
int Sys_CvarInt(const MoTechCvarRegistry *registry, const char *name, int *value) {
    (void)registry;
    Test_Check(strcmp(name, "g_rumbleNotice") == 0, "the notice reads its own option");
    *value = s_shows_notice;
    return MOTECH_OK;
}

/** The music of the pause is another unit's. */
void G_PauseMusicOptions(void) {}
void G_PauseMusicFade(void) {}
void G_PauseMusicMatch(void) {}

_Noreturn void G_Fatal(const char *format, ...) {
    va_list args;
    va_start(args, format);
    (void)vfprintf(stderr, format, args);
    va_end(args);
    exit(EXIT_FAILURE);
}

int S_EventPlay(uint32_t cue, const S_EventSource *source, uint32_t *voice) {
    (void)source;
    (void)voice;
    Test_Check(cue == WHOOSH_CUE, "the cue is the menu whoosh");
    ++s_cues;
    return s_cue_answer;
}

int UI_ScreenOpen(int owner) {
    Test_Check(owner == PAUSE_SCREEN_START, "only the notice opens");
    ++s_notice_opened;
    return MOTECH_OK;
}

/* Only a sweep that leads to a page asks this, and the accept of the notice leads to none. */
void UI_SceneClear(int layer) {
    (void)layer;
}

bool UI_SceneChanging(int layer) {
    (void)layer;
    Test_Check(false, "the wipe over the notice waits for no page");
    return true;
}

int UI_ScreenCut(int owner, UI_CutHow how) {
    Test_Check(owner == COVER_OWNER_MATCH && how == UI_CUT_SETTLED, "the wipe stands at once, with no opening of its own");
    ++s_cuts;
    return MOTECH_OK;
}

int UI_ScreenClose(int owner) {
    if (owner == COVER_OWNER_MATCH) {
        ++s_wipe_closed;
    } else {
        Test_Check(owner == PAUSE_SCREEN_START, "the notice closes");
        ++s_notice_closed;
    }
    return MOTECH_OK;
}

void UI_FadeBuilt(uint8_t alpha) {
    s_black = alpha == 255;
}

void Stage_StartConfiguredMatch(void);
void Stage_StartConfiguredMatch(void) {
    ++s_starts;
    s_black_at_start = s_black;
}

void CL_QuickMatch_ClearIntroOverlay(void);
void CL_QuickMatch_ClearIntroOverlay(void) {}

static MatchState s_match;
static int s_views_closed, s_setups_released;

MatchState *Match_StateGet(void) {
    return &s_match;
}

void Menu_CloseArenaView(void) {
    Test_Check(s_starts == 0, "the arena view closes before the match loads");
    ++s_views_closed;
}

void Setup_Release(void);
void Setup_Release(void) {
    ++s_setups_released;
}

void Control_SetControllerMode(s32 mode);

void Control_SetControllerMode(s32 mode) {
    (void)mode;
}

/** Puts the session on the main menu with nothing counted. */
static void reset(void) {
    s_cues = s_cuts = s_starts = s_wipe_closed = s_notice_opened = s_notice_closed = s_black = s_black_at_start = 0;
    s_cue_answer = MOTECH_OK;
    g_gameSession.mode = MENU_MODE;
}

/** Stepped at any length, the match starts when the time of the sweep is up, half a second after the screen turned black. */
static void wipe_at_every_rate(void) {
    const MwuiAction accept = {.kind = MWUI_ACT_ACTIVATE, .id = PAUSE_ROW_NOTICE_START};
    const double takes = menu_sweep_seconds(MENU_SWEEP_MATCH);
    for (size_t r = 0; r < TEST_MATRIX_RATE_COUNT; ++r) {
        const unsigned hz = test_matrix_rates[r].hz;
        reset();
        Test_Check(G_PauseStartAction(&accept) == MOTECH_OK, "the notice is accepted");
        unsigned steps = 0, black = 0;
        while (s_starts == 0 && steps < 5u * hz) {
            black += menu_sweep_shown(MENU_COVER_MATCH).picture == MENU_SWEEP_SOLID ? 1u : 0u;
            G_PauseStartTick(1.0 / hz);
            ++steps;
        }
        const double took = (double)steps / hz;
        Test_Check(s_starts == 1 && took >= takes - 1e-5 && took < takes + 1.0 / hz + 1e-5, "the match starts in the time of the sweep");
        Test_Check(fabs((double)black / hz - 0.5) <= 1.0 / hz + 1e-6, "black for half a second");
        g_gameSession.mode = TRANSITION_MODE;
        G_PauseStartTick(MENU_STEP);
    }
}

/** Runs a sweep to its end and lets the session leave the menu. */
static void run_out(MenuSweep sweep) {
    for (int step = 0; step < SWEEP_STEPS(sweep); ++step) {
        Test_Check(s_starts == 0, "no match starts before the sweep has ended");
        G_PauseStartTick(MENU_STEP);
    }
    Test_Check(s_starts == 1 && s_black_at_start == 1 && s_wipe_closed == 1 && G_PauseStartBlack(), "the match starts behind the black");
    g_gameSession.mode = TRANSITION_MODE;
    G_PauseStartTick(MENU_STEP);
}

/** Starts the next Quickmatch behind the black of the sweep that left its results, as the results do. */
static int arrive_at_next(void) {
    Menu_SetQuickmatchOptionsTransition(1);
    return G_PauseOpenMatchStart();
}

/** With the option off no notice opens or closes: the start itself whooshes and wipes, once, for every kind of match. */
static void starts_without_notice(void) {
    static const struct {
        int quick, trial;
        MenuSweep sweep;
    } kinds[] = {{0, 0, MENU_SWEEP_MATCH}, {1, 0, MENU_SWEEP_MATCH}, {0, 1, MENU_SWEEP_TRIALS}};
    s_shows_notice = false;
    Test_Check(!G_PauseShowsNotice(), "the option is off");
    for (size_t i = 0; i < sizeof kinds / sizeof kinds[0]; ++i) {
        reset();
        s_views_closed = s_setups_released = 0;
        g_gameSettings.controllerMode = (u8)kinds[i].trial;
        Menu_SetQuickmatchOptionsTransition(kinds[i].quick);
        Test_Check(G_PauseOpenMatchStart() == MOTECH_OK && s_cues == 1 && s_cuts == 1, "the start whooshes at once");
        Test_Check(G_PauseOpenMatchStart() == MOTECH_OK && s_cues == 1 && s_cuts == 1, "and a second press under the sweep does nothing");
        run_out(kinds[i].sweep);
        Test_Check(s_notice_opened == 0 && s_notice_closed == 0, "no notice opened or closed");
        Test_Check(Menu_IsQuickmatchMatch() == kinds[i].quick && s_setups_released == !kinds[i].quick, "the match keeps its origin");
    }
    g_gameSettings.controllerMode = 0;

    reset();
    Test_Check(G_PauseSweep(MENU_SWEEP_MATCH, arrive_at_next) == MOTECH_OK && s_cues == 1, "CONTINUE leaves the results of a Quickmatch");
    run_out(MENU_SWEEP_MATCH);
    Test_Check(s_cues == 1 && s_cuts == 1 && Menu_IsQuickmatchMatch(), "and the next one starts under that one sweep");

    reset();
    s_cue_answer = MOTECH_ERR_NOT_FOUND;
    Menu_SetQuickmatchOptionsTransition(1);
    Test_Check(G_PauseOpenMatchStart() == MOTECH_ERR_NOT_FOUND && s_cuts == 0 && menu_sweep_stage(MENU_COVER_MATCH) == MENU_SWEEP_IDLE,
               "a pack without the whoosh is refused and starts nothing");
    Test_Check(G_PauseNoticeKind() != PAUSE_NOTICE_BOX, "and the match after it is no Quickmatch");
    s_shows_notice = true;
}

int main(void) {
    const MwuiAction accept = {.kind = MWUI_ACT_ACTIVATE, .id = PAUSE_ROW_NOTICE_START};
    const MwuiAction back = {.kind = MWUI_ACT_BACK};

    starts_without_notice();
    reset();
    s_views_closed = s_setups_released = 0;
    Test_Check(G_PauseOpenMatchStart() == MOTECH_OK && s_cues == 0 && s_notice_opened == 1, "opening the notice makes no whoosh");
    G_PauseStartTick(MENU_STEP);
    Test_Check(s_starts == 0 && s_cuts == 0, "nothing runs before the accept");

    Test_Check(G_PauseStartAction(&accept) == MOTECH_OK, "the notice is accepted");
    Test_Check(s_cues == 1 && s_cuts == 1 && menu_sweep_shown(MENU_COVER_MATCH).picture == 0,
               "the whoosh sounds and the wipe stands on its first picture");
    Test_Check(s_starts == 0 && s_notice_closed == 0, "the notice stays under the wipe and the match has not started");

    for (int frame = 1; frame < SWEEP_STEPS(MENU_SWEEP_MATCH); ++frame) {
        G_PauseStartTick(MENU_STEP);
        Test_Check(menu_sweep_stage(MENU_COVER_MATCH) == MENU_SWEEP_RUNS && s_starts == 0 && !G_PauseStartBlack(), "the wipe runs");
        Test_Check(G_PauseStartAction(&accept) == MOTECH_OK && G_PauseStartAction(&back) == MOTECH_OK && s_cues == 1 &&
                       s_notice_closed == 0,
                   "a press during the wipe does nothing");
    }
    G_PauseStartTick(MENU_STEP);
    Test_Check(s_starts == 1 && s_notice_closed == 1 && s_wipe_closed == 1, "the match starts after the last frame");
    Test_Check(s_black_at_start == 1, "the veil is black before the screens under it close");
    Test_Check(s_views_closed == 1 && s_setups_released == 1, "a match set up by hand lets its setup go once");
    Test_Check(G_PauseStartBlack(), "the screen is held black while the session is still on the menu");
    G_PauseStartTick(MENU_STEP);
    Test_Check(s_starts == 1 && G_PauseStartBlack(), "the match starts once");

    g_gameSession.mode = TRANSITION_MODE;
    Test_Check(!G_PauseStartBlack(), "the match's own fade takes over when the session leaves the menu");
    G_PauseStartTick(MENU_STEP);
    g_gameSession.mode = MENU_MODE;
    Test_Check(!G_PauseStartBlack(), "a later return to the menu is not held black");

    reset();
    s_cue_answer = MOTECH_ERR_CONTRACT;
    Test_Check(G_PauseStartAction(&accept) == MOTECH_OK && s_cuts == 1, "a run with no audio plugin wipes in silence");
    for (int step = 0; step < SWEEP_STEPS(MENU_SWEEP_MATCH); ++step) {
        G_PauseStartTick(MENU_STEP);
    }
    Test_Check(s_starts == 1, "and starts the match");
    g_gameSession.mode = TRANSITION_MODE;
    G_PauseStartTick(MENU_STEP);

    reset();
    s_cue_answer = MOTECH_ERR_NOT_FOUND;
    Test_Check(G_PauseStartAction(&accept) == MOTECH_ERR_NOT_FOUND && s_cuts == 0 && menu_sweep_stage(MENU_COVER_MATCH) == MENU_SWEEP_IDLE,
               "a pack without the whoosh is refused and starts nothing");
    Test_Check(G_PauseStartAction(&back) == MOTECH_OK && s_notice_closed == 1, "back closes the notice");

    wipe_at_every_rate();

    /* The notice stands in the console of the setup pages, with the arena or the Gauntlet of the match in the lower bay. */
    s_match.entry = MATCH_ENTRY_GAUNTLET;
    Test_Check(G_PauseNoticeKind() == PAUSE_NOTICE_GAUNTLET, "a Gauntlet shows its glass");
    s_match.entry = MATCH_ENTRY_ARENA + 3;
    Test_Check(G_PauseNoticeKind() == PAUSE_NOTICE_ARENA, "a match shows its arena");
    s_match.entry = MATCH_ENTRY_GAUNTLET;
    g_gameSettings.controllerMode = 1;
    Test_Check(G_PauseNoticeKind() == PAUSE_NOTICE_TRIAL, "a trial keeps its fighter, whatever Create Match chose last");
    Menu_SetQuickmatchOptionsTransition(1);
    Test_Check(G_PauseNoticeKind() == PAUSE_NOTICE_BOX, "a Quickmatch has no setup page and shows the box");
    puts("match wipe: ok");
    return 0;
}
