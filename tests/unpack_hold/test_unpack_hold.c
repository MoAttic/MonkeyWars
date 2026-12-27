/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The start's hold after a ROM unpack:
   1. A warm start, which unpacked nothing, never holds: no bar, no screen, no cue, and a press changes nothing.
   2. A cold start holds the full bar for as long as no press arrives, and drops a press made before its first tick.
   3. A press opens the sweep over the held bar and sounds its cue once. The sweep darkens and then stands solid black
      for half a second, then the bar and the sweep come down and the boot sequence may run.
   4. A refused screen keeps the hold and a refused cue is reported while the sweep goes on. */
#include <assert.h>
#include <math.h>
#include <stdio.h>

#include "motech/status.h"
#include "ui/screens/title_state.h"
#include "ui_boot.h"
#include "ui_screen.h"
#include "ui_unpack_hold.h"

enum { SHOWN_MAX = 64 };

static bool bar_held;
static int bar_sets, cuts, closes, cues;
static int shown[SHOWN_MAX], shown_count;
static int cut_status, cue_status;

void UI_BootHoldSet(bool active) {
    bar_held = active;
    ++bar_sets;
}

int UI_ScreenCut(int owner, UI_CutHow how) {
    assert(owner == TITLE_OWNER_UNPACK_WIPE && how == UI_CUT_SETTLED);
    if (cut_status == MOTECH_OK) {
        ++cuts;
        assert(shown_count < SHOWN_MAX);
        shown[shown_count++] = (int)lround(TitleWhoosh_Seconds() * 60.0);
    }
    return cut_status;
}

int UI_ScreenRefresh(int owner) {
    assert(owner == TITLE_OWNER_UNPACK_WIPE && shown_count < SHOWN_MAX);
    shown[shown_count++] = (int)lround(TitleWhoosh_Seconds() * 60.0);
    return MOTECH_OK;
}

int UI_ScreenClose(int owner) {
    assert(owner == TITLE_OWNER_UNPACK_WIPE);
    ++closes;
    return MOTECH_OK;
}

static int cue(void) {
    ++cues;
    return cue_status;
}

static void reset(void) {
    bar_held = false;
    bar_sets = cuts = closes = cues = shown_count = 0;
    cut_status = cue_status = MOTECH_OK;
}

static int tick(bool pressed) {
    return UI_UnpackHoldTick(pressed, cue, 1.0 / 60.0);
}

/* Ticks until the hold ends and answers how many it took. */
static int run_out(void) {
    int ticks = 0;
    while (UI_UnpackHoldActive()) {
        const int status = tick(false);
        ++ticks;
        assert(status == MOTECH_OK && ticks < 1000);
    }
    return ticks;
}

static void warm_start_boots_at_once(void) {
    reset();
    UI_UnpackHoldArm(false);
    assert(!UI_UnpackHoldActive());
    assert(tick(true) == MOTECH_OK && tick(true) == MOTECH_OK);
    assert(bar_sets == 0 && cuts == 0 && closes == 0 && cues == 0 && !UI_UnpackHoldActive());
}

static void cold_start_holds_then_sweeps(void) {
    reset();
    UI_UnpackHoldArm(true);
    assert(UI_UnpackHoldActive() && bar_held);
    assert(tick(true) == MOTECH_OK && cuts == 0); /* pressed while the ROM unpacked */
    for (int i = 0; i < 600; ++i) {
        assert(tick(false) == MOTECH_OK);
    }
    assert(UI_UnpackHoldActive() && bar_held && cuts == 0 && cues == 0);

    assert(tick(true) == MOTECH_OK);
    assert(cuts == 1 && cues == 1 && bar_held && UI_UnpackHoldActive());
    /* A second press during the sweep neither restarts it nor sounds it again. */
    assert(tick(true) == MOTECH_OK && cuts == 1 && cues == 1);

    /* 11 built frames of darkening and half a second of black, on the 60 tick engine. The second press was a tick of it. */
    const int steps = (int)lround(menu_sweep_seconds(MENU_SWEEP_MATCH) * 60.0);
    assert(steps == 52 && run_out() == steps - 1);
    assert(shown_count == steps);
    for (int i = 0; i < steps; ++i) {
        assert(shown[i] == i);
    }
    assert(!bar_held && closes == 1 && cues == 1 && TitleWhoosh_Phase() == TITLE_WHOOSH_IDLE);
    assert(tick(true) == MOTECH_OK && closes == 1);
}

static void refusals_are_reported(void) {
    reset();
    UI_UnpackHoldArm(true);
    assert(tick(false) == MOTECH_OK);
    cut_status = MOTECH_ERR_NOT_FOUND;
    assert(tick(true) == MOTECH_ERR_NOT_FOUND);
    assert(UI_UnpackHoldActive() && bar_held && cues == 0 && TitleWhoosh_Phase() == TITLE_WHOOSH_IDLE);
    cut_status = MOTECH_OK;
    cue_status = MOTECH_ERR_FULL;
    assert(tick(true) == MOTECH_ERR_FULL && cuts == 1);
    (void)run_out();
    assert(!bar_held && closes == 1);
}

int main(void) {
    warm_start_boots_at_once();
    cold_start_holds_then_sweeps();
    refusals_are_reported();
    puts("unpack_hold: ok");
    return 0;
}
