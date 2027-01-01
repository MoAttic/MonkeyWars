/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file ui_unpack_hold.c
 * @brief The press prompt hold and dismiss sweep after a start that extracted a ROM (ui_unpack_hold.h).
 */
#include "ui_unpack_hold.h"

#include <stdio.h>

#include "input/in_runner.h"
#include "ui/menu_transition.h"
#include "ui/screens/cover_screens.h"
#include "ui_boot.h"
#include "ui_screen.h"

/* STALE is the first tick. */
typedef enum { HOLD_OFF, HOLD_STALE, HOLD_ON, HOLD_SWEEP, HOLD_EXIT } HoldPhase;

static HoldPhase g_phase;
static MoTechExtractScreen *g_screen;
static const struct SysBootFont *g_font;
/* The screen as it stood at the press: a dismissed screen lays out black alone, and the sweep darkens the picture. */
static MoTechExtractScreen g_shown;

/** Ends the hold, so the boot sequence may run. */
static void hold_end(void)
{
    if (g_phase == HOLD_SWEEP) {
        const int closed = UI_ScreenClose(COVER_OWNER_MATCH);
        if (closed != MOTECH_OK)
            (void)fprintf(stderr, "ui: the sweep off the extraction screen did not close: %s\n", motech_status_name(closed));
        menu_sweep_reset(MENU_COVER_MATCH);
    }
    g_phase = HOLD_OFF;
    g_screen = nullptr;
    UI_BootExtractSet(nullptr, nullptr);
}

/** Starts the sweep to black over the picture of the press. A sweep that cannot show ends the hold and says why. */
static void sweep_begin(const MoTechExtractScreen *shown)
{
    g_shown = *shown;
    UI_BootExtractSet(&g_shown, g_font);
    const int cut = UI_ScreenCut(COVER_OWNER_MATCH, UI_CUT_SETTLED);
    if (cut == MOTECH_OK && menu_sweep_start(MENU_COVER_MATCH, MENU_SWEEP_MATCH)) {
        g_phase = HOLD_SWEEP;
        return;
    }
    (void)fprintf(stderr, "ui: the extraction screen cannot sweep away: %s\n", motech_status_name(cut));
    hold_end();
}

void UI_UnpackHoldArm(MoTechExtractScreen *screen, const struct SysBootFont *font)
{
    /* An automatic run has nobody to press. */
    if (!screen || !font || IN_RunnerActive())
        return;
    g_screen = screen;
    g_font = font;
    g_phase = HOLD_STALE;
    UI_BootExtractSet(screen, font);
}

bool UI_UnpackHoldActive(void)
{
    return g_phase != HOLD_OFF;
}

bool UI_UnpackHoldTick(bool pressed, double seconds)
{
    if (g_phase == HOLD_STALE) {
        g_phase = HOLD_ON;
    } else if (g_phase == HOLD_ON && pressed) {
        const MoTechExtractScreen shown = *g_screen;
        const MoTechExtractPress press = motech_extract_screen_press(g_screen);
        if (press == MOTECH_EXTRACT_PRESS_CONTINUE)
            sweep_begin(&shown);
        else if (press == MOTECH_EXTRACT_PRESS_EXIT)
            g_phase = HOLD_EXIT;
    } else if (g_phase == HOLD_SWEEP && menu_sweep_step(MENU_COVER_MATCH, seconds) == MENU_SWEEP_OVER) {
        hold_end();
    }
    return g_phase == HOLD_EXIT;
}
