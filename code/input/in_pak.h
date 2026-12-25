/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Controller Pak card store: one 32 KiB card file per player, held in memory and saved whole.
 *
 * A player has a card when the cvar in_pak<n> (n is 1 to 4) names a file. A file that does not exist is a new card,
 * formatted and written at once. An existing file must be a whole 32 KiB image or a whole DexDrive container.
 * Any other trouble leaves the slot empty with the reason on the host log and the file untouched.
 */
#ifndef IN_PAK_H
#define IN_PAK_H

#include <stdint.h>

#include "in_cpak.h"
#include "motech/cvar.h"
#include "motech/fs.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Bytes of one card block, the unit IN_PakRead and IN_PakWrite move. */
enum { IN_PAK_BLOCK_BYTES = 32, IN_PAK_BLOCKS = IN_CPAK_BYTES / IN_PAK_BLOCK_BYTES };

/**
 * Registers the in_pak1 to in_pak4 cvars and remembers the file seam.
 * @param registry The cvar registry of the engine.
 * @param fs The file seam every card read and write goes through.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a missing registry or seam, or MOTECH_ERR_CONTRACT when the registry refuses a
 * cvar.
 */
int IN_PakInit(MoTechCvarRegistry *registry, const MoTechFs *fs);

/**
 * Tests for a card.
 * @param player Zero based player.
 * @return True when the slot holds a loaded card. The card loads on first use.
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
 * discarding cached RAM so replacing a card file in place takes effect immediately with zero restart.
 * @param player Zero based player index.
 * @return MOTECH_OK when a valid card is now loaded, MOTECH_ERR_NOT_FOUND when empty/invalid,
 *         or MOTECH_ERR_INVALID for a bad player index.
 */
int IN_PakReload(int player);

#ifdef __cplusplus
}
#endif

#endif
