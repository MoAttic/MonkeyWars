/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Starts the walkthrough scenario and nothing else: a bot match on one arena, one camera, that
 * alternates Authentic and Dynamic light every second. It records nothing, the screen is recorded
 * from outside.
 *
 * Usage: walkthrough ARENA [GAME ARGUMENT...]
 *
 * Environment:
 *   MW_EXE        the game */
#include "host_run.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(int argc, char **argv) {
    static const char *const scenario[] = {"+set", "g_skipIntro", "1", "+set", "g_lightingCycle",
                                           "1",    "+demo",       "2", "1"};
    enum { SCENARIO = sizeof scenario / sizeof scenario[0] };
    if (argc < 2) {
        (void)fputs("walkthrough: usage: walkthrough ARENA [GAME ARGUMENT...]\n", stderr);
        return 2;
    }
    char *game = getenv("MW_EXE");
    if (game == nullptr || access(game, X_OK) != 0) {
        (void)fputs("walkthrough: MW_EXE is no program\n", stderr);
        return 2;
    }
    /* The program, its own arguments, the scenario, the arena and the end. */
    char **arguments = calloc((size_t)argc + SCENARIO + 1, sizeof *arguments);
    if (arguments == nullptr)
        return EXIT_FAILURE;
    int count = 0;
    arguments[count++] = game;
    for (int i = 2; i < argc; i++)
        arguments[count++] = argv[i];
    for (int i = 0; i < SCENARIO; i++)
        arguments[count++] = (char *)scenario[i];
    arguments[count] = argv[1];
    Host_Replace(arguments);
    free(arguments);
    (void)fprintf(stderr, "walkthrough: cannot run %s\n", game);
    return 127;
}
