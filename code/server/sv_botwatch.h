/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The botwatch command: matches of bots on one arena, played as fast as the machine runs
 * them, with a line for each stall of a bot and a sum at the end. The sum also says how far all
 * fighters kept apart, how long bodies blocked each other and how many fighters fell. A line names
 * the place, the hops on it, the polygon of the navmesh, the two points of the graph with their link
 * and the off mesh link of the file. It reads the game and changes nothing in it.
 */
#ifndef SV_BOTWATCH_H
#define SV_BOTWATCH_H

#include <stdbool.h>

#include "motech/console.h"
#include "motech/pack.h"

/**
 * Registers the command.
 *
 * @param console The console, which also starts the matches.
 * @param vfs The mounted packs, for the navmesh of the arena.
 * @return MOTECH_OK, or the status of the console.
 */
[[nodiscard]] int Sv_BotWatchOpen(MoTechConsole *console, MoTechVfs *vfs);

/** Removes the command and frees what a watch holds. */
void Sv_BotWatchClose(void);

/**
 * Tells whether a watch runs, so that the loop waits for no clock.
 *
 * @return True while it runs.
 */
bool Sv_BotWatchRuns(void);

/**
 * Tells whether a watch ended because no match began.
 *
 * @return True for a failed watch.
 */
bool Sv_BotWatchFailed(void);

/** Looks at the bots after a tick. The end of the watch asks the server to end. */
void Sv_BotWatchTick(void);

#endif
