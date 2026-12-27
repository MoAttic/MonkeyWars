/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The options notice before the first boot screen: a start that shows no boot never waits on it, a start that does waits for
 * a press made on the notice, it says its two sentences on a line each, and the options pages lead to the reset. */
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

static void the_words_stand_and_the_menus_lead_to_the_reset(void) {
    UI_BootNoticeLine lines[UI_BOOT_NOTICE_LINES_MAX];
    const int count = UI_BootNoticeLines(lines);
    static const char *const words[] = {"THIS PORT ADDS ENHANCEMENTS IN THE SPIRIT OF THE ORIGINAL GAME.",
                                        "CONSULT THE OPTIONS TO ADJUST FOR A CLASSIC N64 EXPERIENCE.",
                                        "PRESS ANY BUTTON TO CONTINUE"};
    Test_Check(count == (int)(sizeof words / sizeof words[0]), "two sentences and the prompt");
    for (int i = 0; i < count; ++i)
        Test_Check(strcmp(lines[i].text, words[i]) == 0, words[i]);
    Test_Check(strcmp(UI_BOOT_NOTICE, "This port adds enhancements in the spirit of the original game. "
                                      "Consult the options to adjust for a classic N64 experience.") == 0,
               "the words are those the owner chose");

    (void)link_row(PAGE_OPTIONS, PAGE_GAME);
    (void)link_row(PAGE_GAME, OPT_PAGE_N64_RESET);
}

int main(void) {
    a_start_without_the_boot_never_waits();
    the_notice_waits_for_a_press_of_its_own();
    the_words_stand_and_the_menus_lead_to_the_reset();
    return 0;
}
