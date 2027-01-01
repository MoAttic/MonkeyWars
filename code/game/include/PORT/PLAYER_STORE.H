/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Where the progress of a player goes. The game writes a player nowhere else.
 *
 * Turok: Rage Wars keeps the record of a player on the Controller Pak the player came from. A match counts for that record when
 * its arena and its match type are those of the cartridge and the player fights with a fighter and weapons of the cartridge.
 * A bot of a pack changes nothing about that.
 *
 * Everything else goes to the save file of MonkeyWars, <user>/saves/<pak>.<identity>.save.json: a match on a pack arena, with a
 * pack fighter, with a pack weapon or in a mode of the menus, a Trials run, and the whole record of a player while a mod that
 * changes the rules is active. Such a mod starts from a copy of the record on the pak.
 *
 * The identity is a number in the record on the pak (ui/screens/pak_card.h), so the file follows its player through a rename, and a
 * new player in the place of a deleted one starts with none of it. Nothing deletes the file of a deleted player.
 */
#ifndef PORT_PLAYER_STORE_H
#define PORT_PLAYER_STORE_H

#include <stdbool.h>
#include <stdint.h>

#include "motech/fs.h"
#include "trials/player_save.h"

struct Shared_PlayerSettingsRecord;

/**
 * Says where the save files are. The boot calls it once.
 * @param folder The folder of the saves, <user>/saves.
 * @param fs The file seam, which outlives the game.
 */
void PlayerStore_Open(const char *folder, const MoTechFs *fs);

/** Lets go of every save file. What was not written is lost. */
void PlayerStore_Close(void);

/**
 * Seats a player of a Controller Pak in a profile, with the record of the game or mod that is played.
 * @param player The profile, below IN_PLAYERS.
 * @param slot The controller whose pak it is.
 * @param place The place of the player on the pak.
 * @return MOTECH_OK, or the error of the pak or of the save file, which leaves the profile with no player.
 */
int PlayerStore_Load(int player, int slot, int place);

/**
 * Takes the players of paks out of their profiles when the packs changed to another game or mod, so no record goes to the store
 * of another one. Call it after each remount.
 */
void PlayerStore_GameChanged(void);

/**
 * Tells whether a profile holds a player of a Controller Pak. A player made for the visit and a guest have no store.
 * @param seat The profile, below IN_PLAYERS.
 * @return True for a player with a store.
 */
bool PlayerStore_Has(int seat);

/**
 * Tells whether the match counts for the record of a player.
 * @param seat The settings record of the player, below IN_PLAYERS.
 * @return False for a match whose arena, match type, fighter or weapons are not those of the cartridge, and for another number.
 */
bool PlayerStore_KeepsRecord(int seat);

/**
 * Writes the progress of a player to its store: the record of a match that counts for it, else the save file.
 * @param seat The profile, below IN_PLAYERS, which holds a player with a store.
 * @return MOTECH_OK, or the refusal of the pak or of the file.
 */
int PlayerStore_Write(int seat);

/**
 * Finds the save file of a player, which opens when the player is another one than before.
 * @param seat The profile, below IN_PLAYERS.
 * @return The save, in memory alone for a player with no store, or nullptr for one that cannot be used, with its reason on stderr.
 */
PlayerSave *PlayerStore_Save(int seat);

/**
 * Counts a finished match for each pack that gave a player the arena, the fighter or a weapon.
 * @param save The save of the player.
 * @param record The settings record of the player.
 * @param level The level number of the arena.
 * @param won The player won.
 * @return The first refusal, or MOTECH_OK.
 */
int PlayerStore_CountPacks(PlayerSave *save, const struct Shared_PlayerSettingsRecord *record, int32_t level, bool won);

/**
 * Counts the finished match in the save file of each human with a store whose record it does not count for.
 * @param winner The settings record of the winner, or -1 for none.
 */
void PlayerStore_CountMatch(int winner);

#endif
