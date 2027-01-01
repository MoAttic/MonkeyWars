/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * The mod list and the choice of the next start. A mod is a folder below <user>/mods that Pack_MountGame mounts over
 * base. The folder name is the mod id, the optional mod.json of the folder (version 1.1) gives the display name.
 */
#include "pack_mods.h"

#include <SDL3/SDL.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "com_json.h"
#include "motech/fs.h"
#include "motech/pack.h"
#include "motech/utf8.h"

/** The longest path of a mod folder or its mod.json. */
enum { PATH_BYTES = 4096, MOD_JSON_LIMIT = 65536 };

typedef struct {
    char *id, *name;
} Mod;

static Mod *choices;
static size_t choice_count, choice_capacity;
static atomic_int selected, pending = -1;
static ModSave save_choice;

/**
 * Copies a string to the heap.
 * @param text The text.
 * @return The copy, nullptr when memory is gone.
 */
static char *copy_text(const char *text)
{
    const size_t size = strlen(text) + 1;
    char *copy = malloc(size);
    if (copy) memcpy(copy, text, size);
    return copy;
}

/**
 * Appends a choice and takes both strings.
 * @param id The mod folder name, empty for vanilla.
 * @param name The display name.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM, in which case both strings are freed.
 */
static int add_choice(char *id, char *name)
{
    if (id && name && choice_count == choice_capacity) {
        const size_t grown = choice_capacity ? choice_capacity * 2 : 8;
        Mod *bigger = realloc(choices, grown * sizeof *bigger);
        if (bigger) {
            choices = bigger;
            choice_capacity = grown;
        }
    }
    if (!id || !name || choice_count == choice_capacity) {
        free(id);
        free(name);
        return MOTECH_ERR_NOMEM;
    }
    choices[choice_count++] = (Mod){id, name};
    return MOTECH_OK;
}

/**
 * Takes the name of a mod.json as a name of one line.
 * @param text The bytes, nullptr for none.
 * @param length Their count.
 * @param name Receives the name.
 * @return true for UTF-8 text that is not empty and has no control character.
 */
static bool name_take(const char *text, size_t length, MoTechUtf8 *name)
{
    if (!text || length == 0) return false;
    for (size_t i = 0; i < length; ++i)
        if ((unsigned char)text[i] < ' ' || text[i] == 0x7F) return false;
    return motech_utf8_view(text, length, name) == MOTECH_OK;
}

/**
 * Copies a name to the heap.
 * @param name The name.
 * @return The copy, nullptr when memory is gone.
 */
static char *copy_name(MoTechUtf8 name)
{
    char *copy = malloc(name.utf8_size + 1);
    if (copy && motech_utf8_copy(name, copy, name.utf8_size + 1) == MOTECH_OK) return copy;
    free(copy);
    return nullptr;
}

/**
 * Finds the display name of a mod folder from its mod.json.
 * A folder without mod.json is named by its id. A mod.json that is not a version 1.1 object, or whose name is
 * empty, has a control character or is no UTF-8, is an error. Any other letter stays as it is.
 * @param user The user directory.
 * @param id The mod folder name.
 * @param name Receives the display name on success, a heap string.
 * @return MOTECH_OK, MOTECH_ERR_FORMAT for a bad mod.json or MOTECH_ERR_NOMEM.
 */
static int display_name(const char *user, const char *id, char **name)
{
    const MoTechFs *fs = motech_fs_host();
    char path[PATH_BYTES];
    if (snprintf(path, sizeof path, "%s/" MOTECH_PACK_MODS_DIR "/%s/mod.json", user, id) >= (int)sizeof path)
        return MOTECH_ERR_INVALID;
    if (fs->kind(fs->self, path) == MOTECH_FS_MISSING) {
        *name = copy_text(id);
        return *name ? MOTECH_OK : MOTECH_ERR_NOMEM;
    }
    void *bytes = nullptr;
    size_t size = 0;
    const int read = fs->read(fs->self, path, MOD_JSON_LIMIT, &bytes, &size);
    if (read != MOTECH_OK) return read == MOTECH_ERR_NOMEM ? read : MOTECH_ERR_FORMAT;
    Com_Json *info = Com_JsonParse(bytes, size);
    free(bytes);
    size_t version_length = 0, name_length = 0;
    const char *version = Com_JsonGetString(Com_JsonMember(info, "version"), &version_length);
    const char *title = Com_JsonGetString(Com_JsonMember(info, "name"), &name_length);
    int status = MOTECH_OK;
    const bool unversioned = !Com_JsonIsObject(info) || !version || version_length != 3;
    const bool named = Com_JsonContains(info, "name");
    MoTechUtf8 shown = {};
    const bool misnamed = named && !name_take(title, name_length, &shown);
    if (unversioned || memcmp(version, "1.1", 3) != 0 || misnamed)
        status = MOTECH_ERR_FORMAT;
    else {
        *name = named ? copy_name(shown) : copy_text(id);
        if (!*name) status = MOTECH_ERR_NOMEM;
    }
    Com_JsonFree(info);
    return status;
}

typedef struct {
    const char *user;
} Listing;

/**
 * Tells whether a folder of <user>/mods holds an additive pack, which nothing reads there.
 * @param user The user directory.
 * @param entry The folder name.
 * @return true when it holds <entry>.rompack or <entry>.modpak.
 */
static bool additive(const char *user, const char *entry)
{
    static const char *const kinds[] = {"rompack", "modpak"};
    const MoTechFs *fs = motech_fs_host();
    for (size_t i = 0; i < 2; ++i) {
        char path[PATH_BYTES];
        if (snprintf(path, sizeof path, "%s/" MOTECH_PACK_MODS_DIR "/%s/%s.%s", user, entry, entry, kinds[i]) <
                (int)sizeof path &&
            fs->kind(fs->self, path) == MOTECH_FS_FILE)
            return true;
    }
    return false;
}

/**
 * Receives one entry name of <user>/mods.
 * @param user The Listing.
 * @param entry The entry name.
 * @return 0 to go on, or a nonzero status that stops the listing.
 */
static int collect(void *user, const char *entry)
{
    Listing *listing = user;
    const MoTechFs *fs = motech_fs_host();
    char path[PATH_BYTES];
    /* A folder whose mod.json would not fit a path is left out, so it does not stop the listing of the others. */
    const int length = snprintf(path, sizeof path, "%s/" MOTECH_PACK_MODS_DIR "/%s", listing->user, entry);
    if (length >= (int)(sizeof path - (sizeof "/mod.json" - 1)) || fs->kind(fs->self, path) != MOTECH_FS_DIR) return 0;
    if (additive(listing->user, entry)) {
        (void)fprintf(stderr, "mods: %s holds an additive pack, which belongs in packs/, and is left out\n", entry);
        return 0;
    }
    if (!motech_pack_name_valid(entry)) {
        (void)fprintf(stderr, "mods: %s is not a valid mod name (a-z 0-9 _ -) and is left out\n", entry);
        return 0;
    }
    char *name = nullptr;
    const int status = display_name(listing->user, entry, &name);
    if (status == MOTECH_ERR_FORMAT) {
        (void)fprintf(stderr, "mods: %s has no valid mod.json (version 1.1, a name of one line) and is left out\n", entry);
        return 0;
    }
    if (status != MOTECH_OK) return status;
    return add_choice(copy_text(entry), name);
}

/**
 * Orders two choices by id.
 * @param a First choice.
 * @param b Second choice.
 * @return The strcmp order of the ids.
 */
static int by_id(const void *a, const void *b)
{
    return strcmp(((const Mod *)a)->id, ((const Mod *)b)->id);
}

int Mods_Open(const char *user, const char *fs_game, ModSave save)
{
    Mods_Close();
    if (!user || !*user) return MOTECH_ERR_INVALID;
    save_choice = save;
    int status = add_choice(copy_text(""), copy_text("Vanilla"));
    char dir[PATH_BYTES];
    const MoTechFs *fs = motech_fs_host();
    if (status == MOTECH_OK && snprintf(dir, sizeof dir, "%s/" MOTECH_PACK_MODS_DIR, user) >= (int)sizeof dir)
        status = MOTECH_ERR_INVALID;
    if (status == MOTECH_OK && fs->kind(fs->self, dir) == MOTECH_FS_DIR) {
        Listing listing = {user};
        status = fs->list(fs->self, dir, collect, &listing);
    }
    if (status == MOTECH_OK && choice_count > 1) qsort(choices + 1, choice_count - 1, sizeof *choices, by_id);
    if (status == MOTECH_OK) status = Mods_Follow(fs_game);
    if (status != MOTECH_OK) Mods_Close();
    return status;
}

void Mods_Close(void)
{
    for (size_t i = 0; i < choice_count; ++i) {
        free(choices[i].id);
        free(choices[i].name);
    }
    free(choices);
    choices = nullptr;
    choice_count = choice_capacity = 0;
    atomic_store(&selected, 0);
    atomic_store(&pending, -1);
    save_choice = nullptr;
}

int Mods_Count(void)
{
    return (int)choice_count;
}

const char *Mods_Name(int index)
{
    return index >= 0 && (size_t)index < choice_count ? choices[index].name : nullptr;
}

const char *Mods_Id(int index)
{
    return index >= 0 && (size_t)index < choice_count ? choices[index].id : nullptr;
}

int Mods_Current(void)
{
    return atomic_load(&selected);
}

bool Mods_Saving(void)
{
    return atomic_load(&pending) >= 0;
}

/**
 * Stores the pending choice on the main thread.
 * @param unused Not used.
 */
static void SDLCALL save_pending(void *unused)
{
    (void)unused;
    const int index = atomic_load(&pending);
    if (index < 0 || index >= Mods_Count()) return;
    if (save_choice && save_choice(choices[index].id)) atomic_store(&selected, index);
    atomic_store(&pending, -1);
}

void Mods_Select(int index)
{
    int idle = -1;
    if (!save_choice || index < 0 || index >= Mods_Count())
        return;
    if (index == atomic_load(&selected) || !atomic_compare_exchange_strong(&pending, &idle, index))
        return;
    if (!SDL_RunOnMainThread(save_pending, nullptr, false)) atomic_store(&pending, -1);
}

int Mods_Follow(const char *fs_game)
{
    if (!fs_game || !*fs_game) {
        atomic_store(&selected, 0);
        return MOTECH_OK;
    }
    for (size_t i = 1; i < choice_count; ++i)
        if (!strcmp(choices[i].id, fs_game)) {
            atomic_store(&selected, (int)i);
            return MOTECH_OK;
        }
    return MOTECH_ERR_NOT_FOUND;
}
