/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Controller Pak card image codec: format, index seal, id checks and the two card checksums.
 */
#include "in_cpak.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/**
 * Writes a 16 bit value in card order.
 * @param p Destination.
 * @param v Value.
 */
static void put16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)((uint32_t)v >> 8u);
    p[1] = (uint8_t)v;
}

/**
 * Reads a 16 bit value in card order.
 * @param p Source.
 * @return The value.
 */
static uint16_t get16(const uint8_t *p)
{
    return (uint16_t)(((uint32_t)p[0] << 8u) | (uint32_t)p[1]);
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
 * @return Nonzero when the checksums and the header fields hold, 0 for a null block.
 */
int IN_CpakIdOk(const uint8_t *id)
{
    if (!id)
        return 0;
    uint16_t sum;
    uint16_t inverted;
    IN_CpakIdSums(id, &sum, &inverted);
    const bool sums_hold = get16(id + 0x1C) == sum && get16(id + 0x1E) == inverted;
    const bool is_card = ((uint32_t)get16(id + 0x18) & 1u) != 0u && id[0x1A] == 1;
    return sums_hold && is_card;
}

/**
 * Seals the index table: the sum of the low bytes of entries 5 to 127 goes into entry 0, then page 1 is copied to page 2.
 * @param image The 32 KiB card image.
 */
void IN_CpakIndexSeal(uint8_t *image)
{
    uint8_t *index = image + IN_CPAK_PAGE;
    uint8_t sum = 0;
    for (size_t i = IN_CPAK_FIRST_DATA_PAGE; i < IN_CPAK_PAGES; i++)
        sum = (uint8_t)(sum + index[i * 2 + 1]);
    index[0] = 0;
    index[1] = sum;
    memcpy(image + (size_t)2 * IN_CPAK_PAGE, index, IN_CPAK_PAGE);
}

/**
 * Finds the first id block whose checksums hold.
 * @param image The 32 KiB card image.
 * @return The offset of the block, or -1.
 */
int IN_CpakIdFind(const uint8_t *image)
{
    static const unsigned at[4] = {0x20, 0x60, 0x80, 0xC0};
    for (int i = 0; image && i < 4; i++)
        if (IN_CpakIdOk(image + at[i]))
            return (int)at[i];
    return -1;
}

/**
 * Tests an index table. It is trusted only when its checksum holds.
 * @param table The 256 byte table.
 * @return Nonzero when the checksum holds, 0 for a null table.
 */
int IN_CpakIndexOk(const uint8_t *table)
{
    if (!table)
        return 0;
    uint8_t sum = 0;
    for (size_t i = IN_CPAK_FIRST_DATA_PAGE; i < IN_CPAK_PAGES; i++)
        sum = (uint8_t)(sum + table[i * 2 + 1]);
    return table[0] == 0 && table[1] == sum;
}

/**
 * Tests whether an image is a usable card.
 * @param image The 32 KiB card image.
 * @return Nonzero when one id block and one of the two index tables hold, 0 for a null image.
 */
int IN_CpakOk(const uint8_t *image)
{
    if (IN_CpakIdFind(image) < 0)
        return 0;
    return IN_CpakIndexOk(image + IN_CPAK_PAGE) || IN_CpakIndexOk(image + (size_t)2 * IN_CPAK_PAGE);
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
        for (uint32_t i = 0; i < 24; i++)
            id[i] = (uint8_t)(0xA5u ^ (i * 29u)); /* a fixed serial: the same card every time */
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
    for (size_t i = 1; i < IN_CPAK_FIRST_DATA_PAGE; i++)
        put16(index + i * 2, IN_CPAK_INDEX_END);
    for (size_t i = IN_CPAK_FIRST_DATA_PAGE; i < IN_CPAK_PAGES; i++)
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
    uint32_t crc = 0;
    for (unsigned i = 0; i < 32; i++) {
        crc ^= (uint32_t)bytes[i];
        for (unsigned bit = 0; bit < 8; bit++)
            crc = ((crc << 1u) ^ ((crc & 0x80u) != 0u ? 0x85u : 0u)) & 0xFFu;
    }
    return (uint8_t)crc;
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
        const unsigned in = bit >= 0 ? ((uint32_t)block >> (unsigned)bit) & 1u : 0u;
        const unsigned top = (reg >> 4u) & 1u;
        reg = ((reg << 1u) | in) & 0x1Fu;
        if (top != 0u)
            reg ^= 0x15u;
    }
    return (uint8_t)reg;
}
