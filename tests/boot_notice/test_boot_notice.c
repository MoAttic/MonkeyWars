/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The options notice before the first boot screen: a start that shows no boot never waits on it, a start that does waits for
 * a press made on the notice, its words wrap into capital lines, and the options pages lead to the
 * reset. */
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "test_check.h"
#include "ui/screens/options_rows.h"
#include "ui/ui_boot_notice.h"

enum { PAGE_OPTIONS = 20001, PAGE_GAME = 20005 };

static void a_start_without_the_boot_never_waits(void) {
    UI_BootNoticeArm(false);
    Test_Check(!UI_BootNoticeActive(), "a skipped intro or a run with no screen shows no notice");
    UI_BootNoticeTick(true);
    UI_BootNoticeTick(true);
    Test_Check(!UI_BootNoticeActive(), "a press opens no notice");
}

static void the_notice_waits_for_a_press_of_its_own(void) {
    UI_BootNoticeArm(true);
    Test_Check(UI_BootNoticeActive(), "the notice is up");
    UI_BootNoticeTick(true); /* pressed before the notice was seen */
    Test_Check(UI_BootNoticeActive(), "an older press is dropped");
    for (int i = 0; i < 6000; ++i)
        UI_BootNoticeTick(false);
    Test_Check(UI_BootNoticeActive(), "no time ends the notice");
    UI_BootNoticeTick(true);
    Test_Check(!UI_BootNoticeActive(), "a press ends it and the boot runs");
    UI_BootNoticeTick(true);
    Test_Check(!UI_BootNoticeActive(), "it does not come back");
}

/* The row of a page that opens another page. */
static const OptRow *link_row(int owner, int target) {
    const OptPage *page = Options_PageFind(owner);
    Test_Check(page != nullptr, "the options page exists");
    for (int i = 0; i < page->count; ++i)
        if (page->rows[i].kind == OPT_ROW_LINK && page->rows[i].target == target)
            return &page->rows[i];
    Test_Check(false, "the options page links the next one");
    return nullptr;
}

static void the_words_wrap_and_follow_the_menus(void) {
    UI_BootNoticeLine lines[UI_BOOT_NOTICE_LINES_MAX];
    const int count = UI_BootNoticeLines(lines);
    Test_Check(count >= 3, "the notice has its lines");
    char all[512] = "";
    for (int i = 0; i < count; ++i) {
        const size_t used = strlen(all), length = strlen(lines[i].text);
        Test_Check(length > 0 && length < sizeof lines[i].text && used + length + 2 <= sizeof all, "a line fits");
        for (const char *c = lines[i].text; *c; ++c)
            Test_Check(!(*c >= 'a' && *c <= 'z'), "a line is in capitals");
        if (i)
            all[used] = ' ';
        memcpy(all + strlen(all), lines[i].text, length + 1);
    }
    char expected[512];
    (void)snprintf(expected, sizeof expected, "%s %s", UI_BOOT_NOTICE, UI_BOOT_NOTICE_PROMPT);
    for (char *c = expected; *c; ++c)
        *c = (char)toupper((unsigned char)*c);
    Test_Check(!strcmp(all, expected), "no word is lost or added");

    (void)link_row(PAGE_OPTIONS, PAGE_GAME);
    (void)link_row(PAGE_GAME, OPT_PAGE_N64_RESET);
}

int main(void) {
    a_start_without_the_boot_never_waits();
    the_notice_waits_for_a_press_of_its_own();
    the_words_wrap_and_follow_the_menus();
    return 0;
}
