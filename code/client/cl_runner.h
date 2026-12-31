/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The scenario runner's program side. Every program links cl_runner.c. Without a --runner option no scenario runs, no
 * match is asked for and the rig calls of the frame loop (cl_runner_rig.h) do nothing. The one pending match request of
 * the console commands lives in cl_runner_match.c (cl_runner_match.h).
 *
 *   monkeywars_runner --runner <scenario> [--runner-report <file.json>] [--runner-floors <file>] --rom <rom>
 *                     --user-dir <dir>      (run with SDL_VIDEODRIVER=offscreen for no window)
 *                     [--runner-speed <n>] [--runner-steps <words>] [--runner-bots|--runner-arena|--runner-characters|
 *                     --runner-loadouts|--runner-viewports <value>]     (cl_runner_script.h, cl_runner_catalog.h)
 *                     [--runner-vibration-pad <1-8|xbox|ps5|switch>]    (input/in_runner.h)
 *   monkeywars_runner --runner-list [slice|permutation|all] [word]   the scenario ids one a line, those holding word
 *   monkeywars_runner --runner-catalog              the demo and scenario catalog as JSON
 *   monkeywars_runner --runner-summary <dir>        every <scenario>.json report of dir as one table and summary.json
 *
 * A scenario run skips the intro, unlocks every character, arena and cheat option, presents unlocked with no cap and no
 * vsync, plays its script on scripted pads and ends the program with 0 only when the script passed and the measured FPS met
 * the floor policy. It opens no real gamepad and no seat vibrates, whatever the saved config says, unless
 * --runner-vibration-pad names the one virtual pad of a vibration test. */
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
/* Whether a scenario drives this run. */
bool RageRunner_Drives(void);
#ifdef __cplusplus
}
#endif
#endif
