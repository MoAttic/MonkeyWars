/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Test support for the Input plugin: a MoTech engine over an in memory file system.
 */
#include "in_test_support.h"

#include <SDL3/SDL_events.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "in_keymap.h"
#include "in_plugin.h"
#include "in_sdl.h"
#include "qcommon/com_format.h"
#include "sys/sys_engine.h"
#include "sys/sys_public.h"

enum { FILES_MAX = 32, PATH_MAX_BYTES = 128 };

typedef struct MemFile {
    char path[PATH_MAX_BYTES];
    uint8_t *data;
    size_t size;
} MemFile;

static MemFile files[FILES_MAX];
static MoTechFs memory_fs;
static MoTechEngine *engine;

/**
 * Finds a file of the in memory file system.
 * @param path Path to find.
 * @return The file, or nullptr.
 */
static MemFile *find(const char *path)
{
    for (size_t i = 0; i < FILES_MAX; ++i)
        if (files[i].data && !strcmp(files[i].path, path))
            return &files[i];
    return nullptr;
}

/**
 * Reports what a path holds.
 * @param self Unused.
 * @param path Path to test.
 * @return MOTECH_FS_FILE or MOTECH_FS_MISSING.
 */
static MoTechFsKind mem_kind(void *self, const char *path)
{
    (void)self;
    return find(path) ? MOTECH_FS_FILE : MOTECH_FS_MISSING;
}

/**
 * Reads a file. The copy ends in one extra NUL byte, as MoTechFs promises, so a caller may read it as text.
 * @param self Unused.
 * @param path Path to read.
 * @param max Largest size accepted.
 * @param data Receives a heap copy.
 * @param size Receives the size without the extra byte.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND, MOTECH_ERR_FULL or MOTECH_ERR_NOMEM.
 */
static int mem_read(void *self, const char *path, size_t max, void **data, size_t *size)
{
    (void)self;
    const MemFile *file = find(path);
    if (!file)
        return MOTECH_ERR_NOT_FOUND;
    if (file->size > max)
        return MOTECH_ERR_FULL;
    char *bytes = malloc(file->size + 1);
    if (!bytes)
        return MOTECH_ERR_NOMEM;
    memcpy(bytes, file->data, file->size);
    bytes[file->size] = '\0';
    *data = bytes;
    *size = file->size;
    return MOTECH_OK;
}

/**
 * Replaces a file.
 * @param self Unused.
 * @param path Path to write.
 * @param data Bytes.
 * @param size Number of bytes.
 * @return MOTECH_OK, MOTECH_ERR_FULL or MOTECH_ERR_NOMEM, with the old file kept on failure.
 */
static int mem_write(void *self, const char *path, const void *data, size_t size)
{
    (void)self;
    if (strlen(path) >= PATH_MAX_BYTES)
        return MOTECH_ERR_FULL;
    MemFile *file = find(path);
    for (size_t i = 0; !file && i < FILES_MAX; ++i)
        if (!files[i].data)
            file = &files[i];
    if (!file)
        return MOTECH_ERR_FULL;
    uint8_t *bytes = malloc(size ? size : 1);
    if (!bytes)
        return MOTECH_ERR_NOMEM;
    if (size)
        memcpy(bytes, data, size);
    free(file->data);
    file->data = bytes;
    file->size = size;
    Com_Text(file->path, sizeof file->path, "%s", path);
    return MOTECH_OK;
}

/**
 * Creates a folder. The memory file system has none, so every request succeeds.
 * @param self Unused.
 * @param path Unused.
 * @return MOTECH_OK.
 */
static int mem_mkdir(void *self, const char *path)
{
    (void)self;
    (void)path;
    return MOTECH_OK;
}

/**
 * Lists a folder. The memory file system keeps no folders, so the listing is empty.
 * @param self Unused.
 * @param dir Unused.
 * @param fn Unused.
 * @param user Unused.
 * @return MOTECH_OK.
 */
static int mem_list(void *self, const char *dir, MoTechFsNameFn fn, void *user)
{
    (void)self;
    const size_t length = strlen(dir);
    for (size_t i = 0; i < FILES_MAX; ++i) {
        const char *path = files[i].path;
        if (!files[i].data || strncmp(path, dir, length) != 0 || path[length] != '/' || strchr(path + length + 1, '/'))
            continue;
        const int status = fn(user, path + length + 1);
        if (status != 0)
            return status;
    }
    return MOTECH_OK;
}

/**
 * Removes a file.
 * @param self Unused.
 * @param path Path to remove.
 * @return MOTECH_OK.
 */
static int mem_remove(void *self, const char *path)
{
    (void)self;
    MemFile *file = find(path);
    if (file) {
        free(file->data);
        *file = (MemFile){0};
    }
    return MOTECH_OK;
}

/**
 * Creates the engine of the test on first use, with the factory binds, as the program does before config.cfg.
 * @return The engine, which owns an empty in memory file system, or nullptr when it or its binds are refused.
 */
MoTechEngine *InTest_Engine(void)
{
    if (engine)
        return engine;
    memory_fs = (MoTechFs){.kind = mem_kind, .read = mem_read, .write = mem_write, .mkdir = mem_mkdir, .list = mem_list, .remove_all = mem_remove};
    const MoTechEngineConfig config = {.table = {(uint32_t)sizeof(MoTechEngineConfig),
                                                 ((uint32_t)MOTECH_ABI_MAJOR << 16u) | (uint32_t)MOTECH_ABI_MINOR},
                                       .tick_rate = SYS_ENGINE_TICK_RATE,
                                       .fs = &memory_fs};
    engine = motech_engine_create(&config);
    if (engine && IN_KeymapFactory(motech_engine_config(engine)) != MOTECH_OK)
        InTest_Destroy();
    return engine;
}

/**
 * Destroys the engine of the test.
 */
void InTest_Destroy(void)
{
    motech_engine_destroy(engine);
    engine = nullptr;
    for (size_t i = 0; i < FILES_MAX; ++i) {
        free(files[i].data);
        files[i] = (MemFile){0};
    }
}

/**
 * Gives a file of the in memory file system.
 * @param path Path as the plugin wrote it.
 * @param size Receives the size in bytes.
 * @return The bytes, or nullptr when no such file exists.
 */
const uint8_t *InTest_File(const char *path, size_t *size)
{
    const MemFile *file = find(path);
    if (!file)
        return nullptr;
    *size = file->size;
    return file->data;
}

/**
 * Presses or releases a keyboard key through the SDL event path of the plugin.
 * @param scancode An SDL_Scancode value.
 * @param down True for a press.
 */
void InTest_Key(int scancode, bool down)
{
    SDL_Event event = {0};
    event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.scancode = (SDL_Scancode)scancode;
    event.key.down = down;
    IN_SdlEvent(&event);
}

/**
 * Drains one polled frame of the Input plugin, as the engine loop does.
 * @return The number of events the plugin handed out.
 */
int InTest_Frame(void)
{
    const MoTechInputApi *api = IN_InputApi();
    MoTechInputEvent event;
    int count = 0;
    while (api->poll(api->self, &event) == 1)
        ++count;
    return count;
}

/**
 * Gives the engine the plugin reads.
 * @return The engine of the test.
 */
MoTechEngine *Sys_Engine(void)
{
    return engine;
}

/**
 * Gives the host table the plugin logs through.
 * @return The host table of the engine of the test, or nullptr before it exists.
 */
const MoTechHost *Sys_Host(void)
{
    return engine ? motech_engine_host(engine) : nullptr;
}
