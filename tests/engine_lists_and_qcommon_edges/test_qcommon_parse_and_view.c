/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Hostile inputs and boundaries of the pure qcommon units. */
#include <stdio.h>

void Test_Json(void);
void Test_Match(void);
void Test_View(void);

int main(void) {
    Test_Json();
    Test_Match();
    Test_View();
    puts("qcommon parse and view edges: ok");
    return 0;
}
