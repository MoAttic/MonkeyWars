/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Controller Pak card image codec: format, index seal, id checks and the two card checksums.
 */
#include "in_cpak.h"

#include <stdint.h>
#include <string.h>

/**
 * Writes a 16 bit value in card order.
 * @param p Destination.
 * @param v Value.
 */
static void put16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)v;
}

/**
 * Reads a 16 bit value in card order.
 * @param p Source.
 * @return The value.
 */
static uint16_t get16(const uint8_t *p)
{
    return (uint16_t)((p[0] << 8) | p[1]);
}

/**
 * Computes the two checksums of the first 28 bytes of an id block.
 * @param id The 32 byte id block.
 * @param sum Receives the sum of the 14 words.
 * @param inverted Receives 0xFFF2 minus the sum.
 */
void IN_CpakIdSums(const uint8_t *id, uint16_t *sum, uint16_t *inverted)
{
    uint16_t s = 0;
    for (int i = 0; i < 28; i += 2)
        s = (uint16_t)(s + get16(id + i));
    *sum = s;
    *inverted = (uint16_t)(0xFFF2 - s);
}

/**
 * Checks an id block.
 * @param id The 32 byte id block.
 * @return Nonzero when the checksums and the header fields hold.
 */
int IN_CpakIdOk(const uint8_t *id)
{
    uint16_t sum;
    uint16_t inverted;
    IN_CpakIdSums(id, &sum, &inverted);
    return get16(id + 0x1C) == sum && get16(id + 0x1E) == inverted && (get16(id + 0x18) & 1) && id[0x1A] == 1;
}

/**
 * Seals the index table: the sum of the low bytes of entries 5 to 127 goes into entry 0, then page 1 is copied to page 2.
 * @param image The 32 KiB card image.
 */
void IN_CpakIndexSeal(uint8_t *image)
{
    uint8_t *index = image + IN_CPAK_PAGE;
    uint8_t sum = 0;
    for (unsigned i = IN_CPAK_FIRST_DATA_PAGE; i < IN_CPAK_PAGES; i++)
        sum = (uint8_t)(sum + index[i * 2 + 1]);
    index[0] = 0;
    index[1] = sum;
    memcpy(image + 2 * IN_CPAK_PAGE, index, IN_CPAK_PAGE);
}

/**
 * Fills a blank card with a fixed serial, valid id blocks and every data page free.
 * @param image The 32 KiB card image.
 */
void IN_CpakFormat(uint8_t *image)
{
    static const unsigned id_at[4] = {0x20, 0x60, 0x80, 0xC0};
    memset(image, 0, IN_CPAK_BYTES);
    for (int b = 0; b < 4; b++) {
        uint8_t *id = image + id_at[b];
        for (int i = 0; i < 24; i++)
            id[i] = (uint8_t)(0xA5 ^ (i * 29)); /* a fixed serial: the same card every time */
        put16(id + 0x18, 0x0001);               /* device: memory card */
        id[0x1A] = 1;                           /* banks */
        id[0x1B] = 1;                           /* version */
        uint16_t sum;
        uint16_t inverted;
        IN_CpakIdSums(id, &sum, &inverted);
        put16(id + 0x1C, sum);
        put16(id + 0x1E, inverted);
    }
    uint8_t *index = image + IN_CPAK_PAGE;
    for (unsigned i = 1; i < IN_CPAK_FIRST_DATA_PAGE; i++)
        put16(index + i * 2, IN_CPAK_INDEX_END);
    for (unsigned i = IN_CPAK_FIRST_DATA_PAGE; i < IN_CPAK_PAGES; i++)
        put16(index + i * 2, IN_CPAK_INDEX_FREE);
    IN_CpakIndexSeal(image);
}

/**
 * Computes the CRC-8 (polynomial 0x85) of 32 data bytes.
 * @param bytes The 32 bytes.
 * @return The checksum.
 */
uint8_t IN_CpakDataCrc(const uint8_t *bytes)
{
    uint8_t crc = 0;
    for (unsigned i = 0; i < 32; i++) {
        crc ^= bytes[i];
        for (unsigned bit = 0; bit < 8; bit++)
            crc = (uint8_t)((crc << 1) ^ ((crc & 0x80) ? 0x85 : 0));
    }
    return crc;
}

/**
 * Computes the 5 bit CRC of a block address.
 * @param block The 11 bit block address.
 * @return The checksum in the low five bits.
 */
uint8_t IN_CpakAddressCrc(uint16_t block)
{
    unsigned reg = 0;
    for (int bit = 10; bit >= -5; bit--) {
        const unsigned in = bit >= 0 ? (block >> bit) & 1u : 0u;
        const unsigned top = (reg >> 4) & 1u;
        reg = ((reg << 1) | in) & 0x1Fu;
        if (top)
            reg ^= 0x15u;
    }
    return (uint8_t)reg;
}
