/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Layer 1: the shared hash against its published values, and the shared curves over their ranges. */
#include "qcommon/com_curves.h"
#include "qcommon/com_hash.h"
#include "test_check.h"

#include <math.h>
#include <stdint.h>
#include <string.h>

static uint32_t text32(const char *text) { return Com_Fnv32Bytes(COM_FNV32_OFFSET, text, strlen(text)); }

static uint64_t text64(const char *text) { return Com_Fnv64Bytes(COM_FNV64_OFFSET, text, strlen(text)); }

static void hashes(void) {
    Test_Check(text32("") == UINT32_C(0x811c9dc5) && text32("a") == UINT32_C(0xe40c292c) &&
                   text32("foobar") == UINT32_C(0xbf9cf968),
               "the published 32 bit values");
    Test_Check(text64("") == UINT64_C(0xcbf29ce484222325) && text64("a") == UINT64_C(0xaf63dc4c8601ec8c) &&
                   text64("foobar") == UINT64_C(0x85944171f73967e8),
               "the published 64 bit values");
    Test_Check(Com_Fnv32Bytes(text32("foo"), "bar", 3) == text32("foobar") &&
                   Com_Fnv64Bytes(text64("foo"), "bar", 3) == text64("foobar"),
               "two pieces make the hash of the whole");
    Test_Check(Com_Fnv32(COM_FNV32_OFFSET, 'a') == text32("a") && Com_Fnv64(COM_FNV64_OFFSET, 'a') == text64("a"),
               "one step is one byte");
    Test_Check(Com_Fnv32Bytes(COM_FNV32_OFFSET, nullptr, 0) == COM_FNV32_OFFSET &&
                   Com_Fnv64Bytes(COM_FNV64_OFFSET, nullptr, 0) == COM_FNV64_OFFSET,
               "no bytes leave the hash");
}

static void curve_round_trip(void) {
    int kept = 0;
    for (int step = 0; step < 256; ++step) {
        const float screen = (float)step / 255.0f;
        kept += lroundf(Com_LinearToSrgb(Com_SrgbToLinear(screen)) * 255.0f) == step;
    }
    Test_Check(kept == 256, "every one of the 256 steps comes back");
    Test_Check(Com_SrgbToLinear(0.0f) == 0.0f && fabsf(Com_SrgbToLinear(1.0f) - 1.0f) < 1.0e-6f &&
                   fabsf(Com_SrgbToLinear(0.5f) - 0.214041f) < 1.0e-5f,
               "the ends and the middle of the curve");
}

static void smoothstep(void) {
    Test_Check(Com_Smoothstep(0.0f) == 0.0f && Com_Smoothstep(1.0f) == 1.0f && Com_Smoothstep(0.5f) == 0.5f,
               "both ends and the middle");
    Test_Check(Com_Smoothstep(0.001f) < 0.001f && Com_Smoothstep(0.999f) > 0.999f, "it is flat at both ends");
}

int main(void) {
    hashes();
    curve_round_trip();
    smoothstep();
    return 0;
}
