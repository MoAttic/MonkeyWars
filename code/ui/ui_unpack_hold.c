/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file ui_unpack_hold.c
 * @brief The press prompt hold and dismiss after a start that extracted a ROM (ui_unpack_hold.h).
 */
#include "ui_unpack_hold.h"

#include "ui_boot.h"

/* STALE is the first tick. */
typedef enum { HOLD_OFF, HOLD_STALE, HOLD_ON } HoldPhase;

static HoldPhase g_phase;
static MoTechExtractScreen *g_screen;

/** Ends the hold, so the boot sequence may run. */
static void hold_end(void)
{
    g_phase = HOLD_OFF;
    g_screen = nullptr;
    UI_BootExtractSet(nullptr, nullptr);
}

void UI_UnpackHoldArm(MoTechExtractScreen *screen, const struct SysBootFont *font)
{
    if (!screen || !font)
        return;
    g_screen = screen;
    g_phase = HOLD_STALE;
    UI_BootExtractSet(screen, font);
}

bool UI_UnpackHoldActive(void)
{
    return g_phase != HOLD_OFF;
}

void UI_UnpackHoldTick(bool pressed)
{
    if (g_phase == HOLD_STALE)
        g_phase = HOLD_ON;
    else if (g_phase == HOLD_ON && pressed && motech_extract_screen_press(g_screen))
        hold_end();
}
