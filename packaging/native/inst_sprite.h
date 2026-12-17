/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_SPRITE_H
#define INST_SPRITE_H
/* ROM sprite resource extractor for MonkeyWars setup. Reads the game's resource bank directory
 * (child 17 graphicsetTypes, child 16 graphicsetDirectory), unpacks RNC1/RNC2 streams, and
 * decodes OnScreenImageTableView / TextureTileGrid sprites into RGBA8888 pixels. No SDL and no
 * copyrighted game art is stored in the repository. */
#include <stddef.h>
#include <stdint.h>

/* Frag Tag monkey face HUD sprite resource id (PLAYER_UPDATEFRAGTAGSELECTION.c). */
#define INST_SPRITE_FRAG_TAG_MONKEY 507u
#define INST_SPRITE_MAX 1024

/* Decodes sprite `resource_id`, frame `frame` from a normalised big-endian Rage Wars ROM image
 * into a malloc'd (*width) * (*height) * 4 RGBA8888 buffer owned by the caller. Returns NULL
 * when the ROM does not contain the sprite or the data is malformed. */
uint8_t *inst_sprite_decode(const uint8_t *rom, size_t size, uint32_t resource_id, int frame,
                            int *width, int *height);

/* Decodes a single raw or RNC-compressed OnScreenImageTableView sprite bundle into a malloc'd
 * RGBA8888 buffer owned by the caller. Returns NULL on malformed input. */
uint8_t *inst_sprite_decode_bundle(const uint8_t *bundle, size_t size, int frame,
                                   int *width, int *height);

/* RNC header CRC-16 (reflected polynomial 0xA001, initial value 0). */
uint16_t inst_rnc_crc16(const uint8_t *data, size_t size);

#endif
