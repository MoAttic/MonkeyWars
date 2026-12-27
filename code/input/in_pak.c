/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Controller Pak card store: one 32 KiB card file per player, held in memory and saved whole.
 */
#include "in_pak.h"
#include "qcommon/com_seat.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "in_actions.h"
#include "in_log.h"
#include "in_plugin.h"
#include "motech/engine.h"

enum { PATH_MAX_BYTES = 512, QUIET_CALLS = 30 };

typedef struct PakSlot {
    const MoTechCvar *cvar;
    char path[PATH_MAX_BYTES];
    char *refused; /* the over long path already reported */
    uint8_t ram[IN_CPAK_BYTES];
    uint8_t dex_header[IN_CPAK_DEX_HEADER];
    bool loaded;  /* the load ran, with or without a card */
    bool ok;      /* a card is in the slot */
    bool dex;     /* the file is a DexDrive container */
    bool dirty;   /* the card in memory is newer than the file */
    bool failing; /* the last save failed and was reported */
    unsigned quiet;
} PakSlot;

static PakSlot slots[IN_PLAYERS];
static const MoTechFs *fs;

/**
 * Registers the in_pak1 to in_pak4 cvars and remembers the file seam.
 * @param registry The cvar registry of the engine.
 * @param seam The file seam every card read and write goes through.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a missing registry or seam, or MOTECH_ERR_CONTRACT when the registry refuses a
 * cvar.
 */
int IN_PakInit(MoTechCvarRegistry *registry, const MoTechFs *seam)
{
    if (!registry || !seam)
        return MOTECH_ERR_INVALID;
    if (!seam->kind || !seam->read || !seam->write)
        return MOTECH_ERR_INVALID;
    fs = seam;
    for (int player = 0; player < IN_PLAYERS; ++player) {
        char name[16];
        if (Com_PakCvarName(player, name, sizeof name) != COM_SEAT_OK) {
            IN_Log(MOTECH_LOG_ERROR, "the Controller Pak slot %d has no cvar name", player);
            return MOTECH_ERR_CONTRACT;
        }
        slots[player].cvar = motech_cvar_register(registry, name, "", MOTECH_CVAR_ARCHIVE);
        if (!slots[player].cvar) {
            IN_Log(MOTECH_LOG_ERROR, "the cvar %s is refused", name);
            return MOTECH_ERR_CONTRACT;
        }
    }
    return MOTECH_OK;
}

/**
 * Writes the card of a slot through the file seam.
 * @param slot The slot.
 * @return MOTECH_OK, or MOTECH_ERR_IO.
 */
static int save_slot(PakSlot *slot)
{
    static uint8_t joined[IN_CPAK_DEX_BYTES];
    const void *data = slot->ram;
    size_t size = sizeof slot->ram;
    if (slot->dex) {
        memcpy(joined, slot->dex_header, IN_CPAK_DEX_HEADER);
        memcpy(joined + IN_CPAK_DEX_HEADER, slot->ram, sizeof slot->ram);
        data = joined;
        size = sizeof joined;
    }
    if (fs->write(fs->self, slot->path, data, size) != MOTECH_OK) {
        if (!slot->failing)
            IN_Log(MOTECH_LOG_ERROR, "the Controller Pak %s stays in memory and the save is tried again", slot->path);
        slot->failing = true;
        return MOTECH_ERR_IO;
    }
    if (slot->failing)
        IN_Log(MOTECH_LOG_INFO, "the Controller Pak %s is saved again", slot->path);
    slot->failing = false;
    slot->dirty = false;
    return MOTECH_OK;
}

/**
 * Loads the card file of a slot, or makes a new card when the file does not exist.
 * @param slot The slot with its path set.
 */
static void load_slot(PakSlot *slot)
{
    const MoTechFsKind kind = fs->kind(fs->self, slot->path);
    if (kind == MOTECH_FS_DIR) {
        IN_Log(MOTECH_LOG_ERROR, "the Controller Pak %s is a folder, the slot stays empty", slot->path);
        return;
    }
    if (kind == MOTECH_FS_MISSING) {
        IN_CpakFormat(slot->ram);
        slot->ok = save_slot(slot) == MOTECH_OK;
        if (!slot->ok)
            IN_Log(MOTECH_LOG_ERROR, "cannot create the Controller Pak %s, the slot stays empty", slot->path);
        return;
    }
    void *data = nullptr;
    size_t size = 0;
    if (fs->read(fs->self, slot->path, IN_CPAK_DEX_BYTES + 1, &data, &size) != MOTECH_OK) {
        IN_Log(MOTECH_LOG_ERROR, "cannot read the Controller Pak %s, the slot stays empty", slot->path);
        return;
    }
    if (size == IN_CPAK_BYTES) {
        memcpy(slot->ram, data, sizeof slot->ram);
        slot->ok = true;
    } else if (size == IN_CPAK_DEX_BYTES && !memcmp(data, IN_CPAK_DEX_MAGIC, IN_CPAK_DEX_MAGIC_BYTES)) {
        memcpy(slot->dex_header, data, IN_CPAK_DEX_HEADER);
        memcpy(slot->ram, (const uint8_t *)data + IN_CPAK_DEX_HEADER, sizeof slot->ram);
        slot->dex = true;
        slot->ok = true;
    } else {
        IN_Log(MOTECH_LOG_ERROR, "Controller Pak %s is not a 32 KiB image or a DexDrive file, the slot stays empty", slot->path);
    }
    free(data);
}

/**
 * Finds the slot of a player and loads its card on first use. A changed card that cannot be saved stays in the slot until
 * it is, even after the cvar names another file, so a switch never loses it.
 * @param player Zero based player.
 * @return The slot, or nullptr for a bad player or an empty slot.
 */
static PakSlot *slot_of(int player)
{
    if (player < 0 || player >= IN_PLAYERS || !fs)
        return nullptr;
    PakSlot *slot = &slots[player];
    const char *path = slot->cvar ? slot->cvar->string : "";
    if (!slot->loaded || strcmp(slot->refused ? slot->refused : slot->path, path) != 0) {
        if (slot->ok && slot->dirty && save_slot(slot) != MOTECH_OK)
            return slot;
        slot->loaded = true;
        slot->ok = false;
        slot->dex = false;
        slot->dirty = false;
        slot->failing = false;
        slot->quiet = 0;
        slot->path[0] = '\0';
        free(slot->refused);
        slot->refused = nullptr;
        if (path[0] && strlen(path) < sizeof slot->path) {
            (void)snprintf(slot->path, sizeof slot->path, "%s", path);
            load_slot(slot);
        } else if (path[0]) {
            IN_Log(MOTECH_LOG_ERROR, "the path of in_pak%d is too long", player + 1);
            slot->refused = strdup(path);
        }
    }
    return slot->ok ? slot : nullptr;
}

/**
 * Tells what the slot of a player holds.
 * @param player Zero based player.
 * @return The health of the slot, IN_PAK_ABSENT for a player out of range.
 */
IN_PakHealth IN_PakCheck(int player)
{
    const PakSlot *slot = slot_of(player);
    if (slot)
        return IN_CpakOk(slot->ram) ? IN_PAK_READY : IN_PAK_UNUSABLE;
    if (player < 0 || player >= IN_PLAYERS || !fs)
        return IN_PAK_ABSENT;
    return slots[player].path[0] || slots[player].refused ? IN_PAK_UNUSABLE : IN_PAK_ABSENT;
}

/**
 * Tests for a card image.
 * @param player Zero based player.
 * @return True when the slot holds a loaded card. The card loads on first use.
 */
bool IN_PakPresent(int player)
{
    return slot_of(player) != nullptr;
}

/**
 * Gives the card image of a player.
 * @param player Zero based player.
 * @return The 32 KiB image, or nullptr when the slot has no card.
 */
uint8_t *IN_PakImage(int player)
{
    PakSlot *slot = slot_of(player);
    return slot ? slot->ram : nullptr;
}

/**
 * Marks a range of the card image changed so the next flush saves it.
 * @param player Zero based player.
 * @param offset First changed byte.
 * @param length Number of changed bytes.
 * @return MOTECH_OK, or a negative status for a slot without a card or a range outside the card.
 */
int IN_PakCommit(int player, uint32_t offset, uint32_t length)
{
    PakSlot *slot = slot_of(player);
    if (!slot)
        return MOTECH_ERR_NOT_FOUND;
    if (offset > IN_CPAK_BYTES || length > IN_CPAK_BYTES - offset)
        return MOTECH_ERR_INVALID;
    slot->dirty = true;
    slot->quiet = 0;
    return MOTECH_OK;
}

/**
 * Saves the changed cards through the file seam.
 * @param force Nonzero saves at once, zero saves once a card was quiet for 30 calls.
 * @return MOTECH_OK, or MOTECH_ERR_IO when a card could not be saved. A failed card stays in memory and is saved again.
 */
int IN_PakFlush(int force)
{
    int result = MOTECH_OK;
    for (int player = 0; player < IN_PLAYERS; ++player) {
        PakSlot *slot = &slots[player];
        if (!slot->ok || !slot->dirty)
            continue;
        if (slot->quiet < QUIET_CALLS)
            ++slot->quiet;
        if (!force && slot->quiet < QUIET_CALLS)
            continue;
        if (save_slot(slot) != MOTECH_OK)
            result = MOTECH_ERR_IO;
    }
    return result;
}

/**
 * Saves every changed card and drops every card from memory.
 * @return MOTECH_OK, or MOTECH_ERR_IO when a save failed.
 */
int IN_PakShutdown(void)
{
    const int result = IN_PakFlush(1);
    for (int player = 0; player < IN_PLAYERS; ++player) {
        slots[player].loaded = slots[player].ok = slots[player].dirty = false;
        free(slots[player].refused);
        slots[player].refused = nullptr;
    }
    return result;
}

int IN_PakReload(int player)
{
    if (player < 0 || player >= IN_PLAYERS || !fs)
        return MOTECH_ERR_INVALID;
    PakSlot *slot = &slots[player];
    slot->loaded = false;
    slot->ok = false;
    slot->dex = false;
    slot->dirty = false;
    slot->quiet = 0;
    slot->path[0] = '\0';
    return IN_PakCheck(player) == IN_PAK_READY ? MOTECH_OK : MOTECH_ERR_NOT_FOUND;
}

/**
 * Reads one 32 byte Controller Pak block for the given player slot.
 * @param player Zero based player index.
 * @param page Zero based 32 byte block index.
 * @param out Destination buffer receiving 32 bytes.
 * @return MOTECH_OK on success or a negative MoTechStatus error code.
 */
int IN_PakRead(int player, uint32_t page, uint8_t out[32])
{
    if (!out || page >= IN_PAK_BLOCKS)
        return MOTECH_ERR_INVALID;
    PakSlot *slot = slot_of(player);
    if (!slot)
        return player < 0 || player >= IN_PLAYERS ? MOTECH_ERR_INVALID : MOTECH_ERR_NOT_FOUND;
    memcpy(out, slot->ram + (size_t)page * IN_PAK_BLOCK_BYTES, IN_PAK_BLOCK_BYTES);
    return MOTECH_OK;
}

/**
 * Writes one 32 byte Controller Pak block for the given player slot.
 * @param player Zero based player index.
 * @param page Zero based 32 byte block index.
 * @param in Source buffer holding 32 bytes to write.
 * @return MOTECH_OK on success or a negative MoTechStatus error code.
 */
int IN_PakWrite(int player, uint32_t page, const uint8_t in[32])
{
    if (!in || page >= IN_PAK_BLOCKS)
        return MOTECH_ERR_INVALID;
    PakSlot *slot = slot_of(player);
    if (!slot)
        return player < 0 || player >= IN_PLAYERS ? MOTECH_ERR_INVALID : MOTECH_ERR_NOT_FOUND;
    memcpy(slot->ram + (size_t)page * IN_PAK_BLOCK_BYTES, in, IN_PAK_BLOCK_BYTES);
    return IN_PakCommit(player, page * IN_PAK_BLOCK_BYTES, IN_PAK_BLOCK_BYTES);
}
