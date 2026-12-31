/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Where the game meets the modes of code/modes. During a match type of the cartridge every call answers as if no mode
 * was there.
 */
#ifndef PORT_GAMEMODE_BRIDGE_H
#define PORT_GAMEMODE_BRIDGE_H

#include <stdbool.h>

struct SharedPlayer;
struct CPlayerPool_t;

/**
 * Starts the match counters and the match of a mode or of a match type of the cartridge. Every match start calls it once the
 * seats are filled. A mode gives each seat its team. A match that cannot start stops the game with the reason.
 * @param kind g_currentResultMode.kind.
 */
void G_GameModeStart(int kind);

/**
 * Runs the match of a mode for one frame in place of the limits of the cartridge.
 * @param world The players of the match.
 * @return True when a mode decides the match, so the limits of the cartridge do not count.
 */
bool G_GameModeFrame(struct CPlayerPool_t *world);

/**
 * Tells whether a player may be placed in the world.
 * @param player The player.
 * @return False only while a mode keeps the player out or already has it standing.
 */
bool G_GameModeMayEnter(const struct SharedPlayer *player);

/** Tells whether a player may start an attack. A mode may bind a player. */
bool G_GameModeMayAttack(const struct SharedPlayer *player);

/** Tells whether a player may take weapons and ammunition from the ground. A mode may forbid it. */
bool G_GameModeMayTakeWeapons(const struct SharedPlayer *player);

#endif
