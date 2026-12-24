/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Controller Pak note payloads as the cartridge keeps them.
 *
 * The cartridge is big endian: every u16 and s32 field of a note payload sits in the card with its high byte first,
 * and the CRC-32 stored after the data is taken over those card bytes. The game holds the same records in host
 * memory in host order, so a payload crosses the card in one of these calls and nowhere else. The calls work in
 * place on the buffer the game stages for a note save or reads from a note.
 *
 * Player packet, 0x648 bytes: four 400 byte profile records, the chosen profile word at 0x640 and the CRC-32 of
 * the first 0x640 bytes, seed 7, at 0x644. Controller record, 24 bytes: four u16 settings, a flag, padding, eight
 * name bytes and the CRC-32 of the first 20 bytes, seed 4, at 0x14.
 *
 * A payload whose checksum does not fit the card order is a damaged note: decode answers IN_PAKFMT_BAD and leaves
 * the bytes as they are.
 */
#ifndef IN_PAKFMT_H
#define IN_PAKFMT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define IN_PAKFMT_PROFILES 4u
#define IN_PAKFMT_PROFILE_BYTES 400u
#define IN_PAKFMT_PLAYER_CRC_BYTES 1600u
#define IN_PAKFMT_PLAYER_BYTES 1608u
#define IN_PAKFMT_CONTROL_BYTES 24u

/** The result of decoding a payload read from the card. */
typedef enum IN_PakFmt {
    IN_PAKFMT_BAD = 0, /* the checksum fits the card order in no way: a damaged note */
    IN_PAKFMT_CART = 1 /* the cartridge order: the fields were converted to host order */
} IN_PakFmt;

/**
 * Computes the CRC-32 (polynomial 0xEDB88320) the game stores in its notes.
 * @param data Bytes to sum.
 * @param bytes Number of bytes.
 * @param seed Running value, 7 for a player packet and 4 for a controller record.
 * @return The checksum.
 */
uint32_t in_pakfmt_crc32(const uint8_t *data, uint32_t bytes, uint32_t seed);

/**
 * Fills one profile record with what a new player holds: no name, no owner, the first three characters, the first four
 * weapons, two lives of progress on every level and the first control settings.
 * @param record IN_PAKFMT_PROFILE_BYTES bytes in host order.
 */
void in_pakfmt_profile_blank(uint8_t *record);

/**
 * Converts a host order player packet to card bytes and seals the checksum.
 * @param packet IN_PAKFMT_PLAYER_BYTES bytes, rewritten in place.
 */
void in_pakfmt_players_encode(uint8_t *packet);

/**
 * Converts card bytes of a player packet to host order.
 * @param packet IN_PAKFMT_PLAYER_BYTES bytes, rewritten in place when the checksum fits.
 * @return IN_PAKFMT_CART, or IN_PAKFMT_BAD with the bytes untouched.
 */
IN_PakFmt in_pakfmt_players_decode(uint8_t *packet);

/**
 * Converts a host order controller record to card bytes and seals the checksum.
 * @param record IN_PAKFMT_CONTROL_BYTES bytes, rewritten in place.
 */
void in_pakfmt_control_encode(uint8_t *record);

/**
 * Converts card bytes of a controller record to host order.
 * @param record IN_PAKFMT_CONTROL_BYTES bytes, rewritten in place when the checksum fits.
 * @return IN_PAKFMT_CART, or IN_PAKFMT_BAD with the bytes untouched.
 */
IN_PakFmt in_pakfmt_control_decode(uint8_t *record);

#ifdef __cplusplus
}
#endif

#endif
