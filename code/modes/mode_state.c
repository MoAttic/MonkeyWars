/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module What the game asks of the running mode while it moves its players. See PORT/GAMEMODE_BRIDGE.H. The unit calls nothing
 * of the game, so every part of the game may ask.
 */
#include "modes/mode_state.h"
#include "modes/mode_arrow.h"

#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/GAMEMODE_BRIDGE.H"

ModeHost g_mode_host;

/**
 * The weapons of a mode that chooses them, from the first step up. A seat past the last step keeps the last weapon. The numbers
 * are weapon ids: Warhammer, Mag 60, Tek Crossbow, Shotgun, Assault Rifle, Razor Wind, Freeze Gun, Plasma Rifle, Minigun,
 * Grenade Launcher, Napalm Gel, Scorpion and Cerebral Bore.
 */
static const int k_weapon_steps[] = {0, 3, 2, 4, 5, 1, 8, 7, 6, 10, 12, 11, 18};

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

/**
 * Tells whether an item on the ground is the picture of an object that the mode itself hands out.
 * @param model The model id of the item.
 * @return True for the arrow of Golden Arrow.
 */
bool G_GameModeOwnsItem(int model) {
    return ModeHost_Runs(&g_mode_host) && (g_mode_host.match.mode->traits & MOTECH_GAME_TRAIT_CARRY) != 0 &&
           model == MODE_ARROW_MODEL;
}

/**
 * Gives the weapon a mode chose for a player.
 * @param record The settings record of the player.
 * @return The weapon id, or -1 when the player chooses.
 */
int G_GameModeWeapon(const Shared_PlayerSettingsRecord *record) {
    const MoTechGameSeat *seat = seat_of(record);
    if (seat == nullptr || (g_mode_host.match.mode->traits & MOTECH_GAME_TRAIT_LOADOUT_TIERS) == 0) {
        return -1;
    }
    constexpr uint32_t last = sizeof k_weapon_steps / sizeof k_weapon_steps[0] - 1;
    return k_weapon_steps[seat->tier < last ? seat->tier : last];
}
