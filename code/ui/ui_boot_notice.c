/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file ui_boot_notice.c
 * @brief The words of the port notice and whether it shows (ui_boot_notice.h).
 */
#include "ui_boot_notice.h"

#include <ctype.h>
#include <string.h>

/* Appends the words of a text as lines, a new line after a full stop. False when they do not fit the array. */
static bool wrap(const char *text, UI_BootNoticeLine out[UI_BOOT_NOTICE_LINES_MAX], int *count)
{
    bool fresh = true;
    float gap = 0.0f;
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
    return wrap(UI_BOOT_NOTICE, out, &count) ? count : 0;
}

static bool g_shown;

void UI_BootNoticeSet(bool active)
{
    g_shown = active;
}

bool UI_BootNoticeShown(void)
{
    return g_shown;
}
