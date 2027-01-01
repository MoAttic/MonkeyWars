/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Runs one of the suites, named on the command line. */
#include <string.h>

#include "test_world.h"

int main(int argc, char **argv) {
    static const struct {
        const char *name;
        void (*run)(void);
    } suites[] = {{"capture", Test_Capture},
                  {"tag", Test_Tag},
                  {"tag_arena", Test_TagArena},
                  {"tag_wheel_rate", Test_TagWheelRate},
                  {"tag_flip_rate", Test_TagFlipRate},
                  {"team_bot", Test_TeamBot},
                  {"determinism", Test_Determinism}};
    for (size_t i = 0; argc == 2 && i < sizeof suites / sizeof suites[0]; ++i) {
        if (strcmp(argv[1], suites[i].name) == 0) {
            suites[i].run();
            (void)printf("game_ai_team_modes: %s holds\n", suites[i].name);
            return 0;
        }
    }
    (void)fprintf(stderr, "usage: %s <suite>\n", argv[0]);
    return 2;
}
