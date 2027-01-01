/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * Accepting the match start notice sounds the menu whoosh, sweeps the notice to black, holds it for half a second
 * and then starts the match. A match that starts at once is the defect this guards against: the menu panel folds
 * away in the open, the picture cuts to black part way through a fade and the whoosh never sounds. A Quickmatch has no
 * notice: it whooshes and sweeps from its own page, and the next one starts behind the black that left the results.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#include "ui/screens/cover_screens.h"
#include "../test_menu_steps.h"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/PAUSE_STATE.H"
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

static int s_open_answer;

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
    Test_Check(owner == PAUSE_SCREEN_START, "no other page opens");
    ++s_notice_opened;
    return s_open_answer;
}

void UI_SceneClear(int layer) {
    (void)layer;
}

bool UI_SceneChanging(int layer) {
    (void)layer;
    Test_Check(false, "the wipe of a match start waits for no page");
    return false;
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
    s_cue_answer = s_open_answer = MOTECH_OK;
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

/** A Quickmatch never opens the notice: it whooshes and sweeps from the page it was entered on, and the next one starts behind the black
 * of the sweep that left the results, with no whoosh of its own. */
static void quickmatch_has_no_notice(void) {
    reset();
    s_views_closed = s_setups_released = 0;
    Test_Check(G_PauseStartQuickmatch() == MOTECH_OK && s_cues == 1 && s_cuts == 1 && s_starts == 0, "it whooshes once and sweeps");
    Test_Check(G_PauseStartQuickmatch() == MOTECH_OK && s_cues == 1 && s_cuts == 1, "a second start during the sweep does nothing");
    run_out(MENU_SWEEP_MATCH);
    Test_Check(s_notice_opened == 0 && s_notice_closed == 0, "no notice came between");
    Test_Check(Menu_IsQuickmatchMatch() == 1 && s_setups_released == 0 && s_views_closed == 0, "the match knows its origin and had no setup");

    reset();
    Test_Check(G_PauseSweep(MENU_SWEEP_MATCH, G_PauseStartQuickmatch) == MOTECH_OK && s_cues == 1, "CONTINUE leaves the results of a Quickmatch");
    run_out(MENU_SWEEP_MATCH);
    Test_Check(s_notice_opened == 0 && s_cues == 1 && s_cuts == 1 && Menu_IsQuickmatchMatch() == 1, "the next one starts in the same black");

    reset();
    s_cue_answer = MOTECH_ERR_NOT_FOUND;
    Test_Check(G_PauseStartQuickmatch() == MOTECH_ERR_NOT_FOUND && s_cuts == 0 && menu_sweep_stage(MENU_COVER_MATCH) == MENU_SWEEP_IDLE,
               "a pack without the whoosh is refused and starts nothing");
}

/** Every match set up by hand, a Gauntlet and a trial open the notice and wait there: nothing whooshes, wipes or starts before the
 * accept. */
static void other_starts_wait_at_the_notice(void) {
    static const MwuiAction accept = {.kind = MWUI_ACT_ACTIVATE, .id = PAUSE_ROW_NOTICE_START};
    static const struct {
        int trial, entry;
        MenuSweep sweep;
        int notice;
    } kinds[] = {{0, MATCH_ENTRY_ARENA, MENU_SWEEP_MATCH, PAUSE_NOTICE_ARENA},
                 {0, MATCH_ENTRY_GAUNTLET, MENU_SWEEP_MATCH, PAUSE_NOTICE_GAUNTLET},
                 {1, MATCH_ENTRY_ARENA, MENU_SWEEP_TRIALS, PAUSE_NOTICE_TRIAL}};
    for (size_t i = 0; i < sizeof kinds / sizeof kinds[0]; ++i) {
        reset();
        s_views_closed = s_setups_released = 0;
        g_gameSettings.controllerMode = (u8)kinds[i].trial;
        s_match.entry = kinds[i].entry;
        Test_Check(G_PauseOpenMatchStart() == MOTECH_OK && s_notice_opened == 1, "the start opens the notice");
        Test_Check(G_PauseNoticeKind() == kinds[i].notice, "of its own kind");
        for (int step = 0; step < SWEEP_STEPS(kinds[i].sweep); ++step) {
            G_PauseStartTick(MENU_STEP);
        }
        Test_Check(s_cues == 0 && s_cuts == 0 && s_starts == 0 && s_notice_closed == 0, "and nothing starts before the accept");
        Test_Check(G_PauseStartAction(&accept) == MOTECH_OK && s_cues == 1 && s_cuts == 1, "the accept whooshes once");
        run_out(kinds[i].sweep);
        Test_Check(s_notice_closed == 1 && Menu_IsQuickmatchMatch() == 0 && s_setups_released == 1, "the match is no Quickmatch");
    }
    g_gameSettings.controllerMode = 0;

    reset();
    s_open_answer = MOTECH_ERR_CONTRACT;
    Test_Check(G_PauseOpenMatchStart() == MOTECH_ERR_CONTRACT && s_starts == 0 && s_cues == 0, "a refused notice starts nothing");
}

int main(void) {
    const MwuiAction accept = {.kind = MWUI_ACT_ACTIVATE, .id = PAUSE_ROW_NOTICE_START};
    const MwuiAction back = {.kind = MWUI_ACT_BACK};

    quickmatch_has_no_notice();
    other_starts_wait_at_the_notice();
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
    puts("match wipe: ok");
    return 0;
}
