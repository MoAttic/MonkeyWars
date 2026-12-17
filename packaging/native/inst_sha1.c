/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "packaging/native/inst_sha1.h"
#include <stdint.h>
#include <string.h>

static uint32_t rotate_left(uint32_t value, unsigned bits) {
    return (value << bits) | (value >> (32 - bits));
}

static void compress(uint32_t state[5], const uint8_t bytes[64]) {
    uint32_t words[80];
    for (size_t i = 0; i < 16; ++i) {
        const uint8_t *word = bytes + i * 4;
        words[i] = (uint32_t)word[0] << 24 | (uint32_t)word[1] << 16 |
                   (uint32_t)word[2] << 8 | word[3];
    }
    for (size_t i = 16; i < 80; ++i)
        words[i] = rotate_left(words[i - 3] ^ words[i - 8] ^ words[i - 14] ^ words[i - 16], 1);

    uint32_t a = state[0], b = state[1], c = state[2], d = state[3], e = state[4];
    for (size_t i = 0; i < 80; ++i) {
        uint32_t mix, constant;
        if (i < 20) {
            mix = (b & c) | (~b & d);
            constant = 0x5a827999;
        } else if (i < 40) {
            mix = b ^ c ^ d;
            constant = 0x6ed9eba1;
        } else if (i < 60) {
            mix = (b & c) | (b & d) | (c & d);
            constant = 0x8f1bbcdc;
        } else {
            mix = b ^ c ^ d;
            constant = 0xca62c1d6;
        }
        uint32_t next = rotate_left(a, 5) + mix + e + constant + words[i];
        e = d;
        d = c;
        c = rotate_left(b, 30);
        b = a;
        a = next;
    }
    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
    state[4] += e;
}

void inst_sha1(const void *data, size_t size, char output[41]) {
    const uint8_t *bytes = data;
    uint32_t state[5] = {0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476, 0xc3d2e1f0};
    size_t whole = size / 64 * 64;
    for (size_t offset = 0; offset < whole; offset += 64)
        compress(state, bytes + offset);

    uint8_t tail[128] = {0};
    size_t remainder = size - whole;
    if (remainder)
        memcpy(tail, bytes + whole, remainder);
    tail[remainder] = 0x80;
    size_t padded = remainder < 56 ? 64 : 128;
    uint64_t bits = (uint64_t)size * 8;
    for (size_t i = 0; i < 8; ++i)
        tail[padded - 1 - i] = (uint8_t)(bits >> (i * 8));
    compress(state, tail);
    if (padded == 128)
        compress(state, tail + 64);

    static const char hex[] = "0123456789abcdef";
    for (size_t i = 0; i < 40; ++i)
        output[i] = hex[(state[i / 8] >> (28 - (i % 8) * 4)) & 0xf];
    output[40] = '\0';
}
