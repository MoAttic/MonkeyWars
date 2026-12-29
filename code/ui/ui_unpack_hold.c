/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file ui_unpack_hold.c
 * @brief The press prompt hold and whoosh sweep after a start that unpacked a ROM (ui_unpack_hold.h).
 */
#include "ui_unpack_hold.h"

#include "motech/status.h"
#include "ui/screens/cover_screens.h"
#include "ui_boot.h"
#include "ui_screen.h"

/* STALE is the first tick. */
typedef enum { HOLD_OFF, HOLD_STALE, HOLD_WAIT, HOLD_SWEEP } HoldPhase;

static HoldPhase g_phase;

void UI_UnpackHoldArm(bool unpacked)
{
    if (!unpacked)
        return;
    g_phase = HOLD_STALE;
    UI_BootHoldSet(true);
}

bool UI_UnpackHoldActive(void)
{
    return g_phase != HOLD_OFF;
}

/**
 * Takes the dismiss press: the sweep's first frame opens over the held bar and its cue sounds.
 * @param cue plays the cue
 * @return MOTECH_OK or the status of the refused screen or cue
 */
static int hold_dismiss(UI_UnpackHoldCue cue)
{
    menu_sweep_reset(MENU_COVER_BOOT);
    (void)menu_sweep_start(MENU_COVER_BOOT, MENU_SWEEP_MATCH);
    const int cut = UI_ScreenCut(COVER_OWNER_BOOT, UI_CUT_SETTLED);
    if (cut != MOTECH_OK) {
        menu_sweep_reset(MENU_COVER_BOOT);
        return cut;
    }
    g_phase = HOLD_SWEEP;
    return cue();
}

/**
 * Ends the hold: the sweep and the bar come down and the boot sequence may run.
 * @return MOTECH_OK or the status of the refused screen close
 */
static int hold_end(void)
{
    g_phase = HOLD_OFF;
    UI_BootHoldSet(false);
    menu_sweep_reset(MENU_COVER_BOOT);
    return UI_ScreenClose(COVER_OWNER_BOOT);
}

int UI_UnpackHoldTick(bool pressed, UI_UnpackHoldCue cue, double seconds)
{
    switch (g_phase) {
    case HOLD_OFF:
        return MOTECH_OK;
    case HOLD_STALE:
        g_phase = HOLD_WAIT;
        return MOTECH_OK;
    case HOLD_WAIT:
        return pressed ? hold_dismiss(cue) : MOTECH_OK;
    case HOLD_SWEEP:
        break;
    }
    return menu_sweep_step(MENU_COVER_BOOT, seconds) == MENU_SWEEP_OVER ? hold_end() : MOTECH_OK;
}
