/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The shelf of Controller Paks. See in_pak_shelf.h.
 */
#include "in_pak_shelf.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "in_actions.h"
#include "in_pak.h"
#include "motech/status.h"
#include "qcommon/com_seat.h"

enum { NAME_TRIES = 1000 };

static const char extension[] = ".mpk";

static MoTechCvarRegistry *cvars;
static const MoTechFs *files;
static char shelf[IN_PAK_SHELF_PATH];

/** The paks a listing has found so far. */
typedef struct Listing {
    IN_PakShelfFile *out;
    int count, capacity;
} Listing;

/**
 * Gives the path in the slot of a player.
 * @param player Zero based player.
 * @return The path, empty for a slot that names no pak.
 */
static const char *slot_path(int player)
{
    char name[16];
    if (Com_PakCvarName(player, name, sizeof name) != COM_SEAT_OK)
        return "";
    const MoTechCvar *held = motech_cvar_find(cvars, name);
    return held && held->string ? held->string : "";
}

/**
 * Names the pak of a slot.
 * @param player Zero based player.
 * @param path The path.
 * @return MOTECH_OK, or the refusal of the registry.
 */
static int slot_set(int player, const char *path)
{
    char name[16];
    if (Com_PakCvarName(player, name, sizeof name) != COM_SEAT_OK)
        return MOTECH_ERR_INVALID;
    return motech_cvar_set(cvars, name, path);
}

/**
 * Finds a name on the shelf that no file and no controller has.
 * @param first The first number to try.
 * @param out Receives IN_PAK_SHELF_PATH characters.
 * @return MOTECH_OK, or MOTECH_ERR_IO when every name is taken or too long.
 */
static int free_path(int first, char out[IN_PAK_SHELF_PATH])
{
    for (int number = first; number < first + NAME_TRIES; ++number) {
        const int length = snprintf(out, IN_PAK_SHELF_PATH, "%s/controller-pak-%d%s", shelf, number, extension);
        if (length < 0 || length >= IN_PAK_SHELF_PATH)
            return MOTECH_ERR_IO;
        if (files->kind(files->self, out) == MOTECH_FS_MISSING && IN_PakShelfHolder(out) < 0)
            return MOTECH_OK;
    }
    return MOTECH_ERR_IO;
}

int IN_PakShelfOpen(MoTechCvarRegistry *registry, const MoTechFs *fs, const char *folder)
{
    const bool folder_ok = folder && folder[0];
    if (!registry || !fs || !folder_ok)
        return MOTECH_ERR_INVALID;
    const size_t length_of_folder = strlen(folder);
    if (length_of_folder >= sizeof shelf)
        return MOTECH_ERR_INVALID;
    cvars = registry;
    files = fs;
    memcpy(shelf, folder, length_of_folder + 1);
    const int made = motech_fs_mkdirs(fs, folder);
    if (made != MOTECH_OK)
        return made;
    for (int player = 0; player < IN_PLAYERS; ++player) {
        char path[IN_PAK_SHELF_PATH];
        if (slot_path(player)[0])
            continue;
        /* The slot takes back its own pak of an earlier start when nobody else has it. */
        const int length = snprintf(path, sizeof path, "%s/controller-pak-%d%s", shelf, player + 1, extension);
        if (length < 0 || length >= (int)sizeof path)
            return MOTECH_ERR_INVALID;
        int status = MOTECH_OK;
        if (IN_PakShelfHolder(path) >= 0)
            status = free_path(IN_PLAYERS + 1, path);
        if (status == MOTECH_OK)
            status = slot_set(player, path);
        if (status != MOTECH_OK)
            return status;
    }
    return MOTECH_OK;
}

/**
 * Keeps a name of the folder that is a pak.
 * @param user The listing.
 * @param name The name of the entry.
 * @return MOTECH_OK, so the listing goes on.
 */
static int keep_pak(void *user, const char *name)
{
    Listing *listing = user;
    const size_t length = strlen(name), tail = sizeof extension - 1;
    if (listing->count >= listing->capacity || length <= tail)
        return MOTECH_OK;
    for (size_t i = 0; i < tail; ++i)
        if (tolower((unsigned char)name[length - tail + i]) != extension[i])
            return MOTECH_OK;
    char *path = listing->out[listing->count].path;
    const int wrote = snprintf(path, IN_PAK_SHELF_PATH, "%s/%s", shelf, name);
    if (wrote > 0 && wrote < IN_PAK_SHELF_PATH && files->kind(files->self, path) == MOTECH_FS_FILE)
        ++listing->count;
    return MOTECH_OK;
}

/**
 * Orders two paks by path.
 * @param a An IN_PakShelfFile.
 * @param b Another one.
 * @return The sign of strcmp.
 */
static int by_path(const void *a, const void *b)
{
    const IN_PakShelfFile *left = a, *right = b;
    return strcmp(left->path, right->path);
}

int IN_PakShelfList(IN_PakShelfFile *out, int capacity)
{
    if (!files || !out || capacity <= 0)
        return MOTECH_ERR_INVALID;
    Listing listing = {.out = out, .capacity = capacity < IN_PAK_SHELF_FILES ? capacity : IN_PAK_SHELF_FILES};
    const int status = files->list(files->self, shelf, keep_pak, &listing);
    if (status != MOTECH_OK)
        return status;
    qsort(out, (size_t)listing.count, sizeof *out, by_path);
    return listing.count;
}

int IN_PakShelfHolder(const char *path)
{
    if (!cvars || !path || !path[0])
        return -1;
    for (int player = 0; player < IN_PLAYERS; ++player)
        if (strcmp(slot_path(player), path) == 0)
            return player;
    return -1;
}

int IN_PakShelfPlug(int player, const char *path)
{
    char before[IN_PAK_SHELF_PATH];
    const bool player_ok = player >= 0 && player < IN_PLAYERS;
    const bool path_ok = path && path[0];
    if (!files || !player_ok || !path_ok)
        return MOTECH_ERR_INVALID;
    if (strlen(path) >= sizeof before || strlen(slot_path(player)) >= sizeof before)
        return MOTECH_ERR_INVALID;
    const int holder = IN_PakShelfHolder(path);
    if (holder >= 0 && holder != player)
        return MOTECH_ERR_CONTRACT;
    if (IN_PakFlush(1) != MOTECH_OK)
        return MOTECH_ERR_IO;
    memcpy(before, slot_path(player), strlen(slot_path(player)) + 1);
    const int status = slot_set(player, path);
    if (status != MOTECH_OK)
        return status;
    if (IN_PakReload(player) == MOTECH_OK)
        return MOTECH_OK;
    const int restored = slot_set(player, before);
    (void)IN_PakReload(player); /* the health of the old pak shows on the pages */
    return restored != MOTECH_OK ? restored : MOTECH_ERR_FORMAT;
}

int IN_PakShelfCreate(int player)
{
    char path[IN_PAK_SHELF_PATH];
    if (!files)
        return MOTECH_ERR_INVALID;
    const int status = free_path(1, path);
    return status != MOTECH_OK ? status : IN_PakShelfPlug(player, path);
}
