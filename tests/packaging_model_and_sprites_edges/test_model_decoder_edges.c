/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Hostile and boundary input for the ROM model decoder, its texture coordinate rules and the GLB
 * writer it feeds. */
#include "../test_text.h"
#include "fixtures.h"
#include "packaging/native/inst_glb.h"
#include "packaging/native/inst_model.h"
#include "packaging/native/inst_model_uv.h"

#include <errno.h>
#include <float.h>
#include <math.h>
#include <stdio.h>

#define NO_TEXTURE 0xFFFFFFFFu

/* ---- fixtures ---- */

typedef struct {
    uint32_t texture, flags;
    Bytes commands;
} PartSpec;

typedef struct {
    size_t records;
    uint32_t baked_count;
    size_t baked_words;
    size_t part_count;
    const PartSpec *parts;
    size_t sections; /* 3, 4 or 6 sections of a good model pack */
    uint32_t bones;  /* section 5 bone count */
} ModelSpec;

static Bytes vertex_section(size_t records) {
    Bytes out = {0};
    bytes_add(&out, NULL, 8);
    for (size_t i = 0; i < records; ++i) {
        add16(&out, i ? (unsigned)i : 0x8000u); /* -32768 */
        add16(&out, 0x7FFFu);
        add16(&out, 0xFFFFu);
        add16(&out, 0);
        add16(&out, 0x0400u);
        add16(&out, 0xFC00u);
        add32(&out, 0x7F0081FFu);
    }
    return out;
}

static Bytes material_of(uint32_t texture, uint32_t flags) {
    Bytes out = {0};
    add32(&out, texture);
    add32(&out, flags);
    bytes_add(&out, NULL, 12);
    bytes_add(&out, NULL, 4);
    return out;
}

static Bytes model_pack_of(const ModelSpec *spec) {
    Bytes sections[6] = {0};
    sections[0] = vertex_section(spec->records);
    add32(&sections[1], 4);
    add32(&sections[1], spec->baked_count);
    for (size_t i = 0; i < spec->baked_words; ++i)
        add32(&sections[1], 0x00807F01u);
    Bytes parts[8] = {0};
    for (size_t i = 0; i < spec->part_count; ++i) {
        Bytes pair[2] = {material_of(spec->parts[i].texture, spec->parts[i].flags), {0}};
        bytes_add(&pair[1], spec->parts[i].commands.data, spec->parts[i].commands.size);
        parts[i] = pack_take(pair, 2);
    }
    sections[2] = pack_take(parts, spec->part_count);
    add32(&sections[5], 0);
    add32(&sections[5], spec->bones);
    Bytes out = pack_take(sections, spec->sections ? spec->sections : 3);
    for (size_t i = 0; i < 6; ++i)
        free(sections[i].data); /* the sections the pack left out */
    return out;
}

/* A world whose object 0 holds the given streams as its variants. */
static Bytes world_of_streams(const Bytes *streams, size_t count, const Bytes *textures) {
    Bytes entry[2] = {0};
    add32(&entry[0], 0);
    entry[1] = pack_of(streams, count);
    Bytes object = pack_take(entry, 2);
    Bytes objects = pack_take(&object, 1);
    Bytes world = world_of(&objects, textures, NULL);
    free(objects.data);
    return world;
}

static Bytes world_of_pack(const Bytes *pack, const Bytes *textures) {
    Bytes stream = rnc2_of(pack->data, pack->size);
    Bytes world = world_of_streams(&stream, 1, textures);
    free(stream.data);
    return world;
}

static void load(Bytes *c, unsigned first, unsigned count) {
    add16(c, 0x2000u | first << 5u | (count & 31u));
}

static void triangle(Bytes *c, unsigned a, unsigned b, unsigned d) {
    add16(c, 0x8000u | a << 10u | b << 5u | d);
}

static Bytes simple_commands(void) {
    Bytes c = {0};
    load(&c, 0, 3);
    triangle(&c, 0, 1, 2);
    add8(&c, 0);
    return c;
}

/* Builds variant 0 of object 0 and returns errno, 0 on success. An exact size copy is decoded. */
static int build(const Bytes *world, uint8_t **glb, size_t *size) {
    uint8_t *copy = exact_copy(world->data, world->size), *out = NULL;
    size_t out_size = 0;
    errno = 0;
    const int result = inst_model_build(copy, world->size, 0, &out, &out_size);
    const int code = result ? errno : 0;
    Test_Check(result == 0 || result == -1, "a model build answers 0 or -1");
    Test_Check(result == 0 ? out && out_size > 28 : !out, "only a success hands out a file");
    free(copy);
    if (glb) {
        *glb = out;
        *size = out_size;
    } else {
        free(out);
    }
    return code;
}

/* Only a part with flag 0x4 is seen from both sides, whatever else its flag word holds. */
static void check_sides(void) {
    static const uint32_t words[] = {0, INST_MODEL_FLAG_TWO_SIDED, 0x48, 0x48u | INST_MODEL_FLAG_TWO_SIDED, 0x02, 0x700};
    for (size_t i = 0; i < sizeof words / sizeof words[0]; ++i) {
        PartSpec part = {.texture = NO_TEXTURE, .flags = words[i], .commands = simple_commands()};
        const ModelSpec spec = {.records = 3, .parts = &part, .part_count = 1};
        Bytes pack = model_pack_of(&spec);
        Bytes world = world_of_pack(&pack, NULL);
        uint8_t *glb = NULL;
        size_t size = 0;
        Test_Check(build(&world, &glb, &size) == 0, "a part of any side builds");
        char json[4096] = {0};
        memcpy(json, glb + 20, size - 20 < sizeof json - 1 ? size - 20 : sizeof json - 1);
        const bool both = strstr(json, "\"doubleSided\":true") != NULL;
        Test_Check(both == ((words[i] & INST_MODEL_FLAG_TWO_SIDED) != 0), "the flag of the game picks the sides");
        free(glb);
        free(world.data);
        free(pack.data);
        free(part.commands.data);
    }
}

static int build_spec(const ModelSpec *spec) {
    Bytes pack = model_pack_of(spec);
    Bytes world = world_of_pack(&pack, NULL);
    const int code = build(&world, NULL, NULL);
    free(pack.data);
    free(world.data);
    return code;
}

static int build_commands(const Bytes *commands, size_t records, uint32_t texture, uint32_t flags) {
    PartSpec part = {texture, flags, *commands};
    const ModelSpec spec = {.records = records, .part_count = 1, .parts = &part};
    return build_spec(&spec);
}

static uint32_t le32_at(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8u | (uint32_t)p[2] << 16u | (uint32_t)p[3] << 24u;
}

/* The JSON chunk of a GLB as a string the caller frees, and where the binary chunk's data starts.
 */
static char *glb_json(const uint8_t *glb, size_t size, const uint8_t **bin) {
    Test_Check(size > 28 && !memcmp(glb, "glTF", 4) && le32_at(glb + 8) == size, "a GLB header");
    const size_t length = le32_at(glb + 12);
    Test_Check(length % 4 == 0 && length <= size - 28, "an aligned JSON chunk");
    char *json = calloc(length + 1, 1);
    Test_Check(json != NULL, "memory for the JSON");
    memcpy(json, glb + 20, length);
    if (bin)
        *bin = glb + 28 + length;
    return json;
}

/* ---- the decoder ---- */

static void vertex_and_light_rules(void) {
    uint8_t record[16] = {0};
    record[12] = 0x80;
    record[13] = 0x7F;
    record[14] = 0xFF;
    uint8_t color[4];
    float normal[3];
    inst_model_vertex_look(record, 0, color, normal);
    Test_Check(color[0] == 255 && color[1] == 255 && color[2] == 255 && color[3] == 255,
               "a lit vertex starts white");
    Test_Check(normal[0] < -1.0f && normal[1] == 1.0f && normal[2] < 0.0f, "signed normals");
    inst_model_vertex_look(record, INST_MODEL_FLAG_UNSHADED, color, normal);
    Test_Check(color[0] == 255 && normal[0] == 0.0f && normal[1] == 0.0f, "unshaded reads nothing");
    record[7] = INST_MODEL_VERTEX_KEEP_COLOR;
    inst_model_vertex_look(record, INST_MODEL_FLAG_CPU_LIT, color, normal);
    Test_Check(color[0] == 0x80 && color[1] == 0x7F && color[2] == 0xFF && color[3] == 255 &&
                   normal[0] == 0.0f,
               "a kept colour");
    inst_model_vertex_look(record, INST_MODEL_FLAG_CPU_LIT | INST_MODEL_FLAG_UNSHADED, color,
                           normal);
    Test_Check(color[0] == 255, "unshaded wins over a kept colour");

    float baked[3];
    inst_model_baked_light(0x00807F01u, baked);
    Test_Check(baked[0] == -256.0f && baked[1] == 254.0f && baked[2] == 2.0f, "signed doubled");
    inst_model_baked_light(0xFF000000u, baked);
    Test_Check(baked[0] == 0.0f && baked[1] == 0.0f && baked[2] == 0.0f, "the top byte is unused");
}

static void uv_rules(void) {
    Test_Check(inst_uv_coord(INT16_MIN, UINT32_MAX, 0) == 0.0f, "no tile, no coordinate");
    Test_Check(inst_uv_coord(INT16_MAX, 0, 32) == 0.0f, "a zero scale");
    Test_Check(inst_uv_coord(32 * 32, 65536u, 32) == 1.0f, "one tile");
    Test_Check(isfinite(inst_uv_coord(INT16_MIN, 0xFFFFu, 1)), "the widest coordinate");
    Test_Check(isfinite(inst_uv_coord(1, 1, 20000)), "a huge tile");
    Test_Check(inst_uv_scale(0, 0, 5) == 0, "no default without the tile flag");
    Test_Check(inst_uv_scale(INST_UV_FLAG_TILE_SIZED, 0, 9) == 1u << 15u, "tile sized");
    Test_Check(inst_uv_scale(INST_UV_FLAG_TILE_SIZED, 0, 10) == 0, "a shift of 10 has none");
    Test_Check(inst_uv_scale(INST_UV_FLAG_TILE_SIZED, 0, UINT32_MAX) == 0, "nor a huge shift");
    Test_Check(inst_uv_scale(0, UINT16_MAX, UINT32_MAX) == UINT16_MAX, "the material wins");
    uint32_t s = 0, t = 0;
    inst_uv_wrap((uint32_t)INST_UV_FLAG_CLAMP | (uint32_t)INST_UV_FLAG_MIRROR, &s, &t);
    Test_Check(s == INST_GLB_CLAMP && t == INST_GLB_CLAMP, "clamp beats mirror");
    inst_uv_wrap(INST_UV_FLAG_MIRROR, &s, &t);
    Test_Check(s == INST_GLB_MIRROR && t == INST_GLB_MIRROR, "mirror");
    inst_uv_wrap(0, &s, &t);
    Test_Check(s == INST_GLB_REPEAT && t == INST_GLB_REPEAT, "repeat");
}

static void paths_and_arguments(void) {
    char path[64];
    Test_Check(inst_model_path(NULL, 0, 0, 0) == -1, "no room");
    Test_Check(inst_model_path(path, 15, 0, 0) == -1, "one byte short");
    Test_Check(inst_model_path(path, 16, 0, 0) == 0 && !strcmp(path, "models/0000.glb"),
               "exact room");
    Test_Check(inst_model_path(path, sizeof path, 7, 3) == 0 && !strcmp(path, "models/0007_03.glb"),
               "a variant");
    Test_Check(inst_model_path(path, sizeof path, SIZE_MAX, SIZE_MAX) == 0, "the widest numbers");
    Test_Check(inst_model_path(path, 24, SIZE_MAX, SIZE_MAX) == -1, "and too long a path");

    const uint8_t junk[8] = {0xFF, 0xFF, 0xFF, 0xFF, 0, 0, 0, 0};
    uint8_t *glb = NULL;
    size_t size = 0, count = 99;
    Test_Check(inst_model_count(NULL, 8, &count) == -1, "no world");
    Test_Check(inst_model_count(junk, sizeof junk, NULL) == -1, "no count");
    Test_Check(inst_model_count(junk, sizeof junk, &count) == -1, "no groups");
    Test_Check(inst_model_count(junk, 0, &count) == -1, "an empty world");
    errno = 0;
    Test_Check(inst_model_variant_count(NULL, 8, 0, &count) == -1 && errno == EINVAL, "no world");
    errno = 0;
    Test_Check(inst_model_variant_count(junk, sizeof junk, 0, NULL) == -1 && errno == EINVAL,
               "no count");
    errno = 0;
    Test_Check(inst_model_variant_count(junk, sizeof junk, 0, &count) == -1 && errno == ENOENT &&
                   count == 0,
               "no object");
    errno = 0;
    Test_Check(inst_model_build(NULL, 8, 0, &glb, &size) == -1 && errno == EINVAL, "no world");
    errno = 0;
    Test_Check(inst_model_build(junk, sizeof junk, 0, NULL, &size) == -1 && errno == EINVAL,
               "no file slot");
    errno = 0;
    Test_Check(inst_model_build(junk, sizeof junk, 0, &glb, NULL) == -1 && errno == EINVAL,
               "no size slot");
    errno = 0;
    Test_Check(inst_model_build(junk, sizeof junk, SIZE_MAX, &glb, &size) == -1 && errno == ENOENT,
               "no such object");
}

static void good_model_is_little_endian(void) {
    PartSpec part = {NO_TEXTURE, 0x100u, simple_commands()};
    const ModelSpec spec = {
        .records = 3, .baked_count = UINT32_MAX, .baked_words = 3, .part_count = 1, .parts = &part};
    Bytes pack = model_pack_of(&spec);
    Bytes streams[2] = {rnc2_of(pack.data, pack.size), rnc2_of(pack.data, pack.size)};
    Bytes world = world_of_streams(streams, 2, NULL);
    size_t count = 0;
    Test_Check(inst_model_count(world.data, world.size, &count) == 0 && count == 1, "one object");
    Test_Check(inst_model_variant_count(world.data, world.size, 0, &count) == 0 && count == 2,
               "two variants");
    uint8_t *glb = NULL;
    size_t size = 0;
    Test_Check(build(&world, &glb, &size) == 0, "the model builds");
    const uint8_t *bin = NULL;
    char *json = glb_json(glb, size, &bin);
    Test_Check(strstr(json, "\"alphaMode\":\"BLEND\"") != NULL, "translucent blends");
    const float want[3] = {-32768.0f, 32767.0f, -1.0f};
    for (int k = 0; k < 3; ++k) {
        const uint32_t word = le32_at(bin + 4 * (size_t)k);
        float value;
        memcpy(&value, &word, sizeof value);
        Test_Check(value == want[k], "big endian s16 positions become little endian floats");
    }
    free(json);
    free(glb);
    glb = NULL;
    Test_Check(inst_model_build_variant(world.data, world.size, 0, 1, &glb, &size) == 0,
               "the second variant");
    free(glb);
    errno = 0;
    Test_Check(inst_model_build_variant(world.data, world.size, 0, 2, &glb, &size) == -1 &&
                   errno == ENOENT,
               "no third variant");
    errno = 0;
    Test_Check(inst_model_build_variant(world.data, world.size, 0, SIZE_MAX, &glb, &size) == -1 &&
                   errno == ENOENT,
               "nor the last number");

    for (size_t n = 0; n < world.size; ++n) {
        Bytes cut = {world.data, n, n};
        (void)build(&cut, NULL, NULL);
        uint8_t *copy = exact_copy(world.data, n);
        (void)inst_model_variant_count(copy, n, 0, &count);
        (void)inst_model_count(copy, n, &count);
        free(copy);
    }
    free(part.commands.data);
    free(streams[0].data);
    free(streams[1].data);
    free(pack.data);
    free(world.data);
}

/* Every byte and every length of the unpacked model pack, damaged, repacked with good CRCs. */
static void damaged_packs(void) {
    Bytes commands = {0};
    add16(&commands, 0x4001u);
    load(&commands, 30, 3);
    add8(&commands, 0x60u | 30u);
    add32(&commands, 0x80007FFFu);
    triangle(&commands, 30, 31, 0);
    triangle(&commands, 0, 31, 30);
    add8(&commands, 0);
    PartSpec part = {NO_TEXTURE, 0, commands};
    const ModelSpec spec = {.records = 3,
                            .baked_count = 3,
                            .baked_words = 3,
                            .part_count = 1,
                            .parts = &part,
                            .sections = 6,
                            .bones = 4};
    Bytes pack = model_pack_of(&spec);
    Test_Check(build_spec(&spec) == 0, "the skinned model builds");
    static const uint8_t poison[] = {0x00, 0x01, 0x20, 0x60, 0x7F, 0x80, 0xFF};
    for (size_t at = 0; at < pack.size; ++at) {
        const uint8_t was = pack.data[at];
        for (size_t i = 0; i < sizeof poison; ++i) {
            pack.data[at] = poison[i];
            Bytes world = world_of_pack(&pack, NULL);
            (void)build(&world, NULL, NULL);
            free(world.data);
        }
        pack.data[at] = was;
    }
    for (size_t n = 1; n < pack.size; ++n) {
        Bytes cut = {pack.data, n, n};
        Bytes world = world_of_pack(&cut, NULL);
        const int code = build(&world, NULL, NULL);
        /* the last section, the bone count, is optional */
        Test_Check(n >= pack.size - 8 || code != 0, "a cut pack is refused");
        free(world.data);
    }
    free(commands.data);
    free(pack.data);
}

static void hostile_commands(void) {
    const struct {
        const char *what;
        uint8_t bytes[8];
        size_t size;
    } bad[] = {
        {"a triangle of empty slots", {0x80, 0x00}, 2},
        {"half a triangle", {0x80}, 1},
        {"half a load", {0x20}, 1},
        {"a load of 32 past the records", {0x20, 0x00}, 2},
        {"a load past the records", {0x20, 0x04}, 2},
        {"half a bone", {0x40}, 1},
        {"a texture coordinate of an empty slot", {0x60, 0, 0, 0, 0}, 5},
        {"a short texture coordinate", {0x20, 0x01, 0x60, 0, 0}, 5},
        {"an unknown command", {0x01}, 1},
        {"a second triangle cut short", {0x20, 0x03, 0x80, 0x22, 0x80}, 5},
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        Bytes c = {0};
        bytes_add(&c, bad[i].bytes, bad[i].size);
        Test_Check(build_commands(&c, 3, NO_TEXTURE, 0) == EILSEQ, bad[i].what);
        free(c.data);
    }
    Bytes good = simple_commands();
    Test_Check(build_commands(&good, 2, NO_TEXTURE, 0) == EILSEQ, "one record short");
    Test_Check(build_commands(&good, 3, NO_TEXTURE, 0x1000u) == EILSEQ, "a shade alpha part");
    Test_Check(build_commands(&good, 3, NO_TEXTURE, 0x2000u) == EILSEQ, "a two level part");
    Test_Check(build_commands(&good, 3, NO_TEXTURE, ~INST_MODEL_FLAGS_UNSUPPORTED) == 0,
               "every other flag decodes");
    const uint32_t textures[] = {0, 1000, 0x7FFFFFFFu, 0x80000000u, 0xFFFFFFFEu};
    for (size_t i = 0; i < sizeof textures / sizeof textures[0]; ++i)
        Test_Check(build_commands(&good, 3, textures[i], 0) == EILSEQ, "no such texture");

    /* A model that draws nothing fails in the writer, with its EINVAL. */
    Bytes empty = {0};
    add8(&empty, 0);
    Test_Check(build_commands(&empty, 3, NO_TEXTURE, 0) == EINVAL, "no triangle at all");

    /* 65535 is the most vertices: each coordinate change makes one more. */
    Bytes many = {0};
    load(&many, 0, 1);
    for (size_t i = 0; i < 65535; ++i) {
        add8(&many, 0x60u);
        add32(&many, (uint32_t)i);
    }
    triangle(&many, 0, 0, 0);
    Test_Check(build_commands(&many, 1, NO_TEXTURE, 0) == ENOMEM, "too many vertices");
    free(good.data);
    free(empty.data);
    free(many.data);
}

static void hostile_sections(void) {
    PartSpec part = {NO_TEXTURE, 0, simple_commands()};
    ModelSpec spec = {
        .records = 3, .baked_count = 3, .baked_words = 2, .part_count = 1, .parts = &part};
    Test_Check(build_spec(&spec) == EILSEQ, "baked light one word short");
    spec.baked_count = 0;
    spec.baked_words = 0;
    spec.sections = 4;
    Test_Check(build_spec(&spec) == 0, "four sections");
    spec.sections = 5;
    Test_Check(build_spec(&spec) == ENOENT, "five sections are no model");
    spec.sections = 2;
    Test_Check(build_spec(&spec) == ENOENT, "nor two");
    spec.sections = 6;
    const uint32_t bones[] = {0, 1, 256, 257, UINT32_MAX};
    for (size_t i = 0; i < sizeof bones / sizeof bones[0]; ++i) {
        spec.bones = bones[i];
        Bytes pack = model_pack_of(&spec);
        Bytes world = world_of_pack(&pack, NULL);
        uint8_t *glb = NULL;
        size_t size = 0;
        Test_Check(build(&world, &glb, &size) == 0, "any bone count decodes");
        char *json = glb_json(glb, size, NULL);
        Test_Check((strstr(json, "\"skins\"") != NULL) == (bones[i] == 1 || bones[i] == 256),
                   "only 1 to 256 bones skin the model");
        Test_Check((strstr(json, "\"bone255\"") != NULL) == (bones[i] == 256), "the last bone");
        free(json);
        free(glb);
        free(pack.data);
        free(world.data);
    }
    spec.sections = 3;
    spec.part_count = 0;
    Test_Check(build_spec(&spec) == ENOENT, "no parts");

    /* A material of the wrong length. */
    for (size_t bytes = 23; bytes <= 25; bytes += 2) {
        Bytes pair[2] = {{0}, {0}};
        bytes_add(&pair[0], NULL, bytes);
        add8(&pair[1], 0);
        Bytes parts = pack_take(pair, 2);
        Bytes sections[3] = {vertex_section(3), {0}, pack_take(&parts, 1)};
        add32(&sections[1], 4);
        add32(&sections[1], 0);
        Bytes pack = pack_take(sections, 3);
        Bytes world = world_of_pack(&pack, NULL);
        Test_Check(build(&world, NULL, NULL) == EILSEQ, "a material is 24 bytes");
        free(pack.data);
        free(world.data);
    }

    /* Streams that are not RNC, or are damaged. */
    Bytes plain = {0};
    bytes_add(&plain, "XYZ1", 4);
    Bytes world = world_of_streams(&plain, 1, NULL);
    Test_Check(build(&world, NULL, NULL) == ENOENT, "a plain stream is no model");
    free(world.data);
    free(plain.data);
    Bytes stream = rnc2_of((const uint8_t *)"abcdefgh", 8);
    stream.data[stream.size - 1] ^= 1u;
    world = world_of_streams(&stream, 1, NULL);
    Test_Check(build(&world, NULL, NULL) == EILSEQ, "a damaged stream");
    free(world.data);
    free(stream.data);
    free(part.commands.data);
}

/* A texture group of one CI8 texture of 1x1 with the given frames and palettes. */
static Bytes texture_group(unsigned log2_w, unsigned frames, unsigned ticks) {
    Bytes sections[3] = {0};
    add8(&sections[0], 0);
    add8(&sections[0], ticks);
    add8(&sections[0], log2_w);
    add8(&sections[0], 0);
    Bytes frame[4] = {0}, palette = {0};
    for (unsigned i = 0; i < frames; ++i)
        add8(&frame[i], 0);
    sections[1] = pack_take(frame, frames);
    add16(&palette, 0xFFFFu);
    sections[2] = pack_take(&palette, 1);
    Bytes texture = pack_take(sections, 3);
    return pack_take(&texture, 1);
}

static void textured_parts(void) {
    Bytes commands = simple_commands();
    PartSpec part = {0, INST_UV_FLAG_TILE_SIZED, commands};
    const ModelSpec spec = {.records = 3, .part_count = 1, .parts = &part};
    Bytes pack = model_pack_of(&spec);

    Bytes textures = texture_group(0, 1, 0);
    Bytes world = world_of_pack(&pack, &textures);
    uint8_t *glb = NULL;
    size_t size = 0;
    Test_Check(build(&world, &glb, &size) == 0, "a 1x1 texture");
    char *json = glb_json(glb, size, NULL);
    Test_Check(strstr(json, "textures/world/") != NULL, "it names its picture");
    free(json);
    free(glb);
    free(world.data);
    free(textures.data);

    textures = texture_group(0, 2, 0);
    world = world_of_pack(&pack, &textures);
    Test_Check(build(&world, NULL, NULL) == EILSEQ, "two frames need a frame time");
    free(world.data);
    free(textures.data);

    textures = texture_group(255, 1, 1);
    world = world_of_pack(&pack, &textures);
    Test_Check(build(&world, NULL, NULL) == EILSEQ, "a huge log2 width has no texels");
    free(world.data);
    free(textures.data);
    free(pack.data);
    free(commands.data);
}

/* ---- the GLB writer ---- */

typedef struct {
    InstGlbVertex vertices[3];
    uint16_t indices[3];
    InstGlbPart part;
    InstGlbMaterial material;
    float bind[1][16];
    InstGlbEvent event;
    InstGlbModel model;
} Triangle;

static void triangle_model(Triangle *t) {
    *t = (Triangle){0};
    for (uint16_t i = 0; i < 3; ++i) {
        t->indices[i] = i;
        t->vertices[i].position[0] = (float)i;
        t->vertices[i].weights[0] = 1.0f;
    }
    t->part.index_count = 3;
    t->material = (InstGlbMaterial){.wrap_s = INST_GLB_REPEAT,
                                    .wrap_t = INST_GLB_CLAMP,
                                    .filter = INST_GLB_NEAREST,
                                    .alpha = INST_GLB_MASK,
                                    .alpha_cutoff = 0.5f};
    t->bind[0][0] = 1.0f;
    t->event.gain = 1.0f;
    t->model = (InstGlbModel){.vertices = t->vertices,
                              .vertex_count = 3,
                              .indices = t->indices,
                              .index_count = 3,
                              .parts = &t->part,
                              .part_count = 1,
                              .materials = &t->material,
                              .material_count = 1,
                              .bind = (const float (*)[16])t->bind,
                              .bone_count = 1,
                              .events = &t->event,
                              .event_count = 1};
}

static void refused(const Triangle *t, const char *what) {
    uint8_t *out = NULL;
    size_t size = 0;
    errno = 0;
    Test_Check(inst_glb_build(&t->model, &out, &size) == -1 && errno == EINVAL && !out, what);
}

static void writer_numbers(void) {
    Triangle t;
    const float hostile[] = {NAN, INFINITY, -INFINITY};
    for (size_t h = 0; h < 3; ++h) {
        triangle_model(&t);
        float *const fields[] = {&t.vertices[2].position[2],
                                 &t.vertices[1].normal[0],
                                 &t.vertices[0].uv[1],
                                 &t.vertices[2].baked[3],
                                 &t.vertices[1].weights[3],
                                 &t.bind[0][15],
                                 &t.event.gain};
        for (size_t f = 0; f < sizeof fields / sizeof fields[0]; ++f) {
            const float was = *fields[f];
            *fields[f] = hostile[h];
            refused(&t, "a value that is not finite");
            *fields[f] = was;
        }
    }
    triangle_model(&t);
    t.vertices[0].position[0] = -FLT_MAX;
    t.vertices[1].position[0] = FLT_MAX;
    t.vertices[2].position[0] = FLT_TRUE_MIN;
    t.vertices[0].position[1] = -0.0f;
    t.vertices[0].uv[0] = -FLT_TRUE_MIN;
    uint8_t *out = NULL;
    size_t size = 0;
    Test_Check(inst_glb_build(&t.model, &out, &size) == 0, "extreme and subnormal values write");
    char *json = glb_json(out, size, NULL);
    Test_Check(strstr(json, "\"min\":[-3.40282347e+38,") != NULL, "the minimum");
    Test_Check(!strstr(json, "nan") && !strstr(json, "inf"), "only JSON numbers");
    free(json);
    free(out);

    /* The cutoff of a masked material is only caught while the JSON is written. */
    triangle_model(&t);
    t.material.alpha_cutoff = NAN;
    out = NULL;
    Test_Check(inst_glb_build(&t.model, &out, &size) == -1 && !out, "a cutoff that is no number");
}

static void writer_counts(void) {
    Triangle t;
    uint8_t *out = NULL;
    size_t size = 0;
    triangle_model(&t);
    errno = 0;
    Test_Check(inst_glb_build(NULL, &out, &size) == -1 && errno == EINVAL, "no model");
    errno = 0;
    Test_Check(inst_glb_build(&t.model, NULL, &size) == -1 && errno == EINVAL, "no file slot");
    errno = 0;
    Test_Check(inst_glb_build(&t.model, &out, NULL) == -1 && errno == EINVAL, "no size slot");

    const uint32_t counts[] = {0, 65536u, 0x7FFFFFFFu, UINT32_MAX};
    for (size_t i = 0; i < 4; ++i) {
        triangle_model(&t);
        t.model.vertex_count = counts[i];
        refused(&t, "a vertex count out of range");
    }
    triangle_model(&t);
    t.model.index_count = 0;
    refused(&t, "no index");
    t.model.index_count = 2;
    refused(&t, "not whole triangles");
    triangle_model(&t);
    t.indices[2] = 3;
    refused(&t, "an index past the vertices");
    triangle_model(&t);
    t.part.first_index = UINT32_MAX;
    refused(&t, "a first index past the end");
    t.part.first_index = 1;
    refused(&t, "a part past the end");
    triangle_model(&t);
    t.part.index_count = UINT32_MAX;
    refused(&t, "a huge part");
    triangle_model(&t);
    t.part.material = UINT32_MAX;
    refused(&t, "no such material");
    triangle_model(&t);
    t.part.bone = 1;
    refused(&t, "no such bone");
    triangle_model(&t);
    t.vertices[0].joints[3] = UINT16_MAX;
    refused(&t, "no such joint");
    triangle_model(&t);
    t.model.bind = NULL;
    refused(&t, "bones with no bind pose");
    triangle_model(&t);
    t.model.events = NULL;
    refused(&t, "events with no list");
    triangle_model(&t);
    t.material.wrap_s = 0;
    refused(&t, "no such wrap");
    triangle_model(&t);
    t.material.filter = UINT32_MAX;
    refused(&t, "no such filter");
    triangle_model(&t);
    t.material.alpha = (InstGlbAlpha)-1;
    refused(&t, "no such alpha mode");

    char images[2][INST_GLB_IMAGE_BYTES] = {"a.png", "b.png"};
    triangle_model(&t);
    t.material.images = images;
    t.material.image_count = 2;
    refused(&t, "two images need a frame time");
    t.material.frame_ticks = 1;
    Test_Check(inst_glb_build(&t.model, &out, &size) == 0, "two timed images");
    free(out);
    out = NULL;
    images[1][0] = 0;
    refused(&t, "an empty path, an early NUL");
    memset(images[1], 'a', sizeof images[1]);
    refused(&t, "a path with no end");
    const char *const bad[] = {"a\"b", "a\\b", "a\nb", "\x01"};
    for (size_t i = 0; i < 4; ++i) {
        Test_Text(images[1], sizeof images[1], "%s", bad[i]);
        refused(&t, "a path that needs a JSON escape");
    }
    t.material.images = NULL;
    refused(&t, "a count with no paths");
}

int main(void) {
    vertex_and_light_rules();
    uv_rules();
    paths_and_arguments();
    good_model_is_little_endian();
    damaged_packs();
    hostile_commands();
    hostile_sections();
    textured_parts();
    check_sides();
    writer_numbers();
    writer_counts();
    return 0;
}
