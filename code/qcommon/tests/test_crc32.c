/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Layer 1: the CRC-32 (com_crc32.h) against its published check value and against the bit by bit definition, at every start
 * and length around the eight byte step, whole and in parts. */
#include "qcommon/com_crc32.h"
#include "test_check.h"

#include <stdio.h>

static uint32_t by_bits(const uint8_t *p, size_t size) {
    uint32_t crc = UINT32_MAX;
    for (size_t i = 0; i < size; ++i) {
        crc ^= p[i];
        for (int k = 0; k < 8; ++k)
            crc = crc >> 1u ^ (crc & 1u ? 0xedb88320u : 0u);
    }
    return ~crc;
}

int main(void) {
    Test_Check(Com_Crc32(0, "123456789", 9) == 0xcbf43926u, "the published check value");
    Test_Check(Com_Crc32(0, nullptr, 0) == 0 && Com_Crc32(7, nullptr, 0) == 7, "no bytes change nothing");
    static uint8_t bytes[1024];
    uint32_t seed = 1;
    for (size_t i = 0; i < sizeof bytes; ++i) {
        seed = seed * 1103515245u + 12345u;
        bytes[i] = (uint8_t)(seed >> 16u);
    }
    for (size_t start = 0; start < 8; ++start)
        for (size_t size = 0; size <= 64; ++size)
            Test_Check(Com_Crc32(0, bytes + start, size) == by_bits(bytes + start, size), "every start and length");
    const uint32_t whole = by_bits(bytes, sizeof bytes);
    for (size_t cut = 0; cut <= sizeof bytes; cut += 13)
        Test_Check(Com_Crc32(Com_Crc32(0, bytes, cut), bytes + cut, sizeof bytes - cut) == whole, "two parts are the whole");
    puts("crc32: ok");
    return 0;
}
