/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Layer 1: the mod list (pack_mods.h) over an in memory file system. This file stands in for the MoTech file system, the
 * MoTech mod name rule and the SDL main thread call. */
#include "motech/fs.h"
#include "motech/pack.h"
#include "qcommon/pack_mods.h"
#include "test_check.h"

#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *name;
    const char *json; /* NULL for a folder without mod.json */
    MoTechFsKind kind;
} Folder;

static const Folder *folders;
static size_t folder_count;
static int read_status;
static SDL_MainThreadCallback queued;
static bool queue_refused;
static char saved[64];
static bool save_refused;

/* The folder a path names, and whether the path goes on to its mod.json. */
static const Folder *folder_of(const char *path, bool *json) {
    for (size_t i = 0; i < folder_count; ++i) {
        const size_t length = strlen(folders[i].name);
        if (strncmp(path, "u/mods/", 7) != 0 || strncmp(path + 7, folders[i].name, length) != 0)
            continue;
        const char *rest = path + 7 + length;
        *json = strcmp(rest, "/mod.json") == 0;
        if (*json || !*rest)
            return &folders[i];
    }
    return NULL;
}

static MoTechFsKind fake_kind(void *self, const char *path) {
    (void)self;
    if (strcmp(path, "u/mods") == 0)
        return MOTECH_FS_DIR;
    if (strcmp(path, "u/mods/fixture/fixture.rompack") == 0 || strcmp(path, "u/mods/yard/yard.modpak") == 0)
        return MOTECH_FS_FILE;
    bool json = false;
    const Folder *folder = folder_of(path, &json);
    if (!folder)
        return MOTECH_FS_MISSING;
    if (!json)
        return folder->kind;
    return folder->json ? MOTECH_FS_FILE : MOTECH_FS_MISSING;
}

static int fake_read(void *self, const char *path, size_t max, void **data, size_t *size) {
    (void)self;
    bool json = false;
    const Folder *folder = folder_of(path, &json);
    if (read_status != MOTECH_OK)
        return read_status;
    if (!folder || !json || !folder->json || strlen(folder->json) > max)
        return MOTECH_ERR_NOT_FOUND;
    *size = strlen(folder->json);
    *data = malloc(*size + 1);
    if (!*data)
        return MOTECH_ERR_NOMEM;
    memcpy(*data, folder->json, *size + 1);
    return MOTECH_OK;
}

static int fake_list(void *self, const char *dir, MoTechFsNameFn fn, void *user) {
    (void)self;
    (void)dir;
    for (size_t i = 0; i < folder_count; ++i) {
        const int status = fn(user, folders[i].name);
        if (status)
            return status;
    }
    return MOTECH_OK;
}

const MoTechFs *motech_fs_host(void) {
    static const MoTechFs fs = {.kind = fake_kind, .read = fake_read, .list = fake_list};
    return &fs;
}

bool motech_pack_name_valid(const char *name) {
    return *name && strspn(name, "abcdefghijklmnopqrstuvwxyz0123456789_-") == strlen(name);
}

bool SDLCALL SDL_RunOnMainThread(SDL_MainThreadCallback callback, void *userdata, bool wait_complete) {
    (void)userdata;
    (void)wait_complete;
    if (queue_refused)
        return false;
    queued = callback;
    return true;
}

static bool save(const char *game) {
    if (save_refused || strlen(game) >= sizeof saved)
        return false;
    memcpy(saved, game, strlen(game) + 1);
    return true;
}

static void listing(void) {
    static const Folder mods[] = {
        {"zeta", "{\"version\": \"1.1\", \"name\": \"Z\u00EBta \u4E2D \U0001F996\"}", MOTECH_FS_DIR},
        {"alpha", NULL, MOTECH_FS_DIR},
        {"old", "{\"version\": \"1.0\"}", MOTECH_FS_DIR},
        {"nulversion", "{\"version\": \"1.1\\u0000\"}", MOTECH_FS_DIR},
        {"numbername", "{\"version\": \"1.1\", \"name\": 984}", MOTECH_FS_DIR},
        {"emptyname", "{\"version\": \"1.1\", \"name\": \"\"}", MOTECH_FS_DIR},
        {"control", "{\"version\": \"1.1\", \"name\": \"a\\nb\"}", MOTECH_FS_DIR},
        {"broken", "{\"version\": ", MOTECH_FS_DIR},
        {"list", "[\"1.1\"]", MOTECH_FS_DIR},
        {"Upper", NULL, MOTECH_FS_DIR},
        {"file", NULL, MOTECH_FS_FILE},
    };
    folders = mods;
    folder_count = sizeof mods / sizeof *mods;
    Test_Check(Mods_Open("u", "zeta", save) == MOTECH_OK && Mods_Count() == 3, "only the good folders are listed");
    Test_Check(strcmp(Mods_Name(0), "Vanilla") == 0 && strcmp(Mods_Id(0), "") == 0 &&
                   strcmp(Mods_Name(1), "alpha") == 0 && strcmp(Mods_Id(2), "zeta") == 0 &&
                   strcmp(Mods_Name(2), "Z\u00EBta \u4E2D \U0001F996") == 0 && Mods_Current() == 2,
               "vanilla first, then by id");
    Test_Check(!Mods_Name(-1) && !Mods_Name(3) && !Mods_Id(-1) && !Mods_Id(3), "no choice outside the list");

    read_status = MOTECH_ERR_NOMEM;
    Test_Check(Mods_Open("u", "", save) == MOTECH_ERR_NOMEM && Mods_Count() == 0, "no memory is not a bad mod");
    read_status = MOTECH_ERR_INVALID;
    Test_Check(Mods_Open("u", "", save) == MOTECH_OK && Mods_Count() == 2, "an unreadable mod.json leaves its mod out");
    read_status = MOTECH_OK;

    char far_user[5000];
    memset(far_user, 'u', sizeof far_user - 1);
    far_user[sizeof far_user - 1] = '\0';
    Test_Check(Mods_Open(far_user, "", save) == MOTECH_ERR_INVALID && Mods_Count() == 0, "a path past the limit");
    Test_Check(Mods_Open("", "", save) == MOTECH_ERR_INVALID && Mods_Open(NULL, "", save) == MOTECH_ERR_INVALID,
               "no user directory");
}

static void additive_packs(void) {
    static const Folder mods[] = {{"alpha", NULL, MOTECH_FS_DIR}, {"fixture", NULL, MOTECH_FS_DIR},
                                  {"yard", NULL, MOTECH_FS_DIR}};
    folders = mods;
    folder_count = 3;
    Test_Check(Mods_Open("u", "", save) == MOTECH_OK && Mods_Count() == 2, "a folder of mods/ with an additive pack is left out");
    Test_Check(Mods_Follow("fixture") == MOTECH_ERR_NOT_FOUND && Mods_Follow("yard") == MOTECH_ERR_NOT_FOUND,
               "and cannot be chosen");
}

static void choosing(void) {
    static const Folder mods[] = {{"alpha", NULL, MOTECH_FS_DIR}};
    folders = mods;
    folder_count = 1;
    Test_Check(Mods_Open("u", NULL, save) == MOTECH_OK && Mods_Current() == 0, "vanilla without a setting");
    Mods_Select(7);
    Mods_Select(-1);
    Mods_Select(0);
    Test_Check(!Mods_Saving() && !queued, "nothing to save");
    Mods_Select(1);
    Test_Check(Mods_Saving() && queued && Mods_Current() == 0, "the save waits for the main thread");
    queued(NULL);
    Test_Check(!Mods_Saving() && Mods_Current() == 1 && strcmp(saved, "alpha") == 0, "then it is stored");

    save_refused = true;
    Mods_Select(0);
    queued(NULL);
    Test_Check(!Mods_Saving() && Mods_Current() == 1, "a refused save keeps the choice");
    save_refused = false;
    queue_refused = true;
    Mods_Select(0);
    Test_Check(!Mods_Saving() && Mods_Current() == 1, "a call that was never queued leaves nothing pending");
    queue_refused = false;

    queued = NULL;
    Mods_Select(0);
    Mods_Close();
    queued(NULL);
    Test_Check(Mods_Count() == 0 && strcmp(saved, "alpha") == 0, "a save that lands after the close does nothing");
}

int main(void) {
    listing();
    additive_packs();
    choosing();
    return 0;
}
