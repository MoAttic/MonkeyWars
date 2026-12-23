/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The ids, exits, whoosh sweep, fade and prompt blink shared by the title screens and G_MenuTitleAction.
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
    TITLE_OWNER_SCROLL = 9,
    TITLE_OWNER_PRESS = 24,
    TITLE_OWNER_SIX = 27,
    TITLE_OWNER_PAIR = 33
};

/** Node ids of the focusable rows of the title screens. */
enum {
    TITLE_ID_NONE = 0,
    TITLE_ID_LEGAL_CONTINUE = 100,
    TITLE_ID_PRESS = 200,
    TITLE_ID_MAIN_TRIALS = 300,
    TITLE_ID_MAIN_ARCADE,
    TITLE_ID_MAIN_STATS,
    TITLE_ID_MAIN_OPTIONS,
    TITLE_ID_MAIN_QUIT,
    TITLE_ID_SCROLL_CHEATS = 400,
    TITLE_ID_SCROLL_SETTINGS,
    TITLE_ID_SCROLL_BACK,
    TITLE_ID_SIX_FIRST = 500, /* six rows: TITLE_ID_SIX_FIRST to TITLE_ID_SIX_FIRST + 5, the last one is Back */
    TITLE_ID_PAIR_RESET = 600,
    TITLE_ID_PAIR_KEEP
};

/** Where the whoosh sweep leaves to once it has covered the main menu. */
typedef enum TitleExit {
    TITLE_EXIT_NONE = 0,
    TITLE_EXIT_TITLE,
    TITLE_EXIT_QUIT
} TitleExit;

/** The phase of the whoosh sweep. */
typedef enum TitleWhooshPhase {
    TITLE_WHOOSH_IDLE = 0,
    TITLE_WHOOSH_SWEEP,
    TITLE_WHOOSH_HOLD,
    TITLE_WHOOSH_DONE
} TitleWhooshPhase;

/** Frames of the sweep: frame 0 to TITLE_WHOOSH_LAST_FRAME, twelve in all matching WHOOSH_FRAMES. */
enum { TITLE_WHOOSH_LAST_FRAME = 11 };

/** The phase of the title fade. */
typedef enum TitleFadePhase {
    TITLE_FADE_IDLE = 0, /* no cover: the scene shows as it is */
    TITLE_FADE_OUT,      /* the cover grows from clear to whole */
    TITLE_FADE_COVERED,  /* the cover is whole and holds until a fade in starts */
    TITLE_FADE_IN        /* the cover shrinks from whole to clear */
} TitleFadePhase;

/** Game ticks a fade takes from one end to the other, and the ticks the press prompt shows and hides for. */
enum { TITLE_FADE_TICKS = 15, TITLE_PROMPT_SHOWN_TICKS = 30, TITLE_PROMPT_HIDDEN_TICKS = 15 };

/** The cue the sweep sounds. */
enum { TITLE_WHOOSH_CUE = 3715 };

/**
 * Starts the whoosh sweep toward an exit.
 * @param exit TITLE_EXIT_TITLE or TITLE_EXIT_QUIT.
 * @return 1 when the sweep started, 0 when one is already running or the exit is TITLE_EXIT_NONE.
 */
int TitleWhoosh_Start(TitleExit exit);

/**
 * Stops the sweep and forgets the exit.
 */
void TitleWhoosh_Reset(void);

/**
 * Advances the sweep one game tick.
 * @param sounding Non zero while the whoosh voice still sounds.
 * @return The exit to run now, or TITLE_EXIT_NONE while the sweep or the hold goes on.
 * @behavior One frame a tick whatever the picture rate. TITLE_EXIT_TITLE runs when the sweep ends. TITLE_EXIT_QUIT waits
 *           for sounding to turn zero so closing the game does not cut the cue.
 */
TitleExit TitleWhoosh_Step(int sounding);

/**
 * Puts a finished sweep back in its hold so the next step offers the exit again.
 * @behavior Does nothing unless the sweep is done. The title fade uses it when a mode change in flight refused the exit.
 */
void TitleWhoosh_Retry(void);

/**
 * The phase of the sweep.
 * @return One of TitleWhooshPhase.
 */
TitleWhooshPhase TitleWhoosh_Phase(void);

/**
 * The frame the screen shows.
 * @return 0 to TITLE_WHOOSH_LAST_FRAME, TITLE_WHOOSH_LAST_FRAME in the hold.
 */
int TitleWhoosh_Frame(void);

/**
 * Starts a title fade.
 * @param direction TITLE_FADE_OUT (from idle only) or TITLE_FADE_IN (from idle, which starts whole, or from covered).
 * @return 1 when the fade started, 0 when one is already running or the direction is neither.
 */
int TitleFade_Start(TitleFadePhase direction);

/**
 * Advances the fade one game tick.
 * @return 1 on the tick a fade out reaches the whole cover, 0 on every other tick.
 */
int TitleFade_Step(void);

/**
 * The cover level to give UI_SceneFade.
 * @return 0 clear to 1 whole.
 */
float TitleFade_Level(void);

/**
 * The phase of the fade.
 * @return One of TitleFadePhase.
 */
TitleFadePhase TitleFade_Phase(void);

/**
 * Stops the fade and clears the cover.
 */
void TitleFade_Reset(void);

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
 * Whether the press prompt is visible (always 1 under continuous smooth fade).
 * @return 1.
 */
int TitlePrompt_Shown(void);

/**
 * Current smooth press prompt opacity in [0.196, 0.980], matching the cartridge's
 * cosf(phase_ms * 0.005f) * 100 + 150 breathing curve.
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
void G_MenuTitleTick(void);

#ifdef __cplusplus
}
#endif

#endif
