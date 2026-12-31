/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module What the game asks of the running mode while it moves its players. See PORT/GAMEMODE_BRIDGE.H. The unit calls nothing
 * of the game, so every part of the game may ask.
 */
#include "modes/mode_state.h"

#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/GAMEMODE_BRIDGE.H"

ModeHost g_mode_host;

/**
 * Gives the match seat of a settings record.
 * @param record The record.
 * @return The seat, or nullptr while no mode runs.
 */
static const MoTechGameSeat *seat_of(const Shared_PlayerSettingsRecord *record) {
    return ModeHost_Runs(&g_mode_host) ? &g_mode_host.seats[record - g_gameSettings.playerSettings] : nullptr;
}

/**
 * Tells whether a player may be placed in the world.
 * @param player The player.
 * @return False while a mode refuses it.
 */
bool G_GameModeMayEnter(const SharedPlayer *player) {
    return seat_of(player->record) == nullptr ||
           ModeHost_MayEnter(&g_mode_host, (uint32_t)(player->record - g_gameSettings.playerSettings));
}

/**
 * Tells whether a player may start an attack.
 * @param player The player.
 * @return False while a mode binds it.
 */
bool G_GameModeMayAttack(const SharedPlayer *player) {
    const MoTechGameSeat *seat = seat_of(player->record);
    return seat == nullptr || (seat->flags & MOTECH_GAME_SEAT_RESTRICT_ATTACK) == 0;
}

/**
 * Tells whether a player may take weapons and ammunition from the ground.
 * @param player The player.
 * @return False while a mode binds it.
 */
bool G_GameModeMayTakeWeapons(const SharedPlayer *player) {
    const MoTechGameSeat *seat = seat_of(player->record);
    return seat == nullptr || (seat->flags & MOTECH_GAME_SEAT_RESTRICT_PICKUP) == 0;
}
