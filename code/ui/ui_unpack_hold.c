/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file ui_unpack_hold.c
 * @brief The press prompt hold and dismiss after a start that extracted a ROM (ui_unpack_hold.h).
 */
#include "ui_unpack_hold.h"

#include "motech/status.h"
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

int UI_UnpackHoldTick(bool pressed, double seconds)
{
    if (g_phase == HOLD_OFF)
        return MOTECH_OK;
    if (g_phase == HOLD_STALE) {
        g_phase = HOLD_ON;
        return MOTECH_OK;
    }
    if (pressed)
        (void)motech_extract_screen_press(g_screen); /* false while it leaves already */
    const int status = motech_extract_screen_advance(g_screen, seconds);
    if (status == MOTECH_OK && g_screen->phase == MOTECH_EXTRACT_DISMISSED)
        hold_end();
    return status;
}
