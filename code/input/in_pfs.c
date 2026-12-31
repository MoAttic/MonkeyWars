/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Controller Pak file system and the Rumble Pak probe over the card store of a player.
 */
#include "in_pfs.h"

#include <string.h>

#include "in_actions.h"
#include "in_cpak.h"
#include "in_pak.h"
#include "in_plugin.h"
#include "in_sdl.h"

#define INDEX(img) ((img) + (size_t)IN_CPAK_PAGE)
#define NOTE(img, n) ((img) + (size_t)3 * IN_CPAK_PAGE + (size_t)(n) * IN_CPAK_NOTE_BYTES)
#define DATA_PAGES (IN_CPAK_PAGES - IN_CPAK_FIRST_DATA_PAGE)

static bool initialized[IN_PLAYERS];

/**
 * Reads a 16 bit value in card order.
 * @param p Source.
 * @return The value.
 */
static uint16_t get16(const uint8_t *p)
{
    return (uint16_t)(((uint32_t)p[0] << 8u) | (uint32_t)p[1]);
}

/**
 * Reads a 32 bit value in card order.
 * @param p Source.
 * @return The value.
 */
static uint32_t get32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24u) | ((uint32_t)p[1] << 16u) | ((uint32_t)p[2] << 8u) | (uint32_t)p[3];
}

/**
 * Writes a 16 bit value in card order.
 * @param p Destination.
 * @param v Value.
 */
static void put16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)((uint32_t)v >> 8u);
    p[1] = (uint8_t)v;
}

/**
 * Writes a 32 bit value in card order.
 * @param p Destination.
 * @param v Value.
 */
static void put32(uint8_t *p, uint32_t v)
{
    put16(p, (uint16_t)(v >> 16u));
    put16(p + 2, (uint16_t)v);
}

/**
 * Tests a note for use. A note holds a file when its first page is a data page.
 * Note layout: game code @0, company @4, first page @6, status @8, extension @0xC (4), name @0x10 (16).
 * @param note The 32 byte note.
 * @return Nonzero when the note holds a file.
 */
static int note_used(const uint8_t *note)
{
    const uint16_t first = get16(note + 6);
    return first >= IN_CPAK_FIRST_DATA_PAGE && first < IN_CPAK_PAGES;
}

/**
 * Gives the card image of a usable slot.
 * @param player Zero based player.
 * @param image Receives the image.
 * @return 0, PFS_ERR_INVALID for a slot that never initialised, PFS_ERR_NOPACK for a card that left.
 */
static int32_t usable(int player, uint8_t **image)
{
    if (player < 0 || player >= IN_PLAYERS || !initialized[player])
        return PFS_ERR_INVALID;
    *image = IN_PakImage(player);
    return *image ? 0 : PFS_ERR_NOPACK;
}

/**
 * Tests a data page number.
 * @param page Page number.
 * @return Nonzero for a page of the data area.
 */
static int page_valid(unsigned page)
{
    return page >= IN_CPAK_FIRST_DATA_PAGE && page < IN_CPAK_PAGES;
}

/**
 * Seals the index table and saves it and the changed range.
 * @param player Zero based player.
 * @param image The card image.
 * @param offset First changed byte after the index.
 * @param length Number of changed bytes, 0 for none.
 * @return 0, or PFS_ERR_CONTRFAIL.
 */
static int32_t commit(int player, uint8_t *image, uint32_t offset, uint32_t length)
{
    IN_CpakIndexSeal(image);
    if (IN_PakCommit(player, IN_CPAK_PAGE, 2 * IN_CPAK_PAGE) != MOTECH_OK)
        return PFS_ERR_CONTRFAIL;
    if (length && IN_PakCommit(player, offset, length) != MOTECH_OK)
        return PFS_ERR_CONTRFAIL;
    return 0;
}

/**
 * Tests whether a card answers in the slot.
 * @param player Zero based player.
 * @return 0 when a card answers, PFS_ERR_NOPACK when not.
 */
int32_t IN_PfsStatus(int player)
{
    return IN_PakPresent(player) ? 0 : PFS_ERR_NOPACK;
}

/**
 * Checks and repairs the file system of the card and makes it usable for the other calls.
 * A call that fails leaves the player uninitialised, also after an earlier call that succeeded.
 * @param player Zero based player.
 * @return 0, or a PFS_ERR code.
 */
int32_t IN_PfsInit(int player)
{
    if (player < 0 || player >= IN_PLAYERS)
        return PFS_ERR_NOPACK;
    initialized[player] = false;
    const int32_t status = IN_PfsStatus(player);
    if (status)
        return status;
    uint8_t *image = IN_PakImage(player);
    if (IN_CpakIdFind(image) < 0)
        return PFS_ERR_ID_FATAL;
    if (!IN_CpakIndexOk(INDEX(image))) {
        if (!IN_CpakIndexOk(INDEX(image) + IN_CPAK_PAGE))
            return PFS_ERR_INCONSISTENT;
        memcpy(INDEX(image), INDEX(image) + IN_CPAK_PAGE, IN_CPAK_PAGE); /* repair from the copy */
        if (commit(player, image, 0, 0) != 0)
            return PFS_ERR_CONTRFAIL;
    }
    initialized[player] = true;
    return 0;
}

/**
 * Counts the free data pages.
 * @param image The card image.
 * @return The number of free pages.
 */
static unsigned count_free(const uint8_t *image)
{
    unsigned n = 0;
    for (size_t i = IN_CPAK_FIRST_DATA_PAGE; i < IN_CPAK_PAGES; i++)
        n += get16(INDEX(image) + i * 2) == IN_CPAK_INDEX_FREE;
    return n;
}

/**
 * Counts the pages of a file, following the chain. A sound chain ends in the end mark. A link out of the data area, or a
 * loop, is damage.
 * @param image The card image.
 * @param first First page of the file.
 * @return The number of pages, or 0 for a damaged chain.
 */
static unsigned chain_length(const uint8_t *image, unsigned first)
{
    unsigned n = 0;
    unsigned page = first;
    while (page_valid(page)) {
        if (++n > DATA_PAGES)
            return 0;
        page = get16(INDEX(image) + (size_t)page * 2);
    }
    return page == IN_CPAK_INDEX_END ? n : 0;
}

/**
 * Reads the state of one note.
 * @param player Zero based player.
 * @param file_no Note number, 0 to 15.
 * @param state Receives the state.
 * @return 0, or a PFS_ERR code.
 */
int32_t IN_PfsFileState(int player, int file_no, IN_PfsState *state)
{
    uint8_t *image;
    const int32_t status = usable(player, &image);
    if (status)
        return status;
    if (file_no < 0 || file_no >= (int)IN_CPAK_NOTES || !state)
        return PFS_ERR_INVALID;
    const uint8_t *note = NOTE(image, file_no);
    if (!note_used(note))
        return PFS_ERR_INVALID;
    const unsigned pages = chain_length(image, get16(note + 6));
    if (!pages)
        return PFS_ERR_INCONSISTENT;
    state->file_size = pages * IN_CPAK_PAGE;
    state->game_code = get32(note);
    state->company_code = get16(note + 4);
    memcpy(state->ext_name, note + 0xC, 4);
    memcpy(state->game_name, note + 0x10, 16);
    return 0;
}

/**
 * Counts the free bytes of the card.
 * @param player Zero based player.
 * @param bytes_not_used Receives the free bytes.
 * @return 0, or a PFS_ERR code.
 */
int32_t IN_PfsFreeBytes(int player, int32_t *bytes_not_used)
{
    uint8_t *image;
    const int32_t status = usable(player, &image);
    if (status)
        return status;
    if (!bytes_not_used)
        return PFS_ERR_INVALID;
    *bytes_not_used =(int32_t)(count_free(image) * IN_CPAK_PAGE);
    return 0;
}

/**
 * Finds the note of a file. A missing name or extension is zero bytes.
 * @param image The card image.
 * @param company Company code.
 * @param game Game code.
 * @param name 16 byte name or nullptr.
 * @param ext 4 byte extension or nullptr.
 * @return The note number, or -1.
 */
static int find_note(const uint8_t *image, uint16_t company, uint32_t game, const uint8_t *name, const uint8_t *ext)
{
    uint8_t n[16] = {0};
    uint8_t e[4] = {0};
    if (name)
        memcpy(n, name, 16);
    if (ext)
        memcpy(e, ext, 4);
    for (size_t i = 0; i < IN_CPAK_NOTES; i++) {
        const uint8_t *note = NOTE(image, i);
        const bool same_game = get16(note + 4) == company && get32(note) == game;
        const bool same_name = !memcmp(note + 0x10, n, 16) && !memcmp(note + 0xC, e, 4);
        if (note_used(note) && same_game && same_name)
            return (int)i;
    }
    return -1;
}

/**
 * Finds a note by its name.
 * @param player Zero based player.
 * @param company_code Company code of the note.
 * @param game_code Game code of the note.
 * @param game_name 16 byte name, or nullptr for zeros.
 * @param ext_name 4 byte extension, or nullptr for zeros.
 * @param file_no Receives the note number.
 * @return 0, or a PFS_ERR code.
 */
int32_t IN_PfsFindFile(int player, uint16_t company_code, uint32_t game_code, const uint8_t *game_name,
                       const uint8_t *ext_name, int32_t *file_no)
{
    uint8_t *image;
    const int32_t status = usable(player, &image);
    if (status)
        return status;
    if (!file_no)
        return PFS_ERR_INVALID;
    const int n = find_note(image, company_code, game_code, game_name, ext_name);
    if (n < 0)
        return PFS_ERR_INVALID;
    *file_no = n;
    return 0;
}

/**
 * Frees every page of a chain.
 * @param image The card image.
 * @param first First page of the chain.
 */
static void free_chain(uint8_t *image, unsigned first)
{
    unsigned page = first;
    unsigned steps = 0;
    while (page_valid(page) && steps++ < IN_CPAK_PAGES) {
        const unsigned next = get16(INDEX(image) + (size_t)page * 2);
        put16(INDEX(image) + (size_t)page * 2, IN_CPAK_INDEX_FREE);
        page = next;
    }
}

/**
 * Deletes a note and frees its pages.
 * @param player Zero based player.
 * @param company_code Company code of the note.
 * @param game_code Game code of the note.
 * @param game_name 16 byte name.
 * @param ext_name 4 byte extension.
 * @return 0, or a PFS_ERR code.
 */
int32_t IN_PfsDeleteFile(int player, uint16_t company_code, uint32_t game_code, const uint8_t *game_name,
                         const uint8_t *ext_name)
{
    uint8_t *image;
    const int32_t status = usable(player, &image);
    if (status)
        return status;
    const int n = find_note(image, company_code, game_code, game_name, ext_name);
    if (n < 0)
        return PFS_ERR_INVALID;
    free_chain(image, get16(NOTE(image, n) + 6));
    memset(NOTE(image, n), 0, IN_CPAK_NOTE_BYTES);
    return commit(player, image, 3 * IN_CPAK_PAGE, 2 * IN_CPAK_PAGE);
}

/** Chains the first free data pages of a card into a new run, cleared, and gives the first. */
static unsigned claim_pages(uint8_t *image, unsigned pages) {
    unsigned prev = 0;
    unsigned first = 0;
    unsigned got = 0;
    for (unsigned p = IN_CPAK_FIRST_DATA_PAGE; p < IN_CPAK_PAGES && got < pages; p++) {
        if (get16(INDEX(image) + (size_t)p * 2) != IN_CPAK_INDEX_FREE)
            continue;
        if (prev)
            put16(INDEX(image) + (size_t)prev * 2, (uint16_t)p);
        else
            first = p;
        memset(image + (size_t)p * IN_CPAK_PAGE, 0, IN_CPAK_PAGE);
        put16(INDEX(image) + (size_t)p * 2, IN_CPAK_INDEX_END);
        prev = p;
        got++;
    }
    return first;
}

/**
 * Creates a note of a given size.
 * @param player Zero based player.
 * @param company_code Company code of the note.
 * @param game_code Game code of the note.
 * @param game_name 16 byte name.
 * @param ext_name 4 byte extension.
 * @param nbytes Size in bytes, a multiple of 32.
 * @param file_no Receives the note number.
 * @return 0, or a PFS_ERR code.
 */
int32_t IN_PfsAllocateFile(int player, uint16_t company_code, uint32_t game_code, const uint8_t *game_name,
                           const uint8_t *ext_name, int nbytes, int32_t *file_no)
{
    uint8_t *image;
    int32_t status = usable(player, &image);
    if (status)
        return status;
    if (nbytes <= 0 || nbytes % 32 || !file_no)
        return PFS_ERR_INVALID;
    if (find_note(image, company_code, game_code, game_name, ext_name) >= 0)
        return PFS_ERR_EXIST;
    const unsigned pages = ((unsigned)nbytes + IN_CPAK_PAGE - 1) / IN_CPAK_PAGE;
    if (pages > count_free(image))
        return PFS_ERR_DATA_FULL;
    int slot = -1;
    for (unsigned i = 0; i < IN_CPAK_NOTES && slot < 0; i++)
        if (!note_used(NOTE(image, i)))
            slot = (int)i;
    if (slot < 0)
        return PFS_ERR_DIR_FULL;
    const unsigned first = claim_pages(image, pages);
    uint8_t *note = NOTE(image, slot);
    memset(note, 0, IN_CPAK_NOTE_BYTES);
    put32(note, game_code);
    put16(note + 4, company_code);
    put16(note + 6, (uint16_t)first);
    note[8] = 2;
    if (ext_name)
        memcpy(note + 0xC, ext_name, 4);
    if (game_name)
        memcpy(note + 0x10, game_name, 16);
    *file_no = slot;
    status = commit(player, image, 3 * IN_CPAK_PAGE, 2 * IN_CPAK_PAGE);
    if (status == 0 && IN_PakCommit(player, IN_CPAK_FIRST_DATA_PAGE * IN_CPAK_PAGE,
                                    (IN_CPAK_PAGES - IN_CPAK_FIRST_DATA_PAGE) * IN_CPAK_PAGE) != MOTECH_OK)
        status = PFS_ERR_CONTRFAIL;
    return status;
}

/** Tells whether a note can take a transfer of whole blocks: a used note, an offset and a size in blocks and a buffer. */
static bool transfer_valid(const uint8_t *image, int32_t file_no, int offset, int nbytes, const uint8_t *buffer)
{
    const bool named = file_no >= 0 && file_no < (int)IN_CPAK_NOTES && note_used(NOTE(image, file_no));
    if (!named)
        return false;
    const bool ranged = offset >= 0 && nbytes > 0 && buffer;
    return ranged && offset % 32 == 0 && nbytes % 32 == 0;
}

/**
 * Reads or writes whole 32 byte blocks of a note.
 * @param player Zero based player.
 * @param file_no Note number.
 * @param write Zero reads, nonzero writes.
 * @param offset Byte offset in the note, a multiple of 32.
 * @param nbytes Number of bytes, a multiple of 32.
 * @param buffer Source or destination.
 * @return 0, or a PFS_ERR code.
 */
int32_t IN_PfsReadWriteFile(int player, int32_t file_no, uint8_t write, int offset, int nbytes, uint8_t *buffer)
{
    uint8_t *image;
    const int32_t status = usable(player, &image);
    if (status)
        return status;
    if (!transfer_valid(image, file_no, offset, nbytes, buffer))
        return PFS_ERR_INVALID;
    const unsigned first = get16(NOTE(image, file_no) + 6);
    const unsigned size = chain_length(image, first) * IN_CPAK_PAGE;
    if (!size)
        return PFS_ERR_INCONSISTENT;
    if ((unsigned)offset + (unsigned)nbytes > size)
        return PFS_ERR_INVALID;
    while (nbytes > 0) {
        unsigned skip = (unsigned)offset / IN_CPAK_PAGE;
        unsigned page = first;
        while (skip--)
            page = get16(INDEX(image) + (size_t)page * 2);
        const unsigned at = page * IN_CPAK_PAGE + (unsigned)offset % IN_CPAK_PAGE;
        if (write) {
            memcpy(image + at, buffer, 32);
            if (IN_PakCommit(player, at, 32) != MOTECH_OK)
                return PFS_ERR_CONTRFAIL;
        } else {
            memcpy(buffer, image + at, 32);
        }
        buffer += 32;
        offset += 32;
        nbytes -= 32;
    }
    return 0;
}

/**
 * Checks the id area of the card.
 * @param player Zero based player.
 * @return 0, or a PFS_ERR code.
 */
int32_t IN_PfsCheckId(int player)
{
    const int32_t status = IN_PfsStatus(player);
    if (status)
        return status;
    return IN_CpakIdFind(IN_PakImage(player)) < 0 ? PFS_ERR_ID_FATAL : 0;
}

/**
 * Probes the accessory of a slot for a Rumble Pak.
 * @param player Zero based player.
 * @return 0 when the controller has a rumble motor, PFS_ERR_NOPACK for no controller, PFS_ERR_DEVICE for no motor.
 */
int32_t IN_PfsMotorProbe(int player)
{
    if (!IN_SdlPadConnected(player))
        return PFS_ERR_NOPACK;
    return IN_SdlRumblePresent(player) ? 0 : PFS_ERR_DEVICE;
}

/**
 * Starts or stops the rumble motor of a slot at full strength.
 * @param player Zero based player.
 * @param on Nonzero starts, zero stops.
 * @return 0, or a PFS_ERR code.
 */
int32_t IN_PfsMotor(int player, int on)
{
    if (player < 0 || player >= IN_PLAYERS)
        return PFS_ERR_INVALID;
    const float strength = on ? 1.0f : 0.0f;
    const unsigned duration = on ? 100u : 0u;
    return IN_Rumble(player, strength, duration) == MOTECH_OK ? 0 : PFS_ERR_CONTRFAIL;
}
