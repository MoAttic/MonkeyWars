/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Controller Pak model: the card image, the player packet and the page flow of the per player cards, all over
 * IN_PakRead and IN_PakWrite. The card is never shown as notes or files: only the players it holds.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "input/in_pad.h"
#include "input/in_pak.h"
#include "motech/status.h"
#include "ui/name_entry.h"
#include "ui/screens/pak_pages.h"
#include "ui/ui_screen.h"

enum {
    NOTE_COUNT = IN_CPAK_NOTES,
    NOTE_TABLE = 0x300,
    INDEX_TABLE = 0x100,
    NOTE_FIRST_PAGE = 6,
    NOTE_COMPANY = 4,
    NOTE_NAME = 0x10,
    PROFILE_BYTES = IN_PAKFMT_PROFILE_BYTES,
    PROFILE_CARD_NUMBER = 8, /* the card a player belongs to, as the packet names it */
    PACKET_CARD_NUMBER = IN_PAKFMT_PLAYER_CRC_BYTES,
    CARD_NUMBER_BYTES = 4
};

static const uint8_t players_title[9] = {0x2B, 0x1A, 0x20, 0x1E, 0x0F, 0x30, 0x1A, 0x2B, 0x2C};
static const char name_letters[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";

/** The player the game has loaded, kept over the visits to the pages. */
typedef struct PakTick {
    bool set;
    int slot;
    int profile;
    char name[PAK_NAME_BYTES];
} PakTick;

static PakState state;
static PakTick ticked;
static PakImportFn import_fn;

/**
 * Sets the import seam.
 * @param import The seam.
 */
void Pak_ImportSet(PakImportFn import)
{
    import_fn = import;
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
    for (int n = 0; n < NOTE_COUNT; ++n) {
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
 * Reads the player packet of a note in host order.
 * @param image The card image.
 * @param note Note number.
 * @param packet Receives IN_PAKFMT_PLAYER_BYTES bytes.
 * @return MOTECH_OK, MOTECH_ERR_CONTRACT for a damaged chain, a short note or a checksum that does not fit.
 */
int Pak_PlayersRead(const uint8_t image[IN_CPAK_BYTES], int note, uint8_t packet[IN_PAKFMT_PLAYER_BYTES])
{
    if (!image || !packet || note < 0 || note >= NOTE_COUNT)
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
    if (!image || !packet || note < 0 || note >= NOTE_COUNT)
        return MOTECH_ERR_INVALID;
    in_pakfmt_players_encode(packet);
    return packet_copy(image, note, packet, true);
}

/**
 * Turns the eight name bytes of a profile into text.
 * @param bytes The profile record.
 * @param out Receives PAK_NAME_BYTES characters.
 * @return True when every character is a letter, a digit or a space, false for a damaged name.
 */
bool Pak_NameText(const uint8_t *bytes, char out[PAK_NAME_BYTES])
{
    memset(out, 0, PAK_NAME_BYTES);
    for (int i = 0; i < PAK_NAME_CHARS && bytes[i] != 0; ++i) {
        if (name_entry_char(bytes[i]) != bytes[i])
            return false;
        out[i] = (char)bytes[i];
    }
    return true;
}

/**
 * Changes the letter under the cursor of a name.
 * @param name PAK_NAME_BYTES characters of text.
 * @param cursor Index 0 to PAK_NAME_CHARS minus one.
 * @param delta Plus or minus one step through space, A to Z and 0 to 9.
 */
void Pak_NameStep(char name[PAK_NAME_BYTES], int cursor, int delta)
{
    if (cursor < 0 || cursor >= PAK_NAME_CHARS)
        return;
    const int count = (int)sizeof name_letters - 1;
    const char *at = strchr(name_letters, name[cursor] ? name[cursor] : ' ');
    int index = at ? (int)(at - name_letters) : 0;
    index = ((index + delta) % count + count) % count;
    name[cursor] = name_letters[index];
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
    state = (PakState){.page = PAK_PAGE_CARD, .return_page = PAK_PAGE_CARD, .slot = slot, .players_note = MOTECH_ERR_NOT_FOUND,
                       .seat = PAK_ANY_SEAT};
}

/**
 * Starts the pages at the card of the first player.
 */
void Pak_Begin(void)
{
    reset(0);
    (void)Pak_Load(0); /* a seat with no card or one that cannot be read is what the page shows */
}

/**
 * Starts the pages for a one player trial at the card of the player who asked for it.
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
    return page >= PAK_PAGE_RESULT ? PAK_OWNER_DIALOG : PAK_OWNER_PAGES;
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
    while (note < NOTE_COUNT && note_used(image, note))
        ++note;
    for (unsigned page = IN_CPAK_FIRST_DATA_PAGE; page < IN_CPAK_PAGES && found < PAK_PLAYER_NOTE_PAGES; ++page)
        if (be16(image + INDEX_TABLE + (size_t)page * 2u) == IN_CPAK_INDEX_FREE)
            pages[found++] = page;
    return note < NOTE_COUNT && found == PAK_PLAYER_NOTE_PAGES ? note : MOTECH_ERR_IO;
}

/**
 * Reads the card of a slot into the state: its players, whether they can be read and whether it has room for one.
 * @param slot Zero based slot.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a slot with no card, or the error of the read.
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
    state.profile_ok = state.damaged = state.full = false;
    state.players = 0;
    state.players_note = MOTECH_ERR_NOT_FOUND;
    state.present = IN_PakPresent(slot);
    if (!state.present)
        return MOTECH_ERR_NOT_FOUND;
    const int status = Pak_CardRead(slot, image);
    if (status < 0) {
        state.damaged = true;
        return status;
    }
    state.players_note = Pak_PlayersFind(image);
    if (state.players_note < 0) {
        state.full = room_find(image, pages) < 0;
        return MOTECH_OK;
    }
    if (Pak_PlayersRead(image, state.players_note, packet) == MOTECH_OK) {
        state.profile_ok = true;
        for (int i = 0; i < PAK_PROFILES; ++i)
            state.profile_ok = Pak_NameText(packet + (size_t)i * PROFILE_BYTES, state.profile_names[i]) && state.profile_ok;
        for (int i = 0; state.profile_ok && i < PAK_PROFILES; ++i)
            state.players += state.profile_names[i][0] != 0;
    }
    state.damaged = !state.profile_ok;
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
    snprintf(state.message, sizeof state.message, "%s", text);
}

/**
 * Moves to a page and refreshes or opens the screens it needs. The card page reads its card again and has the cursor on the row
 * it was left from.
 * @param next The page to show.
 * @return The status of the screen calls.
 */
static int show(PakPage next)
{
    const int from = Pak_PageOwner(state.page);
    const int to = Pak_PageOwner(next);
    if (next != state.page) {
        state.focus = next == PAK_PAGE_CARD ? state.row : 0;
        if (next == PAK_PAGE_CARD) {
            state.option = PAK_OPTION_FIRST;
            state.seat = PAK_ANY_SEAT;
            (void)Pak_Load(state.slot);
        }
    }
    state.page = next;
    if (from == to)
        return UI_ScreenRefresh(to);
    if (to == PAK_OWNER_DIALOG)
        return UI_ScreenOpen(to);
    const int status = UI_ScreenClose(from);
    return status < 0 ? status : UI_ScreenRefresh(to);
}

/* Every result line of this file is a port word of the Controller Pak result page (29): the cartridge answers a failed card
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
        state.row = state.focus;
        result(PAK_PAGE_CARD, "THE PLAYER COULD NOT BE LOADED");
        const int shown = show(PAK_PAGE_RESULT);
        return shown < 0 ? shown : status;
    }
    memcpy(record, packet + (size_t)profile * PROFILE_BYTES, PROFILE_BYTES);
    return MOTECH_OK;
}

/**
 * Marks the player of the card now shown that the game has loaded.
 * @param profile Zero based profile.
 */
void Pak_Tick(int profile)
{
    ticked = (PakTick){.set = true, .slot = state.slot, .profile = profile};
    (void)snprintf(ticked.name, sizeof ticked.name, "%s", state.profile_names[profile]);
}

/**
 * Tells whether a profile of the card now shown is the player the game has loaded.
 * @param profile Zero based profile.
 * @return True while the card of the slot it came from still holds that player under the same name.
 */
bool Pak_Ticked(int profile)
{
    return ticked.set && ticked.slot == state.slot && ticked.profile == profile &&
           strcmp(ticked.name, state.profile_names[profile]) == 0;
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
    if (!record || slot < 0 || slot >= PAK_SLOTS || profile < 0 || profile >= PAK_PROFILES)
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
        memcmp(record, held, PAK_NAME_CHARS) != 0)
        return MOTECH_ERR_CONTRACT;
    memcpy(held, record, PROFILE_BYTES);
    status = Pak_PlayersWrite(image, note, packet);
    return status < 0 ? status : Pak_CardWrite(slot, image);
}

/**
 * Changes the record of the chosen profile on the card and saves the card.
 * @param name The new name, up to PAK_NAME_CHARS characters, or nullptr to empty the profile as a new one.
 * @return MOTECH_OK, or the error of the card.
 */
static int record_write(const char *name)
{
    static uint8_t image[IN_CPAK_BYTES];
    uint8_t packet[IN_PAKFMT_PLAYER_BYTES];
    int status = Pak_CardRead(state.slot, image);
    if (status >= 0)
        status = Pak_PlayersRead(image, state.players_note, packet);
    if (status < 0)
        return status;
    uint8_t *record = packet + (size_t)state.profile * PROFILE_BYTES;
    if (name) {
        memset(record, 0, PAK_NAME_CHARS);
        memcpy(record, name, strlen(name));
    } else {
        in_pakfmt_profile_blank(record);
        memcpy(record + PROFILE_CARD_NUMBER, packet + PACKET_CARD_NUMBER, CARD_NUMBER_BYTES);
    }
    status = Pak_PlayersWrite(image, state.players_note, packet);
    return status < 0 ? status : Pak_CardWrite(state.slot, image);
}

/**
 * Saves the edited name into the profile record of the card.
 * @return MOTECH_OK, or the error that made the result page say so.
 */
static int name_save(void)
{
    char text[PAK_NAME_BYTES];
    snprintf(text, sizeof text, "%s", state.name);
    for (int i = (int)strlen(text) - 1; i >= 0 && text[i] == ' '; --i)
        text[i] = 0;
    if (text[0] == 0) {
        result(PAK_PAGE_NAME, "A NAME NEEDS AT LEAST ONE LETTER");
        return MOTECH_ERR_INVALID;
    }
    const int status = record_write(text);
    if (status < 0)
        result(PAK_PAGE_CARD, "THE NAME COULD NOT BE SAVED TO THE CARD");
    return status < 0 ? status : MOTECH_OK;
}

/**
 * Writes a player note with four profiles that have no name yet on the card of the slot.
 * @return MOTECH_OK, or the error that made the result page say so.
 */
static int note_create(void)
{
    static uint8_t image[IN_CPAK_BYTES];
    uint8_t packet[IN_PAKFMT_PLAYER_BYTES] = {0};
    unsigned pages[PAK_PLAYER_NOTE_PAGES];
    int status = Pak_CardRead(state.slot, image);
    const int note = status < 0 ? status : room_find(image, pages);
    if (note >= 0) {
        for (unsigned i = 0; i < PAK_PLAYER_NOTE_PAGES; ++i) {
            uint8_t *entry = image + INDEX_TABLE + (size_t)pages[i] * 2u;
            const unsigned next = i + 1 < PAK_PLAYER_NOTE_PAGES ? pages[i + 1] : IN_CPAK_INDEX_END;
            entry[0] = (uint8_t)(next >> 8u);
            entry[1] = (uint8_t)next;
        }
        uint8_t *record = image + NOTE_TABLE + (size_t)note * IN_CPAK_NOTE_BYTES;
        memset(record, 0, IN_CPAK_NOTE_BYTES);
        memcpy(record, "NRWE", 4);
        record[NOTE_COMPANY] = 0x35;
        record[NOTE_COMPANY + 1] = 0x31;
        record[NOTE_FIRST_PAGE] = (uint8_t)(pages[0] >> 8u);
        record[NOTE_FIRST_PAGE + 1] = (uint8_t)pages[0];
        memcpy(record + NOTE_NAME, players_title, sizeof players_title);
        for (int i = 0; i < PAK_PROFILES; ++i)
            in_pakfmt_profile_blank(packet + (size_t)i * PROFILE_BYTES);
        status = Pak_PlayersWrite(image, note, packet);
        if (status >= 0) {
            IN_CpakIndexSeal(image);
            status = Pak_CardWrite(state.slot, image);
        }
        if (status >= 0)
            status = Pak_Load(state.slot);
    }
    if (note < 0 || status < 0) {
        result(PAK_PAGE_CARD, "THE PLAYER COULD NOT BE CREATED");
        return note < 0 ? note : status;
    }
    return MOTECH_OK;
}

/**
 * Opens the picker through the import seam and loads the picked Controller Pak into the slot.
 * @return The page to show: the card, or the result for a file that is no Controller Pak or a card with no players.
 */
static PakPage pak_import(void)
{
    char label[PAK_NAME_BYTES * 4] = "";
    if (!import_fn) {
        (void)fprintf(stderr, "pak page: Import Player used before the import seam was set\n");
        abort();
    }
    int status = import_fn(state.slot, label, sizeof label);
    if (status >= 0 && label[0] == 0)
        return PAK_PAGE_CARD; /* the picker was cancelled */
    if (status >= 0)
        status = Pak_Load(state.slot);
    if (status >= 0 && state.players > 0) {
        state.row = 0; /* the cursor goes to the first player of the new card */
        return PAK_PAGE_CARD;
    }
    result(PAK_PAGE_CARD, status < 0 ? "ERROR UNRECOGNIZED" : "NO PLAYERS FOUND");
    return PAK_PAGE_RESULT;
}

/**
 * Tells whether the player selector stops at a slot.
 * @param slot Zero based slot.
 * @return True for the first player, and for one with a controller or a card.
 */
static bool offered(int slot)
{
    return slot == 0 || (((unsigned)IN_PadPresence() >> (unsigned)slot) & 1u) != 0u || IN_PakPresent(slot);
}

/**
 * Tells whether the player selector has another player to turn to.
 * @return True for more than one player.
 */
bool Pak_PlayerTurns(void)
{
    for (int i = 0; i < PAK_SLOTS; ++i)
        if (i != state.slot && offered(i))
            return true;
    return false;
}

/**
 * Gives what a press on a profile does.
 * @param profile Zero based profile.
 * @return PAK_OPTION_CREATE for an empty one, else the option the row shows. A visit that is no trial has no player to load.
 */
PakOption Pak_Option(int profile)
{
    if (state.profile_names[profile][0] == 0)
        return PAK_OPTION_CREATE;
    const PakOption shown = state.focus == PAK_ID_PROFILE + profile ? state.option : PAK_OPTION_FIRST;
    if (shown != PAK_OPTION_FIRST)
        return shown;
    return state.trials ? PAK_OPTION_LOAD : PAK_OPTION_RENAME;
}

/**
 * Takes the move of the cursor to a row. A profile that is left shows its first option again, so a later press never deletes.
 * @param id The row.
 */
void Pak_Focus(int id)
{
    if (id != state.focus)
        state.option = PAK_OPTION_FIRST;
    state.focus = id;
}

/**
 * Turns the option of the profile under the cursor.
 * @param profile Zero based profile.
 * @param delta Minus one or one.
 */
static void option_turn(int profile, int delta)
{
    static const PakOption trial[] = {PAK_OPTION_LOAD, PAK_OPTION_RENAME, PAK_OPTION_DELETE};
    const PakOption *options = state.trials ? trial : &trial[1];
    const int count = state.trials ? 3 : 2;
    const PakOption now = Pak_Option(profile);
    if (now == PAK_OPTION_CREATE)
        return;
    int at = 0;
    while (options[at] != now)
        ++at;
    state.option = options[(at + (delta < 0 ? count - 1 : 1)) % count];
}

/**
 * Does the option a profile shows: opens the name of a new or a renamed player, or asks before one is deleted. Loading a player
 * is the action of the game (PAK_ACTION.c).
 * @param profile Zero based profile.
 * @param next Receives the page to show.
 * @return MOTECH_OK, or the error that was also written to the message.
 */
static int profile_press(int profile, PakPage *next)
{
    const PakOption option = Pak_Option(profile);
    state.profile = profile;
    if (option == PAK_OPTION_DELETE) {
        state.ask = PAK_ASK_DELETE;
        *next = PAK_PAGE_ASK;
        return MOTECH_OK;
    }
    if (state.players_note < 0) {
        const int status = note_create();
        if (status < 0) {
            *next = PAK_PAGE_RESULT;
            return status;
        }
    }
    memset(state.name, ' ', PAK_NAME_CHARS);
    state.name[PAK_NAME_CHARS] = 0;
    memcpy(state.name, state.profile_names[profile], strlen(state.profile_names[profile]));
    state.cursor = 0;
    *next = PAK_PAGE_NAME;
    return MOTECH_OK;
}

/**
 * Takes one action of the card page.
 * @param id A PAK_ID value.
 * @param delta Plus or minus one for a turned row, zero otherwise.
 * @param next Receives the page to show.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a row the page has not now, or the error that was also written to the message.
 */
static int card_act(int id, int delta, PakPage *next)
{
    const bool readable = state.present && !state.damaged && !state.full;
    if (id == PAK_ID_PLAYER) {
        if (!Pak_PlayerTurns())
            return MOTECH_OK;
        int slot = state.slot;
        do
            slot = (slot + (delta < 0 ? PAK_SLOTS - 1 : 1)) % PAK_SLOTS;
        while (!offered(slot));
        (void)Pak_Load(slot); /* what is wrong with the card stands on the page */
        return MOTECH_OK;
    }
    if (readable && id >= PAK_ID_PROFILE && id < PAK_ID_PROFILE + PAK_PROFILES) {
        if (delta != 0) {
            option_turn(id - PAK_ID_PROFILE, delta);
            return MOTECH_OK;
        }
        state.row = id;
        return profile_press(id - PAK_ID_PROFILE, next);
    }
    if (id != PAK_ID_IMPORT)
        return MOTECH_ERR_NOT_FOUND;
    state.row = id;
    if (state.players > 0) { /* the new card takes the place of this one */
        state.ask = PAK_ASK_IMPORT;
        *next = PAK_PAGE_ASK;
        return MOTECH_OK;
    }
    *next = pak_import();
    return MOTECH_OK;
}

/**
 * Does what a question asked for.
 * @param next Receives the page to show.
 * @return MOTECH_OK, or the error that was also written to the message.
 */
static int ask_yes(PakPage *next)
{
    if (state.ask == PAK_ASK_IMPORT) {
        *next = pak_import();
        return MOTECH_OK;
    }
    const int status = record_write(nullptr);
    if (status < 0)
        result(PAK_PAGE_CARD, "THE PLAYER COULD NOT BE DELETED");
    *next = status < 0 ? PAK_PAGE_RESULT : PAK_PAGE_CARD;
    return status < 0 ? status : MOTECH_OK;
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
    case PAK_PAGE_CARD:
        status = card_act(id, delta, &next);
        break;
    case PAK_PAGE_NAME:
        if (id == PAK_ID_NAME_LETTER) {
            Pak_NameStep(state.name, state.cursor, delta == 0 ? 1 : delta);
        } else if (id == PAK_ID_NAME_FIELD || id == PAK_ID_NAME_NEXT) {
            state.cursor = (state.cursor + 1) % PAK_NAME_CHARS;
        } else if (id == PAK_ID_NAME_DELETE) {
            state.name[state.cursor] = ' ';
        } else if (id == PAK_ID_NAME_OK) {
            status = name_save();
            next = status < 0 ? PAK_PAGE_RESULT : PAK_PAGE_CARD;
        } else {
            return MOTECH_ERR_NOT_FOUND;
        }
        break;
    case PAK_PAGE_RESULT:
        if (id != PAK_ID_OK)
            return MOTECH_ERR_NOT_FOUND;
        next = state.return_page;
        break;
    case PAK_PAGE_ASK:
        if (id != PAK_ID_NO && id != PAK_ID_YES)
            return MOTECH_ERR_NOT_FOUND;
        if (id == PAK_ID_NO)
            return Pak_Back();
        status = ask_yes(&next);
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
            state.name[state.cursor] = (char)key.ch;
            if (state.cursor < PAK_NAME_CHARS - 1)
                ++state.cursor;
            changed = true;
            break;
        case UI_NAME_KEY_BACKSPACE:
            if (state.cursor > 0)
                --state.cursor;
            state.name[state.cursor] = ' ';
            changed = true;
            break;
        case NAME_KEY_CONFIRM:
            return Pak_Act(PAK_ID_NAME_OK, 0);
        case UI_NAME_KEY_CANCEL:
            return Pak_Back();
        default:
            break;
        }
    }
    return changed ? UI_ScreenRefresh(PAK_OWNER_PAGES) : MOTECH_OK;
}

/**
 * Takes the back action of the page now up. Back from a question means no.
 * @return MOTECH_OK.
 */
int Pak_Back(void)
{
    switch (state.page) {
    case PAK_PAGE_CARD: {
        const int status = UI_ScreenClose(PAK_OWNER_PAGES);
        reset(0);
        state.finished = true;
        return status;
    }
    case PAK_PAGE_NAME:
    case PAK_PAGE_ASK:
        return show(PAK_PAGE_CARD);
    case PAK_PAGE_RESULT:
        return show(state.return_page);
    default:
        return MOTECH_ERR_INVALID;
    }
}
