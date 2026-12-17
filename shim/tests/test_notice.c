/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The host's one line of news for the main menu: copy in, copy out, clear, truncate to the reader's room. */
#include "ui/n64c_notice.h"
#include "test_check.h"
#include <string.h>

int main(void)
{
    char line[160];
    Test_Check(n64c_notice_get(line, sizeof line) == 0 && line[0] == 0, "no notice at start");
    n64c_notice_set("NEWER RELEASE 1.0.1 AT HOST");
    Test_Check(n64c_notice_get(line, sizeof line) == strlen("NEWER RELEASE 1.0.1 AT HOST") &&
               !strcmp(line, "NEWER RELEASE 1.0.1 AT HOST"), "the line is kept");
    char small[8];
    Test_Check(n64c_notice_get(small, sizeof small) == 7 && !strcmp(small, "NEWER R"), "a small reader gets a cut, ended line");
    Test_Check(n64c_notice_get(NULL, 4) == 0 && n64c_notice_get(line, 0) == 0, "no room, no copy");
    n64c_notice_set("");
    Test_Check(n64c_notice_get(line, sizeof line) == 0, "an empty line clears it");
    n64c_notice_set("X");
    n64c_notice_set(NULL);
    Test_Check(n64c_notice_get(line, sizeof line) == 0, "NULL clears it");
    return 0;
}
