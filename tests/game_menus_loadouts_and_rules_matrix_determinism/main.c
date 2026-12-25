/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file main.c
 * @brief Runs the one area of the matrix the argument names.
 */
#include <string.h>

#include "harness.h"

int main(int argc, char **argv) {
    static const struct {
        const char *name;
        void (*run)(void);
    } areas[] = {{"rules", Rules_Run},
                 {"loadouts", Loadouts_Run},
                 {"bots", Bots_Run},
                 {"determinism", Determinism_Run}};

    Test_Check(argc == 2, "one area is named");
    for (size_t i = 0; i < sizeof areas / sizeof areas[0]; i++) {
        if (strcmp(argv[1], areas[i].name) == 0) {
            areas[i].run();
            return 0;
        }
    }
    Test_Check(false, "the area exists");
    return 1;
}
