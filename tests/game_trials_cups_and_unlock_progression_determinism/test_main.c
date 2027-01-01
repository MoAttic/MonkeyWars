/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Runs one group of the trial, cup and unlock progression checks, named by the first argument. */
#include <string.h>

#include "progression_fixture.h"

int main(int argc, char **argv) {
    static const struct {
        const char *name;
        void (*run)(void);
    } groups[] = {{"progression", Test_Progression},
                  {"unlocks", Test_Unlocks},
                  {"persistence", Test_Persistence},
                  {"determinism", Test_Determinism},
                  {"hidden_modes", Test_HiddenModes}};
    Fixture_Start();
    for (size_t i = 0; argc == 2 && i < sizeof groups / sizeof groups[0]; i++) {
        if (strcmp(argv[1], groups[i].name) == 0) {
            groups[i].run();
            return 0;
        }
    }
    (void)fputs("usage: progression, unlocks, persistence, determinism or hidden_modes\n", stderr);
    return 1;
}
