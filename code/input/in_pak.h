/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Controller Pak card store: 32 KiB card files held in memory and saved whole.
 *
 * A player has a card when the cvar in_pak<n> (n counts the players from 1) names a file. Players who name one file share
 * one card in memory, so what one of them writes the others read at once and no save takes back another. A slot that reads
 * IN_PAK_UNPLUGGED has no card on purpose: nothing is read or written for its player. A file that does not exist is a new
 * card, formatted and written at once. An existing file must be a whole 32 KiB image or a whole DexDrive container.
 * A folder and any other trouble leave the slot without a card, with the reason on the host log and the path untouched.
 */
#ifndef IN_PAK_H
#define IN_PAK_H

#include <stdint.h>

#include "in_cpak.h"
#include "motech/cvar.h"
#include "motech/fs.h"
#include "qcommon/com_seat.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Bytes of one card block, the unit IN_PakRead and IN_PakWrite move. */
enum { IN_PAK_BLOCK_BYTES = 32, IN_PAK_BLOCKS = IN_CPAK_BYTES / IN_PAK_BLOCK_BYTES };

/** The slots of the machine, one for each local player. */
enum { IN_PAK_SLOTS = COM_SEAT_LOCAL_MAX };

/** The text of an in_pak cvar whose player plays with no pak. No path of a pak reads so, as each one names its folder. */
#define IN_PAK_UNPLUGGED "unplugged"

/** What a slot holds. The boot probe and the Controller Pak pages both show this and judge no card themselves. */
typedef enum IN_PakHealth {
    IN_PAK_ABSENT = 0, /* unplugged, or no path is set */
    IN_PAK_READY,      /* a card whose id area and index hold */
    IN_PAK_UNUSABLE    /* a folder, a file that is no card, or a card whose id area or index is lost */
} IN_PakHealth;

/**
 * Registers the in_pak cvar of every slot and remembers the file seam.
 * @param registry The cvar registry of the engine.
 * @param fs The file seam every card read and write goes through.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a missing registry or seam, or MOTECH_ERR_CONTRACT when the registry refuses a
 * cvar.
 */
int IN_PakInit(MoTechCvarRegistry *registry, const MoTechFs *fs);

/**
 * Tells what the slot of a player holds. The card loads on first use.
 * @param player Zero based player.
 * @return The health of the slot, IN_PAK_ABSENT for a player out of range.
 */
IN_PakHealth IN_PakCheck(int player);

/**
 * Tells whether two players have the same card in their controllers.
 * @param player Zero based player.
 * @param other Another one.
 * @return True for one card in both slots, false when either has none.
 */
bool IN_PakShared(int player, int other);

/**
 * Tests for a card image, sound or not: the cartridge sees a damaged card in the controller too. IN_PakCheck judges it.
 * @param player Zero based player.
 * @return True when the slot holds a loaded image. The card loads on first use.
 */
bool IN_PakPresent(int player);

/**
 * Gives the card image of a player.
 * @param player Zero based player.
 * @return The 32 KiB image, or nullptr when the slot has no card.
 */
uint8_t *IN_PakImage(int player);

/**
 * Reads one 32 byte block of a player's card.
 * @param player Zero based player index.
 * @param page Zero based block index, below IN_PAK_BLOCKS.
 * @param out Destination buffer receiving 32 bytes.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a bad player, block or buffer, or MOTECH_ERR_NOT_FOUND for a slot without a card.
 */
int IN_PakRead(int player, uint32_t page, uint8_t out[32]);

/**
 * Writes one 32 byte block of a player's card and marks it changed.
 * @param player Zero based player index.
 * @param page Zero based block index, below IN_PAK_BLOCKS.
 * @param in Source buffer holding 32 bytes.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a bad player, block or buffer, or MOTECH_ERR_NOT_FOUND for a slot without a card.
 */
int IN_PakWrite(int player, uint32_t page, const uint8_t in[32]);

/**
 * Marks a range of the card image changed so the next flush saves it.
 * @param player Zero based player.
 * @param offset First changed byte.
 * @param length Number of changed bytes.
 * @return MOTECH_OK, or a negative status for a slot without a card or a range outside the card.
 */
int IN_PakCommit(int player, uint32_t offset, uint32_t length);

/**
 * Saves the changed cards through the file seam.
 * @param force Nonzero saves at once, zero saves once a card was quiet for 30 calls.
 * @return MOTECH_OK, or MOTECH_ERR_IO when a card could not be saved. A failed card stays in memory and is saved again.
 */
int IN_PakFlush(int force);

/**
 * Saves every changed card and drops every card from memory.
 * @return MOTECH_OK, or MOTECH_ERR_IO when a save failed.
 */
int IN_PakShutdown(void);

/**
 * Forces a live reload of one player's Controller Pak slot from the path currently in in_pak<n>,
 * discarding cached RAM so replacing a card file in place takes effect immediately with zero restart. Every player who
 * shares the card reads the new one.
 * @param player Zero based player index.
 * @return MOTECH_OK when IN_PakCheck now says ready, MOTECH_ERR_NOT_FOUND for an empty or unusable slot,
 *         or MOTECH_ERR_INVALID for a bad player index.
 */
int IN_PakReload(int player);

#ifdef __cplusplus
}
#endif

#endif
