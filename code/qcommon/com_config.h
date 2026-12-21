/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef RW_COM_CONFIG_H
#define RW_COM_CONFIG_H

#ifdef __cplusplus
extern "C" {
#endif
#include "qcommon/com_public.h"

/* The user's settings live in one file, config.cfg, as Quake III keeps them: a seta line for every archived variable and
 * the controls store as ctl, padcfg and padbind lines (com_config_controls.h). The start runs it with exec, before
 * autoexec.cfg, so a player edits it by hand and the console writes it the same way. There is no load call: exec is it. */

/* Writes config.cfg now. While an Options session stages its changes this writes nothing and notes that a save is owed.
 * False, with the reason on the console, when the file could not be written. */
bool Com_ConfigSave(Com_Context *common);
/* The Options session. While an Options menu is open its changes are staged: they take effect in memory (cvars and the
 * controls store) and Com_ConfigSave writes nothing, only notes that a save is owed. Any thread may switch staging on.
 * The calls below are the window thread's, where the context's cvars are owned. */
void Com_ConfigStage(void);
/* The first call of a session keeps the settings as saved: the archived cvars and the controls store as they are then.
 * The window thread calls it before it serves any change. */
void Com_ConfigKeep(Com_Context *common);
/* True while the settings in memory differ from the settings as saved (kept as Com_ConfigKeep does). */
bool Com_ConfigDirty(Com_Context *common);
/* The archived cvars and the controls store go back to the settings as saved, and the session goes on. False with none
 * kept. */
bool Com_ConfigRestore(Com_Context *common);
/* YES, or Go Back with nothing changed: the session ends. config.cfg is written only when a save is owed and the
 * settings differ from the saved ones. True when none is owed or the save was written. */
bool Com_ConfigCommit(Com_Context *common);
/* NO: the settings go back to the saved ones (Com_ConfigRestore) and the session ends with nothing written. */
void Com_ConfigDiscard(Com_Context *common);
/* The base version the player chose (g_baseVersion), read from config.cfg in the user folder before the game starts.
 * False, with an empty id, when the file or the value is absent or unreadable. */
bool Com_ConfigBaseVersion(const char *user, char *id, size_t capacity);
/* The mod the player chose (fs_game), read the same way: its i18n folder adds languages to the menu. */
bool Com_ConfigMod(const char *user, char *id, size_t capacity);

#ifdef __cplusplus
}
#endif
#endif
