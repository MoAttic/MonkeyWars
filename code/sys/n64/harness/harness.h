/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The scenario harness's program side. The harness variant of the game (ragewars_harness) links harness.c, which also is
 * the frame loop's rig (shim/boot/frame_rig.h); every other program links harness_off.c, whose calls do nothing.
 *
 *   ragewars_harness --harness <scenario> [--harness-report <file.json>] [--harness-floors <file>] --rom <rom>
 *                    --user-dir <dir> --offscreen --no-dialog
 *                    [--harness-audio-wav <file.wav>]   the mixer's exact 16-bit stereo output, no playback device
 *   ragewars_harness --harness-list [slice|permutation|all] [word]   the scenario ids, one a line, only those holding word
 *   ragewars_harness --harness-catalog                the demo and scenario catalog as JSON
 *   ragewars_harness --harness-summary <dir>          every <scenario>.json report of dir as one table and summary.json
 *
 * A scenario run skips the intro, unlocks every character, arena and cheat option, presents unlocked with no cap and no
 * vsync, plays its script on four pads and ends the program with 0 only when the script passed and the measured FPS met
 * the floor policy. */
#ifndef RAGE_HARNESS_H
#define RAGE_HARNESS_H

#ifdef __cplusplus
extern "C" {
#endif
/* Before the run line is parsed: takes the --harness options out of the arguments and adds the run's settings. Answers
 * -1 to go on starting the game, or the exit status of a command that needs no game (a list, the catalog, a summary). */
int RageHarness_Boot(int *argc, char ***argv);
/* After the game returned its status: the harness's own status when a scenario ran, else the game's. */
int RageHarness_Exit(int status);
#ifdef __cplusplus
}
#endif
#endif
