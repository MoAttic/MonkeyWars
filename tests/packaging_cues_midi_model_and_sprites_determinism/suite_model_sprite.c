/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The GLB writer, the model decoder over a synthetic world slice, the sprite, texture and world
 * texture decoders and their refusals. */
#include "harness.h"

#include "packaging/native/inst_glb.h"
#include "packaging/native/inst_model.h"
#include "packaging/native/inst_sprite.h"
#include "packaging/native/inst_texture.h"
#include "packaging/native/inst_world.h"

#include <errno.h>
#include <string.h>

/* ---- RNC streams that hold their bytes as literals ---- */

static Bytes rnc_wrap(unsigned method, const Bytes *plain, const Bytes *packed) {
    Bytes out = {0};
    add(&out, "RNC", 3);
    add8(&out, method);
    add32(&out, (uint32_t)plain->size);
    add32(&out, (uint32_t)packed->size);
    add16(&out, inst_rnc_crc16(plain->data, plain->size));
    add16(&out, inst_rnc_crc16(packed->data, packed->size));
    add16(&out, 0);
    add(&out, packed->data, packed->size);
    return out;
}

static Bytes rnc2(const Bytes *plain) {
    Bytes packed = {0};
    /* two leading bits, then a zero bit before each byte: a zero bit byte every eighth */
    for (size_t i = 0; i < 2 + plain->size; ++i) {
        if (i % 8 == 0)
            add8(&packed, 0);
        if (i >= 2)
            add8(&packed, plain->data[i - 2]);
    }
    Bytes out = rnc_wrap(2, plain, &packed);
    bytes_free(&packed);
    return out;
}

typedef struct {
    uint16_t word[8];
    size_t bits;
} BitWords;

static void put_bits(BitWords *out, uint32_t value, unsigned count) {
    for (unsigned i = 0; i < count; ++i, ++out->bits)
        out->word[out->bits / 16] |= (uint16_t)((value >> i & 1u) << (out->bits % 16));
}

/* One literal run of 2 bytes or more: the run table holds one symbol with a one bit code. */
static Bytes rnc1(const Bytes *plain) {
    unsigned symbol = 0;
    while (plain->size >> symbol)
        ++symbol;
    CHECK(symbol >= 2 && symbol <= 17);
    BitWords bits = {0};
    put_bits(&bits, 0, 2);
    put_bits(&bits, symbol + 1, 5);
    for (unsigned i = 0; i <= symbol; ++i)
        put_bits(&bits, i == symbol, 4);
    put_bits(&bits, 0, 5);
    put_bits(&bits, 0, 5);
    put_bits(&bits, 1, 16);
    put_bits(&bits, 0, 1);
    put_bits(&bits, (uint32_t)plain->size, symbol - 1);
    Bytes packed = {0};
    for (size_t i = 0; i < (bits.bits + 15) / 16; ++i) {
        add8(&packed, bits.word[i]);
        add8(&packed, bits.word[i] >> 8u);
    }
    add(&packed, plain->data, plain->size);
    Bytes out = rnc_wrap(1, plain, &packed);
    bytes_free(&packed);
    return out;
}

static void rnc_tests(void) {
    Bytes plain = {0};
    for (unsigned i = 0; i < 300; ++i)
        add8(&plain, i * 13 + 1);
    Bytes streams[2] = {rnc1(&plain), rnc2(&plain)};
    for (unsigned s = 0; s < 2; ++s) {
        uint8_t *owned = nullptr;
        size_t size = 0;
        const uint8_t *out = inst_rnc_unpack_block(streams[s].data, streams[s].size, &owned, &size);
        CHECK(out && out == owned && size == plain.size && !memcmp(out, plain.data, size));
        free(owned);
        /* a cut header is plain bytes, a cut stream is refused */
        for (size_t n = 18; n < streams[s].size; ++n) {
            uint8_t *cut = exact_copy(streams[s].data, n);
            CHECK(!inst_rnc_unpack_block(cut, n, &owned, &size) && !owned);
            free(cut);
        }
        for (size_t at = 4; at < streams[s].size; ++at) {
            uint8_t *bad = exact_copy(streams[s].data, streams[s].size);
            bad[at] = (uint8_t)((unsigned)bad[at] ^ 0x81u);
            const uint8_t *got = inst_rnc_unpack_block(bad, streams[s].size, &owned, &size);
            fold_number(got != nullptr);
            if (got)
                fold(got, size);
            free(owned);
            free(bad);
        }
        bytes_free(&streams[s]);
    }
    bytes_free(&plain);
}

/* ---- the GLB writer ---- */

/* Walks the two chunks of a GLB file and folds the file. */
static void check_glb(const uint8_t *glb, size_t size) {
    CHECK(size >= 28 && !memcmp(glb, "glTF", 4) && glb[4] == 2);
    const size_t total = (size_t)glb[8] | (size_t)glb[9] << 8u | (size_t)glb[10] << 16u;
    const size_t json = (size_t)glb[12] | (size_t)glb[13] << 8u | (size_t)glb[14] << 16u;
    CHECK(total == size && json % 4 == 0 && 28 + json <= size && !memcmp(glb + 16, "JSON", 4));
    const size_t bin =
        (size_t)glb[20 + json] | (size_t)glb[21 + json] << 8u | (size_t)glb[22 + json] << 16u;
    CHECK(28 + json + bin == size && !memcmp(glb + 24 + json, "BIN", 4));
    CHECK(glb[20] == '{' && !memchr(glb + 20, 0, json));
    fold(glb, size);
}

static void glb_tests(void) {
    InstGlbVertex vertices[3] = {0};
    for (unsigned i = 0; i < 3; ++i) {
        vertices[i].position[0] = (float)i * 2.0f;
        vertices[i].position[1] = i == 2 ? 1.5f : -1.0f;
        vertices[i].normal[2] = 1.0f;
        vertices[i].uv[0] = 0.25f * (float)i;
        vertices[i].color[0] = (uint8_t)(i * 100);
        vertices[i].weights[0] = 1.0f;
    }
    uint16_t indices[3] = {0, 1, 2};
    InstGlbPart part = {.index_count = 3, .flags = 7, .mode = 9};
    char images[2][INST_GLB_IMAGE_BYTES] = {"textures/a.png", "textures/b.png"};
    InstGlbMaterial material = {.images = images,
                                .image_count = 2,
                                .frame_ticks = 4,
                                .wrap_s = INST_GLB_CLAMP,
                                .wrap_t = INST_GLB_MIRROR,
                                .filter = INST_GLB_NEAREST,
                                .alpha = INST_GLB_MASK,
                                .alpha_cutoff = 0.5f,
                                .prim = {1, 2, 3, 4},
                                .env = {5, 6, 7, 8}};
    float bind[1][16] = {{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}};
    InstGlbEvent event = {.clip = 1, .frame = 2, .cue = 3, .gain = 0.75f};
    InstGlbModel model = {.vertices = vertices,
                          .vertex_count = 3,
                          .indices = indices,
                          .index_count = 3,
                          .parts = &part,
                          .part_count = 1,
                          .materials = &material,
                          .material_count = 1,
                          .bind = (const float (*)[16])bind,
                          .bone_count = 1,
                          .events = &event,
                          .event_count = 1};
    uint8_t *glb = nullptr;
    size_t size = 0;
    scribble_stack();
    CHECK(!inst_glb_build(&model, &glb, &size));
    check_glb(glb, size);
    CHECK(memmem(glb, size, "\"variations\":[\"textures/a.png\",\"textures/b.png\"]", 48));
    CHECK(memmem(glb, size, "\"inverseBindMatrices\"", 21));
    free(glb);

    model.bone_count = model.event_count = 0;
    material.image_count = 0;
    CHECK(!inst_glb_build(&model, &glb, &size));
    check_glb(glb, size);
    CHECK(!memmem(glb, size, "\"images\"", 8) && !memmem(glb, size, "JOINTS_0", 8));
    free(glb);
    material.image_count = 2;
    model.bone_count = model.event_count = 1;

#define REFUSED(field, value)                                                                      \
    do {                                                                                           \
        const __typeof__(field) was = (field);                                                     \
        (field) = (value);                                                                         \
        glb = nullptr;                                                                             \
        errno = 0;                                                                                 \
        CHECK(inst_glb_build(&model, &glb, &size) == -1 && errno == EINVAL && !glb);               \
        (field) = was;                                                                             \
    } while (0)
    REFUSED(model.vertex_count, 0);
    REFUSED(model.vertex_count, 65536);
    REFUSED(model.index_count, 2);
    REFUSED(model.part_count, 0);
    REFUSED(model.material_count, 0);
    REFUSED(model.bind, nullptr);
    REFUSED(model.events, nullptr);
    REFUSED(indices[2], 3);
    REFUSED(part.index_count, 6);
    REFUSED(part.first_index, 1);
    REFUSED(part.material, 1);
    REFUSED(part.bone, 1);
    REFUSED(material.frame_ticks, 0);
    REFUSED(material.wrap_s, 0);
    REFUSED(material.wrap_t, 0);
    REFUSED(material.filter, 0);
    InstGlbAlpha beyond;
    const int three = INST_GLB_BLEND + 1;
    memcpy(&beyond, &three, sizeof beyond);
    REFUSED(material.alpha, beyond);
    REFUSED(images[1][0], 0);
    REFUSED(images[1][0], '"');
    REFUSED(images[1][0], '\n');
    REFUSED(vertices[1].position[0], 1.0f / 0.0f);
    REFUSED(vertices[1].uv[1], 0.0f / 0.0f);
    REFUSED(vertices[1].baked[0], 1.0f / 0.0f);
    REFUSED(vertices[1].joints[0], 1);
    REFUSED(bind[0][5], 0.0f / 0.0f);
    REFUSED(event.gain, 1.0f / 0.0f);
#undef REFUSED
}

/* ---- a world slice with one model ---- */

enum { RECORDS = 7 };

static Bytes texture_resource(unsigned format) {
    Bytes parts[3] = {{0}, {0}, {0}};
    const uint8_t info[4] = {(uint8_t)format, 4, 2, 2};
    add(&parts[0], info, sizeof info);
    /* the bytes of one frame: two frames that differ */
    const size_t bytes = inst_world_frame_bytes(info);
    Bytes frames[2] = {{0}, {0}}, palettes[1] = {{0}};
    for (unsigned f = 0; f < 2; ++f)
        for (size_t i = 0; i < bytes; ++i)
            add8(&frames[f], (unsigned)(i * 5 + (size_t)f * 3 + format));
    parts[1] = pack_of(frames, 2);
    for (unsigned i = 0; i < 16; ++i)
        add16(&palettes[0], i * 0x1085u + 1);
    parts[2] = pack_of(palettes, 1);
    Bytes out = pack_of(parts, 3);
    for (unsigned i = 0; i < 3; ++i)
        bytes_free(&parts[i]);
    bytes_free(&frames[0]);
    bytes_free(&frames[1]);
    bytes_free(&palettes[0]);
    return out;
}

static Bytes material_part(uint32_t texture, uint32_t flags, const uint8_t *commands, size_t size) {
    Bytes parts[2] = {{0}, {0}};
    add32(&parts[0], texture);
    add32(&parts[0], flags);
    add32(&parts[0], 0x00000300u);
    add32(&parts[0], 0x10203040u);
    add32(&parts[0], 0x50607080u);
    add32(&parts[0], 0);
    add(&parts[1], commands, size);
    Bytes out = pack_of(parts, 2);
    bytes_free(&parts[0]);
    bytes_free(&parts[1]);
    return out;
}

/* The unpacked model pack: skinned with baked light (six sections) or plain (three). */
static Bytes model_pack(bool skinned) {
    Bytes parts[6] = {{0}, {0}, {0}, {0}, {0}, {0}};
    add32(&parts[0], 16);
    add32(&parts[0], RECORDS);
    for (unsigned i = 0; i < RECORDS; ++i) {
        add16(&parts[0], i * 10);
        add16(&parts[0], (i & 1u) ? 0xfff0u : 16u);
        add16(&parts[0], i * i);
        add16(&parts[0], i == 2 ? INST_MODEL_VERTEX_KEEP_COLOR : 0);
        add16(&parts[0], i * 32);
        add16(&parts[0], i * 64);
        add32(&parts[0], 0x7f0081ffu);
    }
    add32(&parts[1], 4);
    add32(&parts[1], skinned ? RECORDS : 0);
    for (unsigned i = 0; skinned && i < RECORDS; ++i)
        add32(&parts[1], 0x007f8001u * i);
    static const uint8_t first[] = {0x20, 0x03, 0x80, 0x22, 0x40, 0x01, 0x20, 0x61, 0x80,
                                    0x43, 0x61, 0x01, 0x00, 0x02, 0x00, 0x80, 0x22, 0x00};
    static const uint8_t empty[] = {0x00};
    static const uint8_t last[] = {0x20, 0x03, 0x80, 0x22, 0x00};
    Bytes drawn[3] = {material_part(0, INST_MODEL_FLAG_CPU_LIT | 0x100u, first, sizeof first),
                      material_part(0, 0x20u, empty, sizeof empty),
                      material_part(0xffffffffu, INST_MODEL_FLAG_UNSHADED, last, sizeof last)};
    parts[2] = pack_of(drawn, 3);
    add32(&parts[5], 64);
    add32(&parts[5], 3);
    Bytes out = pack_of(parts, skinned ? 6 : 3);
    for (unsigned i = 0; i < 3; ++i)
        bytes_free(&drawn[i]);
    for (unsigned i = 0; i < 6; ++i)
        bytes_free(&parts[i]);
    return out;
}

/* The world slice: object 0 has two model variants, object 1 none and object 2 no bytes. */
static Bytes world_of(const Bytes *first_pack, const Bytes *sprite) {
    Bytes plain = model_pack(false);
    Bytes variants[2] = {rnc2(first_pack), rnc2(&plain)};
    Bytes objects[3] = {{0}, {0}, {0}};
    Bytes entry[2] = {{0}, pack_of(variants, 2)};
    add32(&entry[0], 0);
    objects[0] = pack_of(entry, 2);
    Bytes none[2] = {{0}, {0}};
    add32(&none[0], 0);
    objects[1] = pack_of(none, 2);
    Bytes textures[3] = {texture_resource(0), {0}, {0}};
    Bytes packed = texture_resource(1);
    textures[2] = rnc1(&packed);
    Bytes sprites[2] = {rnc2(sprite), {0}};
    Bytes groups[INST_WORLD_GROUP_SPRITES + 1] = {0};
    groups[0] = pack_of(objects, 3);
    groups[INST_WORLD_GROUP_TEXTURES] = pack_of(textures, 3);
    groups[INST_WORLD_GROUP_SPRITES] = pack_of(sprites, 2);
    Bytes world = pack_of(groups, INST_WORLD_GROUP_SPRITES + 1);
    for (size_t i = 0; i <= INST_WORLD_GROUP_SPRITES; ++i)
        bytes_free(&groups[i]);
    for (unsigned i = 0; i < 3; ++i) {
        bytes_free(&objects[i]);
        bytes_free(&textures[i]);
    }
    for (unsigned i = 0; i < 2; ++i) {
        bytes_free(&variants[i]);
        bytes_free(&entry[i]);
        bytes_free(&none[i]);
        bytes_free(&sprites[i]);
    }
    bytes_free(&packed);
    bytes_free(&plain);
    return world;
}

static int build_model(const uint8_t *world, size_t size, size_t object, size_t variant) {
    uint8_t *glb = nullptr;
    size_t glb_size = 0;
    scribble_stack();
    const int rc = inst_model_build_variant(world, size, object, variant, &glb, &glb_size);
    fold_number((uint64_t)rc);
    if (!rc) {
        check_glb(glb, glb_size);
        free(glb);
    }
    return rc;
}

static void model_tests(void) {
    Bytes pack = model_pack(true);
    /* the model decoder reads no sprite: two bytes keep each of its many worlds small */
    Bytes dot = {0};
    add16(&dot, 0);
    Bytes world = world_of(&pack, &dot);
    size_t count = 0;
    CHECK(!inst_model_count(world.data, world.size, &count) && count == 3);
    CHECK(!inst_model_variant_count(world.data, world.size, 0, &count) && count == 2);
    CHECK(!inst_model_variant_count(world.data, world.size, 1, &count) && count == 0);
    CHECK(inst_model_variant_count(world.data, world.size, 2, &count) == -1 && errno == ENOENT);
    CHECK(inst_model_variant_count(nullptr, 0, 0, &count) == -1 && errno == EINVAL);

    uint8_t *glb = nullptr;
    size_t size = 0;
    CHECK(!inst_model_build(world.data, world.size, 0, &glb, &size));
    check_glb(glb, size);
    CHECK(memmem(glb, size, "textures/world/", 15) && memmem(glb, size, "\"bone2\"", 7));
    free(glb);
    CHECK(!build_model(world.data, world.size, 0, 1));
    CHECK(build_model(world.data, world.size, 0, 2) == -1 && errno == ENOENT);
    CHECK(build_model(world.data, world.size, 1, 0) == -1 && errno == ENOENT);
    CHECK(build_model(world.data, world.size, 2, 0) == -1 && errno == ENOENT);
    CHECK(build_model(world.data, world.size, 3, 0) == -1 && errno == ENOENT);
    CHECK(inst_model_build(nullptr, 0, 0, &glb, &size) == -1 && errno == EINVAL);

    char path[32];
    CHECK(!inst_model_path(path, sizeof path, 7, 0) && !strcmp(path, "models/0007.glb"));
    CHECK(!inst_model_path(path, sizeof path, 7, 3) && !strcmp(path, "models/0007_03.glb"));
    CHECK(inst_model_path(path, 8, 7, 0) == -1);

    /* the textures group ends where the model stops reading */
    const uint8_t *end = world.data + 4 + (size_t)4 * (INST_WORLD_GROUP_TEXTURES + 1);
    const size_t needed = (size_t)end[2] << 8u | (size_t)end[3];
    for (size_t n = 0; n < world.size; ++n) {
        uint8_t *cut = exact_copy(world.data, n);
        const int rc = build_model(cut, n, 0, 0);
        CHECK(n >= needed || rc == -1);
        free(cut);
    }
    /* each byte of the unpacked pack in turn, packed again so the checksums pass */
    static const uint8_t flips[] = {0x01, 0xFF};
    for (size_t at = 0; at < pack.size; ++at)
        for (size_t f = 0; f < sizeof flips; ++f) {
            Bytes bad = {0};
            add(&bad, pack.data, pack.size);
            bad.data[at] = (uint8_t)((unsigned)bad.data[at] ^ flips[f]);
            Bytes mutated = world_of(&bad, &dot);
            (void)build_model(mutated.data, mutated.size, 0, 0);
            bytes_free(&mutated);
            bytes_free(&bad);
        }

    uint8_t color[4];
    float normal[3], baked[3];
    const uint8_t record[16] = {[7] = INST_MODEL_VERTEX_KEEP_COLOR, [12] = 127, [13] = 0x81};
    inst_model_vertex_look(record, INST_MODEL_FLAG_CPU_LIT, color, normal);
    CHECK(color[0] == 127 && color[3] == 255 && normal[0] == 0.0f);
    inst_model_vertex_look(record, 0, color, normal);
    CHECK(color[0] == 255 && normal[0] == 1.0f && normal[1] == -1.0f);
    inst_model_baked_light(0x007f8000u, baked);
    CHECK(baked[0] == 254.0f && baked[1] == -256.0f && baked[2] == 0.0f);
    bytes_free(&dot);
    bytes_free(&world);
    bytes_free(&pack);
}

/* ---- sprite bundles ---- */

/* One frame's grid, tiled as the cartridge's tool does, with noise in every pixel and pad column.
 */
static Bytes sprite_grid(unsigned width, unsigned height, unsigned tag) {
    Bytes grid = {0};
    add16(&grid, (width + 31) / 32);
    add16(&grid, (height + 31) / 32);
    add16(&grid, width);
    add16(&grid, height);
    unsigned noise = width * 31 + height + tag;
    for (unsigned y = 0; y < height; y += 32)
        for (unsigned x = 0; x < width; x += 32) {
            const unsigned tw = ((width - x < 32 ? width - x : 32) + 15) / 16 * 16;
            const unsigned th = height - y < 32 ? height - y : 32;
            add32(&grid, tw);
            add32(&grid, th);
            const size_t area = (size_t)tw * th;
            for (size_t i = 0; i < (tag ? area / 2 : area * 2 + area / 2); ++i)
                add8(&grid, (noise = noise * 1103515245u + 12345u) >> 16u);
        }
    return grid;
}

static Bytes bundle_of(const Bytes *grids, const uint8_t *tags, unsigned count) {
    Bytes out = {0};
    add16(&out, count);
    add16(&out, 0x1234);
    add32(&out, 0);
    size_t at = 8 + 8 * (size_t)count;
    for (unsigned i = 0; i < count; ++i) {
        add32(&out, (uint32_t)at);
        add32(&out, (uint32_t)tags[i] << 24u);
        at += grids[i].size;
    }
    for (unsigned i = 0; i < count; ++i)
        add(&out, grids[i].data, grids[i].size);
    return out;
}

static Bytes sprite_bundle(void) {
    static const uint8_t tags[3] = {0, 1, 0};
    Bytes grids[3] = {sprite_grid(33, 33, 0), sprite_grid(20, 5, 1), sprite_grid(1, 1, 0)};
    Bytes out = bundle_of(grids, tags, 3);
    for (unsigned i = 0; i < 3; ++i)
        bytes_free(&grids[i]);
    return out;
}

static void decode_frame(const uint8_t *bundle, size_t size, int frame, int width, int height) {
    int w = 0, h = 0;
    scribble_stack();
    uint8_t *rgba = inst_sprite_decode_bundle(bundle, size, frame, &w, &h);
    CHECK(rgba && w == width && h == height);
    fold(rgba, (size_t)w * (size_t)h * 4);
    free(rgba);
}

static void sprite_tests(void) {
    Bytes bundle = sprite_bundle();
    decode_frame(bundle.data, bundle.size, 0, 33, 33);
    decode_frame(bundle.data, bundle.size, 1, 20, 5);
    decode_frame(bundle.data, bundle.size, 2, 1, 1);
    decode_frame(bundle.data, bundle.size, 4, 20, 5);
    decode_frame(bundle.data, bundle.size, -1, 33, 33);
    Bytes packed[2] = {rnc1(&bundle), rnc2(&bundle)};
    decode_frame(packed[0].data, packed[0].size, 0, 33, 33);
    decode_frame(packed[1].data, packed[1].size, 2, 1, 1);

    InstWorldSpriteFiles files;
    scribble_stack();
    CHECK(!inst_world_sprite_export(bundle.data, bundle.size, &files));
    CHECK(files.id == 0x1234 && files.frames == 3 && files.tags[1] == 1);
    for (size_t i = 0; i < files.frames; ++i)
        fold(files.file[i].data, files.file[i].size);
    uint8_t *back = nullptr;
    size_t back_size = 0;
    png_leak_pause(); /* a sprite frame's PNG carries the private chunk */
    CHECK(!inst_world_sprite_import(&files, &back, &back_size));
    CHECK(back_size == bundle.size && !memcmp(back, bundle.data, back_size));
    free(back);
    /* a damaged or cut picture is refused */
    for (size_t at = 0; at < files.file[1].size; at += 3) {
        uint8_t *whole = files.file[1].data;
        const size_t whole_size = files.file[1].size;
        files.file[1].data = exact_copy(whole, at);
        files.file[1].size = at;
        CHECK(inst_world_sprite_import(&files, &back, &back_size) == -1 && !back);
        free(files.file[1].data);
        files.file[1].data = whole;
        files.file[1].size = whole_size;
    }
    files.tags[0] = 2;
    CHECK(inst_world_sprite_import(&files, &back, &back_size) == -1);
    files.tags[0] = 0;
    files.frames = 0;
    CHECK(inst_world_sprite_import(&files, &back, &back_size) == -1);
    files.frames = 3;
    png_leak_resume();
    inst_world_sprite_files_free(&files);

    /* the last frame's one tile carries the end of the bundle, so every cut is refused */
    for (size_t n = 0; n < bundle.size; n += n + 64 < bundle.size ? 7 : 1) {
        uint8_t *cut = exact_copy(bundle.data, n);
        int w = 0, h = 0;
        CHECK(!inst_sprite_decode_bundle(cut, n, 2, &w, &h));
        CHECK(inst_world_sprite_export(cut, n, &files) == -1 && !files.file);
        free(cut);
    }
    /* grid and tile counts and sizes of the first frame at and past their limits */
    const size_t grid = 8 + 8 * 3;
    const struct {
        size_t at;
        unsigned value;
    } bad[] = {{grid, 0},         {grid, 65},           {grid + 2, 0},
               {grid + 2, 65},    {grid + 8 + 2, 0},    {grid + 8 + 2, 1040},
               {grid + 8 + 6, 0}, {grid + 8 + 6, 1040}, {0, 0},
               {8 + 2, 0xffff},   {8 + 4, 0x0200}};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        uint8_t *copy = exact_copy(bundle.data, bundle.size);
        copy[bad[i].at] = (uint8_t)(bad[i].value >> 8u);
        copy[bad[i].at + 1] = (uint8_t)bad[i].value;
        int w = 0, h = 0;
        CHECK(!inst_sprite_decode_bundle(copy, bundle.size, 0, &w, &h));
        CHECK(inst_world_sprite_export(copy, bundle.size, &files) == -1);
        free(copy);
    }
    bytes_free(&packed[0]);
    bytes_free(&packed[1]);
    bytes_free(&bundle);
}

/* A whole cartridge image around one resource bank, for the lookup by resource id. */
static void sprite_rom_tests(void) {
    enum { TABLE = 0x28B244, BANK = 0x1000, DIRECTORY = 0x60 };
    const size_t size = TABLE + 28;
    uint8_t *rom = calloc(size, 1);
    CHECK(rom);
    Bytes grid = sprite_grid(24, 24, 0);
    static const uint8_t tag = 0;
    Bytes bundle = bundle_of(&grid, &tag, 1);
    Bytes directory = {0}, types = {0};
    add32(&directory, 2);
    add32(&directory, 16);
    add32(&directory, (uint32_t)(16 + bundle.size));
    add32(&directory, (uint32_t)(16 + 2 * bundle.size));
    add(&directory, bundle.data, bundle.size);
    add(&directory, bundle.data, bundle.size);
    add32(&types, 4);
    add32(&types, 2);
    add32(&types, 7);
    add32(&types, INST_SPRITE_FRAG_TAG_MONKEY);
    const uint32_t types_at = DIRECTORY + (uint32_t)directory.size;
    set32(rom + TABLE + 24, BANK);
    set32(rom + BANK, 20);
    set32(rom + BANK + 68, DIRECTORY); /* words 17, 18 and 19 of the bank */
    set32(rom + BANK + 72, types_at);
    set32(rom + BANK + 76, types_at + (uint32_t)types.size);
    memcpy(rom + BANK + DIRECTORY, directory.data, directory.size);
    memcpy(rom + BANK + types_at, types.data, types.size);

    static const uint32_t ids[] = {7, INST_SPRITE_FRAG_TAG_MONKEY};
    for (size_t i = 0; i < 2; ++i) {
        int w = 0, h = 0;
        scribble_stack();
        uint8_t *rgba = inst_sprite_decode(rom, size, ids[i], 0, &w, &h);
        CHECK(rgba && w == 24 && h == 24);
        fold(rgba, (size_t)w * (size_t)h * 4);
        free(rgba);
    }
    int w = 0, h = 0;
    CHECK(!inst_sprite_decode(rom, size, 8, 0, &w, &h));
    CHECK(!inst_sprite_decode(rom, size - 1, 7, 0, &w, &h));
    set32(rom + BANK, 513);
    CHECK(!inst_sprite_decode(rom, size, 7, 0, &w, &h));
    set32(rom + BANK, 20);
    set32(rom + TABLE + 24, (uint32_t)size - 8);
    CHECK(!inst_sprite_decode(rom, size, 7, 0, &w, &h));
    bytes_free(&types);
    bytes_free(&directory);
    bytes_free(&bundle);
    bytes_free(&grid);
    free(rom);
}

/* ---- textures ---- */

static void texture_round_trip(unsigned bits, unsigned width, unsigned height, unsigned colors) {
    const size_t bytes = inst_texture_pixel_bytes(bits, width, height);
    uint8_t *pixels = malloc(bytes), *again = malloc(bytes);
    uint8_t *palette = malloc(colors ? 2 * colors : 1),
            *palette_again = malloc(colors ? 2 * colors : 1);
    CHECK(pixels && again && palette && palette_again);
    for (size_t i = 0; i < bytes; ++i)
        pixels[i] = (uint8_t)(i * 37 + bits);
    for (size_t i = 0; i < 2 * (size_t)colors; ++i)
        palette[i] = (uint8_t)(i * 91 + 5);
    uint8_t *png = nullptr;
    size_t size = 0;
    scribble_stack();
    CHECK(!inst_texture_encode(bits, width, height, colors, pixels, colors ? palette : nullptr,
                               &png, &size));
    fold(png, size);
    const bool padded = inst_texture_row_bytes(bits, width) * 8U != (size_t)width * bits;
    if (padded)
        png_leak_pause(); /* a padded texture's PNG carries the private chunk */
    CHECK(!inst_texture_decode(bits, width, height, colors, png, size, again,
                               colors ? palette_again : nullptr));
    CHECK(!memcmp(pixels, again, bytes));
    CHECK(!colors || !memcmp(palette, palette_again, 2 * (size_t)colors));
    CHECK(inst_texture_decode(bits, width + 1, height, colors, png, size, again, palette_again) ==
          -1);
    CHECK(inst_texture_decode(bits, width, height + 1, colors, png, size, again, palette_again) ==
          -1);
    for (size_t n = 0; n < size; ++n) {
        uint8_t *cut = exact_copy(png, n);
        CHECK(inst_texture_decode(bits, width, height, colors, cut, n, again, palette_again) == -1);
        free(cut);
    }
    if (padded)
        png_leak_resume();
    free(png);
    free(pixels);
    free(again);
    free(palette);
    free(palette_again);
}

static void texture_tests(void) {
    texture_round_trip(4, 7, 3, 0);
    texture_round_trip(4, 16, 2, 11);
    texture_round_trip(8, 9, 3, 0);
    texture_round_trip(8, 1, 1, 256);
    texture_round_trip(16, 5, 3, 0);
    texture_round_trip(32, 3, 2, 0);
    CHECK(inst_texture_row_bytes(4, 17) == 16 && inst_texture_row_bytes(32, 3) == 16);
    CHECK(!inst_texture_convertible(2, 1, 1, 0) && !inst_texture_convertible(8, 0, 1, 0));
    CHECK(!inst_texture_convertible(8, 1, 0, 0) && !inst_texture_convertible(4, 1, 1, 17));
    CHECK(!inst_texture_convertible(16, 1, 1, 1));
    CHECK(!inst_texture_convertible(8, INST_PNG_MAX_SIDE + 1, 1, 0));
    CHECK(inst_texture_convertible(8, INST_PNG_MAX_SIDE, INST_PNG_MAX_SIDE, 0));
    uint8_t *png = nullptr;
    size_t size = 0;
    const uint8_t pixel[8] = {0};
    CHECK(inst_texture_encode(8, 1, 1, 1, pixel, nullptr, &png, &size) == -1 && !png);
    CHECK(inst_texture_encode(8, 1, 1, 0, nullptr, nullptr, &png, &size) == -1);
}

/* ---- world textures ---- */

static void world_tests(void) {
    for (unsigned format = 0; format <= 5; ++format) {
        Bytes block = texture_resource(format);
        InstWorldTexture shape;
        CHECK(!inst_world_texture_shape(block.data, block.size, &shape));
        CHECK(shape.format == format && shape.frames == 2 && shape.palettes == 1);
        InstWorldImage image;
        scribble_stack();
        CHECK(!inst_world_texture_rgba(block.data, block.size, 1, 0, &image));
        CHECK(image.width == shape.width && image.height == shape.height);
        fold(image.rgba, (size_t)image.width * image.height * 4);
        free(image.rgba);
        CHECK(inst_world_texture_rgba(block.data, block.size, 2, 0, &image) == -1 && !image.rgba);
        CHECK((inst_world_texture_rgba(block.data, block.size, 0, 1, &image) == -1) ==
              (inst_world_paletted(format) != 0));
        free(image.rgba);
        uint64_t key = 0;
        CHECK(!inst_world_texture_frame_key(block.data, block.size, 0, &key));
        fold_number(key);
        for (size_t n = 0; n < block.size; ++n) {
            uint8_t *cut = exact_copy(block.data, n);
            CHECK(inst_world_texture_shape(cut, n, &shape) == -1 || shape.palettes == 0);
            if (!inst_world_texture_rgba(cut, n, 0, 0, &image)) {
                fold(image.rgba, (size_t)image.width * image.height * 4);
                free(image.rgba);
            }
            free(cut);
        }
        bytes_free(&block);
    }

    Bytes pack = model_pack(true);
    Bytes sprite = sprite_bundle();
    Bytes world = world_of(&pack, &sprite);
    bytes_free(&sprite);
    InstWorldAudit audit;
    CHECK(!inst_world_audit(world.data, world.size, &audit));
    CHECK(audit.textures == 3 && audit.textures_empty == 1 && audit.textures_read == 2);
    CHECK(audit.formats[0] == 1 && audit.formats[1] == 1);
    CHECK(audit.sprites == 2 && audit.sprites_read == 1 && audit.sprite_frames == 3);
    CHECK(inst_world_audit(world.data, 7, &audit) == -1);
    uint8_t *owned = nullptr;
    const uint8_t *bytes = nullptr;
    size_t size = 0, count = 0;
    CHECK(!inst_world_texture_block(world.data, world.size, 2, &owned, &bytes, &size) && owned);
    fold(bytes, size);
    free(owned);
    CHECK(inst_world_texture_block(world.data, world.size, 1, &owned, &bytes, &size) == -1);
    CHECK(inst_world_texture_block(world.data, world.size, 3, &owned, &bytes, &size) == -1);
    CHECK(!inst_world_sprite_block(world.data, world.size, 0, &owned, &bytes, &size) && owned);
    fold(bytes, size);
    free(owned);
    CHECK(inst_world_sprite_block(world.data, world.size, 1, &owned, &bytes, &size) == -1);
    CHECK(!inst_world_group_count(world.data, world.size, INST_WORLD_GROUP_SPRITES, &count));
    CHECK(count == 2);
    CHECK(inst_world_group_count(world.data, world.size, 1, &count) == -1);
    CHECK(inst_world_group_count(world.data, world.size, 17, &count) == -1);
    bytes_free(&world);
    bytes_free(&pack);
}

void suite_model_glb(void) {
    rnc_tests();
    glb_tests();
    model_tests();
}

void suite_sprite_texture(void) {
    sprite_tests();
    sprite_rom_tests();
    texture_tests();
    world_tests();
}
