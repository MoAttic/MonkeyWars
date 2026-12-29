/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The breathing of the press prompt and the idle wait before the demo. One count of seconds the game steps.
 */
#include <math.h>

#include "ui/menu_transition.h"
#include "ui/screens/title_state.h"

/** Taken off a time that is compared: far under any step, far over the rounding of a sum of steps. */
static const double k_rounding_seconds = 1e-6;

static double prompt_seconds;

void TitlePrompt_Reset(void) {
    prompt_seconds = 0.0;
}

void TitlePrompt_Step(double seconds) {
    prompt_seconds += seconds;
}

int TitlePrompt_Idle(void) {
    return prompt_seconds >= TITLE_ATTRACT_IDLE_SECONDS - k_rounding_seconds;
}

float TitlePrompt_Alpha(void) {
    /* Reduced to one turn in double, so the float cosine stays smooth however long the prompt has been up. */
    const double turn = 6.28318530717958647692;
    const double stands = fmax(prompt_seconds - menu_lag(), 0.0);
    const float angle = (float)fmod(stands * (turn / TITLE_PROMPT_PERIOD_SECONDS), turn);
    return (cosf(angle) * 100.0f + 150.0f) / 255.0f;
}
