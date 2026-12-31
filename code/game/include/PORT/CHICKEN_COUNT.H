/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module How many chickens wander, in plain C types: the game (PORT/CHICKEN.H) and the scenario runner (code/client) read it.
 */
#ifndef PORT_CHICKEN_COUNT_H
#define PORT_CHICKEN_COUNT_H

enum { CHICKENS_MAX = 16 };

/** @return How many chickens are alive, 0 behind the menus. */
int Chickens_Alive(void);

/** @return How many of them have no other within a metre. */
int Chickens_Apart(void);

#endif
