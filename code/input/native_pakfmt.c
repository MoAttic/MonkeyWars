/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../../shim/boot/n64c_pakfmt.h"
#include <string.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
#define WORD_AT_CHECKSUM 0x644u
#define CONTROL_CRC_BYTES 20u
#define PLAYER_SEED 7u
#define CONTROL_SEED 4u
/* Offsets of the 32 bit fields of one profile record (struct Profile): time, progress, the three totals and the
 * thirty-six best times. Every other member is a byte, so a record's bytes are otherwise the same in both orders. */
static const u16 profile_words[] = {
    0x08, 0x10, 0x6C, 0x70, 0x74,
    0x94, 0x98, 0x9C, 0xA0, 0xA4, 0xA8, 0xAC, 0xB0, 0xB4, 0xB8, 0xBC, 0xC0, 0xC4, 0xC8, 0xCC, 0xD0, 0xD4, 0xD8,
    0xDC, 0xE0, 0xE4, 0xE8, 0xEC, 0xF0, 0xF4, 0xF8, 0xFC, 0x100, 0x104, 0x108, 0x10C, 0x110, 0x114, 0x118, 0x11C,
    0x120};
#define PROFILE_WORDS (sizeof profile_words / sizeof profile_words[0])
_Static_assert(PROFILE_WORDS == 5 + 36, "profile word table");
_Static_assert(0x120 + 4 <= 0x124, "the best times end where the track flags begin");
u32 n64c_pakfmt_crc32(const u8 *data, u32 bytes, u32 seed)
{
    u32 table[256], crc = ~seed;
    for (u32 i = 0; i < 256; i++) {
        u32 v = i;
        for (int j = 0; j < 8; j++)
            v = (v >> 1) ^ ((v & 1) ? 0xEDB88320u : 0u);
        table[i] = v;
    }
    while (bytes--)
        crc = table[(crc ^ *data++) & 0xFF] ^ (crc >> 8);
    return ~crc;
}
static u32 host32(const u8 *p)
{
    u32 v;
    memcpy(&v, p, sizeof v);
    return v;
}
static void put_host32(u8 *p, u32 v) { memcpy(p, &v, sizeof v); }
static u32 get_be32(const u8 *p) { return ((u32)p[0] << 24) | ((u32)p[1] << 16) | ((u32)p[2] << 8) | p[3]; }
static void put_be32(u8 *p, u32 v)
{
    p[0] = (u8)(v >> 24); p[1] = (u8)(v >> 16); p[2] = (u8)(v >> 8); p[3] = (u8)v;
}
static u16 host16(const u8 *p)
{
    u16 v;
    memcpy(&v, p, sizeof v);
    return v;
}
static void put_host16(u8 *p, u16 v) { memcpy(p, &v, sizeof v); }
static void put_be16(u8 *p, u16 v) { p[0] = (u8)(v >> 8); p[1] = (u8)v; }
static u16 get_be16(const u8 *p) { return (u16)((p[0] << 8) | p[1]); }
/* Host order fields to card order, or back. */
static void profiles_to_card(u8 *packet)
{
    for (u32 r = 0; r < N64C_PAKFMT_PROFILES; r++)
        for (u32 w = 0; w < PROFILE_WORDS; w++) {
            u8 *p = packet + r * N64C_PAKFMT_PROFILE_BYTES + profile_words[w];
            put_be32(p, host32(p));
        }
    put_be32(packet + N64C_PAKFMT_PLAYER_CRC_BYTES, host32(packet + N64C_PAKFMT_PLAYER_CRC_BYTES));
}
static void profiles_to_host(u8 *packet)
{
    for (u32 r = 0; r < N64C_PAKFMT_PROFILES; r++)
        for (u32 w = 0; w < PROFILE_WORDS; w++) {
            u8 *p = packet + r * N64C_PAKFMT_PROFILE_BYTES + profile_words[w];
            put_host32(p, get_be32(p));
        }
    put_host32(packet + N64C_PAKFMT_PLAYER_CRC_BYTES, get_be32(packet + N64C_PAKFMT_PLAYER_CRC_BYTES));
}
void n64c_pakfmt_players_encode(u8 *packet)
{
    profiles_to_card(packet);
    put_be32(packet + WORD_AT_CHECKSUM, n64c_pakfmt_crc32(packet, N64C_PAKFMT_PLAYER_CRC_BYTES, PLAYER_SEED));
}
N64cPakFmt n64c_pakfmt_players_decode(u8 *packet)
{
    u32 crc = n64c_pakfmt_crc32(packet, N64C_PAKFMT_PLAYER_CRC_BYTES, PLAYER_SEED);
    if (crc == get_be32(packet + WORD_AT_CHECKSUM)) {
        profiles_to_host(packet);
        put_host32(packet + WORD_AT_CHECKSUM, crc);
        return N64C_PAKFMT_CART;
    }
    if (crc == host32(packet + WORD_AT_CHECKSUM))
        return N64C_PAKFMT_LEGACY;
    return N64C_PAKFMT_BAD;
}
void n64c_pakfmt_control_encode(u8 *record)
{
    for (u32 i = 0; i < 4; i++)
        put_be16(record + 2 * i, host16(record + 2 * i));
    put_be32(record + CONTROL_CRC_BYTES, n64c_pakfmt_crc32(record, CONTROL_CRC_BYTES, CONTROL_SEED));
}
N64cPakFmt n64c_pakfmt_control_decode(u8 *record)
{
    u32 crc = n64c_pakfmt_crc32(record, CONTROL_CRC_BYTES, CONTROL_SEED);
    if (crc == get_be32(record + CONTROL_CRC_BYTES)) {
        for (u32 i = 0; i < 4; i++)
            put_host16(record + 2 * i, get_be16(record + 2 * i));
        put_host32(record + CONTROL_CRC_BYTES, crc);
        return N64C_PAKFMT_CART;
    }
    if (crc == host32(record + CONTROL_CRC_BYTES))
        return N64C_PAKFMT_LEGACY;
    return N64C_PAKFMT_BAD;
}
