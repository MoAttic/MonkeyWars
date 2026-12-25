/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Whose seat a player is, apart from who drives it. computerControlled says the bot AI drives the player, as it does every
 * bot and every player of the attract demo. In a one player runner scenario the bot AI also drives the human's own seat, so
 * no pad script plays it. That seat keeps the human's rules: trial lives, spawn and respawn, profile bonuses, HUD and view. */
#ifndef PORT_HUMAN_SEAT_H
#define PORT_HUMAN_SEAT_H

#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/VECTOR4F.H" /* struct SharedPlayer */
#include "PORT/RUNNER_MATCH.H"

/* 1 for a player of a human's seat, whoever drives it. */
static inline int Player_IsHumanSeat(const SharedPlayer *player) {
    return player->computerControlled == 0 || (Runner_BotPilot() && player->record->locked == 0);
}

#endif
