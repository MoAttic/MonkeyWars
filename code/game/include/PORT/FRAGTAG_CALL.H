/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PORT_FRAGTAG_CALL_H
#define PORT_FRAGTAG_CALL_H
/**
 * @module The call a frag tag monkey gives on a jump or on the weapon button. The cartridge starts one each time, and a
 * monkey that jumps over and over at a ladder chirps without a break, so the port gives each player one call in two seconds.
 */
struct SharedPlayer;

/* Authored frames a player waits between two calls. */
enum { FRAGTAG_CALL_GAP_FRAMES = 60 };

/* Plays the call of the frag tag skin at the player, unless that player called less than FRAGTAG_CALL_GAP_FRAMES ago. */
void FragTag_Call(struct SharedPlayer *player);

/* Forgets the last call of every player. A round start does, as the authored frame count starts again there. */
void FragTag_CallsReset(void);

#endif
