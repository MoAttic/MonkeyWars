/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The players of a Controller Pak, read and written only through IN_PakRead and IN_PakWrite.
 *
 * The cartridge keeps four players in one note of the pak and knows only the first such note. A pak that several people share
 * holds more: each further note of the same name carries four more, told apart by its extension B, C and D. The first note stays
 * as the cartridge writes it, so the pak still works there. A player is named by its place, four to a note.
 */
#ifndef PAK_CARD_H
#define PAK_CARD_H

#include <stdbool.h>
#include <stdint.h>

#include "input/in_cpak.h"
#include "input/in_pakfmt.h"
#include "qcommon/com_pakname.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Counts of the card. */
enum {
    PAK_NOTE_PLAYERS = IN_PAKFMT_PROFILES, /* the players of one note */
    PAK_PLAYER_NOTES = 4,                  /* the player notes of one pak */
    PAK_PLAYERS = PAK_NOTE_PLAYERS * PAK_PLAYER_NOTES,
    PAK_PLAYER_NOTE_PAGES = 7,
    PAK_NOTES = IN_CPAK_NOTES,
    PAK_NAME_SHOWN = 20, /* the letters of a pak's file name that a page shows */
    PAK_SHOWN_TEXT = PAK_NAME_SHOWN * (int)COM_UTF8_MOST + 1
};

/**
 * Where a profile record holds its identity, two bytes each, high byte first: bytes the cartridge leaves unused. A new player gets
 * a number of its own, which a rename keeps and which no later player of the same place shares. Zero is a player with none yet.
 */
enum { PAK_IDENTITY_HIGH = 0x92, PAK_IDENTITY_LOW = 0x18E };

/** A clock in nanoseconds, which the identity of a new player is made from. */
typedef uint64_t (*PakClockFn)(void);

/**
 * Sets the clock of the identities. A test that compares the bytes of a pak gives one that stands still. Identities of one run
 * differ under any clock.
 * @param clock The clock, or nullptr for the time of day.
 */
void Pak_SetClock(PakClockFn clock);

/** The slot of the one Controller Pak that every player of the machine shares. */
enum { PAK_SHARED_SLOT = 0 };

/** What can be done with the pak of a player. */
typedef enum PakCondition {
    PAK_UNPLUGGED = 0, /* the player has no pak */
    PAK_USABLE,
    PAK_DAMAGED /* a file that is no pak, or one that cannot be read */
} PakCondition;

/** The players of a pak. */
typedef struct PakPlayers {
    PakCondition condition;
    int count; /* the places with a player */
    bool room; /* one more player fits */
    char name[PAK_PLAYERS][COM_PAKNAME_TEXT]; /* in UTF-8, empty for a free place */
} PakPlayers;

/**
 * Writes the name of a pak as a page shows it: its file name in capitals with no folder and no ending. Its letters outside ASCII
 * stay as they are. A name of more than PAK_NAME_SHOWN letters is cut and ends in three dots.
 * @param path The path of the pak.
 * @param out Receives the name in UTF-8 and an end mark.
 */
void Pak_ShownName(const char *path, char out[PAK_SHOWN_TEXT]);

/**
 * Reads a whole card through IN_PakRead.
 * @param player Zero based player whose pak it is.
 * @param image Receives IN_CPAK_BYTES bytes.
 * @return MOTECH_OK, or the status of the first refused read.
 */
int Pak_CardRead(int player, uint8_t image[IN_CPAK_BYTES]);

/**
 * Writes a whole card through IN_PakWrite and saves it.
 * @param player Zero based player whose pak it is.
 * @param image IN_CPAK_BYTES bytes. Only the blocks that differ are written.
 * @return MOTECH_OK once every block reads back equal and IN_PakFlush saved the file, MOTECH_ERR_IO when a block did not.
 */
int Pak_CardWrite(int player, const uint8_t image[IN_CPAK_BYTES]);

/**
 * Finds a note that holds players.
 * @param image IN_CPAK_BYTES bytes.
 * @param which 0 for the one the cartridge knows, then the further ones.
 * @return The note number, MOTECH_ERR_NOT_FOUND when the card has none, or MOTECH_ERR_INVALID for a bad argument.
 */
int Pak_PlayersFind(const uint8_t image[IN_CPAK_BYTES], int which);

/**
 * Reads the player packet of a note in host order.
 * @param image The card image.
 * @param note Note number.
 * @param packet Receives IN_PAKFMT_PLAYER_BYTES bytes.
 * @return MOTECH_OK, MOTECH_ERR_CONTRACT for a damaged chain, a short note or a checksum that does not fit.
 */
int Pak_PlayersRead(const uint8_t image[IN_CPAK_BYTES], int note, uint8_t packet[IN_PAKFMT_PLAYER_BYTES]);

/**
 * Writes the player packet of a note in card order and seals the checksum.
 * @param image The card image, changed in place.
 * @param note Note number.
 * @param packet IN_PAKFMT_PLAYER_BYTES bytes in host order. It is encoded in place.
 * @return MOTECH_OK, or MOTECH_ERR_CONTRACT for a damaged chain or a short note.
 */
int Pak_PlayersWrite(uint8_t image[IN_CPAK_BYTES], int note, uint8_t packet[IN_PAKFMT_PLAYER_BYTES]);

/**
 * Lists the players of the pak of a player. A note that cannot be read holds none, as the cartridge has it.
 * @param player Zero based player whose pak it is.
 * @param out Receives them.
 */
void Pak_PlayersList(int player, PakPlayers *out);

/**
 * Lists the players of a card image that is a usable pak.
 * @param image IN_CPAK_BYTES bytes.
 * @param out Receives them.
 */
void Pak_ImagePlayers(const uint8_t image[IN_CPAK_BYTES], PakPlayers *out);

/**
 * Counts the notes a card image holds, of any game.
 * @param image IN_CPAK_BYTES bytes.
 * @return From 0 to PAK_NOTES.
 */
int Pak_NotesUsed(const uint8_t image[IN_CPAK_BYTES]);

/**
 * Reads the record of a player of a pak.
 * @param player Zero based player whose pak it is.
 * @param place The place of the player on the pak.
 * @param record Receives IN_PAKFMT_PROFILE_BYTES bytes in host order.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a bad argument, MOTECH_ERR_NOT_FOUND for no pak or no player there, or the error of
 *         the card.
 */
int Pak_PlayerRead(int player, int place, uint8_t record[IN_PAKFMT_PROFILE_BYTES]);

/**
 * Reads a player to seat it. One with no identity, such as one of the cartridge, is given one and the pak is saved.
 * @param player Zero based player whose pak it is.
 * @param place The place of the player on the pak.
 * @param record Receives IN_PAKFMT_PROFILE_BYTES bytes in host order.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a bad argument, MOTECH_ERR_NOT_FOUND for no pak or no player there, or the error of
 *         the card.
 */
int Pak_PlayerIdentify(int player, int place, uint8_t record[IN_PAKFMT_PROFILE_BYTES]);

/**
 * Makes a new player in the first free place of a pak and saves the pak. No other player of the pak changes.
 * @param player Zero based player whose pak it is.
 * @param name The name, which Com_PakNameEncode takes.
 * @param place Receives the place of the new player.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a bad argument, the refusal of Com_PakNameEncode, MOTECH_ERR_IO for a pak with no
 *         room, or the error of the card.
 */
int Pak_PlayerCreate(int player, MoTechUtf8 name, int *place);

/**
 * Writes a player back to the place of the pak it was loaded from and saves the pak.
 * @param player Zero based player whose pak it is.
 * @param place The place of the player on the pak.
 * @param record IN_PAKFMT_PROFILE_BYTES bytes in host order.
 * @return MOTECH_OK once the card file holds the record, MOTECH_ERR_INVALID for a bad argument, MOTECH_ERR_NOT_FOUND for no
 *         pak or no players on it, MOTECH_ERR_CONTRACT for a damaged note or another player in that place, which is never
 *         overwritten, or the error of the write.
 */
int Pak_PlayerSave(int player, int place, const uint8_t record[IN_PAKFMT_PROFILE_BYTES]);

/**
 * Gives a player of a pak another name and saves the pak. The unlocks, the counts and the card number stay as they are, and so does
 * every other player.
 * @param player Zero based player whose pak it is.
 * @param place The place of the player on the pak.
 * @param name The new name, which Com_PakNameEncode takes.
 * @return MOTECH_OK once the card file holds the name, MOTECH_ERR_INVALID for a bad argument, the refusal of Com_PakNameEncode,
 *         MOTECH_ERR_NOT_FOUND for no pak or no player there, MOTECH_ERR_CONTRACT for a damaged note, or the error of the write.
 */
int Pak_PlayerRename(int player, int place, MoTechUtf8 name);

/**
 * Takes a player off a pak and saves the pak. The place is free again and no other player changes.
 * @param player Zero based player whose pak it is.
 * @param place The place of the player on the pak.
 * @return MOTECH_OK once the card file holds the free place, MOTECH_ERR_INVALID for a bad argument, MOTECH_ERR_NOT_FOUND for no pak
 *         or no player there, MOTECH_ERR_CONTRACT for a damaged note, or the error of the write.
 */
int Pak_PlayerDelete(int player, int place);

#ifdef __cplusplus
}
#endif

#endif
