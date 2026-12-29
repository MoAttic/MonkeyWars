/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The cartridge clock: which built frames are authored frames, and where a picture stands between two of them.
 * It adds up the time of the ticks, so it holds at any tick length.
 */
#include <math.h>

#include "COMMON/FIXED_STEP.H"
#include "PORT/GAME_LOOP.H"

/* A sum of equal ticks can round to just short of a period, and a nanosecond covers that. */
static const double k_slack = 1e-9;

static bool s_due = true;
static bool s_pending; /* an authored period ended and no built frame has taken it */
static double s_seconds; /* tick time into the authored period */
static double s_tickSeconds; /* length of the last tick */

bool Game_AuthoredFrameDue(void) {
    return s_due;
}

void Game_AuthoredFrameNote(bool due) {
    s_due = due;
}

void Game_AuthoredClockReset(void) {
    s_due = true;
    s_pending = false;
    s_seconds = 0.0;
    s_tickSeconds = 0.0;
}

void Game_AuthoredClockAdvance(double dt) {
    s_tickSeconds = dt;
    s_seconds += dt;
    if (s_seconds >= GAME_AUTHORED_SECONDS - k_slack) {
        /* A tick longer than a period owes one frame, not a run of them. */
        s_seconds = fmod(s_seconds - GAME_AUTHORED_SECONDS, GAME_AUTHORED_SECONDS);
        s_pending = true;
    }
}

bool Game_AuthoredClockTake(void) {
    const bool pending = s_pending;
    s_pending = false;
    return pending;
}

double Game_AuthoredPhase(double alpha) {
    if (!(alpha > 0.0)) {
        alpha = 0.0;
    } else if (alpha > 1.0) {
        alpha = 1.0;
    }
    /* The menus step on the build, so a period that ended before its build holds the picture at its end. */
    if (s_pending) {
        return 1.0;
    }
    const double phase = s_seconds / GAME_AUTHORED_SECONDS + alpha * (s_tickSeconds / GAME_AUTHORED_SECONDS);
    return phase > 1.0 ? 1.0 : phase < 0.0 ? 0.0 : phase;
}

double Game_AuthoredPassed(double alpha) {
    const double share = alpha > 0.0 ? fmin(alpha, 1.0) : 0.0;
    /* The clock counts an authored frame once that frame is built, so on the build itself it is one behind the time. */
    const double now = s_seconds / GAME_AUTHORED_SECONDS + (s_due ? 1.0 : 0.0);
    return fmin(fmax(now - (1.0 - share) * (s_tickSeconds / GAME_AUTHORED_SECONDS), 0.0), 2.0);
}
