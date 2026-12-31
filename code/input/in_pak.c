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
#include "qcommon/com_format.h"

enum { PATH_MAX_BYTES = 512, QUIET_CALLS = 30 };

typedef struct PakCard {
    char path[PATH_MAX_BYTES];
    uint8_t ram[IN_CPAK_BYTES];
    uint8_t dex_header[IN_CPAK_DEX_HEADER];
    int slots;    /* how many players have it in their controllers, 0 for a free place */
    bool ok;      /* the file is a card */
    bool dex;     /* the file is a DexDrive container */
    bool dirty;   /* the card in memory is newer than the file */
    bool failing; /* the last save failed and was reported */
    unsigned quiet;
} PakCard;

/** The controller of one player. */
typedef struct PakSlot {
    const MoTechCvar *cvar;
    char *refused; /* the over long path already reported */
    PakCard *card; /* the card in it, or nullptr */
} PakSlot;

/* A slot holds one card at most, so there is a free place whenever a slot has let go of its own. */
static PakCard cards[IN_PAK_SLOTS];
static PakSlot slots[IN_PAK_SLOTS];
static const MoTechFs *fs;

/**
 * Registers the in_pak cvar of every slot and remembers the file seam.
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
    for (int player = 0; player < IN_PAK_SLOTS; ++player) {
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
 * Writes a card through the file seam.
 * @param card The card.
 * @return MOTECH_OK, or MOTECH_ERR_IO.
 */
static int save_card(PakCard *card)
{
    static uint8_t joined[IN_CPAK_DEX_BYTES];
    const void *data = card->ram;
    size_t size = sizeof card->ram;
    if (card->dex) {
        memcpy(joined, card->dex_header, IN_CPAK_DEX_HEADER);
        memcpy(joined + IN_CPAK_DEX_HEADER, card->ram, sizeof card->ram);
        data = joined;
        size = sizeof joined;
    }
    if (fs->write(fs->self, card->path, data, size) != MOTECH_OK) {
        if (!card->failing)
            IN_Log(MOTECH_LOG_ERROR, "the Controller Pak %s stays in memory and the save is tried again", card->path);
        card->failing = true;
        return MOTECH_ERR_IO;
    }
    if (card->failing)
        IN_Log(MOTECH_LOG_INFO, "the Controller Pak %s is saved again", card->path);
    card->failing = false;
    card->dirty = false;
    return MOTECH_OK;
}

/**
 * Loads the file of a card, or makes a new card when the file does not exist.
 * @param card The card with its path set.
 */
static void load_card(PakCard *card)
{
    card->ok = card->dex = card->dirty = card->failing = false;
    card->quiet = 0;
    const MoTechFsKind kind = fs->kind(fs->self, card->path);
    if (kind == MOTECH_FS_DIR) {
        IN_Log(MOTECH_LOG_ERROR, "the Controller Pak %s is a folder, the slot stays empty", card->path);
        return;
    }
    if (kind == MOTECH_FS_MISSING) {
        IN_CpakFormat(card->ram);
        card->ok = save_card(card) == MOTECH_OK;
        if (!card->ok)
            IN_Log(MOTECH_LOG_ERROR, "cannot create the Controller Pak %s, the slot stays empty", card->path);
        return;
    }
    void *data = nullptr;
    size_t size = 0;
    if (fs->read(fs->self, card->path, IN_CPAK_DEX_BYTES + 1, &data, &size) != MOTECH_OK) {
        IN_Log(MOTECH_LOG_ERROR, "cannot read the Controller Pak %s, the slot stays empty", card->path);
        return;
    }
    if (size == IN_CPAK_BYTES) {
        memcpy(card->ram, data, sizeof card->ram);
        card->ok = true;
    } else if (size == IN_CPAK_DEX_BYTES && !memcmp(data, IN_CPAK_DEX_MAGIC, IN_CPAK_DEX_MAGIC_BYTES)) {
        memcpy(card->dex_header, data, IN_CPAK_DEX_HEADER);
        memcpy(card->ram, (const uint8_t *)data + IN_CPAK_DEX_HEADER, sizeof card->ram);
        card->dex = true;
        card->ok = true;
    } else {
        IN_Log(MOTECH_LOG_ERROR, "Controller Pak %s is not a 32 KiB image or a DexDrive file, the slot stays empty", card->path);
    }
    free(data);
}

/**
 * Gives the path a slot names.
 * @param slot The slot.
 * @return The path, empty for a slot with no pak and for an unplugged one.
 */
static const char *wanted_path(const PakSlot *slot)
{
    const char *path = slot->cvar ? slot->cvar->string : "";
    return strcmp(path, IN_PAK_UNPLUGGED) == 0 ? "" : path;
}

/**
 * Gives the path a slot stands on.
 * @param slot The slot.
 * @return The path of its card or the one refused, empty for a slot with neither.
 */
static const char *held_path(const PakSlot *slot)
{
    if (slot->refused)
        return slot->refused;
    return slot->card ? slot->card->path : "";
}

/**
 * Takes the card of a path: the one another player has in already, or a card loaded into a free place.
 * @param path The path, which fits a card.
 * @return The card, with one more player on it.
 */
static PakCard *take_card(const char *path)
{
    PakCard *place = nullptr;
    for (int i = 0; i < IN_PAK_SLOTS; ++i) {
        if (cards[i].slots == 0) {
            place = place ? place : &cards[i];
        } else if (strcmp(cards[i].path, path) == 0) {
            ++cards[i].slots;
            return &cards[i];
        }
    }
    if (!place) {
        (void)fprintf(stderr, "input: %d Controller Pak slots hold more cards than there are\n", (int)IN_PAK_SLOTS);
        abort();
    }
    Com_Text(place->path, sizeof place->path, "%s", path);
    place->slots = 1;
    load_card(place);
    return place;
}

/**
 * Finds the slot of a player and brings it to the card its cvar names. A changed card that cannot be saved stays in the slot
 * until it is, even after the cvar names another file, so a switch never loses it.
 * @param player Zero based player.
 * @return The slot, or nullptr for a bad player.
 */
static PakSlot *slot_of(int player)
{
    if (player < 0 || player >= IN_PAK_SLOTS || !fs)
        return nullptr;
    PakSlot *slot = &slots[player];
    const char *path = wanted_path(slot);
    if (strcmp(held_path(slot), path) == 0)
        return slot;
    PakCard *card = slot->card;
    if (card) {
        const bool last = card->slots == 1 && card->ok && card->dirty;
        if (last && save_card(card) != MOTECH_OK)
            return slot;
        --card->slots;
        slot->card = nullptr;
    }
    free(slot->refused);
    slot->refused = nullptr;
    if (strlen(path) >= sizeof cards[0].path) {
        IN_Log(MOTECH_LOG_ERROR, "the path of in_pak%d is too long", player + 1);
        slot->refused = strdup(path);
        if (!slot->refused)
            IN_Log(MOTECH_LOG_ERROR, "no memory to keep the refused path of in_pak%d", player + 1);
    } else if (path[0]) {
        slot->card = take_card(path);
    }
    return slot;
}

/**
 * Finds the card of a player. It loads on first use.
 * @param player Zero based player.
 * @return The card, or nullptr for a bad player or a slot without one.
 */
static PakCard *card_of(int player)
{
    const PakSlot *slot = slot_of(player);
    return slot && slot->card && slot->card->ok ? slot->card : nullptr;
}

/**
 * Tells what the slot of a player holds.
 * @param player Zero based player.
 * @return The health of the slot, IN_PAK_ABSENT for a player out of range.
 */
IN_PakHealth IN_PakCheck(int player)
{
    const PakCard *card = card_of(player);
    if (card)
        return IN_CpakOk(card->ram) ? IN_PAK_READY : IN_PAK_UNUSABLE;
    const PakSlot *slot = slot_of(player);
    return slot && held_path(slot)[0] ? IN_PAK_UNUSABLE : IN_PAK_ABSENT;
}

bool IN_PakShared(int player, int other)
{
    const PakCard *card = card_of(player);
    return card && card == card_of(other);
}

/**
 * Tests for a card image.
 * @param player Zero based player.
 * @return True when the slot holds a loaded card. The card loads on first use.
 */
bool IN_PakPresent(int player)
{
    return card_of(player) != nullptr;
}

/**
 * Gives the card image of a player.
 * @param player Zero based player.
 * @return The 32 KiB image, or nullptr when the slot has no card.
 */
uint8_t *IN_PakImage(int player)
{
    PakCard *card = card_of(player);
    return card ? card->ram : nullptr;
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
    PakCard *card = card_of(player);
    if (!card)
        return MOTECH_ERR_NOT_FOUND;
    if (offset > IN_CPAK_BYTES || length > IN_CPAK_BYTES - offset)
        return MOTECH_ERR_INVALID;
    card->dirty = true;
    card->quiet = 0;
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
    for (int i = 0; i < IN_PAK_SLOTS; ++i) {
        PakCard *card = &cards[i];
        if (!card->slots || !card->ok || !card->dirty)
            continue;
        if (card->quiet < QUIET_CALLS)
            ++card->quiet;
        if (!force && card->quiet < QUIET_CALLS)
            continue;
        if (save_card(card) != MOTECH_OK)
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
    for (int i = 0; i < IN_PAK_SLOTS; ++i) {
        cards[i].slots = 0;
        slots[i].card = nullptr;
        free(slots[i].refused);
        slots[i].refused = nullptr;
    }
    return result;
}

int IN_PakReload(int player)
{
    if (player < 0 || player >= IN_PAK_SLOTS || !fs)
        return MOTECH_ERR_INVALID;
    PakSlot *slot = &slots[player];
    PakCard *card = slot->card;
    if (card && strcmp(card->path, wanted_path(slot)) == 0) {
        load_card(card);
    } else if (card) {
        --card->slots;
        slot->card = nullptr;
    }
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
    const PakCard *card = card_of(player);
    if (!card)
        return player < 0 || player >= IN_PAK_SLOTS ? MOTECH_ERR_INVALID : MOTECH_ERR_NOT_FOUND;
    memcpy(out, card->ram + (size_t)page * IN_PAK_BLOCK_BYTES, IN_PAK_BLOCK_BYTES);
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
    PakCard *card = card_of(player);
    if (!card)
        return player < 0 || player >= IN_PAK_SLOTS ? MOTECH_ERR_INVALID : MOTECH_ERR_NOT_FOUND;
    memcpy(card->ram + (size_t)page * IN_PAK_BLOCK_BYTES, in, IN_PAK_BLOCK_BYTES);
    return IN_PakCommit(player, page * IN_PAK_BLOCK_BYTES, IN_PAK_BLOCK_BYTES);
}
