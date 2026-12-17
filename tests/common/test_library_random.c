/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "qcommon/com_math.h"
#include "../test_check.h"
int main(void) {
    Com_Random library = {.state = 1}, game = {.state = 123};
    const uint32_t expected[] = {41, 18467, 6334, 26500, 19169};
    for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); ++i)
        Test_Check(Com_LibraryRandomNext(&library) == expected[i], "original library recurrence");
    Test_Check(game.state == 123, "independent game stream");
    library.state = UINT32_MAX;
    Test_Check(Com_LibraryRandomNext(&library) == 35 && library.state == 0x235ac6,
               "original unsigned wrap state and15-bit result");
    library.state = 1;
    Test_Check(Com_LibraryRandomNext(&library) % 3 == 2 && library.state == 0x29e2c0,
               "original cold scene choice");
    return 0;
}
