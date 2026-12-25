/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Boundaries of the engine list, stream, sort, material and vector helpers. */
#include <stdio.h>

void Test_Lists(void);
void Test_Data(void);
void Test_Math(void);

int main(void) {
    Test_Lists();
    Test_Data();
    Test_Math();
    puts("engine lists and data edges: ok");
    return 0;
}
