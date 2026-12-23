/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The whoosh sweep that covers the main menu before it leaves to the title or the desktop, the title fade and the
 *         press prompt blink. Plain counters, no screens and no clock: the game tick steps them.
 */
#include "ui/screens/title_state.h"

#include <math.h>

static TitleWhooshPhase phase = TITLE_WHOOSH_IDLE;
static TitleExit target = TITLE_EXIT_NONE;
static int frame;

/**
 * Starts the whoosh sweep toward an exit.
 * @param exit TITLE_EXIT_TITLE or TITLE_EXIT_QUIT.
 * @return 1 when the sweep started, 0 when one is already running or the exit is TITLE_EXIT_NONE.
 */
int TitleWhoosh_Start(TitleExit exit) {
    if (exit != TITLE_EXIT_TITLE && exit != TITLE_EXIT_QUIT) {
        return 0;
    }
    if (phase != TITLE_WHOOSH_IDLE) {
        return 0;
    }
    phase = TITLE_WHOOSH_SWEEP;
    target = exit;
    frame = 0;
    return 1;
}

/**
 * Stops the sweep and forgets the exit.
 */
void TitleWhoosh_Reset(void) {
    phase = TITLE_WHOOSH_IDLE;
    target = TITLE_EXIT_NONE;
    frame = 0;
}

/**
 * Advances the sweep one game tick.
 * @param sounding Non zero while the whoosh voice still sounds.
 * @return The exit to run now, or TITLE_EXIT_NONE while the sweep or the hold goes on.
 */
TitleExit TitleWhoosh_Step(int sounding) {
    if (phase == TITLE_WHOOSH_IDLE || phase == TITLE_WHOOSH_DONE) {
        return TITLE_EXIT_NONE;
    }
    if (phase == TITLE_WHOOSH_SWEEP) {
        if (frame < TITLE_WHOOSH_LAST_FRAME) {
            ++frame;
        }
        if (frame < TITLE_WHOOSH_LAST_FRAME) {
            return TITLE_EXIT_NONE;
        }
        phase = TITLE_WHOOSH_HOLD;
    }
    if (target == TITLE_EXIT_QUIT && sounding) {
        return TITLE_EXIT_NONE;
    }
    phase = TITLE_WHOOSH_DONE;
    return target;
}

/**
 * Puts a finished sweep back in its hold so the next step offers the exit again.
 */
void TitleWhoosh_Retry(void) {
    if (phase == TITLE_WHOOSH_DONE) {
        phase = TITLE_WHOOSH_HOLD;
    }
}

/**
 * The phase of the sweep.
 * @return One of TitleWhooshPhase.
 */
TitleWhooshPhase TitleWhoosh_Phase(void) {
    return phase;
}

/**
 * The frame the screen shows.
 * @return 0 to TITLE_WHOOSH_LAST_FRAME.
 */
int TitleWhoosh_Frame(void) {
    return frame;
}

static TitleFadePhase fade_phase = TITLE_FADE_IDLE;
static int fade_ticks;

/**
 * Starts a title fade.
 * @param direction TITLE_FADE_OUT (from idle only) or TITLE_FADE_IN (from idle, which starts whole, or from covered).
 * @return 1 when the fade started, 0 when one is already running or the direction is neither.
 */
int TitleFade_Start(TitleFadePhase direction) {
    if (direction == TITLE_FADE_OUT && fade_phase == TITLE_FADE_IDLE) {
        fade_phase = TITLE_FADE_OUT;
        fade_ticks = 0;
        return 1;
    }
    if (direction == TITLE_FADE_IN && (fade_phase == TITLE_FADE_IDLE || fade_phase == TITLE_FADE_COVERED)) {
        fade_phase = TITLE_FADE_IN;
        fade_ticks = 0;
        return 1;
    }
    return 0;
}

/**
 * Advances the fade one game tick.
 * @return 1 on the tick a fade out reaches the whole cover, 0 on every other tick.
 */
int TitleFade_Step(void) {
    if (fade_phase == TITLE_FADE_OUT) {
        if (++fade_ticks >= TITLE_FADE_TICKS) {
            fade_phase = TITLE_FADE_COVERED;
            return 1;
        }
    } else if (fade_phase == TITLE_FADE_IN) {
        if (++fade_ticks >= TITLE_FADE_TICKS) {
            fade_phase = TITLE_FADE_IDLE;
            fade_ticks = 0;
        }
    }
    return 0;
}

/**
 * The cover level to give UI_SceneFade.
 * @return 0 clear to 1 whole.
 */
float TitleFade_Level(void) {
    switch (fade_phase) {
    case TITLE_FADE_OUT:
        return (float)fade_ticks / (float)TITLE_FADE_TICKS;
    case TITLE_FADE_COVERED:
        return 1.0f;
    case TITLE_FADE_IN:
        return 1.0f - (float)fade_ticks / (float)TITLE_FADE_TICKS;
    default:
        return 0.0f;
    }
}

/**
 * The phase of the fade.
 * @return One of TitleFadePhase.
 */
TitleFadePhase TitleFade_Phase(void) {
    return fade_phase;
}

/**
 * Stops the fade and clears the cover.
 */
void TitleFade_Reset(void) {
    fade_phase = TITLE_FADE_IDLE;
    fade_ticks = 0;
}

static int prompt_ticks;
static double prompt_phase = 1.0;

/**
 * Sets how far through the prompt tick up now the next TitlePrompt_Alpha reads, so a render between two built frames
 * breathes the prompt smoothly at its authored speed.
 * @param phase 0 for the tick before to 1 for the newest tick, clamped, a value that is not a number counts as 0.
 */
void TitlePrompt_PhaseSet(double phase) {
    if (!(phase > 0.0))
        phase = 0.0;
    else if (phase > 1.0)
        phase = 1.0;
    prompt_phase = phase;
}

/**
 * Restarts the press prompt pulse at full peak opacity.
 */
void TitlePrompt_Reset(void) {
    prompt_ticks = 0;
}

/**
 * Whether the press prompt is shown (always 1; opacity pulses continuously).
 * @return 1.
 */
int TitlePrompt_Shown(void) {
    return 1;
}

/**
 * Current smooth press prompt opacity matching the cartridge's cosine breathing curve:
 * alpha = (cosf(phase_ms * 0.005f) * 100.0f + 150.0f) / 255.0f, one tick a built cartridge frame of two 60 Hz retraces
 * (~1.26 s period).
 * @return Opacity factor in [0.196, 0.980].
 */
float TitlePrompt_Alpha(void) {
    const double smooth_ticks = prompt_ticks > 0 ? (double)prompt_ticks - 1.0 + prompt_phase : 0.0;
    const float phase_rad = (float)(smooth_ticks * (0.005 * (2000.0 / 60.0)));
    const float alpha = (cosf(phase_rad) * 100.0f + 150.0f) / 255.0f;
    if (alpha < 0.0f)
        return 0.0f;
    if (alpha > 1.0f)
        return 1.0f;
    return alpha;
}

/**
 * Advances the smooth press prompt cosine pulse one game tick.
 * @return 0 (no binary tree swap needed).
 */
int TitlePrompt_Tick(void) {
    ++prompt_ticks;
    return 0;
}
