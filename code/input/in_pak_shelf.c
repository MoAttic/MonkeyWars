/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The shelf of Controller Paks. See in_pak_shelf.h.
 */
#include "in_pak_shelf.h"

#include <stdio.h>
#include <string.h>

#include "in_pak.h"
#include "motech/status.h"
#include "qcommon/com_seat.h"

/** The pak a new machine starts with, which its players share. */
static const char first_pak[] = "controller-pak-1.mpk";

static MoTechCvarRegistry *cvars;
static char shelf[IN_PAK_SHELF_PATH];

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
        /* The first player always has a pak. The others may stay unplugged. */
        const char *held = player == 0 ? IN_PakShelfPath(0) : slot_text(player);
        const int status = held[0] ? MOTECH_OK : slot_set(player, path);
        if (status != MOTECH_OK)
            return status;
    }
    return MOTECH_OK;
}

const char *IN_PakShelfPath(int player)
{
    const char *text = cvars && player >= 0 && player < IN_PAK_SLOTS ? slot_text(player) : "";
    return strcmp(text, IN_PAK_UNPLUGGED) == 0 ? "" : text;
}
