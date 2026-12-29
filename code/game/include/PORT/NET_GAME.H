/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PORT_NET_GAME_H
#define PORT_NET_GAME_H
/**
 * @module The network match of the full game. The program opens it once and hands the service to the net_ commands.
 */
#include <stdbool.h>

#include "motech/console.h"

struct NetService;

/**
 * Creates the network play of the game.
 * @param console Console that prints what happens in a match.
 * @param step_hz Ticks the engine runs in one second (sim_hz). A match steps once a tick, so every machine of a match
 * needs the same number, and the host refuses another.
 * @return The service for the net_ commands, or NULL without memory.
 */
[[nodiscard]] struct NetService *Net_GameOpen(MoTechConsole *console, int step_hz);

/** Tells whether the running match is one over the network. */
[[nodiscard]] bool Net_GameInMatch(void);

/** Leaves the match and frees the network play. */
void Net_GameClose(void);

/**
 * Runs the network of one engine tick. On a host it also runs the game tick, between the commands and the
 * snapshot of the step.
 * @param fixed_dt Length of the tick in seconds.
 * @return True when it ran the game tick, false when the caller runs it.
 */
[[nodiscard]] bool Net_GameTick(double fixed_dt);

#endif
