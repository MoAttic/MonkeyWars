/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Slice 2C: the native animation clip decoder. Builds the expanded animation resource the game keeps (the layout
 * Polytrak2_RebuildExpandedAnimationResource writes), decodes it in both byte orders, proves the frame selection equals
 * Gastate_PrepareAnimationFrames' arithmetic, and feeds it truncated, corrupt and impossible packs. A decode that fails
 * must leave no block behind, which native_anim_live_blocks proves and ASan proves for the reads. */
#include "../../code/assets/anim_clip.h"

#include "anim_clip_pack.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The original arithmetic of Gastate_PrepareAnimationFrames, kept verbatim as the reference (float indices, times four). */
static void legacy_select(float framePosition, int frameCountState, int loopStartState, float *blend, int *rf, int *rn, int *tf,
                          int *tn) {
    float frameScale = 1.0f, frameCount = (float)(int16_t)frameCountState;
    int loopStart = loopStartState, floorFrameIndex, currentFrame, nextFrame;
    float floorFramePosition;
    if (framePosition >= 0.0f) {
        floorFrameIndex = (int)framePosition;
        floorFramePosition = (float)floorFrameIndex;
    } else {
        int t = (int)framePosition;
        floorFramePosition = (float)t;
        if (floorFramePosition != framePosition) {
            floorFrameIndex = t - 1;
            floorFramePosition = (float)floorFrameIndex;
        }
    }
    *blend = framePosition - floorFramePosition;
    if (loopStart == 0xFFFF) {
        loopStart = 0;
        if (framePosition >= 0.0f) {
            currentFrame = (int)framePosition;
        } else {
            int t = (int)framePosition;
            currentFrame = ((float)t == framePosition) ? 0 : 1;
            currentFrame = t - currentFrame;
        }
        if (frameCount <= (float)currentFrame) {
            currentFrame = 0;
        }
        nextFrame = currentFrame + 1;
        if (frameCount <= (float)nextFrame) {
            nextFrame = 0;
        }
    } else {
        if (framePosition >= 0.0f) {
            currentFrame = (int)framePosition;
        } else {
            int t = (int)framePosition;
            currentFrame = ((float)t == framePosition) ? 0 : 1;
            currentFrame = t - currentFrame;
        }
        if ((frameCount - 1.0f) <= (float)currentFrame) {
            if (((float)(unsigned)loopStart * frameScale) <= 0.0f) {
                currentFrame = (int)((float)(unsigned)loopStart * frameScale);
            } else {
                currentFrame = ((float)(int)((float)(unsigned)loopStart * frameScale) == ((float)(unsigned)loopStart * frameScale)) ? 0 : 1;
                currentFrame = currentFrame + (int)((float)(unsigned)loopStart * frameScale);
            }
        }
        nextFrame = currentFrame + 1;
        if ((frameCount - 1.0f) <= (float)nextFrame) {
            if (((float)(unsigned)loopStart * frameScale) <= 0.0f) {
                nextFrame = (int)((float)(unsigned)loopStart * frameScale);
            } else {
                nextFrame = ((float)(int)((float)(unsigned)loopStart * frameScale) == ((float)(unsigned)loopStart * frameScale)) ? 0 : 1;
                nextFrame = nextFrame + (int)((float)(unsigned)loopStart * frameScale);
            }
        }
    }
    *rf = currentFrame * 4;
    *rn = nextFrame * 4;
    if (framePosition >= 0.0f) {
        currentFrame = (int)framePosition;
    } else {
        int t = (int)framePosition;
        currentFrame = ((float)t == framePosition) ? 0 : 1;
        currentFrame = t - currentFrame;
    }
    if (frameCount <= (float)currentFrame) {
        float scaled = (float)loopStart * frameScale;
        if (scaled <= 0.0f) {
            currentFrame = (int)scaled;
            nextFrame = currentFrame + 1;
        } else {
            int t = (int)scaled;
            currentFrame = ((float)t == scaled) ? 0 : 1;
            currentFrame = currentFrame + t;
            nextFrame = currentFrame + 1;
        }
    } else {
        nextFrame = currentFrame + 1;
    }
    if (frameCount <= (float)nextFrame) {
        float scaled = (float)loopStart * frameScale;
        if (scaled <= 0.0f) {
            nextFrame = (int)scaled;
        } else {
            int t = (int)scaled;
            nextFrame = ((float)t == scaled) ? 0 : 1;
            nextFrame = nextFrame + t;
        }
    }
    *tf = currentFrame * 4;
    *tn = nextFrame * 4;
}

static void check_clip(const NativeAnimClip *clip) {
    CHECK(clip != NULL);
    CHECK(clip->jointCount == JOINTS && clip->frameCount == FRAMES);
    CHECK(clip->translationCount == TRANSLATIONS && clip->rotationCount == ROTATIONS);
    CHECK(clip->bones[0].translation == -1 && clip->bones[0].rotation == 0);
    CHECK(clip->bones[1].translation == 1 && clip->bones[1].rotation == -1);
    CHECK(clip->bones[4].translation == 1 && clip->bones[4].rotation == 0);
    CHECK(clip->initial[3].position[0] == 3.5f && clip->initial[3].position[1] == 6.0f && clip->initial[3].position[2] == -3.0f);
    CHECK(clip->initial[3].rotation[0] == 32467 && clip->initial[3].rotation[3] == 32464);
    for (uint32_t k = 0; k < TRANSLATIONS; k++) {
        for (uint32_t f = 0; f < FRAMES; f++) {
            const float *s = native_anim_clip_translation(clip, (int)k, f);
            CHECK(s != NULL);
            for (uint32_t c = 0; c < 4; c++) {
                CHECK(s[c] == sample(1, k, f, c));
            }
        }
    }
    for (uint32_t k = 0; k < ROTATIONS; k++) {
        for (uint32_t f = 0; f < FRAMES; f++) {
            const float *s = native_anim_clip_rotation(clip, (int)k, f);
            CHECK(s != NULL && s[3] == sample(2, k, f, 3));
        }
    }
    CHECK(native_anim_clip_translation(clip, -1, 0) == NULL);
    CHECK(native_anim_clip_translation(clip, TRANSLATIONS, 0) == NULL);
    CHECK(native_anim_clip_translation(clip, 0, FRAMES) == NULL);
    CHECK(native_anim_clip_rotation(clip, ROTATIONS, 0) == NULL);
    CHECK(native_anim_clip_rotation(NULL, 0, 0) == NULL);
}

static void test_select(const NativeAnimClip *clip) {
    static const float positions[] = {0.0f, 0.25f, 1.0f, 2.5f, 3.99f, 4.0f, 4.5f, 5.0f, 5.5f, 5.99f, 6.0f, -0.5f, -1.0f, -2.25f};
    static const int loops[] = {0xFFFF, 0, 1, 2, 3, 5};
    unsigned compared = 0;
    for (size_t p = 0; p < sizeof positions / sizeof *positions; p++) {
        for (size_t l = 0; l < sizeof loops / sizeof *loops; l++) {
            float blend;
            int rf, rn, tf, tn;
            legacy_select(positions[p], (int)FRAMES, loops[l], &blend, &rf, &rn, &tf, &tn);
            NativeAnimPlayState state = {positions[p], (int32_t)FRAMES, loops[l]};
            NativeAnimFrames got;
            CHECK(native_anim_frame_select(clip, &state, &got));
            CHECK(got.blend == blend);
            /* the original may read outside the table for a play head outside the clip: only those differ */
            int inside = rf >= 0 && rn >= 0 && tf >= 0 && tn >= 0 && rf < (int)FRAMES * 4 && rn < (int)FRAMES * 4 &&
                         tf < (int)FRAMES * 4 && tn < (int)FRAMES * 4;
            if (inside) {
                CHECK((int)got.rotationFirst * 4 == rf && (int)got.rotationNext * 4 == rn);
                CHECK((int)got.translationFirst * 4 == tf && (int)got.translationNext * 4 == tn);
                compared++;
            }
            CHECK(got.rotationFirst < FRAMES && got.rotationNext < FRAMES);
            CHECK(got.translationFirst < FRAMES && got.translationNext < FRAMES);
        }
    }
    CHECK(compared >= 40);
    /* a state frame count past the clip's own, an absurd play head and a loop start no frame holds stay inside the table */
    float awkward[] = {1.0e12f, -1.0e12f, NAN, INFINITY};
    for (size_t i = 0; i < 4; i++) {
        NativeAnimPlayState state = {awkward[i], 30000, 0x7FFFFFFF};
        NativeAnimFrames got;
        CHECK(native_anim_frame_select(clip, &state, &got));
        CHECK(got.rotationFirst < FRAMES && got.rotationNext < FRAMES && got.translationFirst < FRAMES &&
              got.translationNext < FRAMES);
    }
    NativeAnimFrames untouched = {7.0f, 1, 2, 3, 4};
    NativeAnimPlayState state = {1.0f, 6, 0xFFFF};
    CHECK(!native_anim_frame_select(NULL, &state, &untouched) && untouched.blend == 7.0f && untouched.translationNext == 4u);
    CHECK(!native_anim_frame_select(clip, NULL, &untouched) && !native_anim_frame_select(clip, &state, NULL));
}

static void expect_fail(const uint8_t *data, size_t length, NativeAnimByteOrder order, NativeAnimStatus want) {
    NativeAnimStatus status = NATIVE_ANIM_OK;
    NativeAnimClip *clip = native_anim_clip_decode(data, length, order, &status);
    CHECK(clip == NULL);
    CHECK(status != NATIVE_ANIM_OK);
    if (want != NATIVE_ANIM_OK) {
        CHECK(status == want);
    }
    CHECK(native_anim_live_blocks() == 0);
}

static uint32_t word_at(const uint8_t *buf, size_t at, NativeAnimByteOrder order) {
    uint32_t v;
    if (order == NATIVE_ANIM_ORDER_BIG) {
        return ((uint32_t)buf[at] << 24) | ((uint32_t)buf[at + 1] << 16) | ((uint32_t)buf[at + 2] << 8) | buf[at + 3];
    }
    memcpy(&v, buf + at, 4);
    return v;
}
static void set_word(uint8_t *buf, size_t at, uint32_t v, NativeAnimByteOrder order) {
    if (order == NATIVE_ANIM_ORDER_BIG) {
        buf[at] = (uint8_t)(v >> 24);
        buf[at + 1] = (uint8_t)(v >> 16);
        buf[at + 2] = (uint8_t)(v >> 8);
        buf[at + 3] = (uint8_t)v;
    } else {
        memcpy(buf + at, &v, 4);
    }
}

static void test_corrupt(const uint8_t *good, size_t size, NativeAnimByteOrder order) {
    uint8_t *copy = malloc(size);
    CHECK(copy != NULL);
    /* cut short at every length: ASan sees an exact-size allocation, so any read past the cut is an error */
    for (size_t cut = 0; cut < size; cut++) {
        uint8_t *exact = malloc(cut ? cut : 1);
        CHECK(exact != NULL);
        memcpy(exact, good, cut);
        NativeAnimStatus status;
        NativeAnimClip *clip = native_anim_clip_decode(exact, cut, order, &status);
        CHECK(clip == NULL && status != NATIVE_ANIM_OK);
        CHECK(native_anim_live_blocks() == 0);
        free(exact);
    }
    /* every aligned word replaced by values that are impossible for a count, an offset or a length */
    static const uint32_t poison[] = {0u, 1u, 0xFFFFFFFFu, 0x80000000u, 0x7FFFFFFFu, 0x10000u, 0xDEADBEEFu, 3u, 0xFFFFFFFCu};
    unsigned rejected = 0, accepted = 0;
    for (size_t at = 0; at + 4 <= size; at += 4) {
        for (size_t p = 0; p < sizeof poison / sizeof *poison; p++) {
            memcpy(copy, good, size);
            set_word(copy, at, poison[p], order);
            NativeAnimStatus status;
            NativeAnimClip *clip = native_anim_clip_decode(copy, size, order, &status);
            if (clip == NULL) {
                CHECK(status != NATIVE_ANIM_OK);
                CHECK(native_anim_live_blocks() == 0);
                rejected++;
            } else {
                /* changed sample or initial orientation data is legitimate: every reachable read must stay inside */
                for (uint32_t j = 0; j < clip->jointCount; j++) {
                    if (clip->bones[j].translation >= 0) {
                        CHECK(native_anim_clip_translation(clip, clip->bones[j].translation, clip->frameCount - 1u) != NULL);
                    }
                    if (clip->bones[j].rotation >= 0) {
                        CHECK(native_anim_clip_rotation(clip, clip->bones[j].rotation, clip->frameCount - 1u) != NULL);
                    }
                }
                native_anim_clip_free(clip);
                CHECK(native_anim_live_blocks() == 0);
                accepted++;
            }
        }
    }
    CHECK(rejected > 200 && accepted > 0);
    free(copy);
}

static void test_named_failures(const uint8_t *good, size_t size, NativeAnimByteOrder order) {
    uint8_t *copy = malloc(size);
    CHECK(copy != NULL);
    uint32_t secs[8];
    for (int i = 0; i < 8; i++) {
        secs[i] = word_at(good, 4u + (size_t)i * 4u, order);
    }
    memcpy(copy, good, size);
    set_word(copy, 0, 5, order); /* too few sections */
    expect_fail(copy, size, order, NATIVE_ANIM_BAD_PACK);
    memcpy(copy, good, size);
    set_word(copy, 4u + 6u * 4u, (uint32_t)size + 4u, order); /* section 6 starts past the buffer */
    expect_fail(copy, size, order, NATIVE_ANIM_BAD_PACK);
    memcpy(copy, good, size);
    set_word(copy, 4u + 3u * 4u, secs[2] - 4u, order); /* sections out of order */
    expect_fail(copy, size, order, NATIVE_ANIM_BAD_PACK);
    memcpy(copy, good, size);
    set_word(copy, secs[1] + 4, 0, order); /* no joints */
    expect_fail(copy, size, order, NATIVE_ANIM_BAD_BONES);
    memcpy(copy, good, size);
    set_word(copy, secs[1] + 4, NATIVE_ANIM_MAX_JOINTS + 1u, order);
    expect_fail(copy, size, order, NATIVE_ANIM_BAD_BONES);
    memcpy(copy, good, size);
    set_word(copy, secs[1] + 4, 0x40000000u, order); /* 4 * count wraps 32 bits */
    expect_fail(copy, size, order, NATIVE_ANIM_BAD_BONES);
    memcpy(copy, good, size);
    set_word(copy, secs[2] + 4, JOINTS + 1u, order); /* orientation count differs */
    expect_fail(copy, size, order, NATIVE_ANIM_BAD_INITIAL);
    memcpy(copy, good, size);
    set_word(copy, secs[2], 16, order); /* wrong stride */
    expect_fail(copy, size, order, NATIVE_ANIM_BAD_INITIAL);
    uint32_t motion = secs[5];
    uint32_t header = motion + word_at(good, motion + 4, order);
    memcpy(copy, good, size);
    set_word(copy, header + 4, 0, order); /* no frames */
    expect_fail(copy, size, order, NATIVE_ANIM_BAD_HEADER);
    memcpy(copy, good, size);
    set_word(copy, header + 4, NATIVE_ANIM_MAX_FRAMES + 1u, order);
    expect_fail(copy, size, order, NATIVE_ANIM_BAD_HEADER);
    memcpy(copy, good, size);
    set_word(copy, header + 4, 0xFFFFFFFFu, order);
    expect_fail(copy, size, order, NATIVE_ANIM_BAD_HEADER);
    memcpy(copy, good, size);
    set_word(copy, header + 20, 0xFFFFFFFFu, order); /* translation count */
    expect_fail(copy, size, order, NATIVE_ANIM_BAD_HEADER);
    memcpy(copy, good, size);
    set_word(copy, header + 16, NATIVE_ANIM_MAX_CHANNELS, order); /* more rotation channels than the pack holds */
    expect_fail(copy, size, order, NATIVE_ANIM_BAD_CHANNELS);
    memcpy(copy, good, size);
    set_word(copy, header + 4, FRAMES + 1u, order); /* frames longer than the channels */
    expect_fail(copy, size, order, NATIVE_ANIM_BAD_CHANNELS);
    uint32_t translations = motion + word_at(good, motion + 8, order);
    memcpy(copy, good, size);
    set_word(copy, translations + 8, word_at(good, translations + 4, order) + 4u, order); /* overlapping channels */
    expect_fail(copy, size, order, NATIVE_ANIM_BAD_CHANNELS);
    memcpy(copy, good, size);
    set_word(copy, secs[1] + 8, 0x00090002u, order); /* a bone naming channel 9 (halfword order differs per host) */
    {
        NativeAnimStatus status;
        NativeAnimClip *clip = native_anim_clip_decode(copy, size, order, &status);
        CHECK(clip == NULL && status == NATIVE_ANIM_BAD_REFERENCE);
        CHECK(native_anim_live_blocks() == 0);
    }
    CHECK(native_anim_clip_decode(NULL, size, order, NULL) == NULL);
    CHECK(native_anim_clip_decode(good, 0, order, NULL) == NULL);
    CHECK(native_anim_clip_decode(good, size, (NativeAnimByteOrder)7, NULL) == NULL);
    CHECK(native_anim_live_blocks() == 0);
    free(copy);
}

static void test_object_info(void) {
    uint8_t buf[128] = {0};
    for (int order = 0; order < 2; order++) {
        NativeAnimByteOrder o = (NativeAnimByteOrder)order;
        Out out = {buf, 0, sizeof buf, o};
        memset(buf, 0, sizeof buf);
        put32(&out, 2);
        put32(&out, 16);
        put32(&out, 48);
        put32(&out, 64);
        while (out.pos < 16) {
            put8(&out, 0);
        }
        out.pos = 16 + 0x1C;
        put16(&out, 5);
        put16(&out, 0x3F80);
        NativeAnimObjectInfo info;
        CHECK(native_anim_object_info_decode(buf, 64, o, &info) && info.count == 5 && info.angle == 0x3F80);
        CHECK(!native_anim_object_info_decode(buf, 47, o, &info));        /* the record is cut short */
        CHECK(!native_anim_object_info_decode(buf, 15, o, &info));        /* the table is cut short */
        CHECK(!native_anim_object_info_decode(NULL, 64, o, &info) && !native_anim_object_info_decode(buf, 64, o, NULL));
        Out bad = {buf, 8, sizeof buf, o};
        put32(&bad, 40); /* a section that holds fewer than 32 bytes */
        CHECK(!native_anim_object_info_decode(buf, 64, o, &info));
    }
}

/* Optional: a real resource dumped from the running game (N64C_ANIM_PACK_DIR names a folder of *.pack files in host
 * order). Each must decode, and every bone channel it names must resolve. */
static void test_dumped(void) {
    const char *dir = getenv("N64C_ANIM_PACK_LIST");
    if (dir == NULL) {
        return;
    }
    FILE *list = fopen(dir, "r");
    CHECK(list != NULL);
    char name[1024];
    unsigned decoded = 0;
    while (fgets(name, sizeof name, list) != NULL) {
        name[strcspn(name, "\r\n")] = 0;
        FILE *f = fopen(name, "rb");
        CHECK(f != NULL);
        CHECK(fseek(f, 0, SEEK_END) == 0);
        long length = ftell(f);
        CHECK(length > 0 && fseek(f, 0, SEEK_SET) == 0);
        uint8_t *bytes = malloc((size_t)length);
        CHECK(bytes != NULL && fread(bytes, 1, (size_t)length, f) == (size_t)length);
        fclose(f);
        NativeAnimStatus status;
        NativeAnimClip *clip = native_anim_clip_decode(bytes, (size_t)length, NATIVE_ANIM_ORDER_HOST, &status);
        if (clip == NULL) {
            fprintf(stderr, "%s: %s\n", name, native_anim_status_name(status));
        }
        CHECK(clip != NULL);
        native_anim_clip_free(clip);
        free(bytes);
        decoded++;
    }
    fclose(list);
    CHECK(decoded > 0 && native_anim_live_blocks() == 0);
    printf("anim_clip: %u dumped resources decoded\n", decoded);
}

int main(void) {
    enum { CAP = 16384 };
    static uint8_t host[CAP], big[CAP];
    size_t hostSize = build_pack(host, CAP, NATIVE_ANIM_ORDER_HOST);
    size_t bigSize = build_pack(big, CAP, NATIVE_ANIM_ORDER_BIG);
    CHECK(hostSize == bigSize);

    NativeAnimStatus status = NATIVE_ANIM_BAD_ARGUMENT;
    NativeAnimClip *hostClip = native_anim_clip_decode(host, hostSize, NATIVE_ANIM_ORDER_HOST, &status);
    CHECK(status == NATIVE_ANIM_OK);
    check_clip(hostClip);
    NativeAnimClip *bigClip = native_anim_clip_decode(big, bigSize, NATIVE_ANIM_ORDER_BIG, &status);
    check_clip(bigClip);
    CHECK(memcmp(hostClip->storage, bigClip->storage, (size_t)(TRANSLATIONS + ROTATIONS) * FRAMES * 16u) == 0);
    test_select(hostClip);
    native_anim_clip_free(hostClip);
    native_anim_clip_free(bigClip);
    native_anim_clip_free(NULL);
    CHECK(native_anim_live_blocks() == 0);

    test_named_failures(host, hostSize, NATIVE_ANIM_ORDER_HOST);
    test_named_failures(big, bigSize, NATIVE_ANIM_ORDER_BIG);
    test_corrupt(host, hostSize, NATIVE_ANIM_ORDER_HOST);
    test_corrupt(big, bigSize, NATIVE_ANIM_ORDER_BIG);
    test_object_info();
    NativeAnimObjectInfo info;
    CHECK(native_anim_object_info_decode(host, hostSize, NATIVE_ANIM_ORDER_HOST, &info) && info.count == 9 && info.angle == 0x3F80);
    CHECK(native_anim_object_info_decode(big, bigSize, NATIVE_ANIM_ORDER_BIG, &info) && info.count == 9 && info.angle == 0x3F80);
    test_dumped();
    CHECK(native_anim_live_blocks() == 0);
    puts("anim_clip: ok");
    return 0;
}
