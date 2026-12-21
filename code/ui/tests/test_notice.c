/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The host's one line of news for the main menu: copy in, copy out, clear, truncate to the reader's room. */
#include "ui/notice.h"
#include "tests/test_check.h"
#include <string.h>

int main(void)
{
    char line[160];
    Test_Check(notice_get(line, sizeof line) == 0 && line[0] == 0, "no notice at start");
    notice_set("NEWER RELEASE 1.0.1 AT HOST");
    Test_Check(notice_get(line, sizeof line) == strlen("NEWER RELEASE 1.0.1 AT HOST") &&
               !strcmp(line, "NEWER RELEASE 1.0.1 AT HOST"), "the line is kept");
    char small[8];
    Test_Check(notice_get(small, sizeof small) == 7 && !strcmp(small, "NEWER R"), "a small reader gets a cut, ended line");
    Test_Check(notice_get(NULL, 4) == 0 && notice_get(line, 0) == 0, "no room, no copy");
    notice_set("");
    Test_Check(notice_get(line, sizeof line) == 0, "an empty line clears it");
    notice_set("X");
    notice_set(NULL);
    Test_Check(notice_get(line, sizeof line) == 0, "NULL clears it");
    return 0;
}
