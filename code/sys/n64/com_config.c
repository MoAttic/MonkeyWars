/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "com_config.h"
#include "native_controls.h"
#include "sys/sys_public.h"

#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* What a save writes: the archived variables as seta lines, then the controls store as the console commands that put it
 * back (native_controls.h). One text, so the settings as saved and the settings in memory compare by their bytes. */
enum { CONFIG_BYTES = 1 << 16 };

/* The text of the settings in memory, malloc'd. NULL when memory is gone or the settings do not fit. */
static char *Capture(const Com_Context *common)
{
    char *text = malloc(CONFIG_BYTES);
    if (!text)
        return NULL;
    const size_t size = Com_CvarWriteArchive(&common->cvars, text, CONFIG_BYTES);
    N64cControlSettings controls;
    NativeControls_Get(&controls);
    const size_t more = size ? NativeControls_FormatCommands(&controls, text + size, CONFIG_BYTES - size) : 0;
    if (!size || !more) {
        free(text);
        return NULL;
    }
    return text;
}

/* Replaces config.cfg whole, making the user folder first when it is not there yet. */
static bool WriteText(Com_Context *common, const char *text)
{
    char path[4096];
    if (!Com_FSPath(&common->files, COM_CONFIG, path, sizeof path))
        return false;
    char *slash = strrchr(path, '/');
#if defined(_WIN32)
    char *back = strrchr(path, '\\');
    if (back && (!slash || back > slash))
        slash = back;
#endif
    if (slash) {
        const char kept = *slash;
        *slash = '\0';
        const bool made = Sys_CreateDirectory(path);
        *slash = kept;
        if (!made)
            return false;
    }
    return Sys_WriteFile(path, text, strlen(text));
}

/* The Options session (Com_ConfigStage): while staging is on a save only notes that it is owed. The window thread keeps
 * the settings as saved when the session starts: the archived cvars as they are, the controls store, and the text a save
 * would write of them. */
static atomic_bool staging, owed;
static struct {
    Com_Cvars *cvars;
    N64cControlSettings controls;
    char *captured;
} kept;

void Com_ConfigStage(void) { atomic_store(&staging, true); }

static void Forget(void)
{
    free(kept.captured);
    free(kept.cvars);
    memset(&kept, 0, sizeof kept);
}

void Com_ConfigKeep(Com_Context *common)
{
    if (kept.cvars || !atomic_load(&staging))
        return;
    kept.cvars = malloc(sizeof *kept.cvars);
    kept.captured = Capture(common);
    if (!kept.cvars || !kept.captured) {
        Com_Print(common, "Cannot keep the saved settings for the Options menu.");
        Forget();
        return;
    }
    *kept.cvars = common->cvars;
    NativeControls_Get(&kept.controls);
}

bool Com_ConfigDirty(Com_Context *common)
{
    Com_ConfigKeep(common);
    if (!kept.captured)
        return false;
    char *now = Capture(common);
    const bool dirty = !now || strcmp(now, kept.captured) != 0;
    free(now);
    return dirty;
}

bool Com_ConfigRestore(Com_Context *common)
{
    if (!kept.cvars)
        return false;
    Com_Cvars *vars = &common->cvars;
    for (size_t i = 0; i < kept.cvars->count; ++i) {
        const Com_Cvar *was = &kept.cvars->entries[i];
        if (!(was->flags & COM_CVAR_ARCHIVE))
            continue;
        for (size_t j = 0; j < vars->count; ++j)
            if (!strcmp(vars->entries[j].name, was->name)) {
                vars->entries[j] = *was;
                break;
            }
    }
    char why[128];
    (void)NativeControls_Set(&kept.controls, why, sizeof why);
    return true;
}

bool Com_ConfigCommit(Com_Context *common)
{
    /* A session that could not keep the saved settings saves what it owes. */
    const bool dirty = Com_ConfigDirty(common) || !kept.captured;
    atomic_store(&staging, false);
    const bool was_owed = atomic_exchange(&owed, false);
    Forget();
    return !(was_owed && dirty) || Com_ConfigSave(common);
}

void Com_ConfigDiscard(Com_Context *common)
{
    (void)Com_ConfigRestore(common);
    atomic_store(&staging, false);
    atomic_store(&owed, false);
    Forget();
}

bool Com_ConfigSave(Com_Context *common)
{
    if (atomic_load(&staging)) {
        atomic_store(&owed, true);
        return true;
    }
    if (!common->files.root[0]) {
        Com_Print(common, "Cannot save " COM_CONFIG ", there is no user folder.");
        return false;
    }
    char *text = Capture(common);
    const bool saved = text && WriteText(common, text);
    free(text);
    if (!saved)
        Com_Print(common, "Cannot save " COM_CONFIG ".");
    return saved;
}

/* The value a seta line of config.cfg holds for a variable: the text inside its quotes, up to the first closing quote. */
static bool ConfigText(const char *user, const char *name, char *id, size_t capacity)
{
    if (!user || !id || !capacity)
        return false;
    id[0] = '\0';
    char path[4096], key[96];
    if (snprintf(path, sizeof path, "%s/%s", user, COM_CONFIG) >= (int)sizeof path ||
        snprintf(key, sizeof key, "seta %s \"", name) >= (int)sizeof key)
        return false;
    size_t size = 0;
    char *file = Sys_LoadFile(path, CONFIG_BYTES, &size);
    if (!file)
        return false;
    bool found = false;
    const size_t key_length = strlen(key);
    for (const char *line = file; line && *line; line = strchr(line, '\n') ? strchr(line, '\n') + 1 : NULL) {
        if (strncmp(line, key, key_length))
            continue;
        const char *value = line + key_length, *end = strchr(value, '"');
        const size_t length = end ? (size_t)(end - value) : 0;
        if (end && length < capacity && !memchr(value, '\\', length) && !memchr(value, '\n', length)) {
            memcpy(id, value, length);
            id[length] = '\0';
            found = length > 0;
        }
    }
    Sys_Free(file);
    return found;
}

bool Com_ConfigBaseVersion(const char *user, char *id, size_t capacity)
{
    return ConfigText(user, "g_baseVersion", id, capacity);
}

bool Com_ConfigMod(const char *user, char *id, size_t capacity)
{
    return ConfigText(user, "fs_game", id, capacity);
}
