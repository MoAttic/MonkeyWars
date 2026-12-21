/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Controller Pak note payloads as the cartridge keeps them. The N64 is big endian: every u16 and s32 field of a note
 * payload sits in the card with its high byte first, and the CRC-32 the cartridge stores after the data is taken over
 * those card bytes. The game holds the same records in host memory in host order, so a payload crosses the card in one
 * of these calls and nowhere else. The calls work in place on the buffer the game stages for Note_SaveNote or reads
 * with Note_ReadNoteData.
 *
 * Player packet, 0x648 bytes (PakSavePacket): four 400 byte profile records, the chosen profile word at 0x640 and the
 * CRC-32 of the first 0x640 bytes, seed 7, at 0x644. Controller record, 24 bytes (struct Saved): four u16 settings,
 * a flag, padding, eight name bytes and the CRC-32 of the first 20 bytes, seed 4, at 0x14.
 *
 * Until this module the port wrote both in host order with a host order checksum. Such a card is read once: decode
 * answers N64C_PAKFMT_LEGACY for it, leaves the fields as they are and the caller writes the note back through encode. */
#ifndef NATIVE_PAKFMT_H
#define NATIVE_PAKFMT_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define N64C_PAKFMT_PROFILES 4u
#define N64C_PAKFMT_PROFILE_BYTES 400u
#define N64C_PAKFMT_PLAYER_CRC_BYTES 1600u
#define N64C_PAKFMT_PLAYER_BYTES 1608u
#define NATIVE_PAKFMT_CONTROL_BYTES 24u
typedef enum {
    N64C_PAKFMT_BAD = 0,    /* the checksum fits neither order: a damaged note */
    N64C_PAKFMT_CART = 1,   /* the cartridge order: fields were converted to host order */
    N64C_PAKFMT_LEGACY = 2  /* the port's earlier host order: fields are already host order */
} N64cPakFmt;
/* The CRC-32 (polynomial 0xEDB88320) the game calls Note_Crc32: seed is the running value, so the result of
 * n64c_pakfmt_crc32(p, n, 7) matches Note_Crc32(p, n, 7). */
uint32_t n64c_pakfmt_crc32(const uint8_t *data, uint32_t bytes, uint32_t seed);
/* Host order packet to card bytes, checksum sealed. The buffer holds card bytes until the next decode. */
void n64c_pakfmt_players_encode(uint8_t *packet);
/* Card bytes to a host order packet. */
N64cPakFmt n64c_pakfmt_players_decode(uint8_t *packet);
/* The same for the 24 byte controller record. */
void n64c_pakfmt_control_encode(uint8_t *record);
N64cPakFmt n64c_pakfmt_control_decode(uint8_t *record);
#ifdef __cplusplus
}
#endif
#endif
