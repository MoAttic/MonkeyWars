/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Controller Pak note payloads as the cartridge keeps them.
 */
#include "in_pakfmt.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define WORD_AT_CHECKSUM 0x644u
#define CONTROL_CRC_BYTES 20u
#define PLAYER_SEED 7u
#define CONTROL_SEED 4u

/* Offsets of the 32 bit fields of one profile record: time, progress, the three totals and the thirty-six best
 * times. Every other member is a byte, so a record's bytes are otherwise the same in both orders. */
static const uint16_t profile_words[] = {
    0x08, 0x10, 0x6C, 0x70, 0x74,
    0x94, 0x98, 0x9C, 0xA0, 0xA4, 0xA8, 0xAC, 0xB0, 0xB4, 0xB8, 0xBC, 0xC0, 0xC4, 0xC8, 0xCC, 0xD0, 0xD4, 0xD8,
    0xDC, 0xE0, 0xE4, 0xE8, 0xEC, 0xF0, 0xF4, 0xF8, 0xFC, 0x100, 0x104, 0x108, 0x10C, 0x110, 0x114, 0x118, 0x11C,
    0x120};
#define PROFILE_WORDS (sizeof profile_words / sizeof profile_words[0])
static_assert(PROFILE_WORDS == 5 + 36, "profile word table");
static_assert(0x120 + 4 <= 0x124, "the best times end where the track flags begin");

/* The bytes of a new profile record that are not zero. */
enum {
    PROFILE_PLAYER = 0x0D,
    PROFILE_NO_PLAYER = 0xFF,
    PROFILE_LEVELS = 0x18,
    PROFILE_LEVEL_COUNT = 13,
    PROFILE_LEVEL_START = 2,
    PROFILE_CHARACTERS = 0x51,
    PROFILE_FIRST_CHARACTERS = 0xA1, /* characters 0, 5 and 7 */
    PROFILE_UNLOCKS = 0x79,
    PROFILE_FIRST_UNLOCKS = 0x1D, /* unlocks 0, 2, 3 and 4 */
    PROFILE_SETTINGS = 0x189
};
static const uint8_t first_settings[] = {0, 1, 134, 132, 0};

/**
 * Computes the CRC-32 (polynomial 0xEDB88320) the game stores in its notes.
 * @param data Bytes to sum.
 * @param bytes Number of bytes.
 * @param seed Running value, 7 for a player packet and 4 for a controller record.
 * @return The checksum.
 */
uint32_t in_pakfmt_crc32(const uint8_t *data, uint32_t bytes, uint32_t seed)
{
    uint32_t table[256];
    uint32_t crc = ~seed;
    for (uint32_t i = 0; i < 256; i++) {
        uint32_t v = i;
        for (int j = 0; j < 8; j++)
            v = (v >> 1u) ^ ((v & 1u) != 0u ? 0xEDB88320u : 0u);
        table[i] = v;
    }
    while (bytes--)
        crc = table[(crc ^ (uint32_t)*data++) & 0xFFu] ^ (crc >> 8u);
    return ~crc;
}

/**
 * Reads a 32 bit field in host order.
 * @param p Address of the field.
 * @return The value.
 */
static uint32_t host32(const uint8_t *p)
{
    uint32_t v;
    memcpy(&v, p, sizeof v);
    return v;
}

/**
 * Writes a 32 bit field in host order.
 * @param p Address of the field.
 * @param v The value.
 */
static void put_host32(uint8_t *p, uint32_t v)
{
    memcpy(p, &v, sizeof v);
}

/**
 * Reads a 32 bit field in card order.
 * @param p Address of the field.
 * @return The value.
 */
static uint32_t get_be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24u) | ((uint32_t)p[1] << 16u) | ((uint32_t)p[2] << 8u) | (uint32_t)p[3];
}

/**
 * Writes a 32 bit field in card order.
 * @param p Address of the field.
 * @param v The value.
 */
static void put_be32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24u);
    p[1] = (uint8_t)(v >> 16u);
    p[2] = (uint8_t)(v >> 8u);
    p[3] = (uint8_t)v;
}

/**
 * Reads a 16 bit field in host order.
 * @param p Address of the field.
 * @return The value.
 */
static uint16_t host16(const uint8_t *p)
{
    uint16_t v;
    memcpy(&v, p, sizeof v);
    return v;
}

/**
 * Writes a 16 bit field in host order.
 * @param p Address of the field.
 * @param v The value.
 */
static void put_host16(uint8_t *p, uint16_t v)
{
    memcpy(p, &v, sizeof v);
}

/**
 * Writes a 16 bit field in card order.
 * @param p Address of the field.
 * @param v The value.
 */
static void put_be16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)((uint32_t)v >> 8u);
    p[1] = (uint8_t)v;
}

/**
 * Reads a 16 bit field in card order.
 * @param p Address of the field.
 * @return The value.
 */
static uint16_t get_be16(const uint8_t *p)
{
    return (uint16_t)(((uint32_t)p[0] << 8u) | (uint32_t)p[1]);
}

/**
 * Converts the 32 bit fields of the four profiles from host order to card order.
 * @param packet The player packet.
 */
static void profiles_to_card(uint8_t *packet)
{
    for (size_t r = 0; r < IN_PAKFMT_PROFILES; r++)
        for (size_t w = 0; w < PROFILE_WORDS; w++) {
            uint8_t *p = packet + r * IN_PAKFMT_PROFILE_BYTES + profile_words[w];
            put_be32(p, host32(p));
        }
    put_be32(packet + IN_PAKFMT_PLAYER_CRC_BYTES, host32(packet + IN_PAKFMT_PLAYER_CRC_BYTES));
}

/**
 * Converts the 32 bit fields of the four profiles from card order to host order.
 * @param packet The player packet.
 */
static void profiles_to_host(uint8_t *packet)
{
    for (size_t r = 0; r < IN_PAKFMT_PROFILES; r++)
        for (size_t w = 0; w < PROFILE_WORDS; w++) {
            uint8_t *p = packet + r * IN_PAKFMT_PROFILE_BYTES + profile_words[w];
            put_host32(p, get_be32(p));
        }
    put_host32(packet + IN_PAKFMT_PLAYER_CRC_BYTES, get_be32(packet + IN_PAKFMT_PLAYER_CRC_BYTES));
}

/**
 * Fills one profile record with what a new player holds.
 * @param record IN_PAKFMT_PROFILE_BYTES bytes in host order.
 */
void in_pakfmt_profile_blank(uint8_t *record)
{
    memset(record, 0, IN_PAKFMT_PROFILE_BYTES);
    record[PROFILE_PLAYER] = PROFILE_NO_PLAYER;
    memset(record + PROFILE_LEVELS, PROFILE_LEVEL_START, PROFILE_LEVEL_COUNT);
    record[PROFILE_CHARACTERS] = PROFILE_FIRST_CHARACTERS;
    record[PROFILE_UNLOCKS] = PROFILE_FIRST_UNLOCKS;
    memcpy(record + PROFILE_SETTINGS, first_settings, sizeof first_settings);
}

/**
 * Converts a host order player packet to card bytes and seals the checksum.
 * @param packet IN_PAKFMT_PLAYER_BYTES bytes, rewritten in place.
 */
void in_pakfmt_players_encode(uint8_t *packet)
{
    profiles_to_card(packet);
    put_be32(packet + WORD_AT_CHECKSUM, in_pakfmt_crc32(packet, IN_PAKFMT_PLAYER_CRC_BYTES, PLAYER_SEED));
}

/**
 * Converts card bytes of a player packet to host order.
 * @param packet IN_PAKFMT_PLAYER_BYTES bytes, rewritten in place when the checksum fits.
 * @return IN_PAKFMT_CART, or IN_PAKFMT_BAD with the bytes untouched or a null packet.
 */
IN_PakFmt in_pakfmt_players_decode(uint8_t *packet)
{
    if (!packet)
        return IN_PAKFMT_BAD;
    const uint32_t crc = in_pakfmt_crc32(packet, IN_PAKFMT_PLAYER_CRC_BYTES, PLAYER_SEED);
    if (crc != get_be32(packet + WORD_AT_CHECKSUM))
        return IN_PAKFMT_BAD;
    profiles_to_host(packet);
    put_host32(packet + WORD_AT_CHECKSUM, crc);
    return IN_PAKFMT_CART;
}

/**
 * Converts a host order controller record to card bytes and seals the checksum.
 * @param record IN_PAKFMT_CONTROL_BYTES bytes, rewritten in place.
 */
void in_pakfmt_control_encode(uint8_t *record)
{
    for (size_t i = 0; i < 4; i++)
        put_be16(record + 2 * i, host16(record + 2 * i));
    put_be32(record + CONTROL_CRC_BYTES, in_pakfmt_crc32(record, CONTROL_CRC_BYTES, CONTROL_SEED));
}

/**
 * Converts card bytes of a controller record to host order.
 * @param record IN_PAKFMT_CONTROL_BYTES bytes, rewritten in place when the checksum fits.
 * @return IN_PAKFMT_CART, or IN_PAKFMT_BAD with the bytes untouched or a null record.
 */
IN_PakFmt in_pakfmt_control_decode(uint8_t *record)
{
    if (!record)
        return IN_PAKFMT_BAD;
    const uint32_t crc = in_pakfmt_crc32(record, CONTROL_CRC_BYTES, CONTROL_SEED);
    if (crc != get_be32(record + CONTROL_CRC_BYTES))
        return IN_PAKFMT_BAD;
    for (size_t i = 0; i < 4; i++)
        put_host16(record + 2 * i, get_be16(record + 2 * i));
    put_host32(record + CONTROL_CRC_BYTES, crc);
    return IN_PAKFMT_CART;
}
