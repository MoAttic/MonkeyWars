/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PORT_PLAYER_COMMAND_H
#define PORT_PLAYER_COMMAND_H
/**
 * @module The input of a player as a MoTech move command. A human's pad and a bot's decisions both reach the match through
 * one command, so the match sees only what the command holds, apart from the look turn of the mouse.
 *
 * A new press and a new double tap travel as a toggle bit that flips, never as a set bit, so that a repeated command
 * presses nothing. The seat of a player keeps the toggles it wrote and applied last.
 */

typedef struct MoTechMoveCmd MoTechMoveCmd;
struct SharedPlayer;

/** Forgets the toggles and commands of every seat. Each new match starts here. */
void Player_CommandReset(void);

/**
 * Builds the command of a player's input fields. Call it once for each step of input: each call flips the toggle of every
 * press and double tap the fields hold.
 *
 * @param player The player read. A bot also gives its request to fire.
 * @param out The command.
 */
void Player_CommandRead(const struct SharedPlayer *player, MoTechMoveCmd *out);

/**
 * Writes a player's input fields back from a command. A toggle that differs from the one applied last is a press.
 *
 * @param player The player written.
 * @param command The command.
 */
void Player_CommandApply(struct SharedPlayer *player, const MoTechMoveCmd *command);

/**
 * Passes the input fields of this step through a command, and keeps the command as the last one of the seat.
 *
 * @param player The player.
 */
void Player_CommandPass(struct SharedPlayer *player);

/**
 * Stands a bot's last command in for a step on which it does not think: buttons, axes and held fire stay, and nothing is
 * pressed.
 *
 * @param player A computer player.
 */
void Player_CommandRepeat(struct SharedPlayer *player);

#endif
