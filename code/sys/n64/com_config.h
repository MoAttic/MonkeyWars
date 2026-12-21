/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef RW_COM_CONFIG_H
#define RW_COM_CONFIG_H
#define RAGE_SETTINGS_FILE "settings.json"

#ifdef __cplusplus
extern "C" {
#endif
#include "qcommon/com_public.h"

/* Startup orders defaults, native settings, autoexec and command-line overrides. */
bool Com_ConfigLoad(Com_Context *common);
/* Queues the host settings save for the writer thread and returns at once. */
bool Com_ConfigSave(Com_Context *common);
/* Waits until every queued host settings file is on the disk. False when one failed. Call it at shutdown. */
bool Com_ConfigFlush(void);
/* The Options session. While an Options menu is open its changes are staged: they take effect in memory (cvars and the
 * controls store) and Com_ConfigSave writes nothing, only notes that a save is owed. Any thread may switch staging
 * on. The calls below are the window thread's, where the context's cvars are owned. */
void Com_ConfigStage(void);
/* The first call of a session keeps the settings as saved: the archived cvars and the controls store as they are then.
 * The window thread calls it before it serves any change. */
void Com_ConfigKeep(Com_Context *common);
/* True while the settings in memory differ from the settings as saved (kept as Com_ConfigKeep does). */
bool Com_ConfigDirty(Com_Context *common);
/* The archived cvars and the controls store go back to the settings as saved, and the session goes on. False with none
 * kept. */
bool Com_ConfigRestore(Com_Context *common);
/* YES, or Go Back with nothing changed: the session ends. A save is queued for the writer thread (Com_ConfigSave)
 * only when one is owed and the settings differ from the saved ones. True when none is owed or the save is queued. */
bool Com_ConfigCommit(Com_Context *common);
/* NO: the settings go back to the saved ones (Com_ConfigRestore) and the session ends with nothing written. */
void Com_ConfigDiscard(Com_Context *common);
/* The base version the player chose, read from settings.json in the user folder before the game starts. False, with
 * an empty id, when the file or the value is absent or unreadable. */
bool Com_ConfigBaseVersion(const char *user, char *id, size_t capacity);
/* The mod the player chose (fs_game), read the same way: its i18n folder adds languages to the menu. */
bool Com_ConfigMod(const char *user, char *id, size_t capacity);

#ifdef __cplusplus
}
#endif
#endif
