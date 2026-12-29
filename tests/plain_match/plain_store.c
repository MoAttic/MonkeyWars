/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A match of the cartridge, which counts for the record of every player, for tests that run one unit beside the player store. */
#include "PORT/PLAYER_STORE.H"

bool PlayerStore_KeepsRecord(int seat) {
    (void)seat;
    return true;
}

void PlayerStore_CountMatch(int winner) {
    (void)winner;
}
