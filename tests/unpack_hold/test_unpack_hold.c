/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The start's hold after a ROM unpack:
   1. A warm start, which unpacked nothing, never holds: no bar, no screen, no cue, and a press changes nothing.
   2. A cold start holds the full bar for as long as no press arrives, and drops a press made before its first tick.
   3. A press opens the sweep over the held bar and sounds its cue once. The frames 0 to 12 show in turn, one every two
      ticks, the solid last one stands for a frame, then the bar and the sweep come down and the boot sequence may run.
   4. A refused screen keeps the hold and a refused cue is reported while the sweep goes on. */
#include <assert.h>
#include <stdio.h>

#include "motech/status.h"
#include "ui/screens/title_state.h"
#include "ui_boot.h"
#include "ui_screen.h"
#include "ui_unpack_hold.h"

enum { SHOWN_MAX = 32 };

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
        shown[shown_count++] = TitleWhoosh_Frame();
    }
    return cut_status;
}

int UI_ScreenRefresh(int owner) {
    assert(owner == TITLE_OWNER_UNPACK_WIPE && shown_count < SHOWN_MAX);
    shown[shown_count++] = TitleWhoosh_Frame();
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
    return UI_UnpackHoldTick(pressed, cue);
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

    const int frames = menu_sweep_last(MENU_SWEEP_MATCH) + 1;
    assert(run_out() == frames * UI_UNPACK_HOLD_TICKS_PER_FRAME - 1);
    assert(shown_count == frames);
    for (int i = 0; i < frames; ++i) {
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
