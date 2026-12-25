/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The mod list: which mods lie below <user>/mods and which one the next start mounts.
 *
 * Mounting is not done here. Pack_Mount (code/assets/pack_plugin.h) puts base and the active mod into the
 * MoTech virtual file system, where a mod file overrides the base file of the same pack path. This module only
 * lists the mod folders and keeps the choice the player makes in the options.
 */
#ifndef MONKEYWARS_MODS_H
#define MONKEYWARS_MODS_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Stores the chosen mod for the next start.
 * @param game The mod folder name, an empty string for none.
 * @return true when the choice was saved.
 */
typedef bool (*ModSave)(const char *game);

/**
 * Lists the mods below <user>/mods and selects the one that fs_game names.
 * A folder whose name is not a valid pack name, or whose mod.json is not a version 1.1 file, is reported on
 * stderr and left out of the list. An additive pack folder (assets/pack_additive.h) is no mod and is left out.
 * @param user The user directory.
 * @param fs_game The active mod folder name, empty or nullptr for none.
 * @param save Called on the main thread to store a choice, nullptr when choices cannot be saved.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for no user directory, MOTECH_ERR_NOT_FOUND when fs_game names a mod
 * that is not in the list and MOTECH_ERR_NOMEM or the status of the listing. The list is empty after a failure.
 */
int Mods_Open(const char *user, const char *fs_game, ModSave save);

/**
 * Drops the list and the pending choice.
 */
void Mods_Close(void);

/**
 * Counts the choices.
 * @return The number of choices, vanilla first, 0 before Mods_Open.
 */
int Mods_Count(void);

/**
 * Names a choice for the options page.
 * @param index A choice below Mods_Count.
 * @return The display name, nullptr for an index outside the list.
 */
const char *Mods_Name(int index);

/**
 * Returns the folder id of a choice ("" for vanilla).
 * @param index A choice below Mods_Count.
 * @return The mod id, nullptr for an index outside the list.
 */
const char *Mods_Id(int index);

/**
 * Gives the choice in force.
 * @return The index of the selected choice, 0 for vanilla.
 */
int Mods_Current(void);

/**
 * Saves a choice for the next start. The running game's mounts do not change.
 * @param index A choice below Mods_Count, ignored when it is out of range or already selected.
 */
void Mods_Select(int index);

/**
 * Tells whether a choice made by Mods_Select is still being saved.
 * @return true while the save has not finished.
 */
bool Mods_Saving(void);

/**
 * Makes the choice the mod that the setting names, without saving anything.
 * @param fs_game The mod folder name, an empty string or nullptr for vanilla.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND when no listed mod has that name, in which case the choice stays.
 */
int Mods_Follow(const char *fs_game);

#ifdef __cplusplus
}
#endif

#endif
