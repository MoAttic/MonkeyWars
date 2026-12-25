/* SPDX-License-Identifier: GPL-3.0-or-later */
/* SHA-256 as specified by FIPS 180-4, section 6.2. No external implementation. */
#include "qcommon/com_sha256.h"
#include <stdint.h>
#include <string.h>
static uint32_t rotate(uint32_t x, unsigned n) {
    return (x >> n) | (x << (32 - n));
}
static void block(uint32_t h[8], const uint8_t bytes[64]) {
    /* First 32 bits of fractional cube roots of the first 64 primes. */
    static const uint32_t k[64] = {
        1116352408u, 1899447441u, 3049323471u, 3921009573u, 961987163u,  1508970993u, 2453635748u,
        2870763221u, 3624381080u, 310598401u,  607225278u,  1426881987u, 1925078388u, 2162078206u,
        2614888103u, 3248222580u, 3835390401u, 4022224774u, 264347078u,  604807628u,  770255983u,
        1249150122u, 1555081692u, 1996064986u, 2554220882u, 2821834349u, 2952996808u, 3210313671u,
        3336571891u, 3584528711u, 113926993u,  338241895u,  666307205u,  773529912u,  1294757372u,
        1396182291u, 1695183700u, 1986661051u, 2177026350u, 2456956037u, 2730485921u, 2820302411u,
        3259730800u, 3345764771u, 3516065817u, 3600352804u, 4094571909u, 275423344u,  430227734u,
        506948616u,  659060556u,  883997877u,  958139571u,  1322822218u, 1537002063u, 1747873779u,
        1955562222u, 2024104815u, 2227730452u, 2361852424u, 2428436474u, 2756734187u, 3204031479u,
        3329325298u,
    };
    uint32_t w[64];
    for (size_t i = 0; i < 16; ++i)
        w[i] = (uint32_t)bytes[i * 4] << 24U | (uint32_t)bytes[i * 4 + 1] << 16U |
               (uint32_t)bytes[i * 4 + 2] << 8U | (uint32_t)bytes[i * 4 + 3];
    for (size_t i = 16; i < 64; ++i) {
        uint32_t a = w[i - 15], b = w[i - 2];
        w[i] = w[i - 16] + (rotate(a, 7) ^ rotate(a, 18) ^ (a >> 3U)) + w[i - 7] +
               (rotate(b, 17) ^ rotate(b, 19) ^ (b >> 10U));
    }
    uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], v = h[7];
    for (size_t i = 0; i < 64; ++i) {
        uint32_t t =
            v + (rotate(e, 6) ^ rotate(e, 11) ^ rotate(e, 25)) + ((e & f) ^ (~e & g)) + k[i] + w[i];
        uint32_t u = (rotate(a, 2) ^ rotate(a, 13) ^ rotate(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
        v = g;
        g = f;
        f = e;
        e = d + t;
        d = c;
        c = b;
        b = a;
        a = t + u;
    }
    h[0] += a;
    h[1] += b;
    h[2] += c;
    h[3] += d;
    h[4] += e;
    h[5] += f;
    h[6] += g;
    h[7] += v;
}
void Com_SHA256Begin(ComSHA256 *state) {
    static const uint32_t start[8] = {1779033703u, 3144134277u, 1013904242u, 2773480762u,
                                      1359893119u, 2600822924u, 528734635u,  1541459225u};
    memcpy(state->h, start, sizeof start);
    state->filled = 0;
    state->total = 0;
}
void Com_SHA256Update(ComSHA256 *state, const void *data, size_t size) {
    const uint8_t *bytes = data;
    if (!size)
        return; /* an empty part may come with no pointer at all */
    state->total += size;
    if (state->filled) {
        size_t take = 64 - state->filled;
        if (take > size)
            take = size;
        memcpy(state->pending + state->filled, bytes, take);
        state->filled += take;
        bytes += take;
        size -= take;
        if (state->filled < 64)
            return;
        block(state->h, state->pending);
        state->filled = 0;
    }
    for (; size >= 64; bytes += 64, size -= 64)
        block(state->h, bytes);
    if (size) {
        memcpy(state->pending, bytes, size);
        state->filled = size;
    }
}
void Com_SHA256End(ComSHA256 *state, char output[65]) {
    uint8_t tail[128] = {0};
    size_t rest = state->filled;
    memcpy(tail, state->pending, rest);
    tail[rest] = 128u;
    size_t n = rest < 56 ? 64 : 128;
    uint64_t bits = state->total * 8;
    for (size_t i = 0; i < 8; ++i)
        tail[n - 1 - i] = (uint8_t)(bits >> (i * 8));
    block(state->h, tail);
    if (n == 128)
        block(state->h, tail + 64);
    static const char hex[] = "0123456789abcdef";
    for (size_t i = 0; i < 32; ++i) {
        const uint32_t b = (state->h[i / 4] >> (24U - (i % 4) * 8U)) & 255U;
        output[i * 2] = hex[b >> 4U];
        output[i * 2 + 1] = hex[b & 15U];
    }
    output[64] = 0;
}
void Com_SHA256(const void *data, size_t size, char output[65]) {
    ComSHA256 state;
    Com_SHA256Begin(&state);
    Com_SHA256Update(&state, data, size);
    Com_SHA256End(&state, output);
}
