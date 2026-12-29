/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The one match of this process. mode_bridge.c runs a mode of the menus, and mode_state.c answers what the game asks of
 * it. mode_roles.c and mode_score.c run a match type of the cartridge.
 */
#ifndef MODES_MODE_STATE_H
#define MODES_MODE_STATE_H

#include "modes/mode_host.h"

/** The match. It is zeroed during a match type of the cartridge. */
extern ModeHost g_mode_host;

/** The match of a match type of the cartridge. It has no mode during a mode of the menus and between two matches. */
extern ModeHost g_cartridge_host;

struct Shared_PlayerSettingsRecord;

/** Stops the game on a refusal of MoTech for a match type of the cartridge, which is a defect of this build. */
void Cartridge_Require(int status, const char *fact);

/** Gives the seat of a settings record, or MOTECH_GAME_SEAT_NONE for the record of a player outside a match. */
uint32_t Cartridge_SeatOf(const struct Shared_PlayerSettingsRecord *record);

/** Reads the teams from the records of the game, where people choose theirs after the start. */
void Cartridge_ReadTeams(void);

/** Copies the score of a seat, and those of the teams, into the records that the game reads. */
void Cartridge_ShowScore(uint32_t seat);

/** Forgets how the last match ended, as the next one starts. */
void Cartridge_ForgetEnd(void);

#endif
