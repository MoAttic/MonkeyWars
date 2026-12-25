/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Mutated animation packs, extreme play heads, and random directories fed to the two pack repairs.
 */
#include "assets/anim_clip.h"
#include "assets/model_events.h"
#include "assets/particle_sounds.h"

#include <float.h>
#include <limits.h>
#include <math.h>

#include "deep_check.h"
#define CHECK(x) EXPECT(x)
#include "anim_clip_pack.h"

static void play_heads(const Pack_AnimClip *clip) {
    static const float positions[] = {0.0f,  -0.0f,   -0.5f,    5.5f,     1e9f,
                                      -1e9f, FLT_MAX, -FLT_MAX, INFINITY, -INFINITY,
                                      NAN,   1e-45f,  -1e-45f,  1337.77f};
    static const int32_t counts[] = {INT32_MIN, -1, 0, 1, 6, 419, INT32_MAX};
    static const int32_t loops[] = {INT32_MIN, -1, 0, 3, 0xFFFF, 0x10000, INT32_MAX};
    for (size_t p = 0; p < sizeof positions / sizeof *positions; ++p) {
        for (size_t c = 0; c < sizeof counts / sizeof *counts; ++c) {
            for (size_t l = 0; l < sizeof loops / sizeof *loops; ++l) {
                const Pack_AnimPlayState state = {positions[p], counts[c], loops[l]};
                Pack_AnimFrames frames;
                EXPECT(pack_anim_frame_select(clip, &state, &frames) == 1);
                EXPECT(frames.rotationFirst < clip->frameCount &&
                       frames.rotationNext < clip->frameCount);
                EXPECT(frames.translationFirst < clip->frameCount &&
                       frames.translationNext < clip->frameCount);
            }
        }
    }
}

static void walk(const Pack_AnimClip *clip) {
    for (uint32_t j = 0; j < clip->jointCount; ++j) {
        const Pack_AnimBonePair pair = clip->bones[j];
        EXPECT(pair.translation == -1 || (uint32_t)pair.translation < clip->translationCount);
        EXPECT(pair.rotation == -1 || (uint32_t)pair.rotation < clip->rotationCount);
    }
    volatile float sink = 0;
    for (int c = 0; c < (int)clip->translationCount; ++c)
        sink = pack_anim_clip_translation(clip, c, clip->frameCount - 1u)[3];
    for (int c = 0; c < (int)clip->rotationCount; ++c)
        sink = pack_anim_clip_rotation(clip, c, clip->frameCount - 1u)[3];
    (void)sink;
}

static void animation(Pack_AnimByteOrder order) {
    uint8_t valid[2048];
    const size_t size = build_pack(valid, sizeof valid, order);
    EXPECT(size > 0);
    if (size == 0)
        return;
    Pack_AnimStatus status = PACK_ANIM_BAD_PACK;
    Pack_AnimClip *clip = pack_anim_clip_decode(valid, size, order, &status);
    EXPECT(clip != NULL && status == PACK_ANIM_OK);
    if (!clip)
        return;
    walk(clip);
    play_heads(clip);
    EXPECT(pack_anim_clip_translation(clip, -1, 0) == NULL);
    EXPECT(pack_anim_clip_translation(clip, INT_MAX, 0) == NULL);
    EXPECT(pack_anim_clip_rotation(clip, 0, UINT32_MAX) == NULL);
    Pack_AnimFrames frames;
    EXPECT(!pack_anim_frame_select(clip, NULL, &frames) &&
           !pack_anim_frame_select(NULL, NULL, NULL));
    pack_anim_clip_free(clip);

    for (size_t n = 0; n < size; ++n) {
        uint8_t *cut = deep_copy(valid, n);
        EXPECT(pack_anim_clip_decode(cut, n, order, &status) == NULL && status != PACK_ANIM_OK);
        free(cut);
    }
    uint32_t state = 1999;
    for (int round = 0; round < 20000; ++round) {
        uint8_t *bad = deep_copy(valid, size);
        for (int k = 0; k <= round % 3; ++k)
            bad[deep_next(&state) % size] = (uint8_t)deep_next(&state);
        clip = pack_anim_clip_decode(bad, size, order, NULL);
        if (clip)
            walk(clip);
        pack_anim_clip_free(clip);
        Pack_AnimObjectInfo info;
        (void)pack_anim_object_info_decode(bad, size, order, &info);
        free(bad);
    }
    EXPECT(pack_anim_live_blocks() == 0);
}

/* A byte order no enumerator names, as a corrupt caller would hand it over. */
static Pack_AnimByteOrder raw_order(int number) {
    Pack_AnimByteOrder order;
    _Static_assert(sizeof order == sizeof number, "order is int sized");
    memcpy(&order, &number, sizeof order);
    return order;
}

static void animation_arguments(void) {
    Pack_AnimStatus status = PACK_ANIM_OK;
    EXPECT(pack_anim_clip_decode(NULL, 100, PACK_ANIM_ORDER_HOST, &status) == NULL);
    EXPECT(status == PACK_ANIM_BAD_ARGUMENT);
    const uint8_t byte = 0;
    EXPECT(pack_anim_clip_decode(&byte, 1, raw_order(2), NULL) == NULL);
    EXPECT(!pack_anim_object_info_decode(NULL, 8, PACK_ANIM_ORDER_HOST, NULL));
    for (int s = PACK_ANIM_OK; s <= PACK_ANIM_OUT_OF_MEMORY; ++s)
        EXPECT(strcmp(pack_anim_status_name((Pack_AnimStatus)s), "unknown") != 0);
    const int past = 99;
    Pack_AnimStatus unnamed;
    memcpy(&unnamed, &past, sizeof unnamed);
    EXPECT(strcmp(pack_anim_status_name(unnamed), "unknown") == 0);
    pack_anim_clip_free(NULL);
}

/* A well formed directory of the given section sizes, filled with small random words that look like
 * counts and offsets. */
static size_t directory(uint8_t *out, uint32_t sections, uint32_t *state) {
    size_t at = (4u * ((size_t)sections + 2u) + 7u) & ~(size_t)7;
    memset(out, 0, at);
    memcpy(out, &sections, 4);
    for (uint32_t i = 0; i < sections; ++i) {
        const uint32_t offset = (uint32_t)at;
        memcpy(out + 4 + (size_t)i * 4u, &offset, 4);
        const uint32_t words = 2u + deep_next(state) % 40u * 2u;
        for (uint32_t w = 0; w < words; ++w) {
            const uint32_t pick = deep_next(state);
            const uint32_t value = pick % 4u == 0 ? pick : pick % 4u == 1 ? 60u : pick % 9u;
            memcpy(out + at, &value, 4);
            at += 4;
        }
    }
    const uint32_t end = (uint32_t)at;
    memcpy(out + 4 + (size_t)sections * 4u, &end, 4);
    return at;
}

static void repairs(void) {
    static uint8_t built[4096];
    uint32_t state = 419;
    for (int round = 0; round < 20000; ++round) {
        const size_t size = directory(built, 1u + deep_next(&state) % 4u, &state);
        if (round % 2)
            built[deep_next(&state) % size] ^= (uint8_t)deep_next(&state);
        uint8_t *pack = deep_copy(built, size);
        void *out = NULL;
        size_t out_size = 0;
        const char *why = NULL;
        const int rc = pack_model_events_repair(pack, size, &out, &out_size, NULL, &why);
        EXPECT(rc == 0 ? out != NULL && out_size >= size : out == NULL && why != NULL);
        EXPECT(memcmp(pack, built, size) == 0);
        free(out);
        (void)pack_particle_sounds_repair(pack, size, NULL, NULL);
        free(pack);
    }
    void *out = (void *)built;
    size_t out_size = 1;
    EXPECT(pack_model_events_repair(NULL, 8, &out, &out_size, NULL, NULL) == -1 && out == NULL &&
           out_size == 0);
    EXPECT(pack_model_events_repair(built, 7, &out, &out_size, NULL, NULL) == -1);
    EXPECT(pack_model_events_repair(built, SIZE_MAX, &out, &out_size, NULL, NULL) == -1);
    EXPECT(pack_model_events_repair(built, 8, NULL, &out_size, NULL, NULL) == -1);
    EXPECT(pack_model_events_repair(built, 8, &out, NULL, NULL, NULL) == -1);
    EXPECT(pack_particle_sounds_repair(NULL, 100, NULL, NULL) == -1);
    EXPECT(pack_particle_sounds_repair(built, SIZE_MAX, NULL, NULL) == -1);
}

int main(void) {
    animation(PACK_ANIM_ORDER_HOST);
    animation(PACK_ANIM_ORDER_BIG);
    animation_arguments();
    repairs();
    return deep_failures ? 1 : 0;
}
