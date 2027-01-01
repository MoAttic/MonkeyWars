/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The players of a Controller Pak. See pak_card.h.
 */
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L /* NOLINT(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp) */
#endif
#include "ui/screens/pak_card.h"

#include <string.h>
#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <time.h>
#endif

#include "input/in_pak.h"
#include "motech/status.h"

enum {
    NOTE_TABLE = 0x300,
    INDEX_TABLE = 0x100,
    NOTE_COMPANY = 4,
    NOTE_FIRST_PAGE = 6,
    NOTE_EXTENSION = 0x0C,
    NOTE_NAME = 0x10,
    FONT_A = 0x1A, /* the letter A in the font of the console */
    PROFILE_BYTES = IN_PAKFMT_PROFILE_BYTES,
    PROFILE_CARD_NUMBER = 8, /* the card a player belongs to, as the packet names it */
    PACKET_CARD_NUMBER = IN_PAKFMT_PLAYER_CRC_BYTES,
    CARD_NUMBER_BYTES = 4
};

static const uint8_t players_title[9] = {0x2B, 0x1A, 0x20, 0x1E, 0x0F, 0x30, 0x1A, 0x2B, 0x2C};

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
 * Writes a big endian halfword.
 * @param bytes Receives two bytes.
 * @param value The value.
 */
static void put_be16(uint8_t *bytes, unsigned value)
{
    bytes[0] = (uint8_t)(value >> 8u);
    bytes[1] = (uint8_t)value;
}

void Pak_ShownName(const char *path, char out[PAK_SHOWN_TEXT])
{
    const char *leaf = path;
    for (const char *at = path; *at; ++at)
        if (*at == '/' || *at == '\\')
            leaf = at + 1;
    const char *dot = strrchr(leaf, '.');
    const size_t length = dot && dot != leaf ? (size_t)(dot - leaf) : strlen(leaf);
    static constexpr char MORE[] = "...";
    size_t shown = 0, kept = 0; /* the bytes that fit, and those that leave room for the dots */
    for (size_t letter = 0, at = 0; letter < PAK_NAME_SHOWN && at < length; ++letter) {
        (void)Com_LetterNext(leaf, length, &at);
        if (at >= PAK_SHOWN_TEXT)
            break;
        shown = at;
        if (letter < PAK_NAME_SHOWN + 1 - sizeof MORE && at + sizeof MORE <= PAK_SHOWN_TEXT)
            kept = at;
    }
    memcpy(out, leaf, shown);
    out[shown] = '\0';
    if (shown < length)
        memcpy(out + kept, MORE, sizeof MORE);
    Com_Utf8Caption(out);
    for (char *at = out; *at != '\0'; ++at)
        if (*at == '-' || *at == '_')
            *at = ' '; /* the words of a file name stand apart */
}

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
 * Writes one block of a card when it differs, and reads it back.
 * @param player Zero based player.
 * @param block The block.
 * @param want IN_PAK_BLOCK_BYTES bytes.
 * @return MOTECH_OK, MOTECH_ERR_IO for a block that did not take the bytes, or the refusal of the card.
 */
static int block_write(int player, uint32_t block, const uint8_t *want)
{
    uint8_t now[IN_PAK_BLOCK_BYTES];
    int status = IN_PakRead(player, block, now);
    if (status < 0 || memcmp(now, want, sizeof now) == 0)
        return status;
    status = IN_PakWrite(player, block, want);
    if (status >= 0)
        status = IN_PakRead(player, block, now);
    if (status < 0)
        return status;
    return memcmp(now, want, sizeof now) == 0 ? MOTECH_OK : MOTECH_ERR_IO;
}

int Pak_CardWrite(int player, const uint8_t image[IN_CPAK_BYTES])
{
    if (!image)
        return MOTECH_ERR_INVALID;
    for (uint32_t block = 0; block < IN_PAK_BLOCKS; ++block) {
        const int status = block_write(player, block, image + (size_t)block * IN_PAK_BLOCK_BYTES);
        if (status < 0)
            return status;
    }
    return IN_PakFlush(1);
}

/**
 * Gives the record of a note.
 * @param image The card image.
 * @param note Note number.
 * @return Its record.
 */
static const uint8_t *note_record(const uint8_t image[IN_CPAK_BYTES], int note)
{
    return image + NOTE_TABLE + (size_t)note * IN_CPAK_NOTE_BYTES;
}

/**
 * Tests whether a note slot of the card holds a note.
 * @param image The card image.
 * @param note Note number.
 * @return True for a note with a name and a first page on the data pages.
 */
static bool note_used(const uint8_t image[IN_CPAK_BYTES], int note)
{
    const uint8_t *record = note_record(image, note);
    const unsigned first = be16(record + NOTE_FIRST_PAGE);
    bool named = false;
    for (int i = 0; i < NOTE_COMPANY + 2; ++i)
        named = named || record[i] != 0;
    return named && first >= IN_CPAK_FIRST_DATA_PAGE && first < IN_CPAK_PAGES;
}

/**
 * Tells which of the player notes a note is.
 * @param record Its record, which has the name of a player note.
 * @return 0 for the one of the cartridge, whatever its extension, and 1 to 3 for B, C and D.
 */
static int note_which(const uint8_t *record)
{
    const int letter = (int)record[NOTE_EXTENSION] - FONT_A;
    return letter > 0 && letter < PAK_PLAYER_NOTES ? letter : 0;
}

int Pak_PlayersFind(const uint8_t image[IN_CPAK_BYTES], int which)
{
    if (!image || which < 0 || which >= PAK_PLAYER_NOTES)
        return MOTECH_ERR_INVALID;
    for (int n = 0; n < PAK_NOTES; ++n) {
        const uint8_t *record = note_record(image, n);
        const bool players = note_used(image, n) && memcmp(record + NOTE_NAME, players_title, sizeof players_title) == 0;
        if (players && note_which(record) == which)
            return n;
    }
    return MOTECH_ERR_NOT_FOUND;
}

/**
 * Walks the pages of a note from its first one and gives each stretch of a packet its page.
 * @param image The card image.
 * @param note Note number.
 * @param offsets Receives the byte offset in the image of each page of the packet.
 * @return MOTECH_OK, or MOTECH_ERR_CONTRACT for a damaged chain or a note shorter than the packet.
 */
static int packet_pages(const uint8_t image[IN_CPAK_BYTES], int note, size_t offsets[PAK_PLAYER_NOTE_PAGES])
{
    unsigned page = be16(note_record(image, note) + NOTE_FIRST_PAGE);
    for (int i = 0; i < PAK_PLAYER_NOTE_PAGES; ++i) {
        if (page < IN_CPAK_FIRST_DATA_PAGE || page >= IN_CPAK_PAGES)
            return MOTECH_ERR_CONTRACT;
        offsets[i] = (size_t)page * IN_CPAK_PAGE;
        page = be16(image + INDEX_TABLE + (size_t)page * 2u);
    }
    return MOTECH_OK;
}

/**
 * Gives the bytes of a packet that stand on one of its pages.
 * @param index The page, from 0.
 * @return The count.
 */
static size_t packet_share(int index)
{
    const size_t left = IN_PAKFMT_PLAYER_BYTES - (size_t)index * IN_CPAK_PAGE;
    return left < IN_CPAK_PAGE ? left : IN_CPAK_PAGE;
}

static_assert((IN_PAKFMT_PLAYER_BYTES + IN_CPAK_PAGE - 1u) / IN_CPAK_PAGE == PAK_PLAYER_NOTE_PAGES,
              "a player note is as long as its packet");

/**
 * Tells whether a number names a note of the card.
 * @param note The number.
 * @return True for a note number.
 */
static bool note_number(int note)
{
    return note >= 0 && note < PAK_NOTES;
}

int Pak_PlayersRead(const uint8_t image[IN_CPAK_BYTES], int note, uint8_t packet[IN_PAKFMT_PLAYER_BYTES])
{
    size_t offsets[PAK_PLAYER_NOTE_PAGES];
    if (!image || !packet || !note_number(note))
        return MOTECH_ERR_INVALID;
    const int status = packet_pages(image, note, offsets);
    if (status < 0)
        return status;
    for (int i = 0; i < PAK_PLAYER_NOTE_PAGES; ++i)
        memcpy(packet + (size_t)i * IN_CPAK_PAGE, image + offsets[i], packet_share(i));
    return in_pakfmt_players_decode(packet) == IN_PAKFMT_CART ? MOTECH_OK : MOTECH_ERR_CONTRACT;
}

int Pak_PlayersWrite(uint8_t image[IN_CPAK_BYTES], int note, uint8_t packet[IN_PAKFMT_PLAYER_BYTES])
{
    size_t offsets[PAK_PLAYER_NOTE_PAGES];
    if (!image || !packet || !note_number(note))
        return MOTECH_ERR_INVALID;
    in_pakfmt_players_encode(packet);
    const int status = packet_pages(image, note, offsets);
    if (status < 0)
        return status;
    for (int i = 0; i < PAK_PLAYER_NOTE_PAGES; ++i)
        memcpy(image + offsets[i], packet + (size_t)i * IN_CPAK_PAGE, packet_share(i));
    return MOTECH_OK;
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
 * Makes an empty player note on a card image.
 * @param image The card image, changed in place.
 * @param which Which of the player notes it is.
 * @return The note, or MOTECH_ERR_IO for a card with no room.
 */
static int note_make(uint8_t image[IN_CPAK_BYTES], int which)
{
    unsigned pages[PAK_PLAYER_NOTE_PAGES];
    const int note = room_find(image, pages);
    if (note < 0)
        return note;
    for (unsigned i = 0; i < PAK_PLAYER_NOTE_PAGES; ++i)
        put_be16(image + INDEX_TABLE + (size_t)pages[i] * 2u, i + 1 < PAK_PLAYER_NOTE_PAGES ? pages[i + 1] : IN_CPAK_INDEX_END);
    uint8_t *record = image + NOTE_TABLE + (size_t)note * IN_CPAK_NOTE_BYTES;
    memset(record, 0, IN_CPAK_NOTE_BYTES);
    memcpy(record, "NRWE51", NOTE_COMPANY + 2);
    put_be16(record + NOTE_FIRST_PAGE, pages[0]);
    if (which > 0)
        record[NOTE_EXTENSION] = (uint8_t)(FONT_A + which);
    memcpy(record + NOTE_NAME, players_title, sizeof players_title);
    IN_CpakIndexSeal(image);
    return note;
}

/**
 * Reads the names of the players of a packet.
 * @param packet The packet in host order.
 * @param names Receives the names of one note.
 * @return True when every name can be shown.
 */
static bool names_read(const uint8_t *packet, char names[PAK_NOTE_PLAYERS][COM_PAKNAME_TEXT])
{
    bool ok = true;
    for (int i = 0; i < PAK_NOTE_PLAYERS; ++i)
        ok = Com_PakNameDecode(packet + (size_t)i * PROFILE_BYTES, names[i]) == MOTECH_OK && ok;
    return ok;
}

/**
 * Reads the players of a note, or gives four free places for a note that cannot be read, as the cartridge treats it.
 * @param image The card image.
 * @param note Note number.
 * @param packet Receives the packet in host order.
 * @param names Receives its names.
 */
static void note_open(const uint8_t image[IN_CPAK_BYTES], int note, uint8_t packet[IN_PAKFMT_PLAYER_BYTES],
                      char names[PAK_NOTE_PLAYERS][COM_PAKNAME_TEXT])
{
    if (Pak_PlayersRead(image, note, packet) == MOTECH_OK && names_read(packet, names))
        return;
    memset(packet, 0, IN_PAKFMT_PLAYER_BYTES);
    for (int i = 0; i < PAK_NOTE_PLAYERS; ++i) {
        in_pakfmt_profile_blank(packet + (size_t)i * PROFILE_BYTES);
        memset(names[i], 0, COM_PAKNAME_TEXT);
    }
}

void Pak_PlayersList(int player, PakPlayers *out)
{
    static uint8_t image[IN_CPAK_BYTES];
    *out = (PakPlayers){.condition = PAK_UNPLUGGED};
    const IN_PakHealth health = IN_PakCheck(player);
    if (health == IN_PAK_ABSENT)
        return;
    if (health != IN_PAK_READY || Pak_CardRead(player, image) < 0) {
        out->condition = PAK_DAMAGED;
        return;
    }
    Pak_ImagePlayers(image, out);
}

int Pak_NotesUsed(const uint8_t image[IN_CPAK_BYTES])
{
    int used = 0;
    for (int note = 0; note < PAK_NOTES; ++note)
        used += note_used(image, note);
    return used;
}

void Pak_ImagePlayers(const uint8_t image[IN_CPAK_BYTES], PakPlayers *out)
{
    uint8_t packet[IN_PAKFMT_PLAYER_BYTES];
    unsigned pages[PAK_PLAYER_NOTE_PAGES];
    bool missing = false; /* one of the player notes is still to be made */
    *out = (PakPlayers){.condition = PAK_USABLE};
    for (int which = 0; which < PAK_PLAYER_NOTES; ++which) {
        const int note = Pak_PlayersFind(image, which);
        if (note < 0) {
            missing = true;
            continue;
        }
        char(*names)[COM_PAKNAME_TEXT] = &out->name[(size_t)which * PAK_NOTE_PLAYERS];
        note_open(image, note, packet, names);
        for (int i = 0; i < PAK_NOTE_PLAYERS; ++i) {
            out->count += names[i][0] != 0;
            out->room = out->room || names[i][0] == 0;
        }
    }
    if (!out->room && missing)
        out->room = room_find(image, pages) >= 0;
}

/**
 * Tells whether a number names a place of a pak.
 * @param place The number.
 * @return True for a place.
 */
static bool place_number(int place)
{
    return place >= 0 && place < PAK_PLAYERS;
}

/**
 * Reads the packet a place stands in.
 * @param player Zero based player whose pak it is.
 * @param place The place.
 * @param image Receives the card.
 * @param packet Receives the packet in host order.
 * @return The note, MOTECH_ERR_NOT_FOUND for no pak or no such note, or the error of the card.
 */
static int place_open(int player, int place, uint8_t image[IN_CPAK_BYTES], uint8_t packet[IN_PAKFMT_PLAYER_BYTES])
{
    int status = Pak_CardRead(player, image);
    if (status < 0)
        return status;
    const int note = Pak_PlayersFind(image, place / PAK_NOTE_PLAYERS);
    if (note < 0)
        return note;
    status = Pak_PlayersRead(image, note, packet);
    return status < 0 ? status : note;
}

int Pak_PlayerRead(int player, int place, uint8_t record[IN_PAKFMT_PROFILE_BYTES])
{
    static uint8_t image[IN_CPAK_BYTES];
    uint8_t packet[IN_PAKFMT_PLAYER_BYTES];
    if (!record || !place_number(place))
        return MOTECH_ERR_INVALID;
    const int note = place_open(player, place, image, packet);
    if (note < 0)
        return note;
    const uint8_t *held = packet + (size_t)(place % PAK_NOTE_PLAYERS) * PROFILE_BYTES;
    if (held[0] == 0)
        return MOTECH_ERR_NOT_FOUND;
    memcpy(record, held, PROFILE_BYTES);
    return MOTECH_OK;
}

/**
 * Finds the first free place of a card, in a note made for it when every note there is stands full.
 * @param image The card image, changed in place.
 * @param packet Receives the packet of its note in host order.
 * @param note Receives its note.
 * @return The place, or MOTECH_ERR_IO for a card with no room.
 */
static int place_free(uint8_t image[IN_CPAK_BYTES], uint8_t packet[IN_PAKFMT_PLAYER_BYTES], int *note)
{
    char names[PAK_NOTE_PLAYERS][COM_PAKNAME_TEXT];
    for (int which = 0; which < PAK_PLAYER_NOTES; ++which) {
        *note = Pak_PlayersFind(image, which);
        if (*note < 0)
            *note = note_make(image, which);
        if (*note < 0)
            continue; /* no room for this one, but a later note may stand on the card */
        note_open(image, *note, packet, names);
        for (int i = 0; i < PAK_NOTE_PLAYERS; ++i)
            if (names[i][0] == 0)
                return which * PAK_NOTE_PLAYERS + i;
    }
    return MOTECH_ERR_IO;
}

/**
 * Tells whether a record has an identity.
 * @param record The profile record.
 * @return False for a record that was never given one.
 */
static bool identified(const uint8_t *record)
{
    return (record[PAK_IDENTITY_HIGH] | record[PAK_IDENTITY_HIGH + 1] | record[PAK_IDENTITY_LOW] | record[PAK_IDENTITY_LOW + 1]) != 0;
}

/**
 * Reads the time of day.
 * @return Nanoseconds since 1970.
 */
static uint64_t time_of_day(void)
{
#if defined(_WIN32)
    FILETIME now;
    GetSystemTimeAsFileTime(&now); /* counts of 100 ns since 1601 */
    const uint64_t counts = ((uint64_t)now.dwHighDateTime << 32u) | now.dwLowDateTime;
    return (counts - 116444736000000000ULL) * 100u;
#else
    struct timespec now = {0};
    (void)clock_gettime(CLOCK_REALTIME, &now);
    return (uint64_t)now.tv_sec * 1000000000u + (uint64_t)now.tv_nsec;
#endif
}

static PakClockFn identity_clock = time_of_day;

void Pak_SetClock(PakClockFn clock)
{
    identity_clock = clock != nullptr ? clock : time_of_day;
}

/**
 * Gives a record an identity of its own: the clock and a count of this run, spread over 32 bits. It is never zero.
 * @param record The profile record, changed in place.
 */
static void identity_give(uint8_t *record)
{
    static uint64_t given;
    uint64_t mix = identity_clock() + ++given * 0x9E3779B97F4A7C15u;
    mix = (mix ^ (mix >> 30u)) * 0xBF58476D1CE4E5B9u;
    mix = (mix ^ (mix >> 27u)) * 0x94D049BB133111EBu;
    const uint32_t identity = (uint32_t)(mix ^ (mix >> 31u)) | 1u;
    put_be16(record + PAK_IDENTITY_HIGH, identity >> 16u);
    put_be16(record + PAK_IDENTITY_LOW, identity & 0xFFFFu);
}

int Pak_PlayerCreate(int player, MoTechUtf8 name, int *place)
{
    static uint8_t image[IN_CPAK_BYTES];
    uint8_t packet[IN_PAKFMT_PLAYER_BYTES];
    uint8_t bytes[COM_PAKNAME_BYTES];
    int note = 0;
    int status = place ? Com_PakNameEncode(name, bytes) : MOTECH_ERR_INVALID;
    if (status >= 0)
        status = Pak_CardRead(player, image);
    if (status < 0)
        return status;
    const int free = place_free(image, packet, &note);
    if (free < 0)
        return free;
    uint8_t *record = packet + (size_t)(free % PAK_NOTE_PLAYERS) * PROFILE_BYTES;
    in_pakfmt_profile_blank(record);
    memcpy(record + PROFILE_CARD_NUMBER, packet + PACKET_CARD_NUMBER, CARD_NUMBER_BYTES);
    memcpy(record, bytes, sizeof bytes);
    identity_give(record);
    status = Pak_PlayersWrite(image, note, packet);
    if (status >= 0)
        status = Pak_CardWrite(player, image);
    if (status >= 0)
        *place = free;
    return status;
}

int Pak_PlayerSave(int player, int place, const uint8_t record[IN_PAKFMT_PROFILE_BYTES])
{
    static uint8_t image[IN_CPAK_BYTES];
    uint8_t packet[IN_PAKFMT_PLAYER_BYTES];
    const bool player_ok = player >= 0 && player < IN_PAK_SLOTS;
    if (!record || !player_ok || !place_number(place))
        return MOTECH_ERR_INVALID;
    const int note = place_open(player, place, image, packet);
    if (note < 0)
        return note;
    /* The player keeps the number of the card it came from, its name and its identity. A place that differs in one of these holds
     * another player. */
    uint8_t *held = packet + (size_t)(place % PAK_NOTE_PLAYERS) * PROFILE_BYTES;
    const bool same_card = memcmp(record + PROFILE_CARD_NUMBER, packet + PACKET_CARD_NUMBER, CARD_NUMBER_BYTES) == 0;
    const bool same_name = memcmp(record, held, COM_PAKNAME_BYTES) == 0;
    const bool same_high = memcmp(record + PAK_IDENTITY_HIGH, held + PAK_IDENTITY_HIGH, 2) == 0;
    const bool same_low = memcmp(record + PAK_IDENTITY_LOW, held + PAK_IDENTITY_LOW, 2) == 0;
    const bool same_identity = same_high && same_low;
    if (!same_card || !same_name || !same_identity)
        return MOTECH_ERR_CONTRACT;
    memcpy(held, record, PROFILE_BYTES);
    const int status = Pak_PlayersWrite(image, note, packet);
    return status < 0 ? status : Pak_CardWrite(player, image);
}

/**
 * Opens the record of a player who is on a pak.
 * @param player Zero based player whose pak it is.
 * @param place The place of the player on the pak.
 * @param image Receives the card.
 * @param packet Receives the packet of its note in host order.
 * @return The note, MOTECH_ERR_INVALID for a bad argument, MOTECH_ERR_NOT_FOUND for no pak or no player there, or the error of the
 *         card.
 */
static int held_open(int player, int place, uint8_t image[IN_CPAK_BYTES], uint8_t packet[IN_PAKFMT_PLAYER_BYTES])
{
    if (player < 0 || player >= IN_PAK_SLOTS || !place_number(place))
        return MOTECH_ERR_INVALID;
    const int note = place_open(player, place, image, packet);
    if (note < 0)
        return note;
    return packet[(size_t)(place % PAK_NOTE_PLAYERS) * PROFILE_BYTES] != 0 ? note : MOTECH_ERR_NOT_FOUND;
}

/**
 * Seals a changed packet into its card and saves the card.
 * @param player Zero based player whose pak it is.
 * @param image The card, changed in place.
 * @param note The note of the packet.
 * @param packet The packet in host order. It is encoded in place.
 * @return MOTECH_OK once the card file holds the packet, or the error of the card.
 */
static int packet_save(int player, uint8_t image[IN_CPAK_BYTES], int note, uint8_t packet[IN_PAKFMT_PLAYER_BYTES])
{
    const int status = Pak_PlayersWrite(image, note, packet);
    return status < 0 ? status : Pak_CardWrite(player, image);
}

int Pak_PlayerIdentify(int player, int place, uint8_t record[IN_PAKFMT_PROFILE_BYTES])
{
    static uint8_t image[IN_CPAK_BYTES];
    uint8_t packet[IN_PAKFMT_PLAYER_BYTES];
    if (!record)
        return MOTECH_ERR_INVALID;
    const int note = held_open(player, place, image, packet);
    if (note < 0)
        return note;
    uint8_t *held = packet + (size_t)(place % PAK_NOTE_PLAYERS) * PROFILE_BYTES;
    const bool known = identified(held);
    if (!known)
        identity_give(held);
    memcpy(record, held, PROFILE_BYTES); /* before the save, which encodes the packet in place */
    return known ? MOTECH_OK : packet_save(player, image, note, packet);
}

int Pak_PlayerRename(int player, int place, MoTechUtf8 name)
{
    static uint8_t image[IN_CPAK_BYTES];
    uint8_t packet[IN_PAKFMT_PLAYER_BYTES];
    uint8_t bytes[COM_PAKNAME_BYTES];
    const int encoded = Com_PakNameEncode(name, bytes);
    if (encoded < 0)
        return encoded;
    const int note = held_open(player, place, image, packet);
    if (note < 0)
        return note;
    memcpy(packet + (size_t)(place % PAK_NOTE_PLAYERS) * PROFILE_BYTES, bytes, sizeof bytes);
    return packet_save(player, image, note, packet);
}

int Pak_PlayerDelete(int player, int place)
{
    static uint8_t image[IN_CPAK_BYTES];
    uint8_t packet[IN_PAKFMT_PLAYER_BYTES];
    const int note = held_open(player, place, image, packet);
    if (note < 0)
        return note;
    in_pakfmt_profile_blank(packet + (size_t)(place % PAK_NOTE_PLAYERS) * PROFILE_BYTES);
    return packet_save(player, image, note, packet);
}
