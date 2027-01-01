/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "in_runner.h"

#include "in_players.h"

#include <SDL3/SDL_joystick.h>
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"

static const IN_VirtualMake makes[] = {
    {"xbox", "Virtual Xbox 360 pad", 0x045e, 0x028e},
    {"ps5", "Virtual DualSense pad", 0x054c, 0x0ce6},
    {"switch", "Virtual Switch Pro Controller", 0x057e, 0x2009},
};

static bool active;
static int named_seat = -1;
static const IN_VirtualMake *named_make;

const IN_VirtualMake *IN_RunnerMake(const char *kind)
{
    for (size_t i = 0; kind && i < sizeof makes / sizeof makes[0]; ++i)
        if (strcmp(kind, makes[i].kind) == 0)
            return &makes[i];
    return nullptr;
}

int IN_RunnerBegin(const char *vibration_pad)
{
    int seat = -1;
    const IN_VirtualMake *make = IN_RunnerMake(vibration_pad);
    if (vibration_pad && !make) {
        if (vibration_pad[0] < '1' || vibration_pad[0] >= '1' + IN_PLAYERS || vibration_pad[1] != '\0')
            return MOTECH_ERR_INVALID;
        seat = vibration_pad[0] - '1';
    }
    active = true;
    named_seat = seat;
    named_make = make;
    return MOTECH_OK;
}

bool IN_RunnerActive(void)
{
    return active;
}

/* ---- the blank store: files and folders by their whole path, on the game thread alone */

typedef struct Entry {
    char *path;
    void *data;
    size_t size;
    bool folder;
} Entry;

static Entry *entries;
static size_t entry_count, entry_room;

static Entry *entry_at(const char *path)
{
    for (size_t i = 0; i < entry_count; ++i)
        if (strcmp(entries[i].path, path) == 0)
            return &entries[i];
    return nullptr;
}

/** Tells whether a path lies below a folder, and gives what follows the folder's name. */
static const char *below(const char *path, const char *folder)
{
    const size_t length = strlen(folder);
    return strncmp(path, folder, length) == 0 && path[length] == '/' ? path + length + 1 : nullptr;
}

static void entry_drop(Entry *entry)
{
    free(entry->path);
    free(entry->data);
    *entry = entries[--entry_count];
}

/** Adds an empty entry, or nullptr with no memory. */
static Entry *entry_add(const char *path)
{
    if (entry_count == entry_room) {
        const size_t room = entry_room ? entry_room * 2 : 16;
        Entry *grown = realloc(entries, room * sizeof *grown);
        if (!grown)
            return nullptr;
        entries = grown;
        entry_room = room;
    }
    char *name = strdup(path);
    if (!name)
        return nullptr;
    entries[entry_count] = (Entry){.path = name};
    return &entries[entry_count++];
}

static MoTechFsKind blank_kind(void *self, const char *path)
{
    (void)self;
    const Entry *entry = entry_at(path);
    if (!entry)
        return MOTECH_FS_MISSING;
    return entry->folder ? MOTECH_FS_DIR : MOTECH_FS_FILE;
}

static int blank_read(void *self, const char *path, size_t max, void **data, size_t *size)
{
    (void)self;
    const Entry *entry = entry_at(path);
    if (!entry)
        return MOTECH_ERR_NOT_FOUND;
    if (entry->folder)
        return MOTECH_ERR_IO;
    if (entry->size > max)
        return MOTECH_ERR_FORMAT;
    char *copy = calloc(1, entry->size + 1);
    if (!copy)
        return MOTECH_ERR_NOMEM;
    if (entry->size)
        memcpy(copy, entry->data, entry->size);
    *data = copy;
    *size = entry->size;
    return MOTECH_OK;
}

static int blank_write(void *self, const char *path, const void *data, size_t size)
{
    (void)self;
    Entry *entry = entry_at(path);
    if (entry && entry->folder)
        return MOTECH_ERR_IO;
    void *copy = malloc(size ? size : 1);
    if (!copy)
        return MOTECH_ERR_NOMEM;
    if (size)
        memcpy(copy, data, size);
    entry = entry ? entry : entry_add(path);
    if (!entry) {
        free(copy);
        return MOTECH_ERR_NOMEM;
    }
    free(entry->data);
    entry->data = copy;
    entry->size = size;
    return MOTECH_OK;
}

static int blank_mkdir(void *self, const char *path)
{
    (void)self;
    Entry *entry = entry_at(path);
    if (entry)
        return entry->folder ? MOTECH_OK : MOTECH_ERR_IO;
    entry = entry_add(path);
    if (!entry)
        return MOTECH_ERR_NOMEM;
    entry->folder = true;
    return MOTECH_OK;
}

static int blank_list(void *self, const char *dir, MoTechFsNameFn fn, void *user)
{
    (void)self;
    const Entry *folder = entry_at(dir);
    if (!folder || !folder->folder)
        return MOTECH_ERR_NOT_FOUND;
    int status = 0;
    for (size_t i = 0; i < entry_count && status == 0; ++i) {
        const char *name = below(entries[i].path, dir);
        if (name && !strchr(name, '/'))
            status = fn(user, name);
    }
    return status;
}

static int blank_remove_all(void *self, const char *path)
{
    (void)self;
    if (!path[0])
        return MOTECH_ERR_INVALID;
    /* From the end, as a dropped entry takes the last one into its place. */
    for (size_t i = entry_count; i > 0; --i)
        if (strcmp(entries[i - 1].path, path) == 0 || below(entries[i - 1].path, path))
            entry_drop(&entries[i - 1]);
    return MOTECH_OK;
}

static int blank_move(void *self, const char *from, const char *to)
{
    (void)self;
    Entry *source = entry_at(from);
    if (!source || source->folder)
        return MOTECH_ERR_NOT_FOUND;
    if (strcmp(from, to) == 0)
        return MOTECH_OK;
    const Entry *held = entry_at(to);
    if (held && held->folder)
        return MOTECH_ERR_IO;
    char *name = strdup(to);
    if (!name)
        return MOTECH_ERR_NOMEM;
    Entry *target = entry_at(to);
    if (target) {
        entry_drop(target);
        source = entry_at(from);
    }
    free(source->path);
    source->path = name;
    return MOTECH_OK;
}

const MoTechFs *IN_RunnerStore(const MoTechFs *disk)
{
    static const MoTechFs blank = {.kind = blank_kind,     .read = blank_read,     .write = blank_write,
                                   .mkdir = blank_mkdir,   .list = blank_list,     .remove_all = blank_remove_all,
                                   .write_private = blank_write, .move = blank_move};
    return active ? &blank : disk;
}

bool IN_RunnerRefuses(uint32_t id)
{
    return active && !SDL_IsJoystickVirtual(id);
}

bool IN_RunnerNames(int seat, uint16_t vendor, uint16_t product)
{
    if (named_make)
        return vendor == named_make->vendor && product == named_make->product;
    return named_seat >= 0 && seat == named_seat;
}
