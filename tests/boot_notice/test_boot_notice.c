/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The port notice of the boot: it shows while the session sets it, it says its two sentences on a line each and no more, and
 * the options pages lead to the reset. */
#include <string.h>

#include "test_check.h"
#include "ui/screens/options_rows.h"
#include "ui/ui_boot_notice.h"

enum { PAGE_OPTIONS = 20001, PAGE_GAME = 20005 };

static void the_notice_shows_while_it_is_set(void) {
    Test_Check(!UI_BootNoticeShown(), "a start shows no notice before the session asks for it");
    UI_BootNoticeSet(true);
    Test_Check(UI_BootNoticeShown(), "the notice is up");
    UI_BootNoticeSet(false);
    Test_Check(!UI_BootNoticeShown(), "the notice is down");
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
                                        "CONSULT THE OPTIONS TO ADJUST FOR A CLASSIC N64 EXPERIENCE."};
    Test_Check(count == (int)(sizeof words / sizeof words[0]), "two sentences and no prompt");
    for (int i = 0; i < count; ++i)
        Test_Check(strcmp(lines[i].text, words[i]) == 0, words[i]);
    Test_Check(strcmp(UI_BOOT_NOTICE, "This port adds enhancements in the spirit of the original game. "
                                      "Consult the options to adjust for a classic N64 experience.") == 0,
               "the words are those the owner chose");

    (void)link_row(PAGE_OPTIONS, PAGE_GAME);
    (void)link_row(PAGE_GAME, OPT_PAGE_N64_RESET);
}

int main(void) {
    the_notice_shows_while_it_is_set();
    the_words_stand_and_the_menus_lead_to_the_reset();
    return 0;
}
