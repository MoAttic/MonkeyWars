/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The bridge between config.cfg binds and the MoTech input maps.
 *
 * A bind is `bind <key> "<statement>; <statement>"`. A statement is "+p<n>_<target>" for one player,
 * "+<target>" for the gamepad of every player, "+menu_<target>", or any console command, such as "view_next" or
 * "toggle r_showFps". Keys are the MoTech key names. The maps are rebuilt from the "+" statements by IN_KeymapApply and
 * MoTech runs the console commands when the key goes down, so config.cfg is the only store.
 */
#ifndef IN_KEYMAP_H
#define IN_KEYMAP_H

#include "in_map.h"
#include "motech/config.h"
#include "motech/console.h"
#include "motech/cvar.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The room for the text of one bound command: the longest command MoTech binds and its end. */
enum { IN_KEYMAP_COMMAND_MAX = 201 };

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
 * @param button SDL mouse button number: 1 left, 2 middle, 3 right. The right button is the key mouse2, the middle one mouse3.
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
 * Tells whether a key runs console commands and does nothing else, in the game or in a menu.
 * @param config The config that holds the binds.
 * @param source The key as the config names it. A pad button carries no player.
 * @return True for a key with a command and no target.
 */
bool IN_KeymapCommandOnly(const MoTechConfig *config, MoTechInputSource source);

/**
 * Rebuilds every binding of the maps from the binds of the config.
 * @param config The config that holds the binds.
 * @param maps The maps to rebuild.
 * @param ids The ids of the maps.
 * @return MOTECH_OK, or the first negative status of a bind a map refused.
 */
int IN_KeymapApply(const MoTechConfig *config, const IN_Maps *maps, const IN_MapIds *ids);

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
 * Binds the two pages of the menus on a config that was saved before they had keys. Run after config.cfg. A config with any bind of
 * its own for them stays as it is, and so does a key that has another menu action.
 * @param config The config to bind on.
 * @return MOTECH_OK, or the first refusal of a bind.
 */
int IN_KeymapAddPages(MoTechConfig *config);

/**
 * Binds one key to one game target. Everything the key does in the game becomes this target, its menu statement stays.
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
 * Checks that a text is one console command a key can run: a registered command, "toggle" with a registered cvar, or a
 * registered cvar with its new value. A "+" statement is a target and no command.
 * @param console The console that runs the command.
 * @param cvars The cvars the command may name.
 * @param command The command text, with no space around it.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a text that is no single command, or MOTECH_ERR_NOT_FOUND for a command or a
 * cvar nobody registered.
 */
int IN_KeymapCommandCheck(const MoTechConsole *console, const MoTechCvarRegistry *cvars, const char *command);

/**
 * Binds one key to one console command. Everything the key does in the game becomes this command, its menu statement
 * stays. The caller checks the command with IN_KeymapCommandCheck.
 * @param config The config that holds the binds.
 * @param key A MoTech key name.
 * @param command The command text.
 * @return MOTECH_OK, or a negative status.
 */
int IN_KeymapAssignCommand(MoTechConfig *config, const char *key, const char *command);

/**
 * Drops one console command from one key and keeps the other statements of the key. A key left with no statement is
 * unbound.
 * @param config The config that holds the binds.
 * @param key A MoTech key name.
 * @param command The command text.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND when the key does not run the command, or a negative status from the config.
 */
int IN_KeymapReleaseCommand(MoTechConfig *config, const char *key, const char *command);

/**
 * Finds the keys that run a console command.
 * @param config The config that holds the binds.
 * @param command The command text.
 * @param names Receives up to capacity key names.
 * @param capacity Size of names.
 * @return The number of keys written.
 */
size_t IN_KeymapCommandKeysFor(const MoTechConfig *config, const char *command, const char *names[], size_t capacity);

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
