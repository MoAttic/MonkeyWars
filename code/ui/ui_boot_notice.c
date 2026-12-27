/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file ui_boot_notice.c
 * @brief The words and the press of the options notice before the first boot screen (ui_boot_notice.h).
 */
#include "ui_boot_notice.h"

#include <ctype.h>
#include <string.h>

#include "ui_boot.h"

/* Appends the words of a text as lines, a new line after a full stop. False when they do not fit the array. */
static bool wrap(const char *text, float gap, UI_BootNoticeLine out[UI_BOOT_NOTICE_LINES_MAX], int *count)
{
    bool fresh = true;
    while (*text) {
        const size_t word = strcspn(text, " ");
        if (word >= sizeof out[0].text)
            return false;
        if (!fresh && strlen(out[*count - 1].text) + 1 + word >= sizeof out[0].text)
            fresh = true;
        if (fresh) {
            if (*count == UI_BOOT_NOTICE_LINES_MAX)
                return false;
            out[*count] = (UI_BootNoticeLine){.gap = gap};
            ++*count;
            gap = 0.8f;
        }
        char *line = out[*count - 1].text;
        size_t at = strlen(line);
        if (at)
            line[at++] = ' ';
        for (size_t i = 0; i < word; ++i)
            line[at++] = (char)toupper((unsigned char)text[i]);
        line[at] = '\0';
        fresh = word && text[word - 1] == '.';
        if (fresh)
            gap = 1.6f;
        text += word;
        text += strspn(text, " ");
    }
    return true;
}

int UI_BootNoticeLines(UI_BootNoticeLine out[UI_BOOT_NOTICE_LINES_MAX])
{
    int count = 0;
    if (!wrap(UI_BOOT_NOTICE, 0.0f, out, &count) || !wrap(UI_BOOT_NOTICE_PROMPT, 3.0f, out, &count))
        return 0;
    return count;
}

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
