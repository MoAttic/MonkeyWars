/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The shelf of Controller Paks. See in_pak_shelf.h.
 */
#include "in_pak_shelf.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "in_pak.h"
#include "motech/status.h"
#include "qcommon/com_seat.h"

static const char extension[] = ".mpk";

/** The pak a new machine starts with, which its players share. */
static const char first_pak[] = "controller-pak-1.mpk";

static MoTechCvarRegistry *cvars;
static const MoTechFs *files;
static char shelf[IN_PAK_SHELF_PATH];

/** The paks a listing has found so far. */
typedef struct Listing {
    IN_PakShelfFile *out;
    int count, capacity;
} Listing;

/**
 * Gives the text of the slot of a player.
 * @param player Zero based player.
 * @return The path of a pak, IN_PAK_UNPLUGGED, or empty for a slot that was never given one.
 */
static const char *slot_text(int player)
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
    char path[IN_PAK_SHELF_PATH];
    const int length = snprintf(path, sizeof path, "%s/%s", shelf, first_pak);
    if (length < 0 || length >= (int)sizeof path)
        return MOTECH_ERR_INVALID;
    const char *owned = IN_PakShelfPath(0);
    if (strlen(owned) < sizeof path && owned[0])
        memcpy(path, owned, strlen(owned) + 1);
    for (int player = 0; player < IN_PAK_SLOTS; ++player) {
        const int status = slot_text(player)[0] ? MOTECH_OK : slot_set(player, path);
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

const char *IN_PakShelfPath(int player)
{
    const char *text = cvars && player >= 0 && player < IN_PAK_SLOTS ? slot_text(player) : "";
    return strcmp(text, IN_PAK_UNPLUGGED) == 0 ? "" : text;
}

int IN_PakShelfPlug(int player, const char *path)
{
    char before[IN_PAK_SHELF_PATH];
    const bool player_ok = player >= 0 && player < IN_PAK_SLOTS;
    const bool path_ok = path && path[0];
    if (!files || !player_ok || !path_ok)
        return MOTECH_ERR_INVALID;
    if (strlen(path) >= sizeof before || strlen(slot_text(player)) >= sizeof before)
        return MOTECH_ERR_INVALID;
    if (IN_PakFlush(1) != MOTECH_OK)
        return MOTECH_ERR_IO;
    memcpy(before, slot_text(player), strlen(slot_text(player)) + 1);
    const int status = slot_set(player, path);
    if (status != MOTECH_OK)
        return status;
    if (IN_PakCheck(player) == IN_PAK_READY)
        return MOTECH_OK;
    const int restored = slot_set(player, before);
    return restored != MOTECH_OK ? restored : MOTECH_ERR_FORMAT;
}

int IN_PakShelfUnplug(int player)
{
    if (!files || player < 0 || player >= IN_PAK_SLOTS)
        return MOTECH_ERR_INVALID;
    if (IN_PakFlush(1) != MOTECH_OK)
        return MOTECH_ERR_IO;
    return slot_set(player, IN_PAK_UNPLUGGED);
}
