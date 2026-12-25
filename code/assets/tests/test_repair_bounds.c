/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Overflowing counts and offsets for the animation clip decoder and the two pack repairs. Every input sits in an exact
 * size heap block, so a read past it is a sanitizer report. */
#include "assets/anim_clip.h"
#include "assets/model_events.h"
#include "assets/particle_sounds.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

static void check(int ok, const char *what, int line)
{
    if (ok) return;
    (void)fprintf(stderr, "repair_bounds:%d: %s\n", line, what);
    failures++;
}
#define CHECK(x) check((x) ? 1 : 0, #x, __LINE__)

#include "anim_clip_pack.h"

/* Overwrites one word at a time with each hostile value: the decode refuses or stays inside, and leaks nothing. */
static void test_anim_words(Pack_AnimByteOrder order)
{
    static const uint32_t hostile[] = {0xFFFFFFFFu, 0x80000000u, 0xFFFFFFF8u, 0x00010000u, 0};
    uint8_t valid[2048];
    const size_t size = build_pack(valid, sizeof valid, order);
    uint8_t *copy = malloc(size);
    if (!copy) exit(2);
    for (size_t at = 0; at + 4u <= size; at += 4u) {
        for (size_t v = 0; v < sizeof hostile / sizeof *hostile; ++v) {
            memcpy(copy, valid, size);
            memcpy(copy + at, &hostile[v], 4);
            Pack_AnimClip *clip = pack_anim_clip_decode(copy, size, order, nullptr);
            pack_anim_clip_free(clip);
            Pack_AnimObjectInfo info;
            (void)pack_anim_object_info_decode(copy, size, order, &info);
        }
    }
    CHECK(pack_anim_live_blocks() == 0);
    free(copy);
}

static void test_repair_counts(void)
{
    static const uint32_t counts[] = {0, 3, 0xFFFF, 0x10001u, 0x3FFFFFFFu, 0xFFFFFFFEu, 0xFFFFFFFFu};
    for (size_t size = 8; size <= 64u; size += 8u) {
        uint8_t *pack = malloc(size);
        if (!pack) exit(2);
        for (size_t c = 0; c < sizeof counts / sizeof *counts; ++c) {
            memset(pack, 0xFF, size);
            memcpy(pack, &counts[c], 4);
            void *out = nullptr;
            size_t outSize = 0;
            const char *why = nullptr;
            CHECK(pack_model_events_repair(pack, size, &out, &outSize, nullptr, &why) == -1);
            CHECK(out == nullptr && outSize == 0 && why != nullptr);
            CHECK(pack_particle_sounds_repair(pack, size, nullptr, &why) == -1);
        }
        free(pack);
    }
}

/* A particle directory whose key and template counts overflow 32 bit products. */
static void test_particle_products(void)
{
    static const uint32_t counts[] = {0x40000000u, 0x44444445u, 0xFFFFFFFFu};
    for (size_t i = 0; i < sizeof counts / sizeof *counts; ++i) {
        const uint32_t words[12] = {3, 24, 24, 40, 48, 0, 4, counts[i], 0, 0, 60, counts[i]};
        uint32_t pack[12];
        memcpy(pack, words, sizeof pack);
        CHECK(pack_particle_sounds_repair(pack, sizeof pack, nullptr, nullptr) == -1);
        CHECK(memcmp(pack, words, sizeof pack) == 0);
    }
}

int main(void)
{
    test_anim_words(PACK_ANIM_ORDER_HOST);
    test_anim_words(PACK_ANIM_ORDER_BIG);
    test_repair_counts();
    test_particle_products();
    return failures ? 1 : 0;
}
