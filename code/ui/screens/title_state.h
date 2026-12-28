/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The ids, exits, whoosh sweep and prompt blink shared by the title screens and G_MenuTitleAction.
 */
#ifndef UI_SCREENS_TITLE_STATE_H
#define UI_SCREENS_TITLE_STATE_H

#include "ui/menu_motion.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Screen owners this slice registers. */
enum {
    TITLE_OWNER_BOOT = 0,
    TITLE_OWNER_BACKDROP = 2,
    TITLE_OWNER_MAIN = 3,
    TITLE_OWNER_NEW_GAME = 9, /* a loaded player of the trials: a new game or the one on the card */
    TITLE_OWNER_PRESS = 24,
    TITLE_OWNER_SIX = 27,
    TITLE_OWNER_PAIR = 33,
    TITLE_OWNER_MATCH_WIPE = 20037, /* the same sweep over the match start notice */
    TITLE_OWNER_UNPACK_WIPE = 20039 /* the same sweep over the held loading bar */
};

/** Node ids of the focusable rows of the title screens. */
enum {
    TITLE_ID_NONE = 0,
    TITLE_ID_LEGAL_CONTINUE = 100,
    TITLE_ID_PRESS = 200,
    TITLE_ID_MAIN_TRIALS = 300,
    TITLE_ID_MAIN_ARCADE = 301,
    TITLE_ID_MAIN_STATS = 302,
    TITLE_ID_MAIN_OPTIONS = 303,
    TITLE_ID_MAIN_QUIT = 304,
    TITLE_ID_NEW_GAME = 400,
    TITLE_ID_NEW_CONTINUE = 401,
    TITLE_ID_NEW_BACK = 402,
    TITLE_ID_SIX_FIRST = 500, /* six rows: TITLE_ID_SIX_FIRST to TITLE_ID_SIX_FIRST + 5, the last one is Back */
    TITLE_ID_PAIR_RESET = 600,
    TITLE_ID_PAIR_KEEP = 601
};

/** Where the whoosh sweep leaves to once it has covered the screen. */
typedef enum TitleExit {
    TITLE_EXIT_NONE = 0,
    TITLE_EXIT_TITLE,
    TITLE_EXIT_QUIT,
    TITLE_EXIT_BOOT /* from the held loading bar to the boot sequence */
} TitleExit;

/** The phase of the whoosh sweep. */
typedef enum TitleWhooshPhase {
    TITLE_WHOOSH_IDLE = 0,
    TITLE_WHOOSH_SWEEP,
    TITLE_WHOOSH_HOLD,
    TITLE_WHOOSH_DONE
} TitleWhooshPhase;

/* Page weights of the press page, then of the title backdrop. Each set fills the page, and both put the logo in one place. */
#define TITLE_LOGO_TOP 0.3f
#define TITLE_LOGO_HEIGHT 0.51f
#define TITLE_LOGO_TO_PROMPT 0.06f
#define TITLE_PROMPT_BOTTOM 0.13f
#define TITLE_BACKDROP_TOP 0.268f
#define TITLE_BACKDROP_HEIGHT 0.456f
#define TITLE_BACKDROP_BOTTOM 0.276f

/* The press prompt: how many times larger its words are than a menu row's, and its row in design units, grown to match. */
#define TITLE_PROMPT_LETTERS 1.3f
#define TITLE_PROMPT_W (136.0f * TITLE_PROMPT_LETTERS)
#define TITLE_PROMPT_H (15.0f * TITLE_PROMPT_LETTERS)

/** Game ticks of one breath of the press prompt: 73.1 frames of the original, the mean of 7 periods from frame 2156 to 2668. */
#define TITLE_PROMPT_PERIOD_TICKS (73.1 / 2.0)

/** Game ticks Press Any Button waits without a press before the demo starts: the cartridge's 20 seconds. */
enum { TITLE_ATTRACT_IDLE_TICKS = 20 * 30 };

/**
 * Starts the whoosh sweep toward an exit.
 * @param exit TITLE_EXIT_TITLE, TITLE_EXIT_QUIT or TITLE_EXIT_BOOT.
 * @return 1 when the sweep started, 0 when one is already running or the exit is TITLE_EXIT_NONE.
 */
int TitleWhoosh_Start(TitleExit exit);

/**
 * Stops the sweep and forgets the exit.
 */
void TitleWhoosh_Reset(void);

/**
 * Advances the sweep by a step of time.
 * @param seconds Length of the step.
 * @param sounding Non zero while the whoosh voice still sounds.
 * @return The exit to run now, or TITLE_EXIT_NONE while the sweep or the hold goes on.
 * @behavior The exit is due menu_sweep_seconds(MENU_SWEEP_MATCH) after the start, whatever the step length: the darkening
 *           and then the black hold. TITLE_EXIT_QUIT also waits for sounding to turn zero so closing the game does not cut
 *           the cue.
 */
TitleExit TitleWhoosh_Step(double seconds, int sounding);

/**
 * Puts a finished sweep back in its hold so the next step offers the exit again.
 * @behavior Does nothing unless the sweep is done. The back to title exit uses it when a mode change in flight refused the exit.
 */
void TitleWhoosh_Retry(void);

/**
 * The phase of the sweep.
 * @return One of TitleWhooshPhase.
 */
TitleWhooshPhase TitleWhoosh_Phase(void);

/**
 * The time the sweep stands at.
 * @return Seconds swept, menu_sweep_seconds(MENU_SWEEP_MATCH) or a little over once the sweep has ended.
 */
double TitleWhoosh_Seconds(void);

/**
 * The picture the sweep shows.
 * @return menu_sweep_picture of its time.
 */
int TitleWhoosh_Picture(void);

/**
 * Starts the sweep that covers the match start notice, on its first picture.
 */
void MatchWipe_Start(MenuSweep sweep);

/**
 * Whether the sweep over the notice runs.
 * @return 1 from MatchWipe_Start to the step that ends it.
 */
int MatchWipe_Active(void);

/**
 * Advances the sweep over the notice by a step of time.
 * @param seconds Length of the step.
 * @return 1 on the step that reaches menu_sweep_seconds of the sweep, which ends it, else 0.
 */
int MatchWipe_Step(double seconds);

/**
 * The time the cover of the notice stands at.
 * @return Seconds swept.
 */
double MatchWipe_Seconds(void);

/**
 * The picture the cover of the notice shows.
 * @return menu_sweep_picture of its sweep and time.
 */
int MatchWipe_Picture(void);

/**
 * Restarts the press prompt pulse at full peak opacity.
 */
void TitlePrompt_Reset(void);

/**
 * Advances the smooth press prompt cosine pulse one game tick.
 * @return 0 (continuous alpha modulation requires no layout rebuild).
 */
int TitlePrompt_Tick(void);

/**
 * Whether the prompt has ticked for the demo's whole idle wait since its last reset.
 * @return 1 once TITLE_ATTRACT_IDLE_TICKS ticks have passed, else 0.
 */
int TitlePrompt_Idle(void);

/**
 * Whether the press prompt is visible (always 1 under continuous smooth fade).
 * @return 1.
 */
int TitlePrompt_Shown(void);

/**
 * Current smooth press prompt opacity in [0.196, 0.980], the cartridge's cosine breathing
 * curve over TITLE_PROMPT_PERIOD_TICKS.
 * @return Opacity factor in [0.0, 1.0].
 */
float TitlePrompt_Alpha(void);

/**
 * Sets how far through the prompt tick up now TitlePrompt_Alpha reads. 1, the newest tick as it stands, until set.
 * @param phase 0 for the tick before to 1 for the newest tick, clamped, a value that is not a number counts as 0.
 */
void TitlePrompt_PhaseSet(double phase);

/**
 * Prepares the game state for a fresh main menu: clears seats, profiles and the cup category.
 * Defined by the game side in code/game/src/MENU/TITLE/MENU_TITLEACTION.c. Every path that opens the main menu calls it
 * first.
 */
void G_MenuTitleEnter(void);

/**
 * Runs one game tick of the title screens: steps the whoosh sweep, refreshes the main menu and runs the exit.
 * Defined in code/game/src/MENU/TITLE/MENU_TITLEACTION.c and called once a game tick by the frame loop.
 */
void G_MenuTitleTick(double seconds);

#ifdef __cplusplus
}
#endif

#endif
