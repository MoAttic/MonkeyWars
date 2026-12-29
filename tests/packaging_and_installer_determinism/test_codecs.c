/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Bit identical serialized output of pack.json, compact MIDI, RNC, GLB, the model decoder, PNG and
 * the zip writer. */
#include <errno.h>
#include <stdio.h>
#include <sys/stat.h>

#include "determinism.h"
#include "packaging/native/inst.h"
#include "packaging/native/inst_glb.h"
#include "packaging/native/inst_midi.h"
#include "packaging/native/inst_model.h"
#include "packaging/native/inst_png.h"
#include "packaging/native/inst_sprite.h"
#include "packaging/native/inst_zip.h"

static void be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24u);
    p[1] = (uint8_t)(v >> 16u);
    p[2] = (uint8_t)(v >> 8u);
    p[3] = (uint8_t)v;
}

static uint32_t le32(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8u | (uint32_t)p[2] << 16u | (uint32_t)p[3] << 24u;
}

static unsigned le16(const uint8_t *p) {
    return p[0] | (unsigned)p[1] << 8u;
}

/* ---- pack.json ---- */

static void digest_text(char out[65], char digit) {
    memset(out, digit, 64);
    out[64] = 0;
}

static void manifest_round_trip(void) {
    char *text[RUNS];
    size_t length[RUNS];
    for (int run = 0; run < RUNS; ++run) {
        poison_heap(poisons[run]);
        InstManifest m;
        InstWorldDesc world;
        InstWorldEntry sprites[2];
        InstWorldMerge merge;
        InstWorldRemap remap;
        uint32_t from[3] = {4, 5, 6};
        char tags0[] = "0101", tags1[] = "1";
        memset(&m, poisons[run], sizeof m);
        memset(&world, poisons[run], sizeof world);
        memset(sprites, poisons[run], sizeof sprites);
        memset(&merge, poisons[run], sizeof merge);
        memset(&remap, poisons[run], sizeof remap);
        m.format = INST_FORMAT;
        strcpy(m.game, "monkeywars");
        strcpy(m.dump, "us-rev1");
        digest_text(m.dump_sha256, 'a');
        strcpy(m.source_order, "v64");
        strcpy(m.extracted, "a \"quoted\" \\ note");
        strcpy(m.beside, "synthetic-pack-1");
        m.file_count = 2;
        for (size_t i = 0; i < m.file_count; ++i) {
            Test_Check(snprintf(m.files[i].path, sizeof m.files[i].path, "dir/file%zu.bin", i) > 0,
                       "path");
            m.files[i].size = 1000 + i;
            digest_text(m.files[i].sha256, (char)('1' + (int)i));
        }
        world.overlay = 0xfffffff0u;
        digest_text(world.pristine, 'f');
        sprites[0] = (InstWorldEntry){.index = 1, .start = 16, .size = 8, .id = 507, .tags = tags0};
        sprites[1] =
            (InstWorldEntry){.index = 3, .start = 24, .size = 4, .id = 65535, .tags = tags1};
        world.sprites = sprites;
        world.sprite_count = 2;
        merge.into = 9;
        merge.from_count = 3;
        merge.from = from;
        world.merges = &merge;
        world.merge_count = 1;
        remap = (InstWorldRemap){.texture = 4, .into = 9, .map = {0, 1, 2, 3}};
        world.remaps = &remap;
        world.remap_count = 1;
        m.world = &world;

        text[run] = inst_manifest_text(&m, &length[run]);
        Test_Check(text[run] != nullptr, "manifest text");
        char fixed[4096];
        memset(fixed, poisons[run], sizeof fixed);
        const size_t fixed_length = inst_manifest_format(&m, fixed, sizeof fixed);
        same_bytes(fixed, fixed_length, text[run], length[run],
                   "the fixed and the growing manifest writers agree");
        Test_Check(fixed[fixed_length] == 0 && strlen(text[run]) == length[run],
                   "the manifest holds no stray NUL");

        InstManifest back;
        memset(&back, poisons[run], sizeof back);
        Test_Check(!inst_manifest_parse(text[run], &back), "the manifest parses");
        size_t again_length = 0;
        char *again = inst_manifest_text(&back, &again_length);
        Test_Check(again != nullptr, "parsed manifest text");
        same_bytes(again, again_length, text[run], length[run],
                   "parse then write gives the same manifest");
        free(again);
        inst_manifest_release(&back);
    }
    same_bytes(text[0], length[0], text[1], length[1], "pack.json is the same from either poison");
    free(text[0]);
    free(text[1]);
}

/* ---- compact MIDI and the song header ---- */

#define ADD(...)                                                                                   \
    do {                                                                                           \
        const uint8_t bytes_[] = {__VA_ARGS__};                                                    \
        memcpy(seq + n, bytes_, sizeof bytes_);                                                    \
        n += sizeof bytes_;                                                                        \
    } while (0)

/* Two tracks: tempo, program, running status, a track id, a loop, a delta holding 0xfe and a copy
 * marker. */
static size_t make_sequence(uint8_t *seq) {
    size_t n = 68;
    memset(seq, 0, n);
    be32(seq + 64, 480);
    be32(seq, (uint32_t)n);
    ADD(0x00, 0xff, 0x51, 0x07, 0xa1, 0x20);
    ADD(0x00, 0xc0, 0x05);
    ADD(0x00, 0x90, 0x3c, 0x64, 0x60);
    const size_t target = n;
    ADD(0x60, 0x3e, 0x64, 0x30);
    ADD(0x30, 0xff, 0x2e, 0x07, 0xff);
    ADD(0x00, 0xff, 0x2d, 0x00, 0x02);
    be32(seq + n, (uint32_t)(n + 4 - target));
    n += 4;
    ADD(0x10, 0xff, 0x2f);
    be32(seq + 4, (uint32_t)n);
    ADD(0xfe, 0xfe, 0x00, 0x91, 0x40, 0x7f, 0x10);
    ADD(0x00, 0x91, 0x40, 0x7f, 0x10);
    ADD(0xfe, 0x00, 0x05, 0x05);
    ADD(0x08, 0xb1, 0x07, 0x50);
    ADD(0x04, 0xff, 0x2f);
    return n;
}

typedef struct {
    uint8_t *plain, *kept;
    size_t plain_size, kept_size;
    uint8_t exact[512], encoded[512];
    char *json;
    size_t json_size;
} Song;

static void midi_round_trip(void) {
    static Song songs[RUNS];
    uint8_t seq[512];
    const size_t size = make_sequence(seq);
    for (int run = 0; run < RUNS; ++run) {
        Song *s = &songs[run];
        poison_heap(poisons[run]);
        memset(s->exact, poisons[run], sizeof s->exact);
        memset(s->encoded, poisons[run], sizeof s->encoded);
        Test_Check(!inst_midi_write(seq, size, false, &s->plain, &s->plain_size), "plain MIDI");
        Test_Check(!inst_midi_write(seq, size, true, &s->kept, &s->kept_size), "kept MIDI");

        Test_Check(!inst_midi_read(s->kept, s->kept_size, sizeof s->exact, s->exact),
                   "the kept file reads");
        same_bytes(s->exact, size, seq, size, "an unchanged file gives the original sequence");
        for (size_t i = size; i < sizeof s->exact; ++i)
            Test_Check(!s->exact[i], "the room after the sequence is zero");

        /* without the kept bytes the sequence is encoded again, and that form is a fixed point */
        Test_Check(!inst_midi_read(s->plain, s->plain_size, sizeof s->encoded, s->encoded),
                   "the plain file encodes");
        uint8_t *mid;
        size_t mid_size;
        Test_Check(!inst_midi_write(s->encoded, sizeof s->encoded, false, &mid, &mid_size),
                   "encoded to MIDI");
        same_bytes(mid, mid_size, s->plain, s->plain_size,
                   "encoded sequence gives the same MIDI file");
        uint8_t again[sizeof s->encoded];
        memset(again, (uint8_t)~poisons[run], sizeof again);
        Test_Check(!inst_midi_read(mid, mid_size, sizeof again, again), "second encode");
        same_bytes(again, sizeof again, s->encoded, sizeof s->encoded,
                   "encoding twice gives the same sequence");
        free(mid);

        const uint8_t header[INST_SONG_HEADER_BYTES] = {0, 0, 0, 60, 0x40, 0x20, 0x42, 0};
        uint8_t back[INST_SONG_HEADER_BYTES];
        memset(back, poisons[run], sizeof back);
        Test_Check(!inst_song_json_write(header, &s->json, &s->json_size), "song JSON");
        Test_Check(!inst_song_json_read(s->json, s->json_size, back), "song JSON reads");
        same_bytes(back, sizeof back, header, sizeof header, "the song header round trips");
    }
    same_bytes(songs[0].plain, songs[0].plain_size, songs[1].plain, songs[1].plain_size,
               "plain MIDI is stable");
    same_bytes(songs[0].kept, songs[0].kept_size, songs[1].kept, songs[1].kept_size,
               "kept MIDI is stable");
    same_bytes(songs[0].encoded, sizeof songs[0].encoded, songs[1].encoded, sizeof songs[1].encoded,
               "the encoded sequence is stable");
    same_bytes(songs[0].json, songs[0].json_size, songs[1].json, songs[1].json_size,
               "song JSON is stable");
    for (int run = 0; run < RUNS; ++run) {
        free(songs[run].plain);
        free(songs[run].kept);
        free(songs[run].json);
    }
}

/* ---- RNC2 ---- */

typedef struct {
    uint8_t *out;
    size_t at, control;
    unsigned left;
} Rnc;

static void rnc_bit(Rnc *r, unsigned bit) {
    if (!r->left) {
        r->control = r->at++;
        r->out[r->control] = 0;
        r->left = 8;
    }
    r->out[r->control] |= (uint8_t)(bit << --r->left);
}

static void rnc_byte(Rnc *r, uint8_t byte) {
    r->out[r->at++] = byte;
}

/* An RNC2 stream of literals, and with matches set of two byte copies at distances to 256 where the
 * data repeats. The tree holds no packer of its own, so the unpacker is fed by this one. */
static size_t rnc_pack(uint8_t *out, const uint8_t *data, size_t size, bool matches) {
    Rnc r = {.out = out, .at = 18};
    rnc_bit(&r, 0);
    rnc_bit(&r, 0);
    for (size_t i = 0; i < size;) {
        size_t distance = 0;
        for (size_t d = 1; matches && !distance && i + 1 < size && d <= i && d <= 256; ++d)
            if (data[i - d] == data[i] && data[i - d + 1] == data[i + 1])
                distance = d;
        if (distance) {
            rnc_bit(&r, 1);
            rnc_bit(&r, 1);
            rnc_bit(&r, 0);
            rnc_byte(&r, (uint8_t)(distance - 1));
            i += 2;
        } else {
            rnc_bit(&r, 0);
            rnc_byte(&r, data[i++]);
        }
    }
    const size_t packed = r.at - 18;
    memcpy(out, "RNC\2", 4);
    be32(out + 4, (uint32_t)size);
    be32(out + 8, (uint32_t)packed);
    const uint16_t plain_crc = inst_rnc_crc16(data, size),
                   packed_crc = inst_rnc_crc16(out + 18, packed);
    out[12] = (uint8_t)((unsigned)plain_crc >> 8u);
    out[13] = (uint8_t)plain_crc;
    out[14] = (uint8_t)((unsigned)packed_crc >> 8u);
    out[15] = (uint8_t)packed_crc;
    out[16] = out[17] = 0;
    return r.at;
}

static void rnc_round_trip(void) {
    uint8_t data[600];
    for (size_t i = 0; i < sizeof data; ++i)
        data[i] = (uint8_t)(i % 7 < 4 ? i % 7 : i * 31);
    for (int matches = 0; matches < 2; ++matches) {
        uint8_t stream[RUNS][1024];
        size_t size[RUNS];
        for (int run = 0; run < RUNS; ++run) {
            memset(stream[run], poisons[run], sizeof stream[run]);
            size[run] = rnc_pack(stream[run], data, sizeof data, matches);
            poison_heap(poisons[run]);
            uint8_t *owned = nullptr;
            size_t length = 0;
            const uint8_t *bytes = inst_rnc_unpack_block(stream[run], size[run], &owned, &length);
            Test_Check(bytes && bytes == owned, "the RNC stream unpacks");
            same_bytes(bytes, length, data, sizeof data, "RNC round trip");
            free(owned);
        }
        same_bytes(stream[0], size[0], stream[1], size[1], "RNC stream is stable");
    }
}

/* ---- GLB ---- */

static void glb_check(const uint8_t *glb, size_t size) {
    Test_Check(size >= 28 && size % 4 == 0 && le32(glb + 8) == size, "GLB length");
    const size_t json = le32(glb + 12), bin = le32(glb + 20 + json);
    Test_Check(json % 4 == 0 && 28 + json + bin == size, "GLB chunks fill the file");
    Test_Check(!memchr(glb + 20, 0, json), "the JSON chunk is padded with spaces");
}

static void glb_writer(void) {
    uint8_t *glb[RUNS];
    size_t size[RUNS];
    for (int run = 0; run < RUNS; ++run) {
        InstGlbVertex vertices[3];
        InstGlbMaterial materials[2];
        InstGlbPart parts[2];
        InstGlbEvent events[1];
        float bind[1][16] = {{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}};
        char images[2][INST_GLB_IMAGE_BYTES];
        const uint16_t indices[3] = {0, 1, 2};
        memset(vertices, poisons[run], sizeof vertices);
        memset(materials, poisons[run], sizeof materials);
        memset(parts, poisons[run], sizeof parts);
        memset(events, poisons[run], sizeof events);
        memset(images, poisons[run], sizeof images);
        strcpy(images[0], "textures/a.png");
        strcpy(images[1], "textures/b.png");
        for (int i = 0; i < 3; ++i) {
            InstGlbVertex *v = &vertices[i];
            for (int k = 0; k < 3; ++k) {
                v->position[k] = (float)(i * 3 + k);
                v->normal[k] = k == 2 ? 1.0f : 0.0f;
            }
            v->uv[0] = (float)i / 3.0f;
            v->uv[1] = 0.1f;
            for (int k = 0; k < 4; ++k) {
                v->color[k] = (uint8_t)(i + k);
                v->baked[k] = (float)k;
                v->joints[k] = 0;
                v->weights[k] = k == 0 ? 1.0f : 0.0f;
            }
        }
        for (uint32_t i = 0; i < 2; ++i) {
            InstGlbMaterial *a = &materials[i];
            a->images = i ? nullptr : images;
            a->image_count = i ? 0 : 2;
            a->frame_ticks = 4;
            a->wrap_s = INST_GLB_CLAMP;
            a->wrap_t = INST_GLB_MIRROR;
            a->filter = INST_GLB_LINEAR;
            a->alpha = i ? INST_GLB_OPAQUE : INST_GLB_MASK;
            a->alpha_cutoff = 0.5f;
            a->blend_mode = i;
            a->double_sided = i;
            memset(a->prim, 10, sizeof a->prim);
            memset(a->env, 20, sizeof a->env);
            parts[i] = (InstGlbPart){
                .first_index = 0, .index_count = 3, .material = i, .flags = 7, .mode = 8};
        }
        events[0] = (InstGlbEvent){.clip = 1, .frame = 2, .cue = 3, .gain = 0.25f};
        const InstGlbModel model = {.vertices = vertices,
                                    .vertex_count = 3,
                                    .indices = indices,
                                    .index_count = 3,
                                    .parts = parts,
                                    .part_count = 2,
                                    .materials = materials,
                                    .material_count = 2,
                                    .bind = (const float (*)[16])bind,
                                    .bone_count = 1,
                                    .events = events,
                                    .event_count = 1};
        poison_heap(poisons[run]);
        errno = 0;
        Test_Check(!inst_glb_build(&model, &glb[run], &size[run]), "GLB builds");
        glb_check(glb[run], size[run]);
        /* three indices are six bytes: the two that align the next view are zero */
        const size_t bin = 28 + le32(glb[run] + 12);
        const size_t index_end = bin + (size_t)3 * (12 + 12 + 8 + 4 + 8 + 16) + 6;
        Test_Check(!glb[run][index_end] && !glb[run][index_end + 1],
                   "GLB alignment padding is zero");
    }
    same_bytes(glb[0], size[0], glb[1], size[1], "GLB is stable");
    free(glb[0]);
    free(glb[1]);
}

/* ---- the model decoder ---- */

/* A directory: the count, count plus one offsets, then the sections back to back. */
static size_t pack_build(uint8_t *out, const uint8_t *const *sections, const size_t *sizes,
                         size_t count) {
    size_t at = 4 * (count + 2);
    be32(out, (uint32_t)count);
    for (size_t i = 0; i < count; ++i) {
        be32(out + 4 + 4 * i, (uint32_t)at);
        memcpy(out + at, sections[i], sizes[i]);
        at += sizes[i];
    }
    be32(out + 4 + 4 * count, (uint32_t)at);
    return at;
}

/* One object of one skinned, untextured part: a quad and a triangle on a vertex with changed s and
 * t. */
static size_t model_world(uint8_t *world) {
    uint8_t records[8 + 4 * 16] = {0}, baked[8 + 4 * 4] = {0}, material[24] = {0};
    for (size_t i = 0; i < 4; ++i) {
        uint8_t *r = records + 8 + 16 * i;
        r[1] = (uint8_t)(10 * i);
        r[3] = (uint8_t)(i / 2);
        r[9] = 32;
        r[12 + 2] = 127;
        be32(baked + 8 + 4 * i, 0x00102030u * (uint32_t)i);
    }
    be32(baked, 4);
    be32(baked + 4, 4);
    be32(material, UINT32_MAX);
    be32(material + 4, INST_MODEL_FLAG_CPU_LIT);
    material[10] = 8;
    memset(material + 12, 200, 8);
    material[20] = material[22] = 0x80;
    static const uint8_t commands[] = {0x40, 1,    0x20, 0x04, 0x80, 0x22, 0x80, 0x43,
                                       0x61, 0x00, 0x10, 0x00, 0x20, 0x80, 0x22, 0x00};
    uint8_t part[128], parts[160], pack[512], stream[1024], resource[1100], entry[1200],
        directory[1300];
    const uint8_t *part_list[2] = {material, commands};
    const size_t part_sizes[2] = {sizeof material, sizeof commands};
    const size_t part_size = pack_build(part, part_list, part_sizes, 2);
    const uint8_t *parts_list[1] = {part};
    const size_t parts_size = pack_build(parts, parts_list, &part_size, 1);
    const uint8_t *model_list[3] = {records, baked, parts};
    const size_t model_sizes[3] = {sizeof records, sizeof baked, parts_size};
    const size_t pack_size = pack_build(pack, model_list, model_sizes, 3);
    const size_t stream_size = rnc_pack(stream, pack, pack_size, true);
    const uint8_t *stream_list[1] = {stream};
    const size_t resource_size = pack_build(resource, stream_list, &stream_size, 1);
    const uint8_t *entry_list[2] = {material, resource};
    const size_t entry_sizes[2] = {4, resource_size};
    const size_t entry_size = pack_build(entry, entry_list, entry_sizes, 2);
    const uint8_t *directory_list[1] = {entry};
    const size_t directory_size = pack_build(directory, directory_list, &entry_size, 1);
    const uint8_t *root_list[1] = {directory};
    return pack_build(world, root_list, &directory_size, 1);
}

static void model_decoder(void) {
    static uint8_t world[2048];
    const size_t world_size = model_world(world);
    uint8_t *glb[RUNS];
    size_t size[RUNS];
    for (int run = 0; run < RUNS; ++run) {
        poison_heap(poisons[run]);
        errno = 0;
        Test_Check(!inst_model_build(world, world_size, 0, &glb[run], &size[run]),
                   "the model builds");
        glb_check(glb[run], size[run]);
    }
    same_bytes(glb[0], size[0], glb[1], size[1], "a decoded model is stable");
    free(glb[0]);
    free(glb[1]);
}

/* ---- PNG ---- */

static void png_round_trip(unsigned type, unsigned depth, uint32_t width, uint32_t height) {
    const size_t stride = inst_png_stride(width, depth, type);
    uint8_t *rows = malloc(stride * height);
    Test_Check(stride && rows, "PNG rows");
    for (size_t i = 0; i < stride * height; ++i) {
        /* the half byte no pixel uses is the caller's, and it is zero here */
        const bool half = depth == 4 && width % 2 && i % stride == stride - 1;
        rows[i] = (uint8_t)((i * 13 + i / stride) & (half ? 0xf0u : 0xffu));
    }
    uint8_t *file[RUNS];
    size_t size[RUNS];
    for (int run = 0; run < RUNS; ++run) {
        InstPng png;
        memset(&png, poisons[run], sizeof png);
        png.width = width;
        png.height = height;
        png.depth = (uint8_t)depth;
        png.type = (uint8_t)type;
        png.rows = rows;
        png.stride = stride;
        png.palette_count = type == INST_PNG_INDEXED ? (size_t)1 << depth : 0;
        png.alpha_count = type == INST_PNG_INDEXED ? 3 : 0;
        for (size_t i = 0; i < 3 * png.palette_count; ++i)
            png.palette[i] = (uint8_t)i;
        for (size_t i = 0; i < png.alpha_count; ++i)
            png.alpha[i] = (uint8_t)(i * 100);
        png.extra = nullptr;
        png.extra_size = 0;
        poison_heap(poisons[run]);
        Test_Check(!inst_png_write(&png, &file[run], &size[run]), "PNG writes");

        InstPng back;
        memset(&back, poisons[run], sizeof back);
        Test_Check(!inst_png_read(file[run], size[run], &back), "PNG reads");
        same_bytes(back.rows, back.stride * back.height, rows, stride * height,
                   "PNG rows round trip");
        uint8_t *again;
        size_t again_size;
        Test_Check(!inst_png_write(&back, &again, &again_size), "PNG writes again");
        same_bytes(again, again_size, file[run], size[run], "read then write gives the same PNG");
        free(again);
        inst_png_free(&back);
    }
    same_bytes(file[0], size[0], file[1], size[1], "PNG is stable");
    free(file[0]);
    free(file[1]);
    free(rows);
}

/* ---- the zip writer ---- */

enum { ENTRIES = 10, PAYLOAD = 64, ARCHIVE = 65536 };

static uint8_t *read_file(const char *path, size_t *size) {
    FILE *f = fopen(path, "rb");
    Test_Check(f != nullptr, "open the archive");
    uint8_t *bytes = malloc(ARCHIVE);
    Test_Check(bytes != nullptr, "archive buffer");
    *size = fread(bytes, 1, ARCHIVE, f);
    Test_Check(*size && *size < ARCHIVE && !ferror(f), "read the archive");
    Test_Check(!fclose(f), "close the archive");
    return bytes;
}

/* Every alignment remainder, and an empty entry. */
static void entry_name(char *name, size_t capacity, size_t i) {
    Test_Check(snprintf(name, capacity, "d/%.*s%zu", (int)i, "abcdefghij", i) > 0, "entry name");
}

/* Each local header is aligned by an extra field that holds its tag, its length and zeros. */
static void zip_check(const uint8_t *zip) {
    size_t at = 0;
    for (size_t i = 0; i < ENTRIES; ++i) {
        const uint8_t *h = zip + at;
        Test_Check(le32(h) == 0x04034b50u && !le32(h + 10), "local header, with no time stamp");
        const size_t data = at + 30 + le16(h + 26) + le16(h + 28);
        Test_Check(data % 8 == 0, "the payload is aligned");
        const uint8_t *extra = h + 30 + le16(h + 26);
        for (size_t k = 4; k < le16(h + 28); ++k)
            Test_Check(!extra[k], "the alignment bytes are zero");
        at = data + le32(h + 18);
    }
}

static void zip_writer(const char *work) {
    uint8_t payload[PAYLOAD];
    for (size_t i = 0; i < sizeof payload; ++i)
        payload[i] = (uint8_t)(i * 5 + 1);
    uint8_t *file[RUNS + 1];
    size_t size[RUNS + 1];
    char path[RUNS + 1][1024], error[128];
    for (int run = 0; run <= RUNS; ++run) {
        poison_heap(poisons[run % RUNS]);
        Test_Check(snprintf(path[run], sizeof path[run], "%s/pack%d.pk3", work, run) > 0, "path");
        InstZipWriter *w = inst_zip_writer_create(path[run], error, sizeof error);
        Test_Check(w != nullptr, "create the archive");
        /* the last run takes its payloads from the first archive: extract then write is the same
         * file */
        InstZip *source = run == RUNS ? inst_zip_open(path[0], error, sizeof error) : nullptr;
        Test_Check(run < RUNS || (source && inst_zip_count(source) == ENTRIES),
                   "open the first archive");
        for (size_t i = 0; i < ENTRIES; ++i) {
            char name[32];
            entry_name(name, sizeof name, i);
            const size_t bytes = i * 7 % PAYLOAD;
            if (source) {
                size_t got = 0;
                uint8_t *out = inst_zip_extract(source, i, PAYLOAD, &got, error, sizeof error);
                Test_Check(out && !strcmp(inst_zip_name(source, i), name), "extract an entry");
                same_bytes(out, got, payload, bytes, "zip payload round trip");
                Test_Check(!inst_zip_writer_add(w, inst_zip_name(source, i), out, got),
                           "add it again");
                free(out);
            } else {
                Test_Check(!inst_zip_writer_add(w, name, payload, bytes), "add an entry");
            }
        }
        inst_zip_close(source);
        Test_Check(!inst_zip_writer_finish(w, error, sizeof error), "finish the archive");
        file[run] = read_file(path[run], &size[run]);
        zip_check(file[run]);
    }
    for (int run = 1; run <= RUNS; ++run)
        same_bytes(file[0], size[0], file[run], size[run], "the archive is stable");
    for (int run = 0; run <= RUNS; ++run) {
        free(file[run]);
        Test_Check(!remove(path[run]), "remove the archive");
    }
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "usage: test_codecs <work folder>");
    Test_Check(!mkdir(argv[1], 0755) || errno == EEXIST, "work folder");
    manifest_round_trip();
    midi_round_trip();
    rnc_round_trip();
    glb_writer();
    model_decoder();
    png_round_trip(INST_PNG_GRAY, 4, 7, 5);
    png_round_trip(INST_PNG_GRAY, 8, 9, 3);
    png_round_trip(INST_PNG_RGB, 8, 5, 4);
    png_round_trip(INST_PNG_INDEXED, 4, 11, 3);
    png_round_trip(INST_PNG_INDEXED, 8, 6, 6);
    png_round_trip(INST_PNG_RGBA, 8, 128, 130); /* more than one deflate block */
    zip_writer(argv[1]);
    return EXIT_SUCCESS;
}
