/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file ui_unpack_hold.c
 * @brief The press prompt hold and whoosh sweep after a start that unpacked a ROM (ui_unpack_hold.h).
 */
#include "ui_unpack_hold.h"

#include "motech/status.h"
#include "ui/screens/title_state.h"
#include "ui_boot.h"
#include "ui_screen.h"

/* STALE is the first tick, COVERED keeps the solid last frame on screen for one frame of the sweep. */
typedef enum { HOLD_OFF, HOLD_STALE, HOLD_WAIT, HOLD_SWEEP, HOLD_COVERED } HoldPhase;

static HoldPhase g_phase;
static int g_ticks;

void UI_UnpackHoldArm(bool unpacked)
{
    if (!unpacked)
        return;
    g_phase = HOLD_STALE;
    g_ticks = 0;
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
    TitleWhoosh_Reset();
    (void)TitleWhoosh_Start(TITLE_EXIT_BOOT);
    const int cut = UI_ScreenCut(TITLE_OWNER_UNPACK_WIPE, UI_CUT_SETTLED);
    if (cut != MOTECH_OK) {
        TitleWhoosh_Reset();
        return cut;
    }
    g_phase = HOLD_SWEEP;
    g_ticks = 0;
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
    TitleWhoosh_Reset();
    return UI_ScreenClose(TITLE_OWNER_UNPACK_WIPE);
}

int UI_UnpackHoldTick(bool pressed, UI_UnpackHoldCue cue)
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
    case HOLD_COVERED:
        break;
    }
    if (++g_ticks < UI_UNPACK_HOLD_TICKS_PER_FRAME)
        return MOTECH_OK;
    g_ticks = 0;
    if (g_phase == HOLD_COVERED)
        return hold_end();
    if (TitleWhoosh_Step(0) == TITLE_EXIT_BOOT)
        g_phase = HOLD_COVERED;
    return UI_ScreenRefresh(TITLE_OWNER_UNPACK_WIPE);
}
