/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Controller Pak model: the card image, the player packet, the notes of the card and the page flow, all over
 * IN_PakRead and IN_PakWrite.
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "input/in_pak.h"
#include "input/in_pak_shelf.h"
#include "motech/status.h"
#include "ui/name_entry.h"
#include "ui/screens/pak_pages.h"
#include "ui/ui_screen.h"

enum {
    NOTE_TABLE = 0x300,
    INDEX_TABLE = 0x100,
    NOTE_FIRST_PAGE = 6,
    NOTE_COMPANY = 4,
    NOTE_EXTENSION = 0x0C,
    NOTE_EXTENSION_BYTES = 4,
    NOTE_NAME = 0x10,
    NOTE_NAME_BYTES = 16,
    DATA_PAGES = IN_CPAK_PAGES - IN_CPAK_FIRST_DATA_PAGE,
    PROFILE_BYTES = IN_PAKFMT_PROFILE_BYTES,
    PROFILE_CARD_NUMBER = 8, /* the card a player belongs to, as the packet names it */
    PACKET_CARD_NUMBER = IN_PAKFMT_PLAYER_CRC_BYTES,
    CARD_NUMBER_BYTES = 4
};

static const uint8_t players_title[9] = {0x2B, 0x1A, 0x20, 0x1E, 0x0F, 0x30, 0x1A, 0x2B, 0x2C};

/** The player a controller has loaded, kept over the visits to the pages. */
typedef struct PakTick {
    bool set;
    int profile;
    char name[PAK_NAME_BYTES];
} PakTick;

static PakState state;
static PakTick ticked[PAK_SLOTS];
static PakHost host;
static IN_PakShelfFile shelf[IN_PAK_SHELF_FILES];

void Pak_HostSet(const PakHost *calls)
{
    host = calls ? *calls : (PakHost){0};
}

/**
 * Reads a big endian halfword.
 * @param bytes Two bytes.
 * @return The value.
 */
static uint16_t be16(const uint8_t *bytes)
{
    return (uint16_t)(((unsigned)bytes[0] << 8u) | (unsigned)bytes[1]);
}

/**
 * Reads a whole card through IN_PakRead.
 * @param player Zero based slot.
 * @param image Receives IN_CPAK_BYTES bytes.
 * @return MOTECH_OK, or the status of the first refused read.
 */
int Pak_CardRead(int player, uint8_t image[IN_CPAK_BYTES])
{
    if (!image)
        return MOTECH_ERR_INVALID;
    for (uint32_t block = 0; block < IN_PAK_BLOCKS; ++block) {
        const int status = IN_PakRead(player, block, image + (size_t)block * IN_PAK_BLOCK_BYTES);
        if (status < 0)
            return status;
    }
    return MOTECH_OK;
}

/**
 * Writes a whole card through IN_PakWrite and saves it.
 * @param player Zero based slot.
 * @param image IN_CPAK_BYTES bytes. Only the blocks that differ are written.
 * @return MOTECH_OK once every block reads back equal and IN_PakFlush saved the file, MOTECH_ERR_IO when a block did not.
 */
int Pak_CardWrite(int player, const uint8_t image[IN_CPAK_BYTES])
{
    uint8_t now[IN_PAK_BLOCK_BYTES];
    if (!image)
        return MOTECH_ERR_INVALID;
    for (uint32_t block = 0; block < IN_PAK_BLOCKS; ++block) {
        const uint8_t *want = image + (size_t)block * IN_PAK_BLOCK_BYTES;
        int status = IN_PakRead(player, block, now);
        if (status < 0)
            return status;
        if (memcmp(now, want, IN_PAK_BLOCK_BYTES) == 0)
            continue;
        status = IN_PakWrite(player, block, want);
        if (status < 0)
            return status;
        status = IN_PakRead(player, block, now);
        if (status < 0)
            return status;
        if (memcmp(now, want, IN_PAK_BLOCK_BYTES) != 0)
            return MOTECH_ERR_IO;
    }
    return IN_PakFlush(1);
}

/**
 * Tests whether a note slot of the card holds a note.
 * @param image The card image.
 * @param note Note number.
 * @return True for a note with a name and a first page on the data pages.
 */
static bool note_used(const uint8_t image[IN_CPAK_BYTES], int note)
{
    const uint8_t *record = image + NOTE_TABLE + (size_t)note * IN_CPAK_NOTE_BYTES;
    const unsigned first = be16(record + NOTE_FIRST_PAGE);
    bool named = false;
    for (int i = 0; i < NOTE_COMPANY + 2; ++i)
        named = named || record[i] != 0;
    return named && first >= IN_CPAK_FIRST_DATA_PAGE && first < IN_CPAK_PAGES;
}

/**
 * Finds the note that holds the player profiles.
 * @param image IN_CPAK_BYTES bytes.
 * @return The note number, or MOTECH_ERR_NOT_FOUND.
 */
int Pak_PlayersFind(const uint8_t image[IN_CPAK_BYTES])
{
    if (!image)
        return MOTECH_ERR_INVALID;
    for (int n = 0; n < PAK_NOTES; ++n) {
        const uint8_t *record = image + NOTE_TABLE + (size_t)n * IN_CPAK_NOTE_BYTES;
        if (note_used(image, n) && memcmp(record + NOTE_NAME, players_title, sizeof players_title) == 0)
            return n;
    }
    return MOTECH_ERR_NOT_FOUND;
}

/**
 * Moves bytes between the packet and the pages of a note.
 * @param image The card image.
 * @param note Note number.
 * @param packet The packet.
 * @param write True to copy the packet into the pages.
 * @return MOTECH_OK, or MOTECH_ERR_CONTRACT for a damaged chain or a note shorter than the packet.
 */
static int packet_copy(uint8_t image[IN_CPAK_BYTES], int note, uint8_t packet[IN_PAKFMT_PLAYER_BYTES], bool write)
{
    unsigned page = be16(image + NOTE_TABLE + (size_t)note * IN_CPAK_NOTE_BYTES + NOTE_FIRST_PAGE);
    uint32_t done = 0;
    while (done < IN_PAKFMT_PLAYER_BYTES) {
        if (page < IN_CPAK_FIRST_DATA_PAGE || page >= IN_CPAK_PAGES)
            return MOTECH_ERR_CONTRACT;
        uint32_t take = IN_PAKFMT_PLAYER_BYTES - done;
        if (take > IN_CPAK_PAGE)
            take = IN_CPAK_PAGE;
        if (write)
            memcpy(image + (size_t)page * IN_CPAK_PAGE, packet + done, take);
        else
            memcpy(packet + done, image + (size_t)page * IN_CPAK_PAGE, take);
        done += take;
        page = be16(image + INDEX_TABLE + (size_t)page * 2u);
    }
    return MOTECH_OK;
}

/**
 * Tells whether a number names a note of the card.
 * @param note The number.
 * @return True for a note number.
 */
static bool note_number(int note)
{
    return note >= 0 && note < PAK_NOTES;
}

/**
 * Reads the player packet of a note in host order.
 * @param image The card image.
 * @param note Note number.
 * @param packet Receives IN_PAKFMT_PLAYER_BYTES bytes.
 * @return MOTECH_OK, MOTECH_ERR_CONTRACT for a damaged chain, a short note or a checksum that does not fit.
 */
int Pak_PlayersRead(const uint8_t image[IN_CPAK_BYTES], int note, uint8_t packet[IN_PAKFMT_PLAYER_BYTES])
{
    if (!image || !packet || !note_number(note))
        return MOTECH_ERR_INVALID;
    int status = packet_copy((uint8_t *)image, note, packet, false);
    if (status < 0)
        return status;
    return in_pakfmt_players_decode(packet) == IN_PAKFMT_CART ? MOTECH_OK : MOTECH_ERR_CONTRACT;
}

/**
 * Writes the player packet of a note in card order and seals the checksum.
 * @param image The card image, changed in place.
 * @param note Note number.
 * @param packet IN_PAKFMT_PLAYER_BYTES bytes in host order. It is encoded in place.
 * @return MOTECH_OK, or MOTECH_ERR_CONTRACT for a damaged chain or a short note.
 */
int Pak_PlayersWrite(uint8_t image[IN_CPAK_BYTES], int note, uint8_t packet[IN_PAKFMT_PLAYER_BYTES])
{
    if (!image || !packet || !note_number(note))
        return MOTECH_ERR_INVALID;
    in_pakfmt_players_encode(packet);
    return packet_copy(image, note, packet, true);
}

/**
 * Tells whether a character is one of the order of the name entry.
 * @param letter The character.
 * @return True for A to Z, the space and the ASCII marks and digits up to @.
 */
static bool in_order(int letter)
{
    return (letter >= 'A' && letter <= 'Z') || (letter >= ' ' && letter <= '@');
}

/**
 * Turns the name bytes of a profile into text.
 * @param bytes The profile record.
 * @param out Receives PAK_NAME_BYTES characters.
 * @return True when every character is one the name entry types, false for a damaged name.
 */
bool Pak_NameText(const uint8_t *bytes, char out[PAK_NAME_BYTES])
{
    memset(out, 0, PAK_NAME_BYTES);
    for (int i = 0; i < PAK_NAME_FIELD && bytes[i] != 0; ++i) {
        if (!in_order(bytes[i]))
            return false;
        out[i] = (char)bytes[i];
    }
    return true;
}

/**
 * Gives the letter after or before one in the order of the name entry.
 * @param letter A character of the order.
 * @param delta Plus one for the next, minus one for the one before.
 * @return The letter, or A for a character outside the order.
 */
char Pak_LetterStep(char letter, int delta)
{
    /* After Z the order goes on with ASCII from the space to @, so the two runs join at both ends. */
    if (!in_order(letter))
        return 'A';
    if (delta > 0) {
        if (letter == 'Z')
            return ' ';
        return letter == '@' ? 'A' : (char)(letter + 1);
    }
    if (letter == 'A')
        return '@';
    return letter == ' ' ? 'Z' : (char)(letter - 1);
}

/**
 * Gives the state the pages show.
 * @return The one state.
 */
PakState *Pak_State(void)
{
    return &state;
}

/**
 * Forgets the card, the row and the page of the visit before.
 * @param slot Zero based slot the pages stand on.
 */
static void reset(int slot)
{
    state = (PakState){.page = PAK_PAGE_MENU, .return_page = PAK_PAGE_MENU, .slot = slot, .players_note = MOTECH_ERR_NOT_FOUND,
                       .seat = PAK_ANY_SEAT};
}

/**
 * Starts the pages at the menu of the first player.
 */
void Pak_Begin(void)
{
    reset(0);
    (void)Pak_Load(0);
}

/**
 * Starts the pages for a one player trial at the pak of the player who asked for it.
 * @param seat Zero based seat. One with no slot of its own starts at the first.
 */
void Pak_BeginTrials(int seat)
{
    reset(seat >= 0 && seat < PAK_SLOTS ? seat : 0);
    state.trials = true;
    (void)Pak_Load(state.slot);
}

/**
 * Tests which screen owns a page.
 * @param page A PakPage value.
 * @return PAK_OWNER_PAGES or PAK_OWNER_DIALOG.
 */
int Pak_PageOwner(PakPage page)
{
    return page >= PAK_PAGE_ASK ? PAK_OWNER_DIALOG : PAK_OWNER_PAGES;
}

/**
 * Finds the room a player note takes on a card.
 * @param image The card image.
 * @param pages Receives PAK_PLAYER_NOTE_PAGES free pages.
 * @return The free note, or MOTECH_ERR_IO for a card with no free note or too few free pages.
 */
static int room_find(const uint8_t image[IN_CPAK_BYTES], unsigned pages[PAK_PLAYER_NOTE_PAGES])
{
    int note = 0;
    unsigned found = 0;
    while (note < PAK_NOTES && note_used(image, note))
        ++note;
    for (unsigned page = IN_CPAK_FIRST_DATA_PAGE; page < IN_CPAK_PAGES && found < PAK_PLAYER_NOTE_PAGES; ++page)
        if (be16(image + INDEX_TABLE + (size_t)page * 2u) == IN_CPAK_INDEX_FREE)
            pages[found++] = page;
    return note < PAK_NOTES && found == PAK_PLAYER_NOTE_PAGES ? note : MOTECH_ERR_IO;
}

/**
 * Writes one character of the console's font as ASCII.
 * @param code The font code.
 * @return The character, a space for a code with none.
 */
static char font_char(uint8_t code)
{
    static const char table[] = " 0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ!\"#'*+,-./:=?@";
    const int at = (int)code - 0x0F;
    return at >= 0 && at < (int)sizeof table - 1 ? table[at] : ' ';
}

/**
 * Writes the name of a note with its extension, as RAGE WARS.A.
 * @param record The note record.
 * @param out Receives PAK_NOTE_TEXT characters.
 */
static void note_text(const uint8_t *record, char out[PAK_NOTE_TEXT])
{
    int length = 0;
    for (int i = 0; i < NOTE_NAME_BYTES && record[NOTE_NAME + i] != 0; ++i)
        out[length++] = font_char(record[NOTE_NAME + i]);
    if (record[NOTE_EXTENSION] != 0) {
        out[length++] = '.';
        for (int i = 0; i < NOTE_EXTENSION_BYTES && record[NOTE_EXTENSION + i] != 0; ++i)
            out[length++] = font_char(record[NOTE_EXTENSION + i]);
    }
    if (length == 0)
        out[length++] = '?';
    out[length] = '\0';
}

/**
 * Follows the page chain of a note.
 * @param image The card image.
 * @param note Note number.
 * @param pages Receives the pages of the chain, at most DATA_PAGES.
 * @return The number of pages, ending at the first link that leaves the data pages.
 */
static int chain_pages(const uint8_t image[IN_CPAK_BYTES], int note, unsigned pages[DATA_PAGES])
{
    unsigned page = be16(image + NOTE_TABLE + (size_t)note * IN_CPAK_NOTE_BYTES + NOTE_FIRST_PAGE);
    int count = 0;
    while (count < DATA_PAGES && page >= IN_CPAK_FIRST_DATA_PAGE && page < IN_CPAK_PAGES) {
        pages[count++] = page;
        page = be16(image + INDEX_TABLE + (size_t)page * 2u);
    }
    return count;
}

/**
 * Reads the notes of the card and its free pages into the state.
 * @param image The card image.
 */
static void notes_load(const uint8_t image[IN_CPAK_BYTES])
{
    unsigned pages[DATA_PAGES];
    for (int n = 0; n < PAK_NOTES; ++n) {
        if (!note_used(image, n))
            continue;
        note_text(image + NOTE_TABLE + (size_t)n * IN_CPAK_NOTE_BYTES, state.note_names[n]);
        state.note_pages[n] = chain_pages(image, n, pages);
    }
    for (unsigned page = IN_CPAK_FIRST_DATA_PAGE; page < IN_CPAK_PAGES; ++page)
        state.free_pages += be16(image + INDEX_TABLE + (size_t)page * 2u) == IN_CPAK_INDEX_FREE;
}

/**
 * Reads the names of the players of a packet.
 * @param packet The packet in host order.
 * @param names Receives the four names.
 * @return True when every name can be shown.
 */
static bool names_read(const uint8_t *packet, char names[PAK_PROFILES][PAK_NAME_BYTES])
{
    bool ok = true;
    for (int i = 0; i < PAK_PROFILES; ++i)
        ok = Pak_NameText(packet + (size_t)i * PROFILE_BYTES, names[i]) && ok;
    return ok;
}

/**
 * Reads the card of a slot into the state.
 * @param slot Zero based slot.
 * @return MOTECH_OK, MOTECH_ERR_CONTRACT for an unusable card, or the error of the read.
 */
int Pak_Load(int slot)
{
    static uint8_t image[IN_CPAK_BYTES];
    uint8_t packet[IN_PAKFMT_PLAYER_BYTES];
    unsigned pages[PAK_PLAYER_NOTE_PAGES];
    if (slot < 0 || slot >= PAK_SLOTS)
        return MOTECH_ERR_INVALID;
    state.slot = slot;
    memset(state.profile_names, 0, sizeof state.profile_names);
    memset(state.note_names, 0, sizeof state.note_names);
    memset(state.note_pages, 0, sizeof state.note_pages);
    state.full = false;
    state.players = state.free_pages = 0;
    state.players_note = MOTECH_ERR_NOT_FOUND;
    state.unusable = IN_PakCheck(slot) != IN_PAK_READY;
    if (state.unusable)
        return MOTECH_ERR_CONTRACT;
    const int status = Pak_CardRead(slot, image);
    if (status < 0) {
        state.unusable = true;
        return status;
    }
    notes_load(image);
    state.players_note = Pak_PlayersFind(image);
    if (state.players_note < 0) {
        state.full = room_find(image, pages) < 0;
        return MOTECH_OK;
    }
    if (Pak_PlayersRead(image, state.players_note, packet) == MOTECH_OK && names_read(packet, state.profile_names)) {
        for (int i = 0; i < PAK_PROFILES; ++i)
            state.players += state.profile_names[i][0] != 0;
    } else {
        memset(state.profile_names, 0, sizeof state.profile_names);
    }
    return MOTECH_OK;
}

/**
 * Records a message of the result page.
 * @param page The page to return to when the result is closed.
 * @param text The words.
 */
static void result(PakPage page, const char *text)
{
    state.return_page = page;
    state.focus = 0;
    const int length = snprintf(state.message, sizeof state.message, "%s", text);
    if (length < 0 || length >= (int)sizeof state.message) {
        (void)fprintf(stderr, "pak page: the message \"%s\" is too long\n", text);
        abort();
    }
}

/**
 * Moves to a page and refreshes or opens the screens it needs. The menu, the list and the notes read the card again. The menu
 * has the cursor on the row it was left from.
 * @param next The page to show.
 * @return The status of the screen calls.
 */
static int show(PakPage next)
{
    const int from = Pak_PageOwner(state.page);
    const int to = Pak_PageOwner(next);
    if (next != state.page) {
        state.focus = next == PAK_PAGE_MENU ? state.row : 0;
        if (next == PAK_PAGE_MENU || next == PAK_PAGE_LIST || next == PAK_PAGE_MANAGE)
            (void)Pak_Load(state.slot);
        if (next == PAK_PAGE_MENU || next == PAK_PAGE_LIST || next == PAK_PAGE_MANAGE ||
            next == PAK_PAGE_SHELF || next == PAK_PAGE_NOTICE)
            state.seat = PAK_ANY_SEAT;
    }
    state.page = next;
    if (from == to)
        return UI_ScreenRefresh(to);
    if (to == PAK_OWNER_DIALOG)
        return UI_ScreenOpen(to);
    const int status = UI_ScreenClose(from);
    return status < 0 ? status : UI_ScreenRefresh(to);
}

/* Every result line of this file is a port word of the Controller Pak result page: the cartridge answers a failed card
 * with a stack of fragments such as DAMAGED, CONTROLLER PAK and GAME CANNOT, never with a sentence this page could show. */

/**
 * Reads the record of a player of the card now shown.
 * @param profile Zero based profile.
 * @param record Receives IN_PAKFMT_PROFILE_BYTES bytes in host order.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a bad argument, or the error of the card that the result page now shows.
 */
int Pak_ProfileRead(int profile, uint8_t record[IN_PAKFMT_PROFILE_BYTES])
{
    static uint8_t image[IN_CPAK_BYTES];
    uint8_t packet[IN_PAKFMT_PLAYER_BYTES];
    if (!record || profile < 0 || profile >= PAK_PROFILES)
        return MOTECH_ERR_INVALID;
    int status = Pak_CardRead(state.slot, image);
    if (status >= 0)
        status = Pak_PlayersFind(image);
    if (status >= 0)
        status = Pak_PlayersRead(image, status, packet);
    if (status < 0) {
        result(PAK_PAGE_MENU, "THE PLAYER COULD NOT BE LOADED");
        const int shown = show(PAK_PAGE_RESULT);
        return shown < 0 ? shown : status;
    }
    memcpy(record, packet + (size_t)profile * PROFILE_BYTES, PROFILE_BYTES);
    return MOTECH_OK;
}

/**
 * Marks the player of the card now shown that the game has loaded on its controller.
 * @param profile Zero based profile.
 */
void Pak_Tick(int profile)
{
    PakTick *tick = &ticked[state.slot];
    *tick = (PakTick){.set = true, .profile = profile};
    (void)snprintf(tick->name, sizeof tick->name, "%s", state.profile_names[profile]);
}

/**
 * Tells whether a profile of the card now shown is the player the game has loaded on its controller.
 * @param profile Zero based profile.
 * @return True while the card still holds that player under the same name.
 */
bool Pak_Ticked(int profile)
{
    const PakTick *tick = &ticked[state.slot];
    return tick->set && tick->profile == profile && strcmp(tick->name, state.profile_names[profile]) == 0;
}

/**
 * Gives the name of the player a controller has loaded.
 * @param slot Zero based slot.
 * @return The name, or nullptr for none.
 */
const char *Pak_LoadedName(int slot)
{
    return slot >= 0 && slot < PAK_SLOTS && ticked[slot].set ? ticked[slot].name : nullptr;
}

/**
 * Writes a player back to the profile of the card it was loaded from and saves the card file.
 * @param slot Zero based slot of the card.
 * @param profile Zero based profile.
 * @param record IN_PAKFMT_PROFILE_BYTES bytes in host order.
 * @return MOTECH_OK once the card file holds the record, or the refusal pak_pages.h names.
 */
int Pak_PlayerSave(int slot, int profile, const uint8_t record[IN_PAKFMT_PROFILE_BYTES])
{
    static uint8_t image[IN_CPAK_BYTES];
    uint8_t packet[IN_PAKFMT_PLAYER_BYTES];
    const bool slot_ok = slot >= 0 && slot < PAK_SLOTS;
    const bool profile_ok = profile >= 0 && profile < PAK_PROFILES;
    if (!record || !slot_ok || !profile_ok)
        return MOTECH_ERR_INVALID;
    int status = Pak_CardRead(slot, image);
    if (status < 0)
        return status;
    const int note = Pak_PlayersFind(image);
    if (note < 0)
        return note;
    status = Pak_PlayersRead(image, note, packet);
    if (status < 0)
        return status;
    /* The player keeps the number of the card it came from and its name. A card that holds neither is another card. */
    uint8_t *held = packet + (size_t)profile * PROFILE_BYTES;
    if (memcmp(record + PROFILE_CARD_NUMBER, packet + PACKET_CARD_NUMBER, CARD_NUMBER_BYTES) != 0 ||
        memcmp(record, held, PAK_NAME_FIELD) != 0)
        return MOTECH_ERR_CONTRACT;
    memcpy(held, record, PROFILE_BYTES);
    status = Pak_PlayersWrite(image, note, packet);
    return status < 0 ? status : Pak_CardWrite(slot, image);
}

/**
 * Gives the players of a card image, ready to be changed. A card with no player note gets one in the image, and a note
 * that cannot be read starts over with four empty players, as the cartridge treats it.
 * @param image The card image, changed in place.
 * @param note Receives the player note.
 * @param packet Receives the packet in host order.
 * @return MOTECH_OK, or MOTECH_ERR_IO for a card with no room for a player note.
 */
static int players_open(uint8_t image[IN_CPAK_BYTES], int *note, uint8_t packet[IN_PAKFMT_PLAYER_BYTES])
{
    char names[PAK_PROFILES][PAK_NAME_BYTES];
    unsigned pages[PAK_PLAYER_NOTE_PAGES];
    *note = Pak_PlayersFind(image);
    if (*note >= 0 && Pak_PlayersRead(image, *note, packet) == MOTECH_OK && names_read(packet, names))
        return MOTECH_OK;
    if (*note < 0) {
        *note = room_find(image, pages);
        if (*note < 0)
            return *note;
        for (unsigned i = 0; i < PAK_PLAYER_NOTE_PAGES; ++i) {
            uint8_t *entry = image + INDEX_TABLE + (size_t)pages[i] * 2u;
            const unsigned next = i + 1 < PAK_PLAYER_NOTE_PAGES ? pages[i + 1] : IN_CPAK_INDEX_END;
            entry[0] = (uint8_t)(next >> 8u);
            entry[1] = (uint8_t)next;
        }
        uint8_t *record = image + NOTE_TABLE + (size_t)*note * IN_CPAK_NOTE_BYTES;
        memset(record, 0, IN_CPAK_NOTE_BYTES);
        memcpy(record, "NRWE", 4);
        record[NOTE_COMPANY] = 0x35;
        record[NOTE_COMPANY + 1] = 0x31;
        record[NOTE_FIRST_PAGE] = (uint8_t)(pages[0] >> 8u);
        record[NOTE_FIRST_PAGE + 1] = (uint8_t)pages[0];
        memcpy(record + NOTE_NAME, players_title, sizeof players_title);
        IN_CpakIndexSeal(image);
    }
    memset(packet, 0, IN_PAKFMT_PLAYER_BYTES);
    for (int i = 0; i < PAK_PROFILES; ++i)
        in_pakfmt_profile_blank(packet + (size_t)i * PROFILE_BYTES);
    return MOTECH_OK;
}

/**
 * Empties the chosen profile of the card, or makes a new player of a name in it, and saves the card.
 * @param name The name of the new player, or nullptr to delete.
 * @return MOTECH_OK, or the error of the card.
 */
static int record_write(const char *name)
{
    static uint8_t image[IN_CPAK_BYTES];
    uint8_t packet[IN_PAKFMT_PLAYER_BYTES];
    int note = 0;
    int status = Pak_CardRead(state.slot, image);
    if (status >= 0)
        status = players_open(image, &note, packet);
    if (status < 0)
        return status;
    uint8_t *record = packet + (size_t)state.profile * PROFILE_BYTES;
    in_pakfmt_profile_blank(record);
    memcpy(record + PROFILE_CARD_NUMBER, packet + PACKET_CARD_NUMBER, CARD_NUMBER_BYTES);
    if (name) {
        memset(record, 0, PAK_NAME_FIELD);
        memcpy(record, name, strlen(name));
    }
    status = Pak_PlayersWrite(image, note, packet);
    return status < 0 ? status : Pak_CardWrite(state.slot, image);
}

/**
 * Copies the chosen player to the first empty profile of the pak of the target controller.
 * @return Nullptr, or what went wrong in the words of the result page.
 */
static const char *player_copy(void)
{
    static uint8_t image[IN_CPAK_BYTES];
    uint8_t packet[IN_PAKFMT_PLAYER_BYTES];
    uint8_t player[PROFILE_BYTES];
    int note = 0;
    int status = Pak_CardRead(state.slot, image);
    if (status >= 0)
        status = Pak_PlayersFind(image);
    if (status >= 0)
        status = Pak_PlayersRead(image, status, packet);
    if (status < 0)
        return "THE PLAYER COULD NOT BE READ";
    memcpy(player, packet + (size_t)state.profile * PROFILE_BYTES, PROFILE_BYTES);
    if (IN_PakCheck(state.target) != IN_PAK_READY || Pak_CardRead(state.target, image) < 0)
        return "THAT CONTROLLER PAK CANNOT BE USED";
    if (players_open(image, &note, packet) < 0)
        return "THAT CONTROLLER PAK IS FULL";
    for (int i = 0; i < PAK_PROFILES; ++i) {
        uint8_t *record = packet + (size_t)i * PROFILE_BYTES;
        if (record[0] != 0)
            continue;
        memcpy(record, player, PROFILE_BYTES);
        memcpy(record + PROFILE_CARD_NUMBER, packet + PACKET_CARD_NUMBER, CARD_NUMBER_BYTES);
        status = Pak_PlayersWrite(image, note, packet);
        if (status >= 0)
            status = Pak_CardWrite(state.target, image);
        return status < 0 ? "THE PLAYER COULD NOT BE COPIED" : nullptr;
    }
    return "THAT CONTROLLER PAK HAS NO EMPTY PLAYER";
}

/**
 * Deletes the chosen note: frees its pages and its place in the note table and saves the card.
 * @return MOTECH_OK, or the error of the card.
 */
static int note_delete(void)
{
    static uint8_t image[IN_CPAK_BYTES];
    unsigned pages[DATA_PAGES];
    const int status = Pak_CardRead(state.slot, image);
    if (status < 0)
        return status;
    const int count = chain_pages(image, state.note, pages);
    for (int i = 0; i < count; ++i) {
        uint8_t *entry = image + INDEX_TABLE + (size_t)pages[i] * 2u;
        entry[0] = 0;
        entry[1] = IN_CPAK_INDEX_FREE;
    }
    memset(image + NOTE_TABLE + (size_t)state.note * IN_CPAK_NOTE_BYTES, 0, IN_CPAK_NOTE_BYTES);
    IN_CpakIndexSeal(image);
    return Pak_CardWrite(state.slot, image);
}

/**
 * Makes the damaged card of the slot a blank one. A folder or a file that is no card has no image and is never written.
 * @return MOTECH_OK, or the error of the card.
 */
static int card_repair(void)
{
    static uint8_t image[IN_CPAK_BYTES];
    IN_CpakFormat(image);
    return Pak_CardWrite(state.slot, image);
}

void Pak_ShelfName(int index, char out[PAK_SHELF_TEXT])
{
    memset(out, 0, PAK_SHELF_TEXT);
    if (index < 0 || index >= state.shelf_count)
        return;
    const char *leaf = strrchr(shelf[index].path, '/');
    leaf = leaf ? leaf + 1 : shelf[index].path;
    const char *dot = strrchr(leaf, '.');
    for (int i = 0; i < PAK_SHELF_TEXT - 1 && leaf[i] != '\0' && leaf + i != dot; ++i) {
        const unsigned char letter = (unsigned char)leaf[i];
        const bool drawn = letter > ' ' && letter < 0x7F && letter != '-' && letter != '_';
        out[i] = drawn ? (char)toupper(letter) : ' ';
    }
}

int Pak_ShelfHolder(int index)
{
    return index >= 0 && index < state.shelf_count ? IN_PakShelfHolder(shelf[index].path) : -1;
}

/**
 * Takes note that another pak is in the controller now shown: the player loaded from the one before is not on it.
 * @param next Receives the menu.
 * @return MOTECH_OK, or the error of saving the settings.
 */
static int pak_plugged(PakPage *next)
{
    ticked[state.slot] = (PakTick){0};
    ++state.plugs;
    (void)Pak_Load(state.slot);
    *next = PAK_PAGE_MENU;
    return host.plugged ? host.plugged() : MOTECH_OK;
}

/**
 * Shows the pak of another controller from the menu.
 * @param slot Zero based slot.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND for a number that is no slot or a page that is not the menu.
 */
int Pak_SeatShow(int slot)
{
    if (state.page != PAK_PAGE_MENU || slot < 0 || slot >= PAK_SLOTS)
        return MOTECH_ERR_NOT_FOUND;
    (void)Pak_Load(slot);
    return UI_ScreenRefresh(PAK_OWNER_PAGES);
}

/**
 * Finds the first profile with no player.
 * @return The profile, or -1 when all four hold one.
 */
static int empty_profile(void)
{
    for (int i = 0; i < PAK_PROFILES; ++i)
        if (!state.profile_names[i][0])
            return i;
    return -1;
}

/**
 * Tells whether a row of the page now up can be used.
 * @param id A PAK_ID value.
 * @return True for a row that does something.
 */
bool Pak_Can(int id)
{
    if (id >= PAK_ID_ROW && id < PAK_ID_ROW + PAK_PROFILES) {
        const bool named = state.profile_names[id - PAK_ID_ROW][0] != 0;
        return state.verb == PAK_VERB_CREATE ? !named : named;
    }
    if (id >= PAK_ID_TARGET && id < PAK_ID_TARGET + PAK_SLOTS) {
        const int slot = id - PAK_ID_TARGET;
        return slot != state.slot && IN_PakCheck(slot) == IN_PAK_READY;
    }
    if (id >= PAK_ID_SHELF && id < PAK_ID_SHELF + PAK_SHELF_ROWS)
        return state.shelf_top + id - PAK_ID_SHELF < state.shelf_count;
    if (id == PAK_ID_FILE)
        return host.import != nullptr;
    if (id == PAK_ID_NOTE_DELETE)
        return state.note_names[state.note][0] != 0;
    if (id == PAK_ID_CONTINUE)
        return state.trials;
    return id != PAK_ID_NONE;
}

/**
 * Takes the move of the cursor to a row.
 * @param id The row.
 */
void Pak_Focus(int id)
{
    if (id == PAK_ID_NAME_UP || id == PAK_ID_NAME_DOWN) {
        char *letter = &state.name[state.cursor];
        *letter = *letter == '\0' ? 'A' : Pak_LetterStep(*letter, id == PAK_ID_NAME_UP ? 1 : -1);
        state.focus = PAK_ID_NAME_SLOT;
        return;
    }
    if (id == PAK_ID_NOTE_UP && state.note_top > 0) {
        state.note = --state.note_top;
        state.focus = PAK_ID_NOTE;
        return;
    }
    if (id == PAK_ID_NOTE_DOWN && state.note_top + PAK_NOTE_ROWS < PAK_NOTES) {
        state.note = ++state.note_top + PAK_NOTE_ROWS - 1;
        state.focus = PAK_ID_NOTE + PAK_NOTE_ROWS - 1;
        return;
    }
    if (id == PAK_ID_SHELF_UP && state.shelf_top > 0) {
        --state.shelf_top;
        state.focus = PAK_ID_SHELF;
        return;
    }
    if (id == PAK_ID_SHELF_DOWN && state.shelf_top + PAK_SHELF_ROWS < state.shelf_count) {
        ++state.shelf_top;
        state.focus = PAK_ID_SHELF + PAK_SHELF_ROWS - 1;
        return;
    }
    if (id >= PAK_ID_NOTE && id < PAK_ID_NOTE + PAK_NOTE_ROWS)
        state.note = state.note_top + id - PAK_ID_NOTE;
    state.focus = id;
}

/**
 * Opens the name entry for an empty profile. A new name starts at A.
 * @param profile The profile.
 * @param next Receives the page to show.
 */
static void name_open(int profile, PakPage *next)
{
    state.profile = profile;
    memset(state.name, 0, sizeof state.name);
    state.name[0] = 'A';
    state.cursor = 0;
    *next = PAK_PAGE_NAME;
}

/**
 * Moves the cursor of the name one place. A place never visited starts at A.
 * @param delta Below zero for left, else right.
 */
static void name_move(int delta)
{
    if (delta < 0 && state.cursor > 0)
        --state.cursor;
    else if (delta > 0 && state.cursor < PAK_NAME_CHARS - 1)
        ++state.cursor;
    if (state.name[state.cursor] == '\0')
        state.name[state.cursor] = 'A';
}

/**
 * Types a character at the cursor of the name and moves on, up to the last place.
 * @param letter A character of the order.
 */
static void name_type(char letter)
{
    state.name[state.cursor] = letter;
    if (state.cursor < PAK_NAME_CHARS - 1)
        ++state.cursor;
}

/** Takes back the letter at the cursor and all after it, or the one before when the cursor stands on an empty place. */
static void name_erase(void)
{
    if (state.name[state.cursor] == '\0' && state.cursor > 0)
        --state.cursor;
    memset(state.name + state.cursor, 0, sizeof state.name - (size_t)state.cursor);
}

/**
 * Puts a question up. It opens on the answer that changes nothing.
 * @param ask The question.
 * @param next Receives the page to show.
 */
static void ask_open(PakAsk ask, PakPage *next)
{
    state.ask = ask;
    state.focus = 0;
    *next = PAK_PAGE_ASK;
}

/**
 * Puts the notice of a pak that cannot be worked on up.
 * @param notice Why.
 * @param next Receives the page to show.
 */
static void notice_open(PakNotice notice, PakPage *next)
{
    state.notice = notice;
    state.focus = 0;
    *next = PAK_PAGE_NOTICE;
}

/**
 * Reads the card again and puts up the notice of a damaged one.
 * @param next Receives the notice page.
 * @return True for a card the action can work on.
 */
static bool card_usable(PakPage *next)
{
    (void)Pak_Load(state.slot);
    if (state.unusable)
        notice_open(PAK_NOTICE_DAMAGED, next);
    return !state.unusable;
}

/**
 * Lists the paks that can take the place of the one in the controller, with that one in sight.
 * @param next Receives the shelf, or the result page of a shelf that cannot be read.
 * @return MOTECH_OK, or the error of the shelf.
 */
static int shelf_open(PakPage *next)
{
    const int count = IN_PakShelfList(shelf, IN_PAK_SHELF_FILES);
    state.shelf_count = count > 0 ? count : 0;
    state.shelf_top = 0;
    if (count < 0) {
        result(PAK_PAGE_MENU, "THE CONTROLLER PAKS COULD NOT BE LISTED");
        *next = PAK_PAGE_RESULT;
        return count;
    }
    for (int i = 0; i < count; ++i)
        if (Pak_ShelfHolder(i) == state.slot && i >= PAK_SHELF_ROWS)
            state.shelf_top = i - PAK_SHELF_ROWS + 1;
    *next = PAK_PAGE_SHELF;
    return MOTECH_OK;
}

/**
 * Takes one row of the menu.
 * @param id A PAK_ID value.
 * @param next Receives the page to show.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND for a row the menu has not.
 */
static int menu_act(int id, PakPage *next)
{
    static const struct {
        int id;
        PakVerb verb;
    } lists[] = {{PAK_ID_LOAD, PAK_VERB_LOAD}, {PAK_ID_COPY, PAK_VERB_COPY}, {PAK_ID_DELETE, PAK_VERB_DELETE},
                 {PAK_ID_CREATE, PAK_VERB_CREATE}};
    if (id == PAK_ID_NEW_PAK) {
        state.row = id;
        ask_open(PAK_ASK_NEW_PAK, next);
        return MOTECH_OK;
    }
    if (id == PAK_ID_IMPORT) {
        state.row = id;
        return shelf_open(next);
    }
    if (id == PAK_ID_MANAGE) {
        state.row = id;
        if (card_usable(next)) {
            state.note = state.note_top = 0;
            *next = PAK_PAGE_MANAGE;
        }
        return MOTECH_OK;
    }
    for (size_t i = 0; i < sizeof lists / sizeof lists[0]; ++i) {
        if (lists[i].id != id)
            continue;
        state.row = id;
        state.verb = lists[i].verb;
        if (!card_usable(next))
            return MOTECH_OK;
        if (state.full)
            notice_open(PAK_NOTICE_FULL, next);
        else if (state.verb == PAK_VERB_CREATE && empty_profile() >= 0)
            name_open(empty_profile(), next);
        else if (state.verb != PAK_VERB_CREATE && state.players == 0)
            ask_open(PAK_ASK_NONE_FOUND, next);
        else
            *next = PAK_PAGE_LIST;
        return MOTECH_OK;
    }
    return MOTECH_ERR_NOT_FOUND;
}

/**
 * Takes one row of the player list. Loading a player is the action of the game.
 * @param id A PAK_ID value.
 * @param next Receives the page to show.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND for a row the list has not now.
 */
static int list_act(int id, PakPage *next)
{
    if (id == PAK_ID_DONE) {
        *next = PAK_PAGE_MENU;
        return MOTECH_OK;
    }
    if (id < PAK_ID_ROW || id >= PAK_ID_ROW + PAK_PROFILES || !Pak_Can(id))
        return MOTECH_ERR_NOT_FOUND;
    state.profile = id - PAK_ID_ROW;
    switch (state.verb) {
    case PAK_VERB_CREATE:
        name_open(state.profile, next);
        return MOTECH_OK;
    case PAK_VERB_COPY:
        *next = PAK_PAGE_TARGET;
        return MOTECH_OK;
    case PAK_VERB_DELETE:
        ask_open(PAK_ASK_DELETE, next);
        return MOTECH_OK;
    case PAK_VERB_LOAD:
        break;
    }
    return MOTECH_ERR_NOT_FOUND;
}

/**
 * Takes a press or a turn of the name entry. A press on the letter is done.
 * @param id A PAK_ID value.
 * @param delta Plus or minus one for a turn, zero for a press.
 * @param next Receives the page to show.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a row the page has not, or MOTECH_ERR_INVALID for a name with no letter.
 */
static int name_act(int id, int delta, PakPage *next)
{
    if (id == PAK_ID_NAME_ARROW_UP || id == PAK_ID_NAME_ARROW_DOWN) {
        Pak_Focus(id == PAK_ID_NAME_ARROW_UP ? PAK_ID_NAME_UP : PAK_ID_NAME_DOWN);
        return MOTECH_OK;
    }
    if (id != PAK_ID_NAME_SLOT && id != PAK_ID_OK)
        return MOTECH_ERR_NOT_FOUND;
    if (delta != 0) {
        name_move(delta);
        return MOTECH_OK;
    }
    for (int i = (int)strlen(state.name) - 1; i >= 0 && state.name[i] == ' '; --i)
        state.name[i] = '\0';
    if (state.name[0] == '\0') {
        name_open(state.profile, next);
        result(PAK_PAGE_NAME, "A NAME NEEDS AT LEAST ONE LETTER");
        *next = PAK_PAGE_RESULT;
        return MOTECH_ERR_INVALID;
    }
    if (state.cursor >= (int)strlen(state.name))
        state.cursor = (int)strlen(state.name) - 1;
    ask_open(PAK_ASK_CREATE, next);
    return MOTECH_OK;
}

/**
 * Takes one row of the notes of the pak.
 * @param id A PAK_ID value.
 * @param next Receives the page to show.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND for a row the page has not now.
 */
static int manage_act(int id, PakPage *next)
{
    if (id >= PAK_ID_NOTE && id < PAK_ID_NOTE + PAK_NOTE_ROWS) {
        if (state.note_names[state.note][0]) /* a press on a note goes on to what can be done with it */
            state.focus = PAK_ID_NOTE_DELETE;
        return MOTECH_OK;
    }
    if (id == PAK_ID_DONE) {
        *next = PAK_PAGE_MENU;
        return MOTECH_OK;
    }
    if (id != PAK_ID_NOTE_DELETE || !Pak_Can(id))
        return MOTECH_ERR_NOT_FOUND;
    ask_open(PAK_ASK_NOTE, next);
    return MOTECH_OK;
}

/**
 * Puts a pak in the controller now shown, or says why it cannot be.
 * @param path The path of the pak.
 * @param next Receives the page to show.
 * @return MOTECH_OK, or the error that was also written to the message.
 */
static int shelf_plug(const char *path, PakPage *next)
{
    const int status = IN_PakShelfPlug(state.slot, path);
    if (status == MOTECH_OK)
        return pak_plugged(next);
    result(PAK_PAGE_SHELF, status == MOTECH_ERR_CONTRACT ? "ANOTHER CONTROLLER HAS THAT CONTROLLER PAK"
                                                         : "THAT CONTROLLER PAK CANNOT BE USED");
    *next = PAK_PAGE_RESULT;
    return status;
}

/**
 * Takes one row of the shelf.
 * @param id A PAK_ID value.
 * @param next Receives the page to show.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a row the shelf has not now, or the error that was also written to the message.
 */
static int shelf_act(int id, PakPage *next)
{
    if (id == PAK_ID_DONE) {
        *next = PAK_PAGE_MENU;
        return MOTECH_OK;
    }
    if (!Pak_Can(id))
        return MOTECH_ERR_NOT_FOUND;
    if (id >= PAK_ID_SHELF && id < PAK_ID_SHELF + PAK_SHELF_ROWS) {
        const int index = state.shelf_top + id - PAK_ID_SHELF;
        if (Pak_ShelfHolder(index) != state.slot)
            return shelf_plug(shelf[index].path, next);
        *next = PAK_PAGE_MENU; /* the pak is in already */
        return MOTECH_OK;
    }
    if (id != PAK_ID_FILE)
        return MOTECH_ERR_NOT_FOUND;
    char path[IN_PAK_SHELF_PATH] = "";
    const int status = host.import(path, sizeof path);
    if (status == MOTECH_OK)
        return path[0] ? shelf_plug(path, next) : MOTECH_OK;
    result(PAK_PAGE_SHELF, "THAT FILE IS NO CONTROLLER PAK");
    *next = PAK_PAGE_RESULT;
    return status;
}

/**
 * Takes one option of the notice.
 * @param id A PAK_ID value.
 * @param next Receives the page to show.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND for an option the notice has not.
 */
static int notice_act(int id, PakPage *next)
{
    const bool damaged = state.notice == PAK_NOTICE_DAMAGED;
    if (id == PAK_ID_RETRY && damaged) {
        (void)IN_PakReload(state.slot);
        if (card_usable(next))
            *next = PAK_PAGE_MENU;
    } else if (id == PAK_ID_REPAIR && damaged) {
        ask_open(PAK_ASK_REPAIR, next);
    } else if (id == PAK_ID_OPEN_MANAGE && state.notice == PAK_NOTICE_FULL) {
        state.note = state.note_top = 0;
        *next = PAK_PAGE_MANAGE;
    } else if (id == PAK_ID_UNSAVED) {
        *next = PAK_PAGE_MENU;
    } else {
        return MOTECH_ERR_NOT_FOUND;
    }
    return MOTECH_OK;
}

/**
 * Does what a question asked for.
 * @param next Receives the page to show.
 * @return MOTECH_OK, or the error that was also written to the message.
 */
static int ask_yes(PakPage *next)
{
    int status = MOTECH_OK;
    const char *failed = nullptr;
    PakPage after = PAK_PAGE_MENU; /* where the result page leads back to */
    switch (state.ask) {
    case PAK_ASK_CREATE:
        status = record_write(state.name);
        if (status < 0) {
            failed = "THE PLAYER COULD NOT BE CREATED";
            break;
        }
        (void)Pak_Load(state.slot);
        if (empty_profile() >= 0)
            ask_open(PAK_ASK_ANOTHER, next);
        else
            *next = PAK_PAGE_MENU;
        return MOTECH_OK;
    case PAK_ASK_ANOTHER:
    case PAK_ASK_NONE_FOUND:
        if (card_usable(next)) {
            state.verb = PAK_VERB_CREATE;
            name_open(empty_profile() >= 0 ? empty_profile() : 0, next);
        }
        return MOTECH_OK;
    case PAK_ASK_COPY:
        failed = player_copy();
        status = failed ? MOTECH_ERR_IO : MOTECH_OK;
        *next = PAK_PAGE_MENU;
        break;
    case PAK_ASK_DELETE:
        status = record_write(nullptr);
        failed = status < 0 ? "THE PLAYER COULD NOT BE DELETED" : nullptr;
        (void)Pak_Load(state.slot);
        *next = state.players > 0 ? PAK_PAGE_LIST : PAK_PAGE_MENU;
        break;
    case PAK_ASK_NOTE:
        status = note_delete();
        failed = status < 0 ? "THE NOTE COULD NOT BE DELETED" : nullptr;
        *next = PAK_PAGE_MANAGE;
        break;
    case PAK_ASK_REPAIR:
        status = card_repair();
        failed = status < 0 ? "THE CONTROLLER PAK COULD NOT BE REPAIRED" : nullptr;
        after = PAK_PAGE_NOTICE;
        state.note = state.note_top = 0;
        *next = PAK_PAGE_MANAGE;
        break;
    case PAK_ASK_NEW_PAK:
        status = IN_PakShelfCreate(state.slot);
        if (status == MOTECH_OK)
            return pak_plugged(next);
        failed = "THE CONTROLLER PAK COULD NOT BE CREATED";
        break;
    }
    if (!failed)
        return MOTECH_OK;
    result(after, failed);
    *next = PAK_PAGE_RESULT;
    return status;
}

/**
 * Takes one action of a page and moves to the next page.
 * @param id A PAK_ID value.
 * @param delta Plus or minus one for a turned row, zero otherwise.
 * @return MOTECH_OK, or the error that was also written to the message.
 */
int Pak_Act(int id, int delta)
{
    int status = MOTECH_OK;
    PakPage next = state.page;
    if (id == PAK_ID_BACK)
        return Pak_Back();
    Pak_Focus(id);
    switch (state.page) {
    case PAK_PAGE_MENU:
        status = menu_act(id, &next);
        break;
    case PAK_PAGE_LIST:
        status = list_act(id, &next);
        break;
    case PAK_PAGE_NAME:
        status = name_act(id, delta, &next);
        break;
    case PAK_PAGE_TARGET:
        if (id < PAK_ID_TARGET || id >= PAK_ID_TARGET + PAK_SLOTS || !Pak_Can(id))
            return MOTECH_ERR_NOT_FOUND;
        state.target = id - PAK_ID_TARGET;
        ask_open(PAK_ASK_COPY, &next);
        break;
    case PAK_PAGE_MANAGE:
        status = manage_act(id, &next);
        break;
    case PAK_PAGE_SHELF:
        status = shelf_act(id, &next);
        break;
    case PAK_PAGE_NOTICE:
        status = notice_act(id, &next);
        break;
    case PAK_PAGE_ASK:
        if (id == PAK_ID_NO)
            return Pak_Back();
        if (id != PAK_ID_YES)
            return MOTECH_ERR_NOT_FOUND;
        status = ask_yes(&next);
        break;
    case PAK_PAGE_RESULT:
        if (id != PAK_ID_OK)
            return MOTECH_ERR_NOT_FOUND;
        next = state.return_page;
        break;
    default:
        return MOTECH_ERR_INVALID;
    }
    if (status == MOTECH_ERR_NOT_FOUND && next == state.page)
        return status; /* no page has the row */
    const int shown = show(next);
    return shown < 0 ? shown : status;
}

/**
 * Applies the keyboard keys typed on the name page to the name, once a frame.
 * @return MOTECH_OK, or the status of the page change a confirm or cancel key made.
 */
int Pak_Keys(void)
{
    NameKey key;
    bool changed = false;
    if (state.page != PAK_PAGE_NAME) {
        name_entry_set_active(0);
        return MOTECH_OK;
    }
    name_entry_set_active(1u << (unsigned)state.slot);
    while (name_entry_take(state.slot, &key)) {
        switch (key.kind) {
        case NAME_KEY_CHAR:
            name_type((char)key.ch);
            changed = true;
            break;
        case UI_NAME_KEY_BACKSPACE:
            name_erase();
            changed = true;
            break;
        case NAME_KEY_CONFIRM:
            return Pak_Act(PAK_ID_NAME_SLOT, 0);
        case UI_NAME_KEY_CANCEL:
            return Pak_Back();
        default:
            break;
        }
    }
    return changed ? UI_ScreenRefresh(PAK_OWNER_PAGES) : MOTECH_OK;
}

/**
 * Finds where a question leads back to.
 * @return The page under the question.
 */
static PakPage ask_back(void)
{
    switch (state.ask) {
    case PAK_ASK_CREATE:
        return PAK_PAGE_NAME;
    case PAK_ASK_COPY:
        return PAK_PAGE_TARGET;
    case PAK_ASK_DELETE:
        return PAK_PAGE_LIST;
    case PAK_ASK_NOTE:
        return PAK_PAGE_MANAGE;
    case PAK_ASK_REPAIR:
        return PAK_PAGE_NOTICE;
    case PAK_ASK_ANOTHER:
    case PAK_ASK_NONE_FOUND:
    case PAK_ASK_NEW_PAK:
        break;
    }
    return PAK_PAGE_MENU;
}

/**
 * Takes the back action of the page now up. Back from a question means no.
 * @return MOTECH_OK.
 */
int Pak_Back(void)
{
    switch (state.page) {
    case PAK_PAGE_MENU: {
        const int status = UI_ScreenClose(PAK_OWNER_PAGES);
        reset(0);
        state.finished = true;
        return status;
    }
    case PAK_PAGE_LIST:
    case PAK_PAGE_NAME:
    case PAK_PAGE_MANAGE:
    case PAK_PAGE_SHELF:
    case PAK_PAGE_NOTICE:
        return show(PAK_PAGE_MENU);
    case PAK_PAGE_TARGET:
        return show(PAK_PAGE_LIST);
    case PAK_PAGE_ASK:
        return show(ask_back());
    case PAK_PAGE_RESULT:
        return show(state.return_page);
    default:
        return MOTECH_ERR_INVALID;
    }
}
