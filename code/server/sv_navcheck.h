/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The navcheck command: loads each arena once and tests its navmesh with the route search
 * and the collision of the game. The body of a fighter goes along every link of the graph and
 * through every edge that two polygons share, routes are searched between the starts and the
 * pickups, and the waiting places of lifts and the polygons no bot gets to are looked at. Each
 * fault is a line. It ends the server, which then fails when there was a fault.
 */
#ifndef SV_NAVCHECK_H
#define SV_NAVCHECK_H

#include <stdbool.h>

#include "motech/console.h"
#include "motech/pack.h"

/**
 * Registers the command.
 *
 * @param console The console, which also starts the matches.
 * @param vfs The mounted packs.
 * @return MOTECH_OK, or the status of the console.
 */
[[nodiscard]] int Sv_NavCheckOpen(MoTechConsole *console, MoTechVfs *vfs);

/** Removes the command. */
void Sv_NavCheckClose(void);

/**
 * Tells whether a check runs, so that the loop waits for no clock.
 *
 * @return True while it runs.
 */
bool Sv_NavCheckRuns(void);

/**
 * Tells whether a check found a fault or did not get to its end.
 *
 * @return True for a failed check.
 */
bool Sv_NavCheckFailed(void);

/** Checks the arena in play after a tick, or asks for the next one. */
void Sv_NavCheckTick(void);

#endif
