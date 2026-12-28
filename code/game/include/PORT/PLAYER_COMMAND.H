/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PORT_PLAYER_COMMAND_H
#define PORT_PLAYER_COMMAND_H
/**
 * @module The input of a player as a MoTech move command. A human's pad and mouse, a bot's decisions, a remote machine and a
 * recording all reach the match through one command, so the match sees only what the command holds.
 *
 * A device that turns the view itself, such as a mouse, sends the angles it wants: the command then has its look bit set and
 * the step turns the view to them. Any other device sends its stick and the step eases the view after it.
 *
 * A new press and a new double tap travel as a toggle bit that flips, never as a set bit, so that a repeated command
 * presses nothing. The seat of a player keeps the toggles it wrote and applied last.
 */

#include <stdbool.h>

typedef struct MoTechMoveCmd MoTechMoveCmd;
struct SharedPlayer;

/** Forgets the toggles and commands of every seat. Each new match starts here. */
void Player_CommandReset(void);

/**
 * Notes the turn a device gives the view of a player. The next command read of the player holds the angles after it.
 *
 * @param player The player.
 * @param yaw Radians to the right.
 * @param pitch Radians up.
 */
void Player_CommandLook(const struct SharedPlayer *player, double yaw, double pitch);

/**
 * Takes the turn that the command applied last asks of the view. It answers once for each command.
 *
 * @param player The player.
 * @param yaw Receives the radians from the body's yaw to that of the command.
 * @param pitch Receives the radians from the player's pitch to that of the command.
 * @return True for a command with the look bit, false for one that leaves the view to the stick.
 */
bool Player_CommandTakeLook(const struct SharedPlayer *player, double *yaw, double *pitch);

/**
 * Turns two angles by a command with the look bit. The range of the view is left to the step.
 *
 * @param command The command. One without the look bit turns nothing.
 * @param yaw Radians, turned the short way to the yaw of the command.
 * @param pitch Radians, turned the short way to the pitch of the command.
 */
void Player_CommandTurn(const MoTechMoveCmd *command, float *yaw, float *pitch);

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
