/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The options notice before the first boot screen: a start that shows no boot never waits on it, a start that does waits for
 * a press made on the notice, and the menu names it gives are the captions of the options pages on the way there. */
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

/* Finds a word of the menus after the last one found, so the notice names them in the order the player opens them. */
static const char *expect_next(const char *from, const char *word) {
    const char *at = strstr(from, word);
    Test_Check(at != nullptr, word);
    return at + strlen(word);
}

static void the_words_follow_the_menus(void) {
    char all[512] = "";
    for (int i = 0; i < UI_BOOT_NOTICE_LINES; ++i) {
        const size_t used = strlen(all), length = strlen(UI_BOOT_NOTICE[i].text);
        Test_Check(used + length + 2 <= sizeof all, "the notice fits the buffer");
        for (const char *c = UI_BOOT_NOTICE[i].text; *c; ++c)
            Test_Check(*c == ' ' || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9'),
                       "a line holds only characters that stand as tall as a capital");
        memcpy(all + used, UI_BOOT_NOTICE[i].text, length);
        memcpy(all + used + length, "\n", 2);
    }
    const OptRow *game = link_row(PAGE_OPTIONS, PAGE_GAME);
    const OptRow *n64 = link_row(PAGE_GAME, OPT_PAGE_N64);
    const OptRow *reset = link_row(OPT_PAGE_N64, OPT_PAGE_N64_RESET);
    const char *at = expect_next(all, "ENABLED BY DEFAULT");
    at = expect_next(at, "OPEN OPTIONS THEN ");
    at = expect_next(at, game->caption.text);
    at = expect_next(at, Options_PageFind(PAGE_GAME)->tabs[n64->section]);
    at = expect_next(at, n64->caption.text);
    at = expect_next(at, reset->caption.text);
    (void)expect_next(at, "PRESS ANY BUTTON TO CONTINUE");
}

int main(void) {
    a_start_without_the_boot_never_waits();
    the_notice_waits_for_a_press_of_its_own();
    the_words_follow_the_menus();
    return 0;
}
