/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Key Bindings editor over the config binds.
 *
 * Every edit changes a bind of the engine config and saves config.cfg. The input map follows the config by itself, so
 * no second store exists. All calls run on the window thread.
 */
#ifndef UI_BINDING_MENU_H
#define UI_BINDING_MENU_H

#include <stdbool.h>
#include <stddef.h>

#include "ui/mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The size of a key name label. */
enum { UI_BINDING_LABEL = 24 };

/**
 * Starts capturing the next key, mouse button or gamepad button for a game target.
 * @param player Zero based player. A gamepad button applies to the pad of every player.
 * @param target An IN_Target value.
 * @param replaced The key name the caught key takes the place of, or nullptr to add a key. A press on the other kind of
 * device, pad or keyboard and mouse, adds a bind and replaces nothing.
 * @return True when the capture started, false for a bad target or while another capture runs.
 */
bool UI_BindingCapture(int player, int target, const char *replaced);

/**
 * Starts capturing the next key, mouse button or gamepad button for a menu target.
 * @param target An IN_MenuTarget value.
 * @param replaced The key name the caught key takes the place of, or nullptr to add a key, as for UI_BindingCapture.
 * @return True when the capture started, false for a bad target or while another capture runs.
 */
bool UI_BindingCaptureMenu(int target, const char *replaced);

/**
 * Starts capturing the next key, mouse button or gamepad button for a console command. The button runs it for every pad.
 * @param command The command text, one IN_KeymapCommandCheck takes, such as "view_next" or "toggle r_showFps".
 * @param replaced The key name the caught key takes the place of, or nullptr to add a key, as for UI_BindingCapture.
 * @return True when the capture started, false while another capture runs or for a command the console does not have, which
 * leaves its reason in UI_BindingError.
 */
bool UI_BindingCaptureCommand(const char *command, const char *replaced);

/**
 * Polls the running capture and applies the key it caught.
 * @return 0 while waiting, 1 when the bind was applied and saved, -1 when the capture was cancelled or refused. A
 * refusal leaves its reason in UI_BindingError.
 */
int UI_BindingPoll(void);

/**
 * Cancels a running capture.
 */
void UI_BindingCancel(void);

/**
 * Drops one key bind and saves config.cfg.
 * @param key A MoTech key name.
 * @return True when the bind was dropped and saved.
 */
bool UI_BindingUnbind(const char *key);

/**
 * Restores the factory binds and saves config.cfg.
 * @return True when the factory binds were applied and saved.
 */
bool UI_BindingReset(void);

/**
 * Restores the factory binds, the default tuning of every input row and the usual confirm button of every player, and saves
 * config.cfg.
 * @return True when everything was applied and saved. A refusal leaves its reason in UI_BindingError.
 */
bool UI_ControlsReset(void);

/**
 * Lists the keys bound to a game target.
 * @param player Zero based player.
 * @param target An IN_Target value.
 * @param names Receives up to capacity key names.
 * @param capacity Size of names.
 * @return The number of keys written.
 */
size_t UI_BindingKeys(int player, int target, const char *names[], size_t capacity);

/**
 * Lists the keys bound to a menu target.
 * @param target An IN_MenuTarget value.
 * @param names Receives up to capacity key names.
 * @param capacity Size of names.
 * @return The number of keys written.
 */
size_t UI_BindingMenuKeys(int target, const char *names[], size_t capacity);

/**
 * Lists the keys that run a console command.
 * @param command The command text.
 * @param names Receives up to capacity key names.
 * @param capacity Size of names.
 * @return The number of keys written.
 */
size_t UI_BindingCommandKeys(const char *command, const char *names[], size_t capacity);

/**
 * Formats a key name for display, upper case with the pad buttons named by their position.
 * @param key A MoTech key name.
 * @param out Receives the label.
 * @param capacity Size of out, UI_BINDING_LABEL is enough.
 */
void UI_BindingLabel(const char *key, char *out, size_t capacity);

/**
 * Fills a MWUI_CAP node that shows the keycap of a bound key in a socket on a binding row.
 * @param key A MoTech key name. The node keeps the pointer, so the caller keeps the text as long as the node.
 * @param node Receives the node: kind MWUI_CAP, value_key the key, min_h one cap tall on the design grid.
 * @return True when the node was filled, false for an empty or missing key or a missing node.
 */
bool UI_BindingCapNode(const char *key, MwuiNode *node);

/**
 * Reads one input tuning row for the Controls pages.
 * @param player Zero based player, which picks the seat table of a gamepad row.
 * @param row An IN_Tune value.
 * @return The value of the row, clamped to its range.
 */
int UI_BindingTuneGet(int player, int row);

/**
 * Writes one input tuning row through the engine cvars.
 * @param player Zero based player, which picks the seat table of a gamepad row.
 * @param row An IN_Tune value.
 * @param value The new value, which must lie inside the range of the row.
 * @return True when the cvar took the value, false for a bad row, a value out of range or a refused cvar. A refusal
 * leaves its reason in UI_BindingError.
 */
bool UI_BindingTuneSet(int player, int row, int value);

/**
 * Gives the reason of the last refused edit.
 * @return The text, empty after a success.
 */
const char *UI_BindingError(void);

#ifdef __cplusplus
}
#endif

#endif
