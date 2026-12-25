/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "support.h"

int main(void) {
    Test_Spawn();
    Test_Warp();
    Test_Objects();
    Test_Determinism();
    puts("level objects and spawn: ok");
    return 0;
}
