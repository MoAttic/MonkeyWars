/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * Accepting the match start notice sounds the menu whoosh, wipes the notice to black over thirteen built frames and
 * starts the match after the last one. A match that starts at once is the defect this guards against: the menu panel folds
 * away in the open, the picture cuts to black part way through a fade and the whoosh never sounds.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#include "COMMON/GAME_SESSION.H"
#include "COMMON/SHARED_GAMESLOT.H"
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

/* The length of one built frame of the game, thirty a second. */
#define SWEEP_FRAME (1.0 / 30.0)
/* The built frame on which a sweep's screen changes: its darkening and its half second of black. */
#define SWEEP_STEPS(sweep) ((int)lround(menu_sweep_seconds(sweep) * 30.0))
/* The built frames a sweep has stood for. */
#define SWEPT(seconds) ((int)lround((seconds) * 30.0))

Shared_Game g_gameSettings;
GameSession g_gameSession;

enum { MENU_MODE = 8, TRANSITION_MODE = 20, WHOOSH_CUE = 3715 };

static int s_cues, s_cue_answer, s_cuts, s_refreshes, s_last_frame, s_starts, s_wipe_closed, s_notice_closed, s_black;
static int s_black_at_start;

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
    (void)owner;
    return MOTECH_OK;
}

/* Only a sweep that leads to a page asks this, and the accept of the notice leads to none. */
void UI_SceneClear(int layer) {
    (void)layer;
}

static int s_fine_steps;

bool UI_SceneChanging(int layer) {
    (void)layer;
    Test_Check(false, "the wipe over the notice waits for no page");
    return true;
}

int UI_ScreenCut(int owner, UI_CutHow how) {
    Test_Check(owner == TITLE_OWNER_MATCH_WIPE && how == UI_CUT_SETTLED, "the wipe stands at once, with no opening of its own");
    ++s_cuts;
    s_last_frame = SWEPT(MatchWipe_Seconds());
    return MOTECH_OK;
}

int UI_ScreenRefresh(int owner) {
    Test_Check(owner == TITLE_OWNER_MATCH_WIPE, "only the wipe is redrawn");
    Test_Check(s_fine_steps || SWEPT(MatchWipe_Seconds()) == s_last_frame + 1,
               "the wipe shows every frame once and in order");
    s_last_frame = SWEPT(MatchWipe_Seconds());
    ++s_refreshes;
    return MOTECH_OK;
}

int UI_ScreenClose(int owner) {
    if (owner == TITLE_OWNER_MATCH_WIPE) {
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
    s_cues = s_cuts = s_refreshes = s_last_frame = s_starts = s_wipe_closed = s_notice_closed = s_black = s_black_at_start = 0;
    s_cue_answer = MOTECH_OK;
    g_gameSession.mode = MENU_MODE;
}

/** At every display rate the wipe follows the built frames alone and starts the match after the same count of them. */
static void wipe_at_every_rate(void) {
    enum { BUILT_HZ = 30 };
    const MwuiAction accept = {.kind = MWUI_ACT_ACTIVATE, .id = PAUSE_ROW_NOTICE_START};
    for (size_t r = 0; r < TEST_MATRIX_RATE_COUNT; ++r) {
        const unsigned hz = test_matrix_rates[r].hz;
        reset();
        Test_Check(G_PauseStartAction(&accept) == MOTECH_OK, "the notice is accepted");
        unsigned ticks = 0;
        for (unsigned draw = 0; s_starts == 0 && draw <= hz; ++draw) {
            while (s_starts == 0 && ticks < draw * BUILT_HZ / hz) {
                G_PauseStartTick(SWEEP_FRAME);
                ++ticks;
            }
            Test_Check(s_starts != 0 || SWEPT(MatchWipe_Seconds()) == (int)ticks, "a draw never moves the wipe");
        }
        Test_Check(s_starts == 1 && ticks == (unsigned)SWEEP_STEPS(MENU_SWEEP_MATCH), "the same built frames start the match");
        g_gameSession.mode = TRANSITION_MODE;
        G_PauseStartTick(SWEEP_FRAME);
    }
}

/** Stepped at any length, the match starts half a second after the screen turned black, give or take one step. */
static void black_hold_at_every_rate(void) {
    const MwuiAction accept = {.kind = MWUI_ACT_ACTIVATE, .id = PAUSE_ROW_NOTICE_START};
    s_fine_steps = 1; /* steps shorter than a built frame redraw one frame more than once */
    for (size_t r = 0; r < TEST_MATRIX_RATE_COUNT; ++r) {
        const unsigned hz = test_matrix_rates[r].hz;
        reset();
        Test_Check(G_PauseStartAction(&accept) == MOTECH_OK, "the notice is accepted");
        unsigned steps = 0, black = 0;
        while (s_starts == 0 && steps < 5u * hz) {
            black += MatchWipe_Picture() == MENU_SWEEP_SOLID ? 1u : 0u;
            G_PauseStartTick(1.0 / hz);
            ++steps;
        }
        Test_Check(s_starts == 1 && fabs((double)black / hz - 0.5) <= 1.0 / hz + 1e-6, "black for half a second");
        g_gameSession.mode = TRANSITION_MODE;
        G_PauseStartTick(SWEEP_FRAME);
    }
}

int main(void) {
    const MwuiAction accept = {.kind = MWUI_ACT_ACTIVATE, .id = PAUSE_ROW_NOTICE_START};
    const MwuiAction back = {.kind = MWUI_ACT_BACK};

    reset();
    Test_Check(G_PauseOpenMatchStart() == MOTECH_OK && s_cues == 0, "opening the notice makes no whoosh");
    G_PauseStartTick(SWEEP_FRAME);
    Test_Check(s_starts == 0 && s_refreshes == 0, "nothing runs before the accept");

    Test_Check(G_PauseStartAction(&accept) == MOTECH_OK, "the notice is accepted");
    Test_Check(s_cues == 1 && s_cuts == 1 && s_last_frame == 0, "the whoosh sounds and the wipe stands on its first frame");
    Test_Check(s_starts == 0 && s_notice_closed == 0, "the notice stays under the wipe and the match has not started");

    for (int frame = 1; frame < SWEEP_STEPS(MENU_SWEEP_MATCH); ++frame) {
        G_PauseStartTick(SWEEP_FRAME);
        Test_Check(s_last_frame == frame && s_starts == 0 && !G_PauseStartBlack(), "the wipe moves one frame a built frame");
        Test_Check(G_PauseStartAction(&accept) == MOTECH_OK && G_PauseStartAction(&back) == MOTECH_OK && s_cues == 1 &&
                       s_notice_closed == 0,
                   "a press during the wipe does nothing");
    }
    G_PauseStartTick(SWEEP_FRAME);
    Test_Check(s_starts == 1 && s_notice_closed == 1 && s_wipe_closed == 1, "the match starts after the last frame");
    Test_Check(s_black_at_start == 1, "the veil is black before the screens under it close");
    Test_Check(s_views_closed == 1 && s_setups_released == 1, "a match set up by hand lets its setup go once");
    Test_Check(G_PauseStartBlack(), "the screen is held black while the session is still on the menu");
    G_PauseStartTick(SWEEP_FRAME);
    Test_Check(s_starts == 1 && G_PauseStartBlack(), "the match starts once");

    g_gameSession.mode = TRANSITION_MODE;
    Test_Check(!G_PauseStartBlack(), "the match's own fade takes over when the session leaves the menu");
    G_PauseStartTick(SWEEP_FRAME);
    g_gameSession.mode = MENU_MODE;
    Test_Check(!G_PauseStartBlack(), "a later return to the menu is not held black");

    reset();
    s_cue_answer = MOTECH_ERR_CONTRACT;
    Test_Check(G_PauseStartAction(&accept) == MOTECH_OK && s_cuts == 1, "a run with no audio plugin wipes in silence");
    for (int step = 0; step < SWEEP_STEPS(MENU_SWEEP_MATCH); ++step) {
        G_PauseStartTick(SWEEP_FRAME);
    }
    Test_Check(s_starts == 1, "and starts the match");
    g_gameSession.mode = TRANSITION_MODE;
    G_PauseStartTick(SWEEP_FRAME);

    reset();
    s_cue_answer = MOTECH_ERR_NOT_FOUND;
    Test_Check(G_PauseStartAction(&accept) == MOTECH_ERR_NOT_FOUND && s_cuts == 0 && !MatchWipe_Active(),
               "a pack without the whoosh is refused and starts nothing");
    Test_Check(G_PauseStartAction(&back) == MOTECH_OK && s_notice_closed == 1, "back closes the notice");

    wipe_at_every_rate();
    black_hold_at_every_rate();

    /* The notice stands in the console of the setup pages, with the arena or the Gauntlet of the match in the lower bay. */
    s_match.selection = 0;
    Test_Check(G_PauseNoticeKind() == PAUSE_NOTICE_GAUNTLET, "a Gauntlet shows its glass");
    s_match.selection = 3;
    Test_Check(G_PauseNoticeKind() == PAUSE_NOTICE_ARENA, "a match shows its arena");
    s_match.selection = 0;
    g_gameSettings.controllerMode = 1;
    Test_Check(G_PauseNoticeKind() == PAUSE_NOTICE_TRIAL, "a trial keeps its fighter, whatever Create Match chose last");
    Menu_SetQuickmatchOptionsTransition(1);
    Test_Check(G_PauseNoticeKind() == PAUSE_NOTICE_BOX, "a Quickmatch has no setup page and shows the box");
    puts("match wipe: ok");
    return 0;
}
