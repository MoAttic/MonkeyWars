/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "harness.h"

int main(int argc, char **argv) {
    static const struct {
        const char *name;
        void (*run)(void);
    } suites[] = {
        {"props", Suite_Props},
        {"triggers", Suite_Triggers},
        {"events", Suite_Events},
        {"animation", Suite_Animation},
    };
    Test_Check(argc == 2, "one suite is named");
    for (size_t i = 0; i < sizeof suites / sizeof suites[0]; i++) {
        if (strcmp(argv[1], suites[i].name) == 0) {
            suites[i].run();
            printf("actor_world_determinism %s: ok\n", suites[i].name);
            return 0;
        }
    }
    Test_Check(false, "the suite exists");
    return 1;
}
