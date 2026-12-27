/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The cheap checks of tools/ci/ci.sh come before the full build. This reads the script and runs
 * nothing of it. */
#include "test_check.h"

#include <string.h>

enum { LINE_BYTES = 1024 };
enum { STOP, LINT, GUARD, TIDY, BUILD, STEPS };

/** The step a line of the script is, or STEPS when it is none of them. */
static int step_of(const char *line) {
    if (strcmp(line, "set -eu") == 0)
        return STOP;
    if (strcmp(line, "sh tools/ci/format-check.sh --strict") == 0)
        return LINT;
    if (strncmp(line, "ctest ", strlen("ctest ")) == 0 &&
        strstr(line, "-R '^motech_guard$'") != nullptr)
        return GUARD;
    if (strncmp(line, "sh tools/ci/tidy-gate.sh ", strlen("sh tools/ci/tidy-gate.sh ")) == 0)
        return TIDY;
    if (strcmp(line, "cmake --build \"$build\" --parallel \"$JOBS\"") == 0)
        return BUILD;
    return STEPS;
}

/** Fills the first line number of each step, and leaves 0 for a step the script lacks. */
static void find_steps(FILE *script, int first[STEPS]) {
    char line[LINE_BYTES];
    for (int number = 1; fgets(line, sizeof line, script) != nullptr; number++) {
        char *end = strchr(line, '\n');
        if (end != nullptr)
            *end = '\0';
        const int step = step_of(line);
        if (step < STEPS && first[step] == 0)
            first[step] = number;
    }
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "the path of ci.sh is given");
    FILE *script = fopen(argv[1], "r");
    Test_Check(script != nullptr, "ci.sh opens");
    int first[STEPS] = {0};
    find_steps(script, first);
    Test_Check(fclose(script) == 0, "ci.sh closes");
    /* The first failure ends the script, so the order of the steps is the order of refusal. */
    for (int step = STOP + 1; step < STEPS; step++)
        Test_Check(first[step - 1] > 0 && first[step] > first[step - 1],
                   "ci.sh runs lint, guard and tidy first");
}
