/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The ids and the press prompt shared by the title screens and G_MenuTitleAction.
 */
#ifndef UI_SCREENS_TITLE_STATE_H
#define UI_SCREENS_TITLE_STATE_H

#ifdef __cplusplus
extern "C" {
#endif

/** Screen owners this slice registers. */
enum {
    TITLE_OWNER_BOOT = 0,
    TITLE_OWNER_BACKDROP = 2,
    TITLE_OWNER_MAIN = 3,
    TITLE_OWNER_NEW_GAME = 9, /* the loaded players of a Trial: a new game or run, or the one that is kept */
    TITLE_OWNER_PRESS = 24,
    TITLE_OWNER_PAIR = 33,
    TITLE_OWNER_SUPPORT = 20056 /* the support screen of the third start (support_state.h) */
};

/** Node ids of the focusable rows of the title screens. */
enum {
    TITLE_ID_NONE = 0,
    TITLE_ID_LEGAL_CONTINUE = 100,
    TITLE_ID_PRESS = 200,
    TITLE_ID_MAIN_TRIALS = 300,
    TITLE_ID_MAIN_ARCADE = 301,
    TITLE_ID_MAIN_HONORS = 302,
    TITLE_ID_MAIN_OPTIONS = 303,
    TITLE_ID_MAIN_QUIT = 304,
    TITLE_ID_NEW_GAME = 400,
    TITLE_ID_NEW_CONTINUE = 401,
    TITLE_ID_NEW_BACK = 402,
    TITLE_ID_PAIR_RESET = 600,
    TITLE_ID_PAIR_KEEP = 601
};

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

/** One breath of the press prompt: 73.1 frames of the original, the mean of 7 periods from frame 2156 to 2668. */
#define TITLE_PROMPT_PERIOD_SECONDS (73.1 / 60.0)

/** How long Press Any Button waits without a press before the demo starts, as on the cartridge. */
#define TITLE_ATTRACT_IDLE_SECONDS (20.0)

/**
 * Restarts the press prompt at its full opacity, and its idle wait.
 */
void TitlePrompt_Reset(void);

/**
 * Moves the press prompt by a time.
 * @param seconds Length of the step.
 */
void TitlePrompt_Step(double seconds);

/**
 * Whether the prompt has stood for the demo's whole idle wait since its last reset.
 * @return 1 once TITLE_ATTRACT_IDLE_SECONDS have passed, else 0.
 */
int TitlePrompt_Idle(void);

/**
 * Opacity of the press prompt for the render drawn now, menu_lag behind the newest step: the cartridge's cosine breathing curve,
 * cos * 100 + 150 of 255, over TITLE_PROMPT_PERIOD_SECONDS.
 * @return Opacity factor in [0.196, 0.980].
 */
float TitlePrompt_Alpha(void);

/**
 * Prepares the game state for a fresh main menu: clears seats, profiles and the cup category.
 * Defined by the game side in code/game/src/MENU/TITLE/MENU_TITLEACTION.c. Every path that opens the main menu calls it
 * first.
 */
void G_MenuTitleEnter(void);

/**
 * Moves the title screens by a time: the sweep over the main menu and its exit, the landing of the legal page and the press prompt.
 * Defined in code/game/src/MENU/TITLE/MENU_TITLEACTION.c and called once an engine tick by the frame loop.
 * @param seconds Length of the step.
 */
void G_MenuTitleTick(double seconds);

#ifdef __cplusplus
}
#endif

#endif
