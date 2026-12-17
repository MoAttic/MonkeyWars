/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Controller Pak note payloads in the cartridge's byte order: the CRC-32, the 0x648 byte player packet and the 24 byte
 * controller record, and the earlier host order notes that are read once. */
#include "../boot/n64c_pakfmt.h"
#include <stdio.h>
#include <string.h>
static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)
static uint32_t be32(const uint8_t *p) { return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3]; }
static void set_host32(uint8_t *p, uint32_t v) { memcpy(p, &v, sizeof v); }
static uint16_t host16(const uint8_t *p)
{
    uint16_t v;
    memcpy(&v, p, sizeof v);
    return v;
}
static void set_host16(uint8_t *p, uint16_t v) { memcpy(p, &v, sizeof v); }
/* The 32 bit offsets of a record: time, progress, three totals, thirty-six best times. */
static void fill_host_packet(uint8_t *packet)
{
    memset(packet, 0, N64C_PAKFMT_PLAYER_BYTES);
    for (unsigned r = 0; r < 4; r++) {
        uint8_t *rec = packet + r * N64C_PAKFMT_PROFILE_BYTES;
        rec[0] = (uint8_t)('A' + r);
        set_host32(rec + 0x08, 0x00938bceu + r);
        set_host32(rec + 0x10, 0x00000500u * (r + 1));
        set_host32(rec + 0x6C, 0x11223344u);
        set_host32(rec + 0x70, 0x01020304u);
        set_host32(rec + 0x74, 0xA0B0C0D0u);
        for (unsigned t = 0; t < 36; t++)
            set_host32(rec + 0x94 + 4 * t, 0x00010000u * (t + 1) + r);
        memset(rec + 0x125, 0x5A, 20); /* byte members stay as they are */
        rec[0x18] = (uint8_t)(0x20 + r);
    }
    set_host32(packet + 0x640, 0x00938bceu);
}
static void crc_vectors(void)
{
    CHECK(n64c_pakfmt_crc32((const uint8_t *)"123456789", 9, 0) == 0xCBF43926u);
    /* the sample controller record note of test_cpak: four u16, flag, name, seed 4 */
    const uint8_t rec[20] = {1, 2, 3, 4, 5, 6, 7, 8, 1, 0, 0, 0, 'P', 'L', 'A', 'Y', 'E', 'R', '1', 0};
    CHECK(n64c_pakfmt_crc32(rec, 20, 4) == 0x17884633u);
}
/* The card holds each field high byte first, the checksum over the card bytes, and a decode returns the host record. */
static void players_cartridge_order(void)
{
    uint8_t host[N64C_PAKFMT_PLAYER_BYTES], card[N64C_PAKFMT_PLAYER_BYTES];
    fill_host_packet(host);
    memcpy(card, host, sizeof card);
    n64c_pakfmt_players_encode(card);
    CHECK(card[0x08] == 0x00 && card[0x09] == 0x93 && card[0x0A] == 0x8b && card[0x0B] == 0xce);
    CHECK(card[0x640] == 0x00 && card[0x641] == 0x93 && card[0x642] == 0x8b && card[0x643] == 0xce);
    CHECK(be32(card + 0x644) == n64c_pakfmt_crc32(card, 1600, 7));
    CHECK(be32(card + 400 + 0x94) == 0x00010000u + 1);
    CHECK(card[0x18] == 0x20 && card[400] == 'B' && card[0x125] == 0x5A);
    CHECK(n64c_pakfmt_players_decode(card) == N64C_PAKFMT_CART);
    CHECK(memcmp(card, host, 1600 + 4) == 0);
}
/* A note the port wrote in host order is told by its checksum, left as it is and answered as legacy. */
static void players_legacy_and_damaged(void)
{
    uint8_t note[N64C_PAKFMT_PLAYER_BYTES], copy[N64C_PAKFMT_PLAYER_BYTES];
    fill_host_packet(note);
    set_host32(note + 0x644, n64c_pakfmt_crc32(note, 1600, 7));
    memcpy(copy, note, sizeof copy);
    CHECK(n64c_pakfmt_players_decode(note) == N64C_PAKFMT_LEGACY);
    CHECK(memcmp(note, copy, sizeof note) == 0);
    note[0x20] ^= 1;
    CHECK(n64c_pakfmt_players_decode(note) == N64C_PAKFMT_BAD);
}
/* The 24 byte record: the sample the Pfs test stores reads as four u16 values 0x0102 to 0x0708. */
static void control_record(void)
{
    uint8_t note[24] = {1, 2, 3, 4, 5, 6, 7, 8, 1, 0, 0, 0, 'P', 'L', 'A', 'Y', 'E', 'R', '1', 0, 0x17, 0x88, 0x46, 0x33};
    uint8_t copy[24];
    memcpy(copy, note, sizeof copy);
    CHECK(n64c_pakfmt_control_decode(note) == N64C_PAKFMT_CART);
    CHECK(host16(note) == 0x0102 && host16(note + 2) == 0x0304 && host16(note + 4) == 0x0506 && host16(note + 6) == 0x0708);
    CHECK(note[8] == 1 && memcmp(note + 12, "PLAYER1", 8) == 0);
    n64c_pakfmt_control_encode(note);
    CHECK(memcmp(note, copy, sizeof note) == 0);
    /* host order, the port's earlier note */
    set_host16(note, 0x0102);
    set_host16(note + 2, 0x0304);
    set_host16(note + 4, 0x0506);
    set_host16(note + 6, 0x0708);
    memcpy(copy, note, 20);
    set_host32(note + 20, n64c_pakfmt_crc32(note, 20, 4));
    CHECK(n64c_pakfmt_control_decode(note) == N64C_PAKFMT_LEGACY);
    CHECK(memcmp(note, copy, 20) == 0);
    note[3] ^= 0x10;
    CHECK(n64c_pakfmt_control_decode(note) == N64C_PAKFMT_BAD);
}
int main(void)
{
    crc_vectors();
    players_cartridge_order();
    players_legacy_and_damaged();
    control_record();
    if (fails)
        return 1;
    printf("pakfmt passed\n");
    return 0;
}
