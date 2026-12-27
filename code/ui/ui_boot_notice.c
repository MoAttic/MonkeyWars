/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file ui_boot_notice.c
 * @brief The words and the press of the options notice before the first boot screen (ui_boot_notice.h).
 */
#include "ui_boot_notice.h"

#include "ui_boot.h"

/* The menu names are the captions of the options pages (screens/options_rows.c). The lines hold letters and digits alone: the
 * prompt font keeps every glyph at the top of its cell, so a comma or a period would hang at the top of the line. */
const UI_BootNoticeLine UI_BOOT_NOTICE[UI_BOOT_NOTICE_LINES] = {
    {"ENHANCED OPTIONS IN THE SPIRIT OF THE GAME", false, 0.0f},
    {"ARE ENABLED BY DEFAULT", false, 0.8f},
    {"IF YOU PREFER THE CLASSIC EXPERIENCE", false, 2.0f},
    {"OPEN OPTIONS THEN GAME THEN GENERAL THEN N64 OPTIONS", true, 0.8f},
    {"AND CHOOSE RESET ALL TO N64", true, 0.8f},
    {"PRESS ANY BUTTON TO CONTINUE", true, 3.0f},
};

/* STALE is the first tick. */
typedef enum { NOTICE_OFF, NOTICE_STALE, NOTICE_WAIT } NoticePhase;

static NoticePhase g_phase;

void UI_BootNoticeArm(bool show)
{
    if (!show)
        return;
    g_phase = NOTICE_STALE;
    UI_BootNoticeSet(true);
}

bool UI_BootNoticeActive(void)
{
    return g_phase != NOTICE_OFF;
}

void UI_BootNoticeTick(bool pressed)
{
    if (g_phase == NOTICE_STALE) {
        g_phase = NOTICE_WAIT;
    } else if (g_phase == NOTICE_WAIT && pressed) {
        g_phase = NOTICE_OFF;
        UI_BootNoticeSet(false);
    }
}
