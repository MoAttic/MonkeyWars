/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "test_check.h"
#include "test_harness.h"

#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv) {
    static const struct {
        const char *name;
        void (*run)(Run *run);
    } scenarios[] = {
        {"files", Scenario_Files}, {"core", Scenario_Core},   {"ticks", Scenario_Ticks},
        {"wake", Scenario_Wake},   {"crash", Scenario_Crash},
    };
    for (size_t i = 0; argc == 2 && i < sizeof scenarios / sizeof *scenarios; ++i) {
        if (!strcmp(argv[1], scenarios[i].name)) {
            Harness_Run(scenarios[i].name, scenarios[i].run);
            return EXIT_SUCCESS;
        }
    }
    Test_Check(false, "name one scenario: files, core, ticks, wake or crash");
    return EXIT_FAILURE;
}
