/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdint.h>
#include "native_cpak.h"
#include <string.h>
static void put16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static uint16_t get16(const uint8_t *p) { return (uint16_t)((p[0] << 8) | p[1]); }
void native_cpak_id_sums(const uint8_t *id, uint16_t *sum, uint16_t *inverted)
{
    uint16_t s = 0;
    for (int i = 0; i < 28; i += 2)
        s = (uint16_t)(s + get16(id + i));
    *sum = s;
    *inverted = (uint16_t)(0xFFF2 - s);
}
int native_cpak_id_ok(const uint8_t *id)
{
    uint16_t sum, inverted;
    native_cpak_id_sums(id, &sum, &inverted);
    return get16(id + 0x1C) == sum && get16(id + 0x1E) == inverted && (get16(id + 0x18) & 1) && id[0x1A] == 1;
}
void native_cpak_index_seal(uint8_t *image)
{
    uint8_t *index = image + NATIVE_CPAK_PAGE;
    uint8_t sum = 0;
    for (unsigned i = NATIVE_CPAK_FIRST_DATA_PAGE; i < NATIVE_CPAK_PAGES; i++)
        sum = (uint8_t)(sum + index[i * 2 + 1]);
    index[0] = 0;
    index[1] = sum;
    memcpy(image + 2 * NATIVE_CPAK_PAGE, index, NATIVE_CPAK_PAGE);
}
void native_cpak_format(uint8_t *image)
{
    static const unsigned id_at[4] = {0x20, 0x60, 0x80, 0xC0};
    memset(image, 0, NATIVE_CPAK_BYTES);
    for (int b = 0; b < 4; b++) {
        uint8_t *id = image + id_at[b];
        for (int i = 0; i < 24; i++)
            id[i] = (uint8_t)(0xA5 ^ (i * 29)); /* a fixed serial: the same card every time */
        put16(id + 0x18, 0x0001);          /* device: memory card */
        id[0x1A] = 1;                      /* banks */
        id[0x1B] = 1;                      /* version */
        uint16_t sum, inverted;
        native_cpak_id_sums(id, &sum, &inverted);
        put16(id + 0x1C, sum);
        put16(id + 0x1E, inverted);
    }
    uint8_t *index = image + NATIVE_CPAK_PAGE;
    for (unsigned i = 1; i < NATIVE_CPAK_FIRST_DATA_PAGE; i++)
        put16(index + i * 2, NATIVE_CPAK_INDEX_END);
    for (unsigned i = NATIVE_CPAK_FIRST_DATA_PAGE; i < NATIVE_CPAK_PAGES; i++)
        put16(index + i * 2, NATIVE_CPAK_INDEX_FREE);
    native_cpak_index_seal(image);
}
uint8_t native_cpak_data_crc(const uint8_t *bytes)
{
    uint8_t crc = 0;
    for (unsigned i = 0; i < 32; i++) {
        crc ^= bytes[i];
        for (unsigned bit = 0; bit < 8; bit++)
            crc = (uint8_t)((crc << 1) ^ ((crc & 0x80) ? 0x85 : 0));
    }
    return crc;
}
uint8_t native_cpak_address_crc(uint16_t block)
{
    unsigned reg = 0;
    for (int bit = 10; bit >= -5; bit--) {
        unsigned in = bit >= 0 ? (block >> bit) & 1u : 0u, top = (reg >> 4) & 1u;
        reg = ((reg << 1) | in) & 0x1Fu;
        if (top)
            reg ^= 0x15u;
    }
    return (uint8_t)reg;
}
