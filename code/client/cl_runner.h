/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The scenario runner's program side. The runner variant of the game (ragewars_runner) links cl_runner.c, which also is
 * the frame loop's rig (shim/boot/frame_rig.h); every other program links cl_runner_off.c, whose calls do nothing.
 *
 *   ragewars_runner --runner <scenario> [--runner-report <file.json>] [--runner-floors <file>] --rom <rom>
 *                    --user-dir <dir> --offscreen --no-dialog
 *   ragewars_runner --runner-list [slice|permutation|all] [word]   the scenario ids, one a line, only those holding word
 *   ragewars_runner --runner-catalog                the demo and scenario catalog as JSON
 *   ragewars_runner --runner-summary <dir>          every <scenario>.json report of dir as one table and summary.json
 *
 * A scenario run skips the intro, unlocks every character, arena and cheat option, presents unlocked with no cap and no
 * vsync, plays its script on four pads and ends the program with 0 only when the script passed and the measured FPS met
 * the floor policy. */
#ifndef RAGE_RUNNER_H
#define RAGE_RUNNER_H

#ifdef __cplusplus
extern "C" {
#endif
/* Before the run line is parsed: takes the --runner options out of the arguments and adds the run's settings. Answers
 * -1 to go on starting the game, or the exit status of a command that needs no game (a list, the catalog, a summary). */
int RageRunner_Boot(int *argc, char ***argv);
/* After the game returned its status: the runner's own status when a scenario ran, else the game's. */
int RageRunner_Exit(int status);
#ifdef __cplusplus
}
#endif
#endif
