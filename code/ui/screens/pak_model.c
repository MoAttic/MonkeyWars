/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Controller Pak model: the card image, its notes, the player packet and the page flow, all over IN_PakRead
 * and IN_PakWrite.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "input/in_pak.h"
#include "input/in_plugin.h"
#include "motech/status.h"
#include "ui/name_entry.h"
#include "ui/screens/pak_pages.h"
#include "ui/ui_screen.h"

enum {
    NOTE_TABLE = 0x300,
    INDEX_TABLE = 0x100,
    NOTE_FIRST_PAGE = 6,
    NOTE_COMPANY = 4,
    NOTE_NAME = 0x10,
    NOTE_NAME_BYTES = 16,
    PROFILE_BYTES = IN_PAKFMT_PROFILE_BYTES
};

static const char players_title[] = "RAGE WARS";
static const char name_letters[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
static const char note_punctuation[] = "!\"#`*+,-./:=?@";

static PakState state;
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
    return (uint16_t)((bytes[0] << 8) | bytes[1]);
}

/**
 * Turns one note name byte of the card into text.
 * @param code The card byte.
 * @return The character, zero for the end of the name.
 */
static char note_char(uint8_t code)
{
    if (code == 0)
        return 0;
    if (code == 0x0F)
        return ' ';
    if (code >= 0x10 && code <= 0x19)
        return (char)('0' + (code - 0x10));
    if (code >= 0x1A && code <= 0x33)
        return (char)('A' + (code - 0x1A));
    if (code >= 0x34 && code < 0x34 + sizeof note_punctuation - 1)
        return note_punctuation[code - 0x34];
    return '?';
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
 * Counts the pages of the chain of a note.
 * @param image The card image.
 * @param first First page of the note.
 * @return The page count, or MOTECH_ERR_CONTRACT for a chain that leaves the data pages or never ends.
 */
static int chain_pages(const uint8_t image[IN_CPAK_BYTES], unsigned first)
{
    unsigned page = first;
    int count = 0;
    while (page != IN_CPAK_INDEX_END) {
        if (page < IN_CPAK_FIRST_DATA_PAGE || page >= IN_CPAK_PAGES || ++count > (int)IN_CPAK_PAGES)
            return MOTECH_ERR_CONTRACT;
        page = be16(image + INDEX_TABLE + page * 2u);
    }
    return count;
}

/**
 * Lists the notes of a card image.
 * @param image IN_CPAK_BYTES bytes.
 * @param notes Receives PAK_NOTES entries.
 * @param free_pages Receives the pages the index table marks free, or nullptr.
 * @return MOTECH_OK, or MOTECH_ERR_CONTRACT for a note chain that leaves the card or never ends.
 */
int Pak_NotesScan(const uint8_t image[IN_CPAK_BYTES], PakNote notes[PAK_NOTES], uint32_t *free_pages)
{
    if (!image || !notes)
        return MOTECH_ERR_INVALID;
    for (int n = 0; n < PAK_NOTES; ++n) {
        const uint8_t *record = image + NOTE_TABLE + (size_t)n * IN_CPAK_NOTE_BYTES;
        PakNote *note = &notes[n];
        const unsigned first = be16(record + NOTE_FIRST_PAGE);
        *note = (PakNote){0};
        bool named = false;
        for (int i = 0; i < NOTE_COMPANY + 2; ++i)
            named = named || record[i] != 0;
        if (!named || first < IN_CPAK_FIRST_DATA_PAGE || first >= IN_CPAK_PAGES)
            continue;
        const int pages = chain_pages(image, first);
        if (pages < 0)
            return pages;
        note->used = true;
        note->first_page = (uint16_t)first;
        note->pages = (uint16_t)pages;
        note->game_code = (uint32_t)record[0] << 24 | (uint32_t)record[1] << 16 | (uint32_t)record[2] << 8 | record[3];
        note->company = be16(record + NOTE_COMPANY);
        for (int i = 0; i < NOTE_NAME_BYTES; ++i) {
            const char c = note_char(record[NOTE_NAME + i]);
            if (c == 0)
                break;
            note->name[i] = c;
        }
    }
    if (free_pages) {
        *free_pages = 0;
        for (unsigned page = IN_CPAK_FIRST_DATA_PAGE; page < IN_CPAK_PAGES; ++page)
            if (be16(image + INDEX_TABLE + page * 2u) == IN_CPAK_INDEX_FREE)
                ++*free_pages;
    }
    return MOTECH_OK;
}

/**
 * Erases a note of a card image and seals the index table.
 * @param image IN_CPAK_BYTES bytes, changed in place.
 * @param note Note number.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a note that is not used, MOTECH_ERR_CONTRACT for a damaged chain.
 */
int Pak_NoteErase(uint8_t image[IN_CPAK_BYTES], int note)
{
    PakNote notes[PAK_NOTES];
    if (!image || note < 0 || note >= PAK_NOTES)
        return MOTECH_ERR_INVALID;
    const int status = Pak_NotesScan(image, notes, nullptr);
    if (status < 0)
        return status;
    if (!notes[note].used)
        return MOTECH_ERR_NOT_FOUND;
    unsigned page = notes[note].first_page;
    while (page != IN_CPAK_INDEX_END) {
        uint8_t *entry = image + INDEX_TABLE + page * 2u;
        page = be16(entry);
        entry[0] = 0;
        entry[1] = (uint8_t)IN_CPAK_INDEX_FREE;
    }
    memset(image + NOTE_TABLE + (size_t)note * IN_CPAK_NOTE_BYTES, 0, IN_CPAK_NOTE_BYTES);
    IN_CpakIndexSeal(image);
    return MOTECH_OK;
}

/**
 * Finds the note that holds the player profiles.
 * @param notes The scanned notes.
 * @return The note number, or MOTECH_ERR_NOT_FOUND.
 */
int Pak_PlayersFind(const PakNote notes[PAK_NOTES])
{
    for (int n = 0; n < PAK_NOTES; ++n)
        if (notes[n].used && strncmp(notes[n].name, players_title, sizeof players_title - 1) == 0)
            return n;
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
            memcpy(image + page * IN_CPAK_PAGE, packet + done, take);
        else
            memcpy(packet + done, image + page * IN_CPAK_PAGE, take);
        done += take;
        page = be16(image + INDEX_TABLE + page * 2u);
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
    if (!image || !packet || note < 0 || note >= PAK_NOTES)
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
    if (!image || !packet || note < 0 || note >= PAK_NOTES)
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
 * Starts the pages at the slot list.
 */
void Pak_Begin(void)
{
    state = (PakState){0};
    state.page = PAK_PAGE_SLOTS;
    state.return_page = PAK_PAGE_SLOTS;
    state.players_note = MOTECH_ERR_NOT_FOUND;
}

/**
 * Tests which screen owns a page.
 * @param page A PakPage value.
 * @return PAK_OWNER_PAGES or PAK_OWNER_DIALOG.
 */
int Pak_PageOwner(PakPage page)
{
    return page >= PAK_PAGE_NOTE ? PAK_OWNER_DIALOG : PAK_OWNER_PAGES;
}

/**
 * Reads the card of a slot into the state: its notes, free pages and profiles.
 * @param slot Zero based slot.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a slot with no card, or the error of the read.
 */
int Pak_Load(int slot)
{
    static uint8_t image[IN_CPAK_BYTES];
    uint8_t packet[IN_PAKFMT_PLAYER_BYTES];
    if (slot < 0 || slot >= PAK_SLOTS)
        return MOTECH_ERR_INVALID;
    state.slot = slot;
    state.present = IN_PakPresent(slot);
    if (!state.present)
        return MOTECH_ERR_NOT_FOUND;
    int status = Pak_CardRead(slot, image);
    if (status < 0)
        return status;
    status = Pak_NotesScan(image, state.notes, &state.free_pages);
    if (status < 0)
        return status;
    memset(state.profile_names, 0, sizeof state.profile_names);
    state.profile_ok = false;
    state.players = 0;
    state.players_note = Pak_PlayersFind(state.notes);
    if (state.players_note >= 0 && Pak_PlayersRead(image, state.players_note, packet) == MOTECH_OK) {
        state.profile_ok = true;
        for (int i = 0; i < PAK_PROFILES; ++i)
            state.profile_ok = Pak_NameText(packet + (size_t)i * PROFILE_BYTES, state.profile_names[i]) && state.profile_ok;
        for (int i = 0; state.profile_ok && i < PAK_PROFILES; ++i)
            state.players += state.profile_names[i][0] != 0;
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
    snprintf(state.message, sizeof state.message, "%s", text);
}

/**
 * Moves to a page and refreshes or opens the screens it needs.
 * @param next The page to show.
 * @return The status of the screen calls.
 */
static int show(PakPage next)
{
    const int from = Pak_PageOwner(state.page);
    const int to = Pak_PageOwner(next);
    if (next != state.page)
        state.focus = 0;
    state.page = next;
    if (from == to)
        return UI_ScreenRefresh(to);
    if (to == PAK_OWNER_DIALOG)
        return UI_ScreenOpen(to);
    const int status = UI_ScreenClose(from);
    return status < 0 ? status : UI_ScreenRefresh(to);
}

/**
 * Saves the edited name into the profile record of the card.
 * @return MOTECH_OK, or the error that made the result page say so.
 */
static int name_save(void)
{
    static uint8_t image[IN_CPAK_BYTES];
    uint8_t packet[IN_PAKFMT_PLAYER_BYTES];
    char text[PAK_NAME_BYTES];
    snprintf(text, sizeof text, "%s", state.name);
    for (int i = (int)strlen(text) - 1; i >= 0 && text[i] == ' '; --i)
        text[i] = 0;
    if (text[0] == 0) {
        result(PAK_PAGE_NAME, "A NAME NEEDS AT LEAST ONE LETTER");
        return MOTECH_ERR_INVALID;
    }
    int status = Pak_CardRead(state.slot, image);
    if (status >= 0)
        status = Pak_PlayersRead(image, state.players_note, packet);
    if (status >= 0) {
        uint8_t *record = packet + (size_t)state.profile * PROFILE_BYTES;
        memset(record, 0, PAK_NAME_CHARS);
        memcpy(record, text, strlen(text));
        status = Pak_PlayersWrite(image, state.players_note, packet);
    }
    if (status >= 0)
        status = Pak_CardWrite(state.slot, image);
    if (status >= 0)
        status = Pak_Load(state.slot);
    if (status < 0) {
        result(PAK_PAGE_PROFILES, "THE NAME COULD NOT BE SAVED TO THE CARD");
        return status;
    }
    return MOTECH_OK;
}

/**
 * Erases the selected note from the card and saves it.
 * @return MOTECH_OK, or the error that made the result page say so.
 */
static int note_erase(void)
{
    static uint8_t image[IN_CPAK_BYTES];
    int status = Pak_CardRead(state.slot, image);
    if (status >= 0)
        status = Pak_NoteErase(image, state.note);
    if (status >= 0)
        status = Pak_CardWrite(state.slot, image);
    if (status >= 0)
        status = Pak_Load(state.slot);
    result(PAK_PAGE_NOTES, status < 0 ? "THE NOTE COULD NOT BE ERASED" : "NOTE ERASED");
    return status < 0 ? status : MOTECH_OK;
}

/**
 * Saves the card of the slot to its file as it is now, byte for byte.
 * @return MOTECH_OK, or the error that made the result page say so.
 */
static int dex_save(void)
{
    static uint8_t image[IN_CPAK_BYTES];
    int status = Pak_CardRead(state.slot, image);
    if (status >= 0)
        status = Pak_CardWrite(state.slot, image);
    result(PAK_PAGE_PROFILES, status < 0 ? "THE CARD COULD NOT BE SAVED TO ITS FILE" : "CARD SAVED TO ITS FILE");
    return status < 0 ? status : MOTECH_OK;
}

/**
 * Loads the card of the slot back from its file.
 * @return MOTECH_OK, or the error that made the result page say so.
 */
static int dex_load(void)
{
    const int slot = state.slot;
    int status = IN_PakShutdown();
    if (status >= 0)
        status = IN_PakPresent(slot) ? Pak_Load(slot) : MOTECH_ERR_NOT_FOUND;
    result(PAK_PAGE_PROFILES, status < 0 ? "THE CARD FILE COULD NOT BE LOADED" : "CARD LOADED FROM ITS FILE");
    return status < 0 ? status : MOTECH_OK;
}

/**
 * Writes a fresh player note with four empty profiles on the card of the slot.
 * @return MOTECH_OK, or the error that made the result page say so.
 */
static int player_create(void)
{
    static uint8_t image[IN_CPAK_BYTES];
    static const uint8_t title[9] = {0x2B, 0x1A, 0x20, 0x1E, 0x0F, 0x30, 0x1A, 0x2B, 0x2C};
    uint8_t packet[IN_PAKFMT_PLAYER_BYTES] = {0};
    PakNote notes[PAK_NOTES];
    unsigned pages[PAK_PLAYER_NOTE_PAGES];
    int free_note = -1;
    unsigned found = 0;
    if (!state.present) {
        result(PAK_PAGE_NOPLAYERS, "NO CONTROLLER PAK IN THIS SLOT");
        return MOTECH_ERR_NOT_FOUND;
    }
    if (state.players_note >= 0 && state.profile_ok)
        return MOTECH_OK; /* the player note is sound and holds no names: the profile list is the place to name one */
    int status = Pak_CardRead(state.slot, image);
    if (status >= 0 && state.players_note >= 0)
        status = Pak_NoteErase(image, state.players_note);
    if (status >= 0)
        status = Pak_NotesScan(image, notes, nullptr);
    for (int n = 0; status >= 0 && n < PAK_NOTES && free_note < 0; ++n)
        if (!notes[n].used)
            free_note = n;
    for (unsigned page = IN_CPAK_FIRST_DATA_PAGE; status >= 0 && page < IN_CPAK_PAGES && found < PAK_PLAYER_NOTE_PAGES; ++page)
        if (be16(image + INDEX_TABLE + page * 2u) == IN_CPAK_INDEX_FREE)
            pages[found++] = page;
    if (status < 0 || free_note < 0 || found < PAK_PLAYER_NOTE_PAGES) {
        result(PAK_PAGE_NOPLAYERS, status < 0 ? "THE CONTROLLER PAK COULD NOT BE READ" : "THE CARD HAS NO ROOM FOR A PLAYER");
        return status < 0 ? status : MOTECH_ERR_IO;
    }
    for (unsigned i = 0; i < PAK_PLAYER_NOTE_PAGES; ++i) {
        uint8_t *entry = image + INDEX_TABLE + pages[i] * 2u;
        const unsigned next = i + 1 < PAK_PLAYER_NOTE_PAGES ? pages[i + 1] : IN_CPAK_INDEX_END;
        entry[0] = (uint8_t)(next >> 8);
        entry[1] = (uint8_t)next;
    }
    uint8_t *record = image + NOTE_TABLE + (size_t)free_note * IN_CPAK_NOTE_BYTES;
    memset(record, 0, IN_CPAK_NOTE_BYTES);
    memcpy(record, "NRWE", 4);
    record[NOTE_COMPANY] = 0x35;
    record[NOTE_COMPANY + 1] = 0x31;
    record[NOTE_FIRST_PAGE] = (uint8_t)(pages[0] >> 8);
    record[NOTE_FIRST_PAGE + 1] = (uint8_t)pages[0];
    memcpy(record + NOTE_NAME, title, sizeof title);
    status = Pak_PlayersWrite(image, free_note, packet);
    if (status >= 0) {
        IN_CpakIndexSeal(image);
        status = Pak_CardWrite(state.slot, image);
    }
    if (status >= 0)
        status = Pak_Load(state.slot);
    if (status < 0) {
        result(PAK_PAGE_NOPLAYERS, "THE PLAYER COULD NOT BE CREATED");
        return status;
    }
    return MOTECH_OK;
}

/**
 * Opens the picker through the import seam and loads the picked Controller Pak into the slot.
 * @param next Receives the page to show.
 * @return MOTECH_OK for every outcome the pages show: players found, a cancel, an unrecognized file or no players.
 */
static int pak_import(PakPage *next)
{
    char label[PAK_NAME_BYTES * 4] = "";
    if (!import_fn) {
        fprintf(stderr, "pak page: Import Player used before the import seam was set\n");
        abort();
    }
    const int slot = state.slot;
    int status = import_fn(slot, label, sizeof label);
    if (status >= 0 && label[0] == 0) {
        *next = PAK_PAGE_NOPLAYERS; /* the picker was cancelled */
        return MOTECH_OK;
    }
    if (status >= 0)
        status = Pak_Load(slot);
    if (status < 0) {
        result(PAK_PAGE_NOPLAYERS, "ERROR UNRECOGNIZED");
        *next = PAK_PAGE_RESULT;
    } else if (state.players == 0) {
        result(PAK_PAGE_NOPLAYERS, "NO PLAYERS FOUND");
        *next = PAK_PAGE_RESULT;
    } else {
        *next = PAK_PAGE_PROFILES;
    }
    return MOTECH_OK;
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
    state.focus = id;
    if (id >= PAK_ID_SLOT && id < PAK_ID_SLOT + PAK_SLOTS) {
        status = Pak_Load(id - PAK_ID_SLOT);
        if (status == MOTECH_ERR_NOT_FOUND) {
            next = PAK_PAGE_NOPLAYERS;
            status = MOTECH_OK;
        } else if (status < 0) {
            result(PAK_PAGE_SLOTS, "THE CONTROLLER PAK COULD NOT BE READ");
            next = PAK_PAGE_RESULT;
        } else {
            next = state.players == 0 ? PAK_PAGE_NOPLAYERS : PAK_PAGE_PROFILES;
        }
    } else if (id >= PAK_ID_PROFILE && id < PAK_ID_PROFILE + PAK_PROFILES) {
        state.profile = id - PAK_ID_PROFILE;
        if (!state.profile_ok) {
            result(PAK_PAGE_PROFILES, "THIS CARD HAS NO READABLE PLAYER NOTE");
            next = PAK_PAGE_RESULT;
            status = MOTECH_ERR_NOT_FOUND;
        } else {
            memset(state.name, ' ', PAK_NAME_CHARS);
            state.name[PAK_NAME_CHARS] = 0;
            memcpy(state.name, state.profile_names[state.profile], strlen(state.profile_names[state.profile]));
            state.cursor = 0;
            next = PAK_PAGE_NAME;
        }
    } else if (id >= PAK_ID_NOTE && id < PAK_ID_NOTE + PAK_NOTES) {
        if (state.notes[id - PAK_ID_NOTE].used) {
            state.note = id - PAK_ID_NOTE;
            next = PAK_PAGE_NOTE;
        }
    } else {
        switch (id) {
        case PAK_ID_BACK:
            return Pak_Back();
        case PAK_ID_DEXDRIVE:
            next = PAK_PAGE_DEXDRIVE;
            break;
        case PAK_ID_NOTES:
            next = PAK_PAGE_NOTES;
            break;
        case PAK_ID_NAME_LETTER:
            Pak_NameStep(state.name, state.cursor, delta == 0 ? 1 : delta);
            break;
        case PAK_ID_NAME_FIELD:
        case PAK_ID_NAME_NEXT:
            state.cursor = (state.cursor + 1) % PAK_NAME_CHARS;
            break;
        case PAK_ID_NAME_DELETE:
            state.name[state.cursor] = ' ';
            break;
        case PAK_ID_NAME_OK:
            status = name_save();
            next = status < 0 ? PAK_PAGE_RESULT : PAK_PAGE_PROFILES;
            break;
        case PAK_ID_NOTE_ERASE:
            next = PAK_PAGE_ERASE;
            break;
        case PAK_ID_YES:
            status = note_erase();
            next = PAK_PAGE_RESULT;
            break;
        case PAK_ID_NO:
            next = PAK_PAGE_NOTE;
            break;
        case PAK_ID_DEX_SAVE:
            status = dex_save();
            next = PAK_PAGE_RESULT;
            break;
        case PAK_ID_DEX_LOAD:
            status = dex_load();
            next = PAK_PAGE_RESULT;
            break;
        case PAK_ID_OK:
            next = state.return_page;
            break;
        case PAK_ID_CREATE:
            status = player_create();
            next = status < 0 ? PAK_PAGE_RESULT : PAK_PAGE_PROFILES;
            break;
        case PAK_ID_IMPORT:
            status = pak_import(&next);
            break;
        default:
            return MOTECH_ERR_NOT_FOUND;
        }
    }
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
    name_entry_set_active(1u << state.slot);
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
 * Takes the back action of the page now up.
 * @return MOTECH_OK.
 */
int Pak_Back(void)
{
    switch (state.page) {
    case PAK_PAGE_SLOTS: {
        const int owner = UI_ScreenTop(UI_LAYER_NOTICE) == PAK_OWNER_DIALOG ? PAK_OWNER_DIALOG : PAK_OWNER_PAGES;
        const int status = UI_ScreenClose(owner);
        Pak_Begin();
        state.finished = true;
        return status;
    }
    case PAK_PAGE_PROFILES:
        return show(PAK_PAGE_SLOTS);
    case PAK_PAGE_NAME:
        return show(PAK_PAGE_PROFILES);
    case PAK_PAGE_NOTES:
        return show(PAK_PAGE_PROFILES);
    case PAK_PAGE_NOTE:
        return show(PAK_PAGE_NOTES);
    case PAK_PAGE_ERASE:
        return show(PAK_PAGE_NOTE);
    case PAK_PAGE_DEXDRIVE:
        return show(PAK_PAGE_PROFILES);
    case PAK_PAGE_NOPLAYERS:
        return show(PAK_PAGE_SLOTS);
    case PAK_PAGE_RESULT:
        return show(state.return_page);
    default:
        return MOTECH_ERR_INVALID;
    }
}
