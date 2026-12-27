/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The whoosh sweep that covers the main menu before it leaves to the title or the desktop, or the held loading
 *         bar before the boot sequence, and the press prompt blink. Plain counters, no screens and no clock: the game tick steps them.
 */
#include "ui/screens/title_state.h"

#include <math.h>
#include <stdint.h>

static TitleWhooshPhase phase = TITLE_WHOOSH_IDLE;
static TitleExit target = TITLE_EXIT_NONE;
static double elapsed;

/**
 * Starts the whoosh sweep toward an exit.
 * @param exit TITLE_EXIT_TITLE, TITLE_EXIT_QUIT or TITLE_EXIT_BOOT.
 * @return 1 when the sweep started, 0 when one is already running or the exit is TITLE_EXIT_NONE.
 */
int TitleWhoosh_Start(TitleExit exit) {
    if (exit != TITLE_EXIT_TITLE && exit != TITLE_EXIT_QUIT && exit != TITLE_EXIT_BOOT) {
        return 0;
    }
    if (phase != TITLE_WHOOSH_IDLE) {
        return 0;
    }
    phase = TITLE_WHOOSH_SWEEP;
    target = exit;
    elapsed = 0.0;
    return 1;
}

/**
 * Stops the sweep and forgets the exit.
 */
void TitleWhoosh_Reset(void) {
    phase = TITLE_WHOOSH_IDLE;
    target = TITLE_EXIT_NONE;
    elapsed = 0.0;
}

/**
 * Advances the sweep by a step of time.
 * @param seconds Length of the step.
 * @param sounding Non zero while the whoosh voice still sounds.
 * @return The exit to run now, or TITLE_EXIT_NONE while the sweep or the hold goes on.
 */
TitleExit TitleWhoosh_Step(double seconds, int sounding) {
    if (phase == TITLE_WHOOSH_IDLE || phase == TITLE_WHOOSH_DONE) {
        return TITLE_EXIT_NONE;
    }
    if (phase == TITLE_WHOOSH_SWEEP) {
        elapsed += seconds;
        if (!menu_sweep_done(MENU_SWEEP_MATCH, elapsed)) {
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
 * The time the sweep stands at.
 * @return Seconds swept, menu_sweep_seconds(MENU_SWEEP_MATCH) or a little over once the sweep has ended.
 */
double TitleWhoosh_Seconds(void) {
    return elapsed;
}

/**
 * The picture the sweep shows.
 * @return menu_sweep_picture of its time.
 */
int TitleWhoosh_Picture(void) {
    return menu_sweep_picture(MENU_SWEEP_MATCH, elapsed);
}

static int wipe_active;
static double wipe_elapsed;
static MenuSweep wipe_sweep;

/**
 * Starts the sweep over the match start notice.
 */
void MatchWipe_Start(MenuSweep sweep) {
    wipe_sweep = sweep;
    wipe_active = 1;
    wipe_elapsed = 0.0;
}

/**
 * Whether the sweep over the notice runs.
 * @return 1 while it runs.
 */
int MatchWipe_Active(void) {
    return wipe_active;
}

/**
 * Advances the sweep over the notice by a step of time.
 * @param seconds Length of the step.
 * @return 1 on the step that ends it.
 */
int MatchWipe_Step(double seconds) {
    if (!wipe_active) {
        return 0;
    }
    wipe_elapsed += seconds;
    if (!menu_sweep_done(wipe_sweep, wipe_elapsed)) {
        return 0;
    }
    wipe_active = 0;
    return 1;
}

/**
 * The time the cover of the notice stands at.
 * @return Seconds swept, menu_sweep_seconds of its sweep or a little over once it has ended.
 */
double MatchWipe_Seconds(void) {
    return wipe_elapsed;
}

/**
 * The picture the cover of the notice shows.
 * @return menu_sweep_picture of its sweep and time.
 */
int MatchWipe_Picture(void) {
    return menu_sweep_picture(wipe_sweep, wipe_elapsed);
}

/* Wide enough that a prompt left up at any tick rate never overflows. */
static uint64_t prompt_ticks;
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
 * Whether the prompt has ticked for the demo's whole idle wait since its last reset.
 * @return 1 once it has, else 0.
 */
int TitlePrompt_Idle(void) {
    return prompt_ticks >= TITLE_ATTRACT_IDLE_TICKS;
}

/**
 * Whether the press prompt is shown (always 1; opacity pulses continuously).
 * @return 1.
 */
int TitlePrompt_Shown(void) {
    return 1;
}

/**
 * Current smooth press prompt opacity on the cartridge's cosine breathing curve, cos * 100 + 150 of 255, one tick a built
 * cartridge frame of two 60 Hz retraces. Its period is TITLE_PROMPT_PERIOD_TICKS, as the original's footage runs.
 * @return Opacity factor in [0.196, 0.980].
 */
float TitlePrompt_Alpha(void) {
    const double smooth_ticks = prompt_ticks > 0 ? (double)prompt_ticks - 1.0 + prompt_phase : 0.0;
    /* Reduced to one turn in double, so the float cosine stays smooth however long the prompt has been up. */
    const double turn = 6.28318530717958647692;
    const float phase_rad = (float)fmod(smooth_ticks * (turn / TITLE_PROMPT_PERIOD_TICKS), turn);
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
