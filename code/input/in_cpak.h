/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Controller Pak image: the 32 KiB memory card that plugs into a controller. Layout written from the public
 * description of the card (128 pages of 256 bytes):
 *   page 0      id area: four 32-byte id blocks at 0x20, 0x60, 0x80, 0xC0 and the 32-byte label at 0xE0
 *   page 1, 2   index table (128 big-endian uint16_t, one per page; page 2 is a second copy)
 *   page 3, 4   note table (16 notes of 32 bytes)
 *   page 5..127 data pages
 * Standard .mpk files are this image, so saves from other emulators and tools load as they are. */
#ifndef IN_CPAK_H
#define IN_CPAK_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define IN_CPAK_BYTES 0x8000u
#define IN_CPAK_PAGE 256u
#define IN_CPAK_PAGES 128u
#define IN_CPAK_FIRST_DATA_PAGE 5u
#define IN_CPAK_NOTES 16u
#define IN_CPAK_NOTE_BYTES 32u
/* DexDrive container: the ASCII magic at offset 0, a 4160 byte header, then the 32 KiB card image. */
#define IN_CPAK_DEX_MAGIC "123-456-STD"
#define IN_CPAK_DEX_MAGIC_BYTES 11u
#define IN_CPAK_DEX_HEADER 4160u
#define IN_CPAK_DEX_BYTES (IN_CPAK_DEX_HEADER + IN_CPAK_BYTES)
#define IN_CPAK_INDEX_END 0x0001u  /* last page of a file */
#define IN_CPAK_INDEX_FREE 0x0003u /* unused page */
/* Fill a blank card: fixed serial (replays must start from identical bytes), valid id blocks, all data pages free. */
void IN_CpakFormat(uint8_t *image);
/* Index table: sum of the low bytes of entries 5..127 into entry 0. Call after any change, then copy to page 2. */
void IN_CpakIndexSeal(uint8_t *image);
/* Id block at offset (0x20 etc.): checksums and header fields hold. */
int IN_CpakIdOk(const uint8_t *id_block);
/* The offset of the first of the four id blocks that holds, or -1 for a card with none or a null image. */
int IN_CpakIdFind(const uint8_t *image);
/* A 256 byte index table is trusted when its checksum holds. */
int IN_CpakIndexOk(const uint8_t *table);
/* A usable card: one id block and one of the two index tables hold. The boot, the pages and the note calls all ask this. */
int IN_CpakOk(const uint8_t *image);
/* The two checksums of the first 28 bytes of an id block. */
void IN_CpakIdSums(const uint8_t *id_block, uint16_t *sum, uint16_t *inverted);
/* CRC-8 (polynomial 0x85) the card sends after 32 data bytes and after a write. */
uint8_t IN_CpakDataCrc(const uint8_t *bytes32);
/* The 5-bit CRC in the low bits of the two address bytes of a read or write packet. */
uint8_t IN_CpakAddressCrc(uint16_t block_address);
#ifdef __cplusplus
}
#endif
#endif
