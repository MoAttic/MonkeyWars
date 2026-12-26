/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Hostile inputs of the animation clip, model event, particle sound, GLB model and texture readers. Truncated inputs sit
 * in exact size heap blocks, so a read past one is a sanitizer report. */
#include "assets/anim_clip.h"
#include "assets/model_events.h"
#include "assets/pack_model.h"
#include "assets/pack_texture.h"
#include "assets/particle_sounds.h"
#include "../test_text.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

static void check(int ok, const char *what, int line)
{
    if (ok) return;
    (void)fprintf(stderr, "assets_parsers_edges:%d: %s\n", line, what);
    failures++;
}
#define CHECK(x) check((x) ? 1 : 0, #x, __LINE__)

/* ---- the VFS seams the readers call ---- */

struct MoTechVfs {
    const void *data; /* the one file, nullptr for none */
    size_t size;
    char asked[96]; /* the last path asked for */
};

int motech_vfs_read(const MoTechVfs *vfs, const char *path, void **data, size_t *size)
{
    MoTechVfs *log = (MoTechVfs *)vfs;
    Test_Text(log->asked, sizeof log->asked, "%s", path);
    if (!vfs->data) return MOTECH_ERR_NOT_FOUND;
    void *copy = malloc(vfs->size ? vfs->size : 1u);
    if (!copy) return MOTECH_ERR_NOMEM;
    if (vfs->size) memcpy(copy, vfs->data, vfs->size);
    *data = copy;
    *size = vfs->size;
    return MOTECH_OK;
}

void motech_vfs_free(void *data)
{
    free(data);
}

const char *motech_status_name(int status)
{
    return status == MOTECH_OK ? "ok" : "error";
}

bool motech_pack_name_valid(const char *name)
{
    return name[0] != '\0' && strchr(name, '/') == nullptr;
}

bool motech_pack_path_valid(const char *path)
{
    return path[0] != '\0' && path[0] != '/';
}

/* An exact size heap copy of the first size bytes. */
static uint8_t *exact(const void *data, size_t size)
{
    uint8_t *copy = malloc(size ? size : 1u);
    if (!copy) exit(2);
    if (size) memcpy(copy, data, size);
    return copy;
}

static void put_word(uint8_t *at, uint32_t value, Pack_AnimByteOrder order)
{
    if (order == PACK_ANIM_ORDER_HOST) {
        memcpy(at, &value, sizeof value);
        return;
    }
    for (unsigned i = 0; i < 4u; i++) at[i] = (uint8_t)(value >> (24u - 8u * i));
}

static void put_half(uint8_t *at, uint16_t value, Pack_AnimByteOrder order)
{
    if (order == PACK_ANIM_ORDER_HOST) {
        memcpy(at, &value, sizeof value);
        return;
    }
    at[0] = (uint8_t)(value >> 8u);
    at[1] = (uint8_t)value;
}

static void put_words(uint8_t *at, const uint32_t *words, size_t count, Pack_AnimByteOrder order)
{
    for (size_t i = 0; i < count; i++) put_word(at + i * 4u, words[i], order);
}

/* ---- animation clips ---- */

enum {
    ANIM_FRAMES = 4,
    ANIM_INFO = 32,
    ANIM_BONES = ANIM_INFO + 32,
    ANIM_INITIAL = ANIM_BONES + 12,
    ANIM_MOTION = ANIM_INITIAL + 28,
    ANIM_HEADER = ANIM_MOTION + 20,
    ANIM_CHANNEL = 16 + ANIM_FRAMES * 16,
    ANIM_TRANSLATION = ANIM_HEADER + 32,
    ANIM_ROTATION = ANIM_TRANSLATION + ANIM_CHANNEL,
    ANIM_SIZE = ANIM_ROTATION + ANIM_CHANNEL
};

/* One joint, one translation and one rotation channel of four frames. */
static void build_clip(uint8_t pack[ANIM_SIZE], Pack_AnimByteOrder order)
{
    memset(pack, 0, ANIM_SIZE);
    const uint32_t table[8] = {6, ANIM_INFO, ANIM_BONES, ANIM_INITIAL, ANIM_MOTION, ANIM_MOTION, ANIM_MOTION, ANIM_SIZE};
    put_words(pack, table, 8, order);
    put_half(pack + ANIM_INFO + 0x1C, 7, order);
    put_half(pack + ANIM_INFO + 0x1E, 0x3F80, order);
    const uint32_t bones[2] = {4, 1};
    put_words(pack + ANIM_BONES, bones, 2, order);
    const uint32_t initial[2] = {20, 1};
    put_words(pack + ANIM_INITIAL, initial, 2, order);
    const uint32_t motion[5] = {3, 20, 20 + 32, 20 + 32 + ANIM_CHANNEL, ANIM_SIZE - ANIM_MOTION};
    put_words(pack + ANIM_MOTION, motion, 5, order);
    put_word(pack + ANIM_HEADER + 4, ANIM_FRAMES, order);
    put_word(pack + ANIM_HEADER + 16, 1, order);
    put_word(pack + ANIM_HEADER + 20, 1, order);
    const uint32_t channel[3] = {1, 16, ANIM_CHANNEL};
    put_words(pack + ANIM_TRANSLATION, channel, 3, order);
    put_words(pack + ANIM_ROTATION, channel, 3, order);
}

static Pack_AnimStatus clip_status(const uint8_t *data, size_t size, Pack_AnimByteOrder order)
{
    Pack_AnimStatus status = PACK_ANIM_OK;
    Pack_AnimClip *clip = pack_anim_clip_decode(data, size, order, &status);
    CHECK((clip != nullptr) == (status == PACK_ANIM_OK));
    pack_anim_clip_free(clip);
    CHECK(pack_anim_live_blocks() == 0);
    return status;
}

/* One hostile word at a byte offset of a valid pack. */
typedef struct {
    size_t at;
    uint32_t value;
    Pack_AnimStatus expected;
} Patch;

static void test_clip_refusals(Pack_AnimByteOrder order)
{
    uint8_t pack[ANIM_SIZE];
    build_clip(pack, order);
    CHECK(clip_status(pack, sizeof pack, order) == PACK_ANIM_OK);
    CHECK(clip_status(nullptr, sizeof pack, order) == PACK_ANIM_BAD_ARGUMENT);
    for (size_t size = 0; size < sizeof pack; size++) {
        uint8_t *cut = exact(pack, size);
        CHECK(clip_status(cut, size, order) != PACK_ANIM_OK);
        Pack_AnimObjectInfo info;
        CHECK(!pack_anim_object_info_decode(cut, size, order, &info)); /* the end offset lies past the cut */
        free(cut);
    }
    uint8_t ones[ANIM_SIZE];
    memset(ones, 0xFF, sizeof ones);
    CHECK(clip_status(ones, sizeof ones, order) == PACK_ANIM_BAD_PACK);

    static const Patch patches[] = {
        {0, 5, PACK_ANIM_BAD_PACK},
        {0, 65, PACK_ANIM_BAD_PACK},
        {0, UINT32_MAX, PACK_ANIM_BAD_PACK},
        {4, ANIM_INFO + 1, PACK_ANIM_BAD_PACK},
        {ANIM_BONES, 8, PACK_ANIM_BAD_BONES},
        {ANIM_BONES + 4, 0, PACK_ANIM_BAD_BONES},
        {ANIM_BONES + 4, PACK_ANIM_MAX_JOINTS + 1u, PACK_ANIM_BAD_BONES},
        {ANIM_BONES + 4, UINT32_MAX, PACK_ANIM_BAD_BONES},
        {ANIM_INITIAL + 4, 2, PACK_ANIM_BAD_INITIAL},
        {ANIM_MOTION, 2, PACK_ANIM_BAD_MOTION},
        {ANIM_HEADER + 4, 0, PACK_ANIM_BAD_HEADER},
        {ANIM_HEADER + 4, PACK_ANIM_MAX_FRAMES + 1u, PACK_ANIM_BAD_HEADER},
        {ANIM_HEADER + 16, UINT32_MAX, PACK_ANIM_BAD_HEADER},
        {ANIM_HEADER + 20, PACK_ANIM_MAX_CHANNELS + 1u, PACK_ANIM_BAD_HEADER},
        {ANIM_TRANSLATION, 2, PACK_ANIM_BAD_CHANNELS},
        {ANIM_ROTATION + 4, UINT32_MAX - 3u, PACK_ANIM_BAD_CHANNELS},
        {ANIM_HEADER + 4, ANIM_FRAMES + 1, PACK_ANIM_BAD_CHANNELS},
    };
    for (size_t i = 0; i < sizeof patches / sizeof *patches; i++) {
        build_clip(pack, order);
        put_word(pack + patches[i].at, patches[i].value, order);
        CHECK(clip_status(pack, sizeof pack, order) == patches[i].expected);
    }
    build_clip(pack, order);
    put_half(pack + ANIM_BONES + 8, 1, order); /* one past the last translation channel */
    CHECK(clip_status(pack, sizeof pack, order) == PACK_ANIM_BAD_REFERENCE);
    put_half(pack + ANIM_BONES + 8, 0xFFFE, order);
    CHECK(clip_status(pack, sizeof pack, order) == PACK_ANIM_BAD_REFERENCE);

    /* Both channel caps at the frame cap ask for more sample bytes than a clip may hold. */
    build_clip(pack, order);
    put_word(pack + ANIM_HEADER + 4, PACK_ANIM_MAX_FRAMES, order);
    put_word(pack + ANIM_HEADER + 16, PACK_ANIM_MAX_CHANNELS, order);
    put_word(pack + ANIM_HEADER + 20, PACK_ANIM_MAX_CHANNELS, order);
    CHECK(clip_status(pack, sizeof pack, order) == PACK_ANIM_BAD_HEADER);
}

static void test_clip_access(void)
{
    uint8_t pack[ANIM_SIZE];
    build_clip(pack, PACK_ANIM_ORDER_BIG);
    Pack_AnimObjectInfo info = {0};
    CHECK(pack_anim_object_info_decode(pack, sizeof pack, PACK_ANIM_ORDER_BIG, &info));
    CHECK(info.count == 7 && info.angle == 0x3F80);
    CHECK(!pack_anim_object_info_decode(nullptr, sizeof pack, PACK_ANIM_ORDER_BIG, &info));
    CHECK(!pack_anim_object_info_decode(pack, sizeof pack, PACK_ANIM_ORDER_BIG, nullptr));
    CHECK(!pack_anim_object_info_decode(pack, 0, PACK_ANIM_ORDER_BIG, &info));

    Pack_AnimClip *clip = pack_anim_clip_decode(pack, sizeof pack, PACK_ANIM_ORDER_BIG, nullptr);
    CHECK(clip != nullptr);
    if (!clip) return;
    CHECK(pack_anim_clip_translation(clip, 0, ANIM_FRAMES - 1) != nullptr);
    CHECK(pack_anim_clip_translation(clip, -1, 0) == nullptr && pack_anim_clip_translation(clip, 1, 0) == nullptr);
    CHECK(pack_anim_clip_rotation(clip, 0, ANIM_FRAMES) == nullptr);
    CHECK(pack_anim_clip_rotation(clip, 0, UINT32_MAX) == nullptr);
    CHECK(pack_anim_clip_translation(nullptr, 0, 0) == nullptr && pack_anim_clip_rotation(nullptr, 0, 0) == nullptr);
    pack_anim_clip_free(clip);
    pack_anim_clip_free(nullptr);
    CHECK(pack_anim_live_blocks() == 0);
    const unsigned raw = 99;
    Pack_AnimStatus odd;
    _Static_assert(sizeof odd == sizeof raw, "a status is the size of its raw value");
    memcpy(&odd, &raw, sizeof odd);
    CHECK(strcmp(pack_anim_status_name(odd), "unknown") == 0);
}

static bool inside(const Pack_AnimFrames *f, uint32_t frames)
{
    return f->rotationFirst < frames && f->rotationNext < frames && f->translationFirst < frames &&
           f->translationNext < frames;
}

/* The frame selection reads only the frame count of the clip. */
static void test_frame_select(void)
{
    const Pack_AnimClip clip = {.frameCount = ANIM_FRAMES};
    const Pack_AnimClip empty = {0};
    Pack_AnimPlayState state = {0.0f, ANIM_FRAMES, 0xFFFF};
    Pack_AnimFrames frames = {0};
    CHECK(!pack_anim_frame_select(nullptr, &state, &frames));
    CHECK(!pack_anim_frame_select(&clip, nullptr, &frames));
    CHECK(!pack_anim_frame_select(&clip, &state, nullptr));
    CHECK(!pack_anim_frame_select(&empty, &state, &frames));

    static const float positions[] = {NAN, INFINITY, -INFINITY, -1.0f, -0.25f, -1.0e30f, 1.0e30f, 3.5f, 4.0f};
    static const int32_t counts[] = {INT32_MIN, -1, 0, 1, ANIM_FRAMES, 1337, INT32_MAX};
    static const int32_t loops[] = {INT32_MIN, -1, 0, 1, 0xFFFF, INT32_MAX};
    for (size_t p = 0; p < sizeof positions / sizeof *positions; p++) {
        for (size_t c = 0; c < sizeof counts / sizeof *counts; c++) {
            for (size_t l = 0; l < sizeof loops / sizeof *loops; l++) {
                state = (Pack_AnimPlayState){positions[p], counts[c], loops[l]};
                CHECK(pack_anim_frame_select(&clip, &state, &frames) && inside(&frames, clip.frameCount));
            }
        }
    }

    state = (Pack_AnimPlayState){-0.25f, ANIM_FRAMES, 0xFFFF};
    CHECK(pack_anim_frame_select(&clip, &state, &frames) && frames.blend == 0.75f && frames.rotationFirst == 0);
    state = (Pack_AnimPlayState){3.5f, ANIM_FRAMES, 0xFFFF};
    CHECK(pack_anim_frame_select(&clip, &state, &frames) && frames.rotationFirst == 3 && frames.rotationNext == 0);
    state = (Pack_AnimPlayState){2.5f, ANIM_FRAMES, 1};
    CHECK(pack_anim_frame_select(&clip, &state, &frames) && frames.rotationFirst == 2 && frames.rotationNext == 1 &&
          frames.translationFirst == 2 && frames.translationNext == 3);

    /* One second of a 30 frame per second clip stepped at a slow and a fast tick rate. */
    static const int rates[] = {37, 984};
    for (size_t r = 0; r < sizeof rates / sizeof *rates; r++) {
        for (int tick = 0; tick < rates[r]; tick++) {
            state = (Pack_AnimPlayState){30.0f * (float)tick / (float)rates[r], ANIM_FRAMES, 0xFFFF};
            CHECK(pack_anim_frame_select(&clip, &state, &frames) && inside(&frames, clip.frameCount));
            CHECK(frames.blend >= 0.0f && frames.blend < 1.0f);
            CHECK(frames.rotationFirst == (uint32_t)(30 * tick / rates[r] < ANIM_FRAMES ? 30 * tick / rates[r] : 0));
        }
    }
}

/* ---- model events ---- */

static int events_status(const void *pack, size_t size, const char *reason)
{
    void *out = &failures;
    size_t outSize = 99;
    Pack_ModelEventReport report;
    memset(&report, 0xFF, sizeof report);
    const char *why = nullptr;
    const int rc = pack_model_events_repair(pack, size, &out, &outSize, &report, &why);
    CHECK(report.status[0] == PACK_MEVENT_ABSENT);
    if (rc == 0) {
        CHECK(pack != nullptr && out != nullptr && outSize == size && memcmp(out, pack, size) == 0);
        free(out);
    } else {
        CHECK(out == nullptr && outSize == 0 && why != nullptr && strcmp(why, reason) == 0);
    }
    return rc;
}

static void test_model_events(void)
{
    const uint32_t empty[2] = {0, 8};
    CHECK(events_status(empty, sizeof empty, "") == 0);
    CHECK(events_status(nullptr, sizeof empty, "arguments") == -1);
    CHECK(events_status(empty, 0, "arguments") == -1);
    CHECK(events_status(empty, 7, "arguments") == -1);
    void *out = nullptr;
    size_t outSize = 0;
    CHECK(pack_model_events_repair(empty, sizeof empty, nullptr, &outSize, nullptr, nullptr) == -1);
    CHECK(pack_model_events_repair(empty, sizeof empty, &out, nullptr, nullptr, nullptr) == -1 && out == nullptr);

    static const uint32_t bad[][4] = {
        {0, 9, 0, 0},                /* the end is not aligned */
        {0, 8, 0, 0},                /* the end is inside the pack */
        {1, 16, 24, 0},              /* the end is past the pack */
        {1, 8, 16, 0},               /* a section starts in the offset list */
        {65537, 8, 16, 0},           /* more sections than allowed */
        {UINT32_MAX, 8, 16, 0},      /* a count that overflows the offset list */
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; i++) {
        uint8_t *pack = exact(bad[i], sizeof bad[i]);
        CHECK(events_status(pack, sizeof bad[i], "directory") == -1);
        free(pack);
    }
    uint8_t ones[64];
    memset(ones, 0xFF, sizeof ones);
    CHECK(events_status(ones, sizeof ones, "directory") == -1);

    /* One bundle that is no directory is not a bundle of the rule. */
    const uint32_t other[6] = {1, 16, 24, 0, 0xFFFFFFFFu, 0xFFFFFFFFu};
    CHECK(events_status(other, sizeof other, "") == 0);
}

/* ---- particle sounds ---- */

enum { SOUND_PACK = 120, SOUND_KEYS = 32, SOUND_TEMPLATES = 48, SOUND_TEMPLATE = SOUND_TEMPLATES + 8 };

/* One template of one key, with an eight byte component pool. */
static void build_sounds(uint32_t pack[SOUND_PACK / 4], uint32_t key)
{
    memset(pack, 0, SOUND_PACK);
    const uint32_t head[5] = {3, 24, SOUND_KEYS, SOUND_TEMPLATES, SOUND_PACK};
    memcpy(pack, head, sizeof head);
    pack[SOUND_KEYS / 4] = 4;
    pack[SOUND_KEYS / 4 + 1] = 1;
    pack[SOUND_KEYS / 4 + 2] = key;
    pack[SOUND_TEMPLATES / 4] = 60;
    pack[SOUND_TEMPLATES / 4 + 1] = 1;
}

/* Runs the repair on an exact size copy, which a refusal or an absent rule must leave untouched. */
static int sounds_status(const void *pack, size_t size, const char *reason)
{
    uint8_t *copy = exact(pack, size);
    Pack_ParticleSoundReport report;
    const char *why = nullptr;
    const int rc = pack_particle_sounds_repair(copy, size, &report, &why);
    CHECK(why != nullptr && strcmp(why, reason) == 0);
    CHECK(memcmp(copy, pack, size) == 0);
    for (size_t i = 0; i < PACK_PSOUND_RULES; i++) CHECK(report.status[i] == PACK_PSOUND_ABSENT);
    free(copy);
    return rc;
}

/* One word of a valid pack replaced, and the check that refuses it. */
typedef struct {
    size_t at;
    uint32_t value;
    const char *reason;
} SoundPatch;

static void test_particle_sounds(void)
{
    uint32_t pack[SOUND_PACK / 4];
    build_sounds(pack, 1);
    CHECK(sounds_status(pack, sizeof pack, "shotgun-mp-alternate") == 0);
    const char *why = nullptr;
    CHECK(pack_particle_sounds_repair(nullptr, sizeof pack, nullptr, &why) == -1 && strcmp(why, "directory") == 0);
    for (size_t size = 0; size < SOUND_PACK; size++) CHECK(sounds_status(pack, size, "directory") == -1);

    static const SoundPatch patches[] = {
        {0, 2, "directory"},
        {0, UINT32_MAX, "directory"},
        {4, 16, "directory"},
        {4, 28, "directory"},
        {16, SOUND_PACK + 8, "directory"},
        {SOUND_KEYS, 8, "key section"},
        {SOUND_KEYS + 4, 0, "key section"},
        {SOUND_KEYS + 4, 4097, "key section"},
        {SOUND_KEYS + 4, UINT32_MAX, "key section"},
        {SOUND_TEMPLATES, 59, "template section"},
        {SOUND_TEMPLATES + 4, 2, "template section"},
    };
    for (size_t i = 0; i < sizeof patches / sizeof *patches; i++) {
        build_sounds(pack, 1);
        pack[patches[i].at / 4] = patches[i].value;
        CHECK(sounds_status(pack, sizeof pack, patches[i].reason) == -1);
    }

    /* A rule key whose template has no impact record, or params outside the pool, is refused by name. */
    build_sounds(pack, 1029);
    CHECK(sounds_status(pack, sizeof pack, "freeze-gun-1p-primary") == -1);
    pack[(SOUND_TEMPLATE + 0x38) / 4] = UINT32_MAX - 1u;
    CHECK(sounds_status(pack, sizeof pack, "freeze-gun-1p-primary") == -1);
    /* An impact record that does not fit in the pool. */
    pack[(SOUND_TEMPLATE + 0x18) / 4] = 0x7FFFFFFFu;
    pack[(SOUND_TEMPLATE + 0x38) / 4] = 4;
    pack[(24 + 4) / 4] = 200; /* lifeBase of the projectile */
    CHECK(sounds_status(pack, sizeof pack, "freeze-gun-1p-primary") == -1);
}

/* ---- GLB models ---- */

#define GOOD_MATERIAL "{\"extras\":{\"prim\":[1,2,3,4],\"env\":[5,6,7,8]}}"
#define ACCESSORS(vertices, indices)                                                                            \
    "\"bufferViews\":[{\"buffer\":0,\"byteLength\":36},{\"buffer\":0,\"byteOffset\":36,\"byteLength\":6}],"     \
    "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"type\":\"VEC3\",\"count\":" vertices "},"        \
    "{\"bufferView\":1,\"componentType\":5123,\"type\":\"SCALAR\",\"count\":" indices "}]"
#define MESHES "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1,\"material\":0}]}]"
#define MODEL(vertices, indices, material, rest) \
    "{" ACCESSORS(vertices, indices) ",\"materials\":[" material "]," MESHES rest "}"
#define GOOD_MODEL MODEL("3", "3", GOOD_MATERIAL, "")

enum { GLB_ROOM = 1024, GLB_BIN = 44 };

static void put_le(uint8_t *at, uint32_t value)
{
    for (unsigned i = 0; i < 4u; i++) at[i] = (uint8_t)(value >> (8u * i));
}

/* A GLB of the document and a triangle whose positions are NaN, infinities and zeros. */
static size_t make_glb(uint8_t out[GLB_ROOM], const char *json)
{
    const size_t length = strlen(json);
    const size_t padded = (length + 3u) / 4u * 4u;
    const size_t total = 12u + 8u + padded + 8u + GLB_BIN;
    if (total > GLB_ROOM) exit(2);
    memset(out, ' ', total);
    put_le(out, 0x46546C67u);
    put_le(out + 4, 2);
    put_le(out + 8, (uint32_t)total);
    put_le(out + 12, (uint32_t)padded);
    put_le(out + 16, 0x4E4F534Au);
    for (size_t i = 0; i < length; i++) out[20 + i] = (uint8_t)json[i]; /* spaces after it pad the chunk */
    uint8_t *bin = out + 20 + padded;
    put_le(bin, GLB_BIN);
    put_le(bin + 4, 0x004E4942u);
    memset(bin + 8, 0, GLB_BIN);
    const float odd[3] = {NAN, INFINITY, -INFINITY};
    memcpy(bin + 8, odd, sizeof odd);
    const uint16_t indices[3] = {0, 1, 2};
    memcpy(bin + 8 + 36, indices, sizeof indices);
    return total;
}

static int model_status(const void *bytes, size_t size)
{
    MoTechVfs vfs = {bytes, size, ""};
    Pack_Model model;
    const int status = Pack_ModelLoadPath(&vfs, "m.glb", &model);
    if (status != MOTECH_OK)
        CHECK(model.vertices == nullptr && model.materials == nullptr && model.part_count == 0);
    Pack_ModelFree(&model);
    return status;
}

static void test_model_container(void)
{
    uint8_t file[GLB_ROOM];
    const size_t size = make_glb(file, GOOD_MODEL);
    MoTechVfs vfs = {file, size, ""};
    Pack_Model model;
    CHECK(Pack_ModelLoadPath(&vfs, "m.glb", &model) == MOTECH_OK);
    /* The reader copies vertex floats as they are, finite or not. */
    CHECK(model.vertex_count == 3 && isnan(model.vertices[0].position[0]) && isinf(model.vertices[0].position[1]));
    Pack_ModelFree(&model);
    CHECK(model.vertices == nullptr && model.vertex_count == 0);
    Pack_ModelFree(&model);
    Pack_ModelFree(nullptr);

    /* magic, version, total too long and too short, JSON length unaligned and huge, JSON chunk missing and empty */
    static const struct {
        size_t at;
        uint32_t value;
    } patches[] = {{0, 0},        {0, UINT32_MAX}, {4, 1},           {4, 3},  {8, UINT32_MAX}, {8, 19},
                   {12, 3},       {12, UINT32_MAX - 3u}, {16, 0}, {12, 0}};
    for (size_t i = 0; i < sizeof patches / sizeof *patches; i++) {
        (void)make_glb(file, GOOD_MODEL);
        put_le(file + patches[i].at, patches[i].value);
        CHECK(model_status(file, size) == MOTECH_ERR_FORMAT);
    }
    (void)make_glb(file, GOOD_MODEL);
    CHECK(model_status(file, 0) == MOTECH_ERR_FORMAT);
    CHECK(model_status(file, 19) == MOTECH_ERR_FORMAT);
    CHECK(model_status(file, size - 1) == MOTECH_ERR_FORMAT);
    memset(file, 0xFF, size);
    CHECK(model_status(file, size) == MOTECH_ERR_FORMAT);
}

static void test_model_documents(void)
{
    static const char *const bad[] = {
        "[]",
        "{",
        "{}",
        MODEL("3", "4", GOOD_MATERIAL, ""),          /* not whole triangles, and past the view */
        MODEL("2", "3", GOOD_MATERIAL, ""),          /* an index past the vertices */
        MODEL("-1", "3", GOOD_MATERIAL, ""),         /* a negative count */
        MODEL("65537", "3", GOOD_MATERIAL, ""),      /* past the view */
        MODEL("3", "2147483649", GOOD_MATERIAL, ""), /* an index count that overflows 32 bit sizes */
        MODEL("3", "3", "{}", ""),
        MODEL("3", "3", "{\"extras\":{\"prim\":[1,2,3,256],\"env\":[5,6,7,8]}}", ""),
        MODEL("3", "3", "{\"extras\":{\"prim\":[1,2,3,4],\"env\":[-1,6,7,8]}}", ""),
        MODEL("3", "3", "{\"extras\":{\"prim\":[1.5,2,3,4],\"env\":[5,6,7,8]}}", ""),
        MODEL("3", "3", "{\"alphaMode\":\"GLASS\",\"extras\":{\"prim\":[1,2,3,4],\"env\":[5,6,7,8]}}", ""),
        MODEL("3", "3", GOOD_MATERIAL, ",\"skins\":[]"),
        MODEL("3", "3", GOOD_MATERIAL, ",\"extras\":{\"events\":{}}"),
        MODEL("3", "3", GOOD_MATERIAL, ",\"extras\":{\"events\":[{\"clip\":-1,\"frame\":0,\"cue\":0,\"gain\":1}]}"),
        MODEL("3", "3", GOOD_MATERIAL, ",\"extras\":{\"events\":[{\"clip\":0,\"frame\":0,\"cue\":0}]}"),
    };
    uint8_t file[GLB_ROOM];
    for (size_t i = 0; i < sizeof bad / sizeof *bad; i++) {
        const size_t size = make_glb(file, bad[i]);
        CHECK(model_status(file, size) == MOTECH_ERR_FORMAT);
    }
    const size_t size = make_glb(file, MODEL("3", "3", GOOD_MATERIAL, ",\"extras\":{\"events\":[]}"));
    CHECK(model_status(file, size) == MOTECH_OK);
}

static void test_model_paths(void)
{
    MoTechVfs vfs = {nullptr, 0, ""};
    Pack_Model model;
    CHECK(Pack_ModelLoad(&vfs, 7, &model) == MOTECH_ERR_NOT_FOUND && strcmp(vfs.asked, "models/0007.glb") == 0);
    CHECK(Pack_ModelLoadVariant(&vfs, 7, 2, &model) == MOTECH_ERR_NOT_FOUND);
    CHECK(strcmp(vfs.asked, "models/0007_02.glb") == 0);
    CHECK(Pack_ModelLoadVariant(&vfs, UINT32_MAX, UINT32_MAX, &model) == MOTECH_ERR_NOT_FOUND);
    CHECK(strcmp(vfs.asked, "models/4294967295_4294967295.glb") == 0);
    CHECK(Pack_ModelLoad(nullptr, 7, &model) == MOTECH_ERR_INVALID && model.vertices == nullptr);
    CHECK(Pack_ModelLoad(&vfs, 7, nullptr) == MOTECH_ERR_INVALID);
    CHECK(Pack_ModelLoadPath(&vfs, nullptr, &model) == MOTECH_ERR_INVALID);
}

/* ---- textures ---- */

static void test_textures(void)
{
    MoTechVfs vfs = {nullptr, 0, ""};
    Pack_Image image = {1, 1, nullptr};
    CHECK(Pack_ImageLoad(&vfs, "a.png", nullptr) == MOTECH_ERR_INVALID);
    CHECK(Pack_ImageLoad(nullptr, "a.png", &image) == MOTECH_ERR_INVALID && image.width == 0);
    CHECK(Pack_ImageLoad(&vfs, nullptr, &image) == MOTECH_ERR_INVALID);
    CHECK(Pack_ImageLoad(&vfs, "a.png", &image) == MOTECH_ERR_NOT_FOUND && image.rgba == nullptr);
    CHECK(Pack_TextureLoad(&vfs, 0x1Au, 0, &image) == MOTECH_ERR_NOT_FOUND);
    CHECK(strcmp(vfs.asked, "textures/world/000000000000001a_0000000000000000.png") == 0);
    CHECK(Pack_TextureLoad(nullptr, 0, 0, &image) == MOTECH_ERR_INVALID);
    CHECK(Pack_TextureLoad(&vfs, 0, 0, nullptr) == MOTECH_ERR_INVALID);

    uint8_t bytes[64] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    static const size_t sizes[] = {0, 7, 8, 19, 20, sizeof bytes};
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; i++) {
        vfs.data = bytes;
        vfs.size = sizes[i];
        CHECK(Pack_ImageLoad(&vfs, "a.png", &image) == MOTECH_ERR_FORMAT && image.rgba == nullptr);
    }
    memset(bytes, 0xFF, sizeof bytes);
    CHECK(Pack_ImageLoad(&vfs, "a.png", &image) == MOTECH_ERR_FORMAT && image.rgba == nullptr);
    Pack_ImageFree(&image);
    Pack_ImageFree(nullptr);
}

int main(void)
{
    test_clip_refusals(PACK_ANIM_ORDER_HOST);
    test_clip_refusals(PACK_ANIM_ORDER_BIG);
    test_clip_access();
    test_frame_select();
    test_model_events();
    test_particle_sounds();
    test_model_container();
    test_model_documents();
    test_model_paths();
    test_textures();
    return failures ? 1 : 0;
}
