/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "harness.h"

int main(void) {
    Test_Protection();
    Test_Lethal();
    Test_Hazards();
    Test_Determinism();
    Test_Teleport();
    return 0;
}
