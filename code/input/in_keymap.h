/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The bridge between config.cfg binds and the MoTech input map.
 *
 * A bind is `bind <key> "<statement>; <statement>"`. A statement is "+p<n>_<target>" for one player,
 * "+<target>" for the gamepad of every player, or "+menu_<target>". Keys are the MoTech key names.
 * The map is rebuilt from the binds by IN_KeymapApply, so config.cfg is the only store.
 */
#ifndef IN_KEYMAP_H
#define IN_KEYMAP_H

#include "in_map.h"
#include "motech/config.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Builds the scancode table from the MoTech key names.
 * @return MOTECH_OK, or MOTECH_ERR_CONTRACT when MoTech refuses a key name the plugin needs.
 */
int IN_KeymapInit(void);

/**
 * Looks up the MoTech key code of an SDL scancode.
 * @param scancode An SDL_Scancode value.
 * @return The MoTech keyboard code, or 0 for a key the config cannot name.
 */
uint32_t IN_KeymapKeyCode(int scancode);

/**
 * Looks up the MoTech key code of an SDL mouse button.
 * @param button SDL mouse button number, 1 for the left button.
 * @return The MoTech mouse code, or 0 for a button the config cannot name.
 */
uint32_t IN_KeymapMouseCode(int button);

/**
 * Counts the key names the config can bind.
 * @return The number of names IN_KeymapName returns.
 */
size_t IN_KeymapNameCount(void);

/**
 * Names one bindable key.
 * @param index Index below IN_KeymapNameCount.
 * @return The lowercase key name, or nullptr for an index out of range.
 */
const char *IN_KeymapName(size_t index);

/**
 * Rebuilds every binding of the map from the binds of the config.
 * @param config The config that holds the binds.
 * @param map The map to rebuild.
 * @param ids The ids of the map.
 * @return MOTECH_OK, or the first negative status of a bind the map refused.
 */
int IN_KeymapApply(const MoTechConfig *config, MoTechInputMap *map, const IN_MapIds *ids);

/**
 * Computes a signature of the binds of the config.
 * @param config The config that holds the binds.
 * @return A hash that changes whenever a key name changes its command.
 */
uint64_t IN_KeymapSignature(const MoTechConfig *config);

/**
 * Binds the factory keys on the config. Run before config.cfg so a saved bind wins.
 * @param config The config to bind on.
 * @return MOTECH_OK, or the first negative status motech_config_bind returned.
 */
int IN_KeymapFactory(MoTechConfig *config);

/**
 * Binds one key to one game target. The statement of the key for a game target becomes this one, its menu statement stays.
 * @param config The config that holds the binds.
 * @param key A MoTech key name.
 * @param player Zero based player, IN_PLAYER_ANY for the pad of every player.
 * @param target An IN_Target value.
 * @return MOTECH_OK, or a negative status.
 */
int IN_KeymapAssign(MoTechConfig *config, const char *key, int player, int target);

/**
 * Binds one key to one menu target. The menu statement of the key becomes this one, its game statement stays.
 * @param config The config that holds the binds.
 * @param key A MoTech key name.
 * @param target An IN_MenuTarget value.
 * @return MOTECH_OK, or a negative status.
 */
int IN_KeymapAssignMenu(MoTechConfig *config, const char *key, int target);

/**
 * Drops one target from one key and keeps the other statements of the key. A key left with no statement is unbound.
 * @param config The config that holds the binds.
 * @param key A MoTech key name.
 * @param player Zero based player, or IN_PLAYER_MENU for a menu target. A pad key also drops the statement for the pad of
 * every player.
 * @param target An IN_Target value, or an IN_MenuTarget value for IN_PLAYER_MENU.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND when the key does not name the target, or a negative status from the config.
 */
int IN_KeymapRelease(MoTechConfig *config, const char *key, int player, int target);

/**
 * Gives the pad keys the last IN_KeymapApply bound to a menu action. Every pad reads them for its own seat.
 * @param target An IN_MenuTarget value.
 * @return One bit for each pad key number, 0 for a target out of range.
 */
uint32_t IN_KeymapMenuPadKeys(int target);

/**
 * Finds the keys bound to a menu target.
 * @param config The config that holds the binds.
 * @param target An IN_MenuTarget value.
 * @param names Receives up to capacity key names.
 * @param capacity Size of names.
 * @return The number of keys written.
 */
size_t IN_KeymapMenuKeysFor(const MoTechConfig *config, int target, const char *names[], size_t capacity);

/**
 * Finds the keys bound to a target of a player.
 * @param config The config that holds the binds.
 * @param player Zero based player.
 * @param target An IN_Target value.
 * @param names Receives up to capacity key names.
 * @param capacity Size of names.
 * @return The number of keys written.
 */
size_t IN_KeymapKeysFor(const MoTechConfig *config, int player, int target, const char *names[], size_t capacity);

#ifdef __cplusplus
}
#endif

#endif
