/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The animation clip decoder and the model cue and particle sound repairs on built packs, whole,
 * cut and damaged. */
#include "assets/anim_clip.h"
#include "assets/model_events.h"
#include "assets/particle_sounds.h"
#include "fixture.h"

#include <math.h>

typedef struct {
    uint8_t *bytes;
    size_t size;
} Blob;

static void put32(uint8_t *p, uint32_t v, Pack_AnimByteOrder order) {
    if (order == PACK_ANIM_ORDER_BIG) {
        put_be32(p, v);
    } else {
        memcpy(p, &v, 4);
    }
}

static void put16(uint8_t *p, uint16_t v, Pack_AnimByteOrder order) {
    if (order == PACK_ANIM_ORDER_BIG) {
        p[0] = (uint8_t)(v >> 8U);
        p[1] = (uint8_t)v;
    } else {
        memcpy(p, &v, 2);
    }
}

static void putf(uint8_t *p, float v, Pack_AnimByteOrder order) {
    uint32_t bits = 0;
    memcpy(&bits, &v, 4);
    put32(p, bits, order);
}

/* A directory of sections: count, count + 1 offsets, then the sections, each at a multiple of 8.
 * Frees the parts. */
static Blob directory(Blob *parts, size_t count, Pack_AnimByteOrder order) {
    const size_t head = (4U * (count + 2U) + 7U) & ~(size_t)7;
    size_t size = head;
    for (size_t i = 0; i < count; ++i) {
        size += (parts[i].size + 7U) & ~(size_t)7;
    }
    Blob out = {must_alloc(size), size};
    put32(out.bytes, (uint32_t)count, order);
    size_t at = head;
    for (size_t i = 0; i < count; ++i) {
        put32(out.bytes + 4 + 4 * i, (uint32_t)at, order);
        if (parts[i].size) {
            memcpy(out.bytes + at, parts[i].bytes, parts[i].size);
        }
        at += (parts[i].size + 7U) & ~(size_t)7;
        free(parts[i].bytes);
        parts[i] = (Blob){0};
    }
    put32(out.bytes + 4 + 4 * count, (uint32_t)at, order);
    return out;
}

static Blob blob(size_t size) {
    return (Blob){must_alloc(size), size};
}

/* ---- animation clips ---- */

static Blob channel_pack(uint32_t channels, uint32_t frames, Pack_AnimByteOrder order) {
    if (!channels) {
        Blob empty = blob(8);
        return empty;
    }
    Blob parts[8];
    for (uint32_t c = 0; c < channels; ++c) {
        parts[c] = blob((size_t)frames * 16U);
        for (size_t i = 0; i < (size_t)frames * 4U; ++i) {
            const float odd[4] = {NAN, INFINITY, -INFINITY, (float)i};
            putf(parts[c].bytes + 4 * i, odd[i % 4U], order);
        }
    }
    return directory(parts, channels, order);
}

static Blob clip_pack(uint32_t joints, uint32_t frames, uint32_t translations, uint32_t rotations,
                      int16_t reference, Pack_AnimByteOrder order) {
    Blob sections[6] = {0};
    sections[0] = blob(32);
    put16(sections[0].bytes + 28, 37, order);
    put16(sections[0].bytes + 30, 984, order);
    sections[1] = blob(8U + (size_t)joints * 4U);
    put32(sections[1].bytes, 4, order);
    put32(sections[1].bytes + 4, joints, order);
    sections[2] = blob(8U + (size_t)joints * 20U);
    put32(sections[2].bytes, 20, order);
    put32(sections[2].bytes + 4, joints, order);
    for (size_t j = 0; j < joints; ++j) {
        put16(sections[1].bytes + 8 + 4 * j, (uint16_t)reference, order);
        put16(sections[1].bytes + 10 + 4 * j, (uint16_t)-1, order);
        putf(sections[2].bytes + 8 + 20 * j, NAN, order);
        putf(sections[2].bytes + 12 + 20 * j, -INFINITY, order);
    }
    Blob motion[3];
    motion[0] = blob(32);
    put32(motion[0].bytes + 4, frames, order);
    put32(motion[0].bytes + 16, rotations, order);
    put32(motion[0].bytes + 20, translations, order);
    motion[1] = channel_pack(translations, frames, order);
    motion[2] = channel_pack(rotations, frames, order);
    sections[5] = directory(motion, 3, order);
    return directory(sections, 6, order);
}

static Pack_AnimStatus clip_status(uint32_t joints, uint32_t frames, uint32_t translations,
                                   uint32_t rotations, int16_t reference) {
    Blob pack = clip_pack(joints, frames, translations, rotations, reference, PACK_ANIM_ORDER_HOST);
    Pack_AnimStatus status = PACK_ANIM_OK;
    Pack_AnimClip *clip =
        pack_anim_clip_decode(pack.bytes, pack.size, PACK_ANIM_ORDER_HOST, &status);
    CHECK((clip != nullptr) == (status == PACK_ANIM_OK));
    pack_anim_clip_free(clip);
    CHECK(pack_anim_live_blocks() == 0);
    free(pack.bytes);
    return status;
}

static void test_clip_shapes(void) {
    /* values outside both enums, copied in as bytes */
    Pack_AnimByteOrder no_order;
    Pack_AnimStatus no_status;
    const int order_bits = 2, status_bits = 99;
    static_assert(sizeof no_order == sizeof order_bits && sizeof no_status == sizeof status_bits);
    memcpy(&no_order, &order_bits, sizeof no_order);
    memcpy(&no_status, &status_bits, sizeof no_status);
    for (int o = 0; o < 2; ++o) {
        const Pack_AnimByteOrder order = o ? PACK_ANIM_ORDER_BIG : PACK_ANIM_ORDER_HOST;
        Blob pack = clip_pack(3, 37, 2, 1, 1, order);
        Pack_AnimClip *clip = pack_anim_clip_decode(pack.bytes, pack.size, order, nullptr);
        CHECK(clip && clip->jointCount == 3 && clip->frameCount == 37);
        const float *sample = pack_anim_clip_translation(clip, 1, 36);
        CHECK(sample && isnan(sample[0]) && isinf(sample[1]) && sample[3] == 147.0F);
        CHECK(clip && isnan(clip->initial[2].position[0]) && isinf(clip->initial[2].position[1]));
        CHECK(pack_anim_clip_translation(clip, 2, 0) == nullptr);
        CHECK(pack_anim_clip_translation(clip, -1, 0) == nullptr);
        CHECK(pack_anim_clip_translation(clip, 0, 37) == nullptr);
        CHECK(pack_anim_clip_rotation(clip, 0, UINT32_MAX) == nullptr);
        CHECK(pack_anim_clip_rotation(clip, 1, 0) == nullptr);
        pack_anim_clip_free(clip);

        Pack_AnimObjectInfo info = {0};
        CHECK(pack_anim_object_info_decode(pack.bytes, pack.size, order, &info) == 1);
        CHECK(info.count == 37 && info.angle == 984);

        for (size_t n = 0; n < pack.size; ++n) {
            uint8_t *cut = must_alloc(n);
            memcpy(cut, pack.bytes, n);
            CHECK(pack_anim_clip_decode(cut, n, order, nullptr) == nullptr);
            (void)pack_anim_object_info_decode(cut, n, order, &info);
            free(cut);
        }
        static const uint8_t masks[3] = {0x01, 0x80, 0xFF};
        for (size_t at = 0; at < pack.size; ++at) {
            for (size_t m = 0; m < 3; ++m) {
                pack.bytes[at] ^= masks[m];
                pack_anim_clip_free(pack_anim_clip_decode(pack.bytes, pack.size, order, nullptr));
                pack.bytes[at] ^= masks[m];
            }
        }
        CHECK(pack_anim_live_blocks() == 0);
        CHECK(pack_anim_object_info_decode(pack.bytes, pack.size, order, nullptr) == 0);
        CHECK(pack_anim_clip_decode(pack.bytes, pack.size, no_order, nullptr) == nullptr);
        free(pack.bytes);
    }
    CHECK(clip_status(1, 1, 0, 0, -1) == PACK_ANIM_OK);
    CHECK(clip_status(PACK_ANIM_MAX_JOINTS, 1, 1, 0, 0) == PACK_ANIM_OK);
    CHECK(clip_status(PACK_ANIM_MAX_JOINTS + 1U, 1, 1, 0, 0) == PACK_ANIM_BAD_BONES);
    CHECK(clip_status(0, 1, 0, 0, -1) == PACK_ANIM_BAD_BONES);
    CHECK(clip_status(1, PACK_ANIM_MAX_FRAMES, 1, 1, 0) == PACK_ANIM_OK);
    CHECK(clip_status(1, 0, 0, 0, -1) == PACK_ANIM_BAD_HEADER);
    CHECK(clip_status(1, 1, 1, 0, 1) == PACK_ANIM_BAD_REFERENCE);
    CHECK(clip_status(1, 1, 1, 0, -2) == PACK_ANIM_BAD_REFERENCE);

    Pack_AnimStatus status = PACK_ANIM_OK;
    CHECK(pack_anim_clip_decode(nullptr, 64, PACK_ANIM_ORDER_HOST, &status) == nullptr);
    CHECK(status == PACK_ANIM_BAD_ARGUMENT);
    pack_anim_clip_free(nullptr);
    CHECK(pack_anim_clip_translation(nullptr, 0, 0) == nullptr);
    CHECK(pack_anim_clip_rotation(nullptr, 0, 0) == nullptr);
    CHECK(strcmp(pack_anim_status_name(no_status), "unknown") == 0);
}

static bool inside(const Pack_AnimFrames *f, uint32_t frames) {
    return f->rotationFirst < frames && f->rotationNext < frames && f->translationFirst < frames &&
           f->translationNext < frames;
}

static void test_frame_select(void) {
    static const uint32_t counts[] = {1, 2, 37, 984};
    static const float positions[] = {NAN,     INFINITY, -INFINITY, -0.0F, -1.5F, 0.5F,
                                      36.999F, 983.999F, 984.0F,    1e30F, -1e30F};
    static const int32_t plays[] = {INT32_MIN, -1, 0, 1, 37, 984, INT32_MAX};
    static const int32_t loops[] = {0xFFFF, 0, 1, 36, 983, -1, INT32_MAX, INT32_MIN};
    Pack_AnimClip clip = {0};
    Pack_AnimFrames frames;
    for (size_t c = 0; c < 4; ++c) {
        clip.frameCount = counts[c];
        for (size_t p = 0; p < sizeof positions / sizeof *positions; ++p) {
            for (size_t n = 0; n < sizeof plays / sizeof *plays; ++n) {
                for (size_t l = 0; l < sizeof loops / sizeof *loops; ++l) {
                    const Pack_AnimPlayState state = {positions[p], plays[n], loops[l]};
                    CHECK(pack_anim_frame_select(&clip, &state, &frames) == 1);
                    CHECK(inside(&frames, counts[c]));
                }
            }
        }
    }
    /* a looping play head advanced at 1, 37 and 984 Hz steps over ten seconds */
    static const float rates[] = {1.0F, 37.0F, 984.0F};
    clip.frameCount = 37;
    for (size_t r = 0; r < 3; ++r) {
        for (int tick = 0; tick < (int)(rates[r] * 10.0F); ++tick) {
            const float position = fmodf((float)tick * 30.0F / rates[r], 36.0F);
            const Pack_AnimPlayState state = {position, 37, 0};
            CHECK(pack_anim_frame_select(&clip, &state, &frames) == 1 && inside(&frames, 37));
            CHECK(frames.blend >= 0.0F && frames.blend < 1.0F);
            CHECK(frames.rotationFirst == (uint32_t)position);
        }
    }
    const Pack_AnimPlayState state = {0};
    CHECK(pack_anim_frame_select(nullptr, &state, &frames) == 0);
    CHECK(pack_anim_frame_select(&clip, nullptr, &frames) == 0);
    CHECK(pack_anim_frame_select(&clip, &state, nullptr) == 0);
    clip.frameCount = 0;
    CHECK(pack_anim_frame_select(&clip, &state, &frames) == 0);
}

/* ---- model sound cues ---- */

static Blob event_table(int has, uint16_t frame, uint16_t sound) {
    Blob table = blob(has ? 40 : 8);
    if (has) {
        put32(table.bytes, 28, PACK_ANIM_ORDER_HOST);
        put32(table.bytes + 4, 1, PACK_ANIM_ORDER_HOST);
        put16(table.bytes + 8, frame, PACK_ANIM_ORDER_HOST);
        put16(table.bytes + 8 + 22, sound, PACK_ANIM_ORDER_HOST);
    }
    return table;
}

/* A model bundle of seven animations: first_person holds the anchor cue, source the event to copy.
 */
static Blob bundle(int first_person, int source) {
    Blob animations[7];
    for (int a = 0; a < 7; ++a) {
        Blob parts[5] = {0};
        parts[4] = a == 1   ? event_table(source, 0, 2510)
                   : a == 6 ? event_table(first_person, 5, 2521)
                            : event_table(0, 0, 0);
        animations[a] = directory(parts, 5, PACK_ANIM_ORDER_HOST);
    }
    Blob sections[3] = {0};
    sections[2] = directory(animations, 7, PACK_ANIM_ORDER_HOST);
    return directory(sections, 3, PACK_ANIM_ORDER_HOST);
}

static int repair_events(const void *pack, size_t size, Pack_ModelEventStatus expect) {
    void *out = nullptr;
    size_t out_size = 0;
    Pack_ModelEventReport report;
    const char *why = nullptr;
    const int rc = pack_model_events_repair(pack, size, &out, &out_size, &report, &why);
    CHECK(why != nullptr);
    CHECK(rc == 0 ? out != nullptr : out == nullptr && out_size == 0);
    if (rc == 0) {
        CHECK(report.status[0] == expect);
    }
    free(out);
    return rc;
}

static void test_model_events(void) {
    Blob parts[3] = {bundle(1, 0), bundle(0, 0), bundle(0, 1)};
    Blob pack = directory(parts, 3, PACK_ANIM_ORDER_HOST);
    uint8_t *original = must_alloc(pack.size);
    memcpy(original, pack.bytes, pack.size);

    void *fixed = nullptr;
    size_t fixed_size = 0;
    CHECK(pack_model_events_repair(pack.bytes, pack.size, &fixed, &fixed_size, nullptr, nullptr) ==
          0);
    CHECK(fixed_size == pack.size + 32);
    CHECK(memcmp(original, pack.bytes, pack.size) == 0);
    CHECK(repair_events(fixed, fixed_size, PACK_MEVENT_ALREADY) == 0);
    free(fixed);

    for (size_t n = 0; n < pack.size; ++n) {
        uint8_t *cut = must_alloc(n);
        memcpy(cut, pack.bytes, n);
        CHECK(repair_events(cut, n, PACK_MEVENT_ABSENT) == -1);
        free(cut);
    }
    static const uint8_t masks[3] = {0x01, 0x80, 0xFF};
    for (size_t at = 0; at < pack.size; ++at) {
        for (size_t m = 0; m < 3; ++m) {
            pack.bytes[at] ^= masks[m];
            void *out = nullptr;
            size_t out_size = 0;
            const int rc =
                pack_model_events_repair(pack.bytes, pack.size, &out, &out_size, nullptr, nullptr);
            CHECK(rc == 0 ? out && out_size >= pack.size : !out);
            free(out);
            pack.bytes[at] ^= masks[m];
        }
    }

    Blob alone[1] = {bundle(1, 0)};
    Blob half = directory(alone, 1, PACK_ANIM_ORDER_HOST);
    CHECK(repair_events(half.bytes, half.size, PACK_MEVENT_ABSENT) == -1);
    Blob doubled[3] = {bundle(1, 0), bundle(1, 0), bundle(0, 1)};
    Blob twice = directory(doubled, 3, PACK_ANIM_ORDER_HOST);
    CHECK(repair_events(twice.bytes, twice.size, PACK_MEVENT_ABSENT) == -1);
    Blob none = directory(nullptr, 0, PACK_ANIM_ORDER_HOST);
    CHECK(repair_events(none.bytes, none.size, PACK_MEVENT_ABSENT) == 0);

    void *out = &fixed_size;
    size_t out_size = 9;
    CHECK(pack_model_events_repair(nullptr, pack.size, &out, &out_size, nullptr, nullptr) == -1);
    CHECK(out == nullptr && out_size == 0);
    CHECK(pack_model_events_repair(pack.bytes, pack.size, nullptr, &out_size, nullptr, nullptr) ==
          -1);
    CHECK(pack_model_events_repair(pack.bytes, pack.size, &out, nullptr, nullptr, nullptr) == -1);
    CHECK(pack_model_events_repair(pack.bytes, 7, &out, &out_size, nullptr, nullptr) == -1);
    free(none.bytes);
    free(twice.bytes);
    free(half.bytes);
    free(original);
    free(pack.bytes);
}

/* ---- particle sounds ---- */

static const size_t RECORD = 0xC4;

/* Freeze gun (1029): a 3 frame flash that carries the sounds and a 200 frame projectile. Scorpion
 * (1004) and the multiplayer effect it copies from (1204), both 70 frames. Template i owns record i
 * + 1 of the pool. */
static Blob particle_pack(void) {
    static const uint32_t keys[4] = {1004, 1029, 1029, 1204};
    static const uint16_t lives[4] = {70, 3, 200, 70};
    Blob sections[3] = {blob(5U * RECORD), blob(8 + 16), blob(8 + 4 * 60)};
    memset(sections[0].bytes, 0xFF, 5U * RECORD);
    put32(sections[1].bytes, 4, PACK_ANIM_ORDER_HOST);
    put32(sections[1].bytes + 4, 4, PACK_ANIM_ORDER_HOST);
    put32(sections[2].bytes, 60, PACK_ANIM_ORDER_HOST);
    put32(sections[2].bytes + 4, 4, PACK_ANIM_ORDER_HOST);
    for (size_t i = 0; i < 4; ++i) {
        put32(sections[1].bytes + 8 + 4 * i, keys[i], PACK_ANIM_ORDER_HOST);
        put32(sections[2].bytes + 8 + 60 * i + 0x18, (uint32_t)((i + 1U) * RECORD - 0x10),
              PACK_ANIM_ORDER_HOST);
        put32(sections[2].bytes + 8 + 60 * i + 0x38, (uint32_t)(2U + 2U * i), PACK_ANIM_ORDER_HOST);
        put16(sections[0].bytes + 2 + 2 * i, lives[i], PACK_ANIM_ORDER_HOST);
    }
    /* sounds of the flash (slots 3 and 4) and of the copy source (slot 3) */
    put16(sections[0].bytes + 2 * RECORD - 0x10 + 0xAE, 100, PACK_ANIM_ORDER_HOST);
    put16(sections[0].bytes + 2 * RECORD - 0x10 + 0xB0, 101, PACK_ANIM_ORDER_HOST);
    put16(sections[0].bytes + 4 * RECORD - 0x10 + 0xAE, 102, PACK_ANIM_ORDER_HOST);
    return directory(sections, 3, PACK_ANIM_ORDER_HOST);
}

static void test_particle_sounds(void) {
    Blob pack = particle_pack();
    uint8_t *original = must_alloc(pack.size);
    memcpy(original, pack.bytes, pack.size);
    /* a pack at an odd address repairs the same way */
    uint8_t *shifted = must_alloc(pack.size + 1);
    memcpy(shifted + 1, pack.bytes, pack.size);
    Pack_ParticleSoundReport report;
    const char *why = nullptr;
    CHECK(pack_particle_sounds_repair(shifted + 1, pack.size, &report, &why) == 0);
    CHECK(report.status[0] == PACK_PSOUND_APPLIED && report.status[1] == PACK_PSOUND_ABSENT);
    CHECK(report.status[2] == PACK_PSOUND_APPLIED && report.status[6] == PACK_PSOUND_ABSENT);
    CHECK(pack_particle_sounds_repair(shifted + 1, pack.size, &report, nullptr) == 0);
    CHECK(report.status[0] == PACK_PSOUND_ALREADY && report.status[2] == PACK_PSOUND_ALREADY);
    CHECK(pack_particle_sounds_repair(pack.bytes, pack.size, nullptr, nullptr) == 0);
    CHECK(memcmp(pack.bytes, shifted + 1, pack.size) == 0);
    CHECK(memcmp(pack.bytes, original, pack.size) != 0);
    free(shifted);

    for (size_t n = 0; n < pack.size; ++n) {
        uint8_t *cut = must_alloc(n);
        memcpy(cut, original, n);
        CHECK(pack_particle_sounds_repair(cut, n, &report, &why) == -1 && why && *why);
        CHECK(memcmp(cut, original, n) == 0);
        free(cut);
    }
    static const uint8_t masks[3] = {0x01, 0x80, 0xFF};
    for (size_t at = 0; at < pack.size; ++at) {
        for (size_t m = 0; m < 3; ++m) {
            memcpy(pack.bytes, original, pack.size);
            pack.bytes[at] ^= masks[m];
            const int rc = pack_particle_sounds_repair(pack.bytes, pack.size, &report, &why);
            CHECK(rc == 0 || rc == -1);
        }
    }
    CHECK(pack_particle_sounds_repair(nullptr, pack.size, nullptr, &why) == -1);
    CHECK(pack_particle_sounds_repair(original, 0, nullptr, nullptr) == -1);
    free(original);
    free(pack.bytes);
}

int main(void) {
    test_clip_shapes();
    test_frame_select();
    test_model_events();
    test_particle_sounds();
    (void)printf("assets_roundtrip_repairs: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
