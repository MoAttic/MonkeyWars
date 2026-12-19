/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef RW_NATIVE_SETTINGS_H
#define RW_NATIVE_SETTINGS_H
#define RAGE_SETTINGS_FILE "settings.json"

#ifdef __cplusplus
extern "C" {
#endif
#include "qcommon/com_public.h"

/* Startup orders defaults, native settings, autoexec and command-line overrides. */
bool NativeSettings_Load(Com_Context *common);
/* Queues the host settings save for the writer thread and returns at once. */
bool NativeSettings_Save(Com_Context *common);
/* Waits until every queued host settings file is on the disk. False when one failed. Call it at shutdown. */
bool NativeSettings_Flush(void);
/* The Options session. While an Options menu is open its changes are staged: they take effect in memory (cvars and the
 * controls store) and NativeSettings_Save writes nothing, only notes that a save is owed. Any thread may switch staging
 * on. The calls below are the window thread's, where the context's cvars are owned. */
void NativeSettings_Stage(void);
/* The first call of a session keeps the settings as saved: the archived cvars and the controls store as they are then.
 * The window thread calls it before it serves any change. */
void NativeSettings_Keep(Com_Context *common);
/* True while the settings in memory differ from the settings as saved (kept as NativeSettings_Keep does). */
bool NativeSettings_Dirty(Com_Context *common);
/* The archived cvars and the controls store go back to the settings as saved, and the session goes on. False with none
 * kept. */
bool NativeSettings_Restore(Com_Context *common);
/* YES, or Go Back with nothing changed: the session ends. A save is queued for the writer thread (NativeSettings_Save)
 * only when one is owed and the settings differ from the saved ones. True when none is owed or the save is queued. */
bool NativeSettings_Commit(Com_Context *common);
/* NO: the settings go back to the saved ones (NativeSettings_Restore) and the session ends with nothing written. */
void NativeSettings_Discard(Com_Context *common);
/* The base version the player chose, read from settings.json in the user folder before the game starts. False, with
 * an empty id, when the file or the value is absent or unreadable. */
bool NativeSettings_BaseVersion(const char *user, char *id, size_t capacity);
/* The mod the player chose (fs_game), read the same way: its i18n folder adds languages to the menu. */
bool NativeSettings_Mod(const char *user, char *id, size_t capacity);

#ifdef __cplusplus
}
#endif
#endif
