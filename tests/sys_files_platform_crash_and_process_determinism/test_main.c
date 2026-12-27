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
    if (argc == 5 && !strcmp(argv[2], "check")) {
        Harness_Check(argv[1], argv[3], argv[4]);
        return EXIT_SUCCESS;
    }
    for (size_t i = 0; argc == 5 && i < sizeof scenarios / sizeof *scenarios; ++i) {
        if (!strcmp(argv[1], scenarios[i].name) && !strcmp(argv[2], "run")) {
            Harness_Run(scenarios[i].name, scenarios[i].run,
                        (unsigned char)strtoul(argv[3], NULL, 0), argv[4]);
            return EXIT_SUCCESS;
        }
    }
    Test_Check(false,
               "usage: files|core|ticks|wake|crash run <byte> <file>, or check <file> <file>");
    return EXIT_FAILURE;
}
