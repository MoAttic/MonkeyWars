/* SPDX-License-Identifier: GPL-3.0-or-later */
/* PNG, texture, GLB model and level readers: round trips through a mod layer and hostile files
 * through the real VFS. */
#include "../test_text.h"
#include "assets/pack_level.h"
#include "assets/pack_model.h"
#include "assets/pack_png.h"
#include "assets/pack_texture.h"
#include "fixture.h"

#include <math.h>

/* ---- PNG ---- */

static uint8_t predictor(int a, int b, int c) {
    const int p = a + b - c;
    const int pa = abs(p - a), pb = abs(p - b), pc = abs(p - c);
    return (uint8_t)(pa <= pb && pa <= pc ? a : pb <= pc ? b : c);
}

/* Filters RGBA rows, cycling through the five PNG filters from the row `first`. */
static uint8_t *filter_rows(const uint8_t *rgba, size_t width, size_t height, size_t first,
                            size_t *size) {
    const size_t stride = width * 4U;
    const size_t total = (stride + 1U) * height;
    uint8_t *out = must_alloc(total);
    for (size_t y = 0; y < height; ++y) {
        const uint8_t filter = (uint8_t)((y + first) % 5U);
        const size_t row = y * (stride + 1U);
        if (row < total) {
            out[row] = filter;
        }
        for (size_t i = 0; i < stride; ++i) {
            const int a = i >= 4 ? rgba[y * stride + i - 4] : 0;
            const int b = y ? rgba[(y - 1) * stride + i] : 0;
            const int c = y && i >= 4 ? rgba[(y - 1) * stride + i - 4] : 0;
            const int guess[5] = {0, a, b, (a + b) / 2, predictor(a, b, c)};
            if (row + 1U + i < total) {
                out[row + 1U + i] = (uint8_t)(rgba[y * stride + i] - guess[filter]);
            }
        }
    }
    *size = total;
    return out;
}

static void rgba_roundtrip(uint32_t width, uint32_t height, size_t first_filter, size_t step) {
    const size_t bytes = (size_t)width * height * 4U;
    uint8_t *source = must_alloc(bytes);
    uint32_t seed = width * 2654435761U + height;
    for (size_t i = 0; i < bytes; ++i) {
        seed = seed * 1103515245U + 12345U;
        source[i] = (uint8_t)(seed >> 16U);
    }
    size_t scan_size = 0, size = 0;
    uint8_t *scan = filter_rows(source, width, height, first_filter, &scan_size);
    uint8_t *png = png_build(&(PngSpec){.width = width,
                                        .height = height,
                                        .depth = 8,
                                        .ctype = 6,
                                        .scan = scan,
                                        .scan_size = scan_size,
                                        .idat_step = step},
                             &size);
    Pack_Image image;
    CHECK(Pack_PngDecode(png, size, &image) == MOTECH_OK);
    CHECK(image.width == width && image.height == height);
    CHECK(image.rgba && memcmp(image.rgba, source, bytes) == 0);
    Pack_ImageFree(&image);
    Pack_ImageFree(&image);
    CHECK(image.rgba == nullptr);
    free(png);
    free(scan);
    free(source);
}

static int decode(const PngSpec *spec, Pack_Image *keep) {
    size_t size = 0;
    uint8_t *png = png_build(spec, &size);
    Pack_Image image;
    const int status = Pack_PngDecode(png, size, &image);
    CHECK(status == MOTECH_OK ? image.rgba != nullptr
                              : image.rgba == nullptr && !image.width && !image.height);
    if (keep) {
        *keep = image;
    } else {
        Pack_ImageFree(&image);
    }
    free(png);
    return status;
}

static void test_png_roundtrips(void) {
    for (size_t filter = 0; filter < 5; ++filter) {
        rgba_roundtrip(1, 1, filter, 0);
    }
    rgba_roundtrip(1337, 777, 0, 0);
    rgba_roundtrip(419, 1999, 1, 4099);
    rgba_roundtrip(1, 1999, 3, 1);
    rgba_roundtrip(1337, 1, 4, 1);
    rgba_roundtrip(16384, 1, 1, 0);
    rgba_roundtrip(1, 16384, 2, 0);

    /* 4 bit palette of odd width, a transparency table shorter than the palette, an index past it
     */
    static const uint8_t palette[6] = {10, 20, 30, 40, 50, 60};
    static const uint8_t alpha[1] = {7};
    static const uint8_t scan[3] = {0, 0x01, 0xF0};
    Pack_Image image;
    CHECK(decode(&(PngSpec){.width = 3,
                            .height = 1,
                            .depth = 4,
                            .ctype = 3,
                            .palette = palette,
                            .palette_size = 6,
                            .trns = alpha,
                            .trns_size = 1,
                            .scan = scan,
                            .scan_size = 3},
                 &image) == MOTECH_OK);
    static const uint8_t expected[12] = {10, 20, 30, 7, 40, 50, 60, 255, 0, 0, 0, 0};
    CHECK(image.rgba && memcmp(image.rgba, expected, sizeof expected) == 0);
    Pack_ImageFree(&image);
}

static void test_png_refusals(void) {
    static const uint8_t scan[64] = {0};
    const PngSpec one = {.width = 1, .height = 1, .depth = 8, .scan = scan, .scan_size = 2};
    static const struct {
        uint32_t width, height;
        uint8_t depth, ctype, interlace;
        int status;
    } cases[] = {
        {0, 1, 8, 0, 0, MOTECH_ERR_FORMAT},         {1, 0, 8, 0, 0, MOTECH_ERR_FORMAT},
        {20000, 10984, 8, 6, 0, MOTECH_ERR_FORMAT}, {16385, 1, 8, 0, 0, MOTECH_ERR_FORMAT},
        {1, 16385, 8, 0, 0, MOTECH_ERR_FORMAT},     {16384, 16384, 8, 6, 0, MOTECH_ERR_FORMAT},
        {1, 1, 16, 0, 0, MOTECH_ERR_UNSUPPORTED},   {1, 1, 4, 2, 0, MOTECH_ERR_UNSUPPORTED},
        {1, 1, 1, 0, 0, MOTECH_ERR_UNSUPPORTED},    {1, 1, 8, 0, 1, MOTECH_ERR_UNSUPPORTED},
        {1, 1, 8, 1, 0, MOTECH_ERR_FORMAT},         {1, 1, 8, 7, 0, MOTECH_ERR_FORMAT},
    };
    for (size_t i = 0; i < sizeof cases / sizeof *cases; ++i) {
        PngSpec spec = one;
        spec.width = cases[i].width;
        spec.height = cases[i].height;
        spec.depth = cases[i].depth;
        spec.ctype = cases[i].ctype;
        spec.interlace = cases[i].interlace;
        CHECK(decode(&spec, nullptr) == cases[i].status);
    }
    static const uint8_t bad_filter[2] = {5, 0};
    PngSpec spec = one;
    spec.scan = bad_filter;
    CHECK(decode(&spec, nullptr) == MOTECH_ERR_FORMAT);

    size_t size = 0;
    uint8_t *png = png_marker(9, &size);
    Pack_Image image;
    CHECK(Pack_PngDecode(nullptr, size, &image) == MOTECH_ERR_INVALID && !image.rgba);
    CHECK(Pack_PngDecode(png, size, nullptr) == MOTECH_ERR_INVALID);
    CHECK(Pack_PngDecode(png, 0, &image) == MOTECH_ERR_FORMAT);
    /* every single byte damaged, in a buffer of the exact size */
    uint8_t *exact = must_alloc(size);
    static const uint8_t masks[4] = {0x01, 0x04, 0x80, 0xFF};
    for (size_t at = 0; at < size; ++at) {
        for (size_t m = 0; m < 4; ++m) {
            memcpy(exact, png, size);
            exact[at] ^= masks[m];
            const int status = Pack_PngDecode(exact, size, &image);
            CHECK(status == MOTECH_OK ? image.rgba != nullptr : image.rgba == nullptr);
            Pack_ImageFree(&image);
        }
    }
    free(exact);
    free(png);
    Pack_ImageFree(nullptr);
}

/* ---- the mounted tree ---- */

static MoTechVfs *mount(const Tree *tree, const char *mod) {
    MoTechVfs *vfs = motech_vfs_create();
    const char *mods[1] = {mod};
    if (!vfs || motech_vfs_mount(vfs, tree->path, mod ? mods : nullptr, mod ? 1 : 0) != MOTECH_OK) {
        abort();
    }
    return vfs;
}

static void test_texture_layers(void) {
    const Tree tree = tree_make();
    size_t base_size = 0, mod_size = 0;
    uint8_t *base = png_marker(11, &base_size);
    uint8_t *mod = png_marker(22, &mod_size);
    tree_write(&tree, "base/textures/world/0000000000000001_00000000000000ff.png", base, base_size);
    tree_write(&tree, "base/textures/world/ffffffffffffffff_0000000000000000.png", base, base_size);
    tree_write(&tree, "base/images/broken.png", base, base_size - 30);
    tree_write(&tree, "base/images/empty.png", "", 0);
    tree_write(&tree, "mods/m/textures/world/0000000000000001_00000000000000ff.png", mod, mod_size);

    Pack_Image image;
    MoTechVfs *vfs = mount(&tree, nullptr);
    CHECK(Pack_TextureLoad(vfs, 1, 255, &image) == MOTECH_OK && image.rgba[0] == 11);
    Pack_ImageFree(&image);
    motech_vfs_destroy(vfs);
    vfs = mount(&tree, "m");
    CHECK(Pack_TextureLoad(vfs, 1, 255, &image) == MOTECH_OK && image.rgba[0] == 22);
    Pack_ImageFree(&image);
    CHECK(Pack_TextureLoad(vfs, UINT64_MAX, 0, &image) == MOTECH_OK && image.rgba[0] == 11);
    Pack_ImageFree(&image);
    CHECK(Pack_TextureLoad(vfs, 0, 0, &image) == MOTECH_ERR_NOT_FOUND && !image.rgba);
    CHECK(Pack_ImageLoad(vfs, "images/broken.png", &image) != MOTECH_OK && !image.rgba);
    CHECK(Pack_ImageLoad(vfs, "images/empty.png", &image) == MOTECH_ERR_FORMAT && !image.rgba);
    CHECK(Pack_ImageLoad(vfs, "../images/empty.png", &image) == MOTECH_ERR_INVALID);
    CHECK(Pack_ImageLoad(vfs, nullptr, &image) == MOTECH_ERR_INVALID);
    CHECK(Pack_ImageLoad(nullptr, "images/a.png", &image) == MOTECH_ERR_INVALID);
    CHECK(Pack_ImageLoad(vfs, "images/a.png", nullptr) == MOTECH_ERR_INVALID);
    motech_vfs_destroy(vfs);
    free(base);
    free(mod);
    tree_drop(&tree);
}

/* ---- GLB models ---- */

/* One triangle: three positions then three 16 bit indices. */
static void triangle_bin(uint8_t bin[44], float x0, const uint16_t index[3]) {
    memset(bin, 0, 44);
    const float positions[9] = {x0, 0, 0, 1, 0, 0, 0, 1, 0};
    memcpy(bin, positions, sizeof positions);
    memcpy(bin + 36, index, 6);
}

typedef struct {
    const char *position_count, *position_offset, *index_count, *stride, *bone, *extras;
} ModelSpec;

static const ModelSpec good_model = {"3", "0", "3", "12", "0", "{}"};

static size_t model_json(char *json, size_t capacity, const ModelSpec *spec) {
    const int n = snprintf(
        json, capacity,
        "{\"bufferViews\":[{\"buffer\":0,\"byteLength\":36,\"byteStride\":%s},"
        "{\"buffer\":0,\"byteOffset\":36,\"byteLength\":6}],"
        "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"type\":\"VEC3\",\"count\":%s,"
        "\"byteOffset\":%s},{\"bufferView\":1,\"componentType\":5123,\"type\":\"SCALAR\","
        "\"count\":%s}],\"materials\":[{\"extras\":{\"prim\":[1,2,3,4],\"env\":[5,6,7,8]}}],"
        "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1,"
        "\"material\":0,\"extras\":{\"bone\":%s}}]}],\"extras\":%s}",
        spec->stride, spec->position_count, spec->position_offset, spec->index_count, spec->bone,
        spec->extras);
    if (n < 0 || (size_t)n >= capacity) {
        abort();
    }
    return (size_t)n;
}

static uint8_t *glb_build(const char *json, size_t json_size, const uint8_t *bin, size_t bin_size,
                          size_t *size) {
    const size_t padded = (json_size + 3U) & ~(size_t)3;
    const size_t total = 20U + padded + 8U + bin_size;
    uint8_t *out = must_alloc(total);
    put_le32(out, 0x46546C67U);
    put_le32(out + 4, 2);
    put_le32(out + 8, (uint32_t)total);
    put_le32(out + 12, (uint32_t)padded);
    put_le32(out + 16, 0x4E4F534AU);
    memset(out + 20, ' ', padded);
    memcpy(out + 20, json, json_size);
    put_le32(out + 20 + padded, (uint32_t)bin_size);
    put_le32(out + 24 + padded, 0x004E4942U);
    memcpy(out + 28 + padded, bin, bin_size);
    *size = total;
    return out;
}

static int load_glb(const Tree *tree, MoTechVfs *vfs, const uint8_t *glb, size_t size,
                    Pack_Model *keep) {
    tree_write(tree, "base/models/0001.glb", glb, size);
    Pack_Model model;
    const int status = Pack_ModelLoad(vfs, 1, &model);
    CHECK(status == MOTECH_OK || (!model.vertices && !model.indices && !model.parts &&
                                  !model.materials && !model.events && !model.vertex_count));
    if (keep) {
        *keep = model;
    } else {
        Pack_ModelFree(&model);
    }
    return status;
}

static int load_spec(const Tree *tree, MoTechVfs *vfs, const ModelSpec *spec, float x0,
                     const uint16_t index[3], Pack_Model *keep) {
    char json[2048];
    const size_t json_size = model_json(json, sizeof json, spec);
    uint8_t bin[44];
    triangle_bin(bin, x0, index);
    size_t size = 0;
    uint8_t *glb = glb_build(json, json_size, bin, sizeof bin, &size);
    const int status = load_glb(tree, vfs, glb, size, keep);
    free(glb);
    return status;
}

static const uint16_t good_index[3] = {0, 1, 2};

static uint32_t float_bits(float value) {
    uint32_t bits = 0;
    memcpy(&bits, &value, sizeof bits);
    return bits;
}

static void test_model_values(void) {
    const Tree tree = tree_make();
    char path[128];
    tree_path(&tree, "base/keep", path, sizeof path);
    MoTechVfs *vfs = mount(&tree, nullptr);
    const float odd[4] = {NAN, INFINITY, -INFINITY, -0.0F};
    for (size_t i = 0; i < 4; ++i) {
        Pack_Model model;
        CHECK(load_spec(&tree, vfs, &good_model, odd[i], good_index, &model) == MOTECH_OK);
        CHECK(model.vertex_count == 3 && model.index_count == 3 && model.part_count == 1);
        CHECK(model.vertices && float_bits(model.vertices[0].position[0]) == float_bits(odd[i]));
        CHECK(model.lit_count == 0 && model.lit_slots && model.lit_slots[0] == PACK_LIT_NONE);
        Pack_ModelFree(&model);
        Pack_ModelFree(&model);
    }

    /* cues at odd rates */
    ModelSpec spec = good_model;
    spec.extras = "{\"events\":[{\"clip\":0,\"frame\":1,\"cue\":1,\"gain\":1},"
                  "{\"clip\":1,\"frame\":37,\"cue\":37,\"gain\":-0.5},"
                  "{\"clip\":4294967295,\"frame\":984,\"cue\":984,\"gain\":0}]}";
    Pack_Model model;
    CHECK(load_spec(&tree, vfs, &spec, 0, good_index, &model) == MOTECH_OK);
    CHECK(model.event_count == 3 && model.events[1].frame == 37 && model.events[2].cue == 984);
    CHECK(model.events && model.events[2].clip == UINT32_MAX);
    Pack_ModelFree(&model);
    spec.extras = "{\"events\":[]}";
    CHECK(load_spec(&tree, vfs, &spec, 0, good_index, nullptr) == MOTECH_OK);

    static const char *const bad_extras[] = {
        "{\"events\":{}}",
        "{\"events\":[1]}",
        "{\"events\":[{\"clip\":0,\"frame\":1,\"cue\":1}]}",
        "{\"events\":[{\"clip\":0,\"frame\":1,\"cue\":1,\"gain\":NaN}]}",
        "{\"events\":[{\"clip\":-1,\"frame\":1,\"cue\":1,\"gain\":1}]}",
        "{\"events\":[{\"clip\":4294967296,\"frame\":1,\"cue\":1,\"gain\":1}]}",
    };
    for (size_t i = 0; i < sizeof bad_extras / sizeof *bad_extras; ++i) {
        spec.extras = bad_extras[i];
        CHECK(load_spec(&tree, vfs, &spec, 0, good_index, nullptr) != MOTECH_OK);
    }

    const ModelSpec bad[] = {
        {"0", "0", "3", "12", "0", "{}"},          {"4", "0", "3", "12", "0", "{}"},
        {"4294967295", "0", "3", "12", "0", "{}"}, {"3", "4", "3", "12", "0", "{}"},
        {"3", "4294967295", "3", "12", "0", "{}"}, {"3", "0", "2", "12", "0", "{}"},
        {"3", "0", "6", "12", "0", "{}"},          {"3", "0", "4294967295", "12", "0", "{}"},
        {"3", "0", "3", "8", "0", "{}"},           {"3", "0", "3", "4294967295", "0", "{}"},
        {"3", "0", "3", "12", "1", "{}"},          {"-3", "0", "3", "12", "0", "{}"},
        {"3.5", "0", "3", "12", "0", "{}"},
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        CHECK(load_spec(&tree, vfs, &bad[i], 0, good_index, nullptr) == MOTECH_ERR_FORMAT);
    }
    static const uint16_t outside[2][3] = {{0, 1, 3}, {65535, 1, 2}};
    for (size_t i = 0; i < 2; ++i) {
        CHECK(load_spec(&tree, vfs, &good_model, 0, outside[i], nullptr) == MOTECH_ERR_FORMAT);
    }
    motech_vfs_destroy(vfs);
    tree_drop(&tree);
}

static void test_model_damage(void) {
    const Tree tree = tree_make();
    char path[128];
    tree_path(&tree, "base/keep", path, sizeof path);
    MoTechVfs *vfs = mount(&tree, nullptr);
    char json[2048];
    const size_t json_size = model_json(json, sizeof json, &good_model);
    uint8_t bin[44];
    triangle_bin(bin, 0, good_index);
    size_t size = 0;
    uint8_t *glb = glb_build(json, json_size, bin, sizeof bin, &size);
    CHECK(load_glb(&tree, vfs, glb, size, nullptr) == MOTECH_OK);

    /* cut short with the header length still true to the file, then with the old length */
    uint8_t *cut = must_alloc(size);
    for (size_t n = 0; n < size; ++n) {
        memcpy(cut, glb, size);
        CHECK(load_glb(&tree, vfs, cut, n, nullptr) == MOTECH_ERR_FORMAT);
        if (n >= 12) {
            put_le32(cut + 8, (uint32_t)n);
            /* without any of the binary chunk the accessors have nothing to read */
            CHECK(load_glb(&tree, vfs, cut, n, nullptr) == MOTECH_ERR_FORMAT);
        }
    }
    free(cut);

    /* a NUL inside the JSON chunk */
    glb[20 + 1] = '\0';
    CHECK(load_glb(&tree, vfs, glb, size, nullptr) == MOTECH_ERR_FORMAT);
    free(glb);

    /* deeply nested JSON */
    const size_t depth = 20000;
    char *nest = must_alloc(depth * 2U);
    memset(nest, '[', depth);
    memset(nest + depth, ']', depth);
    glb = glb_build(nest, depth * 2U, bin, sizeof bin, &size);
    CHECK(load_glb(&tree, vfs, glb, size, nullptr) == MOTECH_ERR_FORMAT);
    free(glb);
    free(nest);

    Pack_Model model;
    CHECK(Pack_ModelLoad(vfs, UINT32_MAX, &model) == MOTECH_ERR_NOT_FOUND);
    CHECK(Pack_ModelLoadVariant(vfs, UINT32_MAX, UINT32_MAX, &model) == MOTECH_ERR_NOT_FOUND);
    CHECK(Pack_ModelLoadPath(vfs, "../models/0001.glb", &model) == MOTECH_ERR_INVALID);
    CHECK(Pack_ModelLoadPath(vfs, nullptr, &model) == MOTECH_ERR_INVALID);
    CHECK(Pack_ModelLoadPath(nullptr, "models/0001.glb", &model) == MOTECH_ERR_INVALID);
    CHECK(Pack_ModelLoad(vfs, 1, nullptr) == MOTECH_ERR_INVALID);
    Pack_ModelFree(nullptr);
    motech_vfs_destroy(vfs);
    tree_drop(&tree);
}

/* ---- levels ---- */

static void put_text(const Tree *tree, const char *rel, const char *text) {
    tree_write(tree, rel, text, strlen(text));
}

static int open_level(MoTechVfs *vfs, uint32_t id) {
    Pack_Level level;
    const int status = Pack_LevelOpen(vfs, id, &level);
    CHECK(status == MOTECH_OK || (!level.sections && !level.section_count));
    Pack_LevelClose(&level);
    return status;
}

static void test_level_layers(void) {
    const Tree tree = tree_make();
    put_text(&tree, "base/levels/0003/level.json",
             "{\"id\":3,\"geometry\":\"levels/0003/level.glb\","
             "\"sections\":[\"spawns\",\"items\"]}");
    char json[2048];
    const size_t json_size = model_json(json, sizeof json, &good_model);
    uint8_t bin[44];
    triangle_bin(bin, 5, good_index);
    size_t size = 0;
    uint8_t *glb = glb_build(json, json_size, bin, sizeof bin, &size);
    tree_write(&tree, "base/levels/0003/level.glb", glb, size);
    free(glb);
    tree_write(&tree, "base/levels/0003/spawns.bin", "base\0spawns", 11);
    tree_write(&tree, "base/levels/0003/items.bin", "", 0);
    triangle_bin(bin, 9, good_index);
    glb = glb_build(json, json_size, bin, sizeof bin, &size);
    tree_write(&tree, "mods/m/levels/0003/level.glb", glb, size);
    free(glb);
    tree_write(&tree, "mods/m/levels/0003/spawns.bin", "mod", 3);

    for (int i = 0; i < 40; ++i) {
        const bool modded = i % 2 != 0;
        MoTechVfs *vfs = mount(&tree, modded ? "m" : nullptr);
        Pack_Level level;
        CHECK(Pack_LevelOpen(vfs, 3, &level) == MOTECH_OK);
        const Pack_Model *geometry = Pack_LevelGeometry(&level);
        CHECK(geometry && geometry->vertices[0].position[0] == (modded ? 9.0F : 5.0F));
        const uint8_t *bytes = nullptr;
        size_t length = 99;
        CHECK(Pack_LevelSection(&level, "spawns", &bytes, &length) == MOTECH_OK);
        CHECK(length == (modded ? 3U : 11U) &&
              memcmp(bytes, modded ? "mod" : "base\0spawns", length) == 0);
        CHECK(Pack_LevelSection(&level, "items", &bytes, &length) == MOTECH_OK && length == 0);
        CHECK(Pack_LevelSection(&level, "Spawns", &bytes, &length) == MOTECH_ERR_NOT_FOUND);
        CHECK(Pack_LevelSection(&level, "", &bytes, &length) == MOTECH_ERR_NOT_FOUND);
        CHECK(Pack_LevelSection(&level, nullptr, &bytes, &length) == MOTECH_ERR_INVALID);
        CHECK(Pack_LevelSection(&level, "items", nullptr, &length) == MOTECH_ERR_INVALID);
        CHECK(Pack_LevelSection(&level, "items", &bytes, nullptr) == MOTECH_ERR_INVALID);
        Pack_LevelClose(&level);
        Pack_LevelClose(&level);
        CHECK(Pack_LevelGeometry(&level) == nullptr);
        motech_vfs_destroy(vfs);
    }
    tree_drop(&tree);
}

static void test_level_refusals(void) {
    const Tree tree = tree_make();
    char path[128];
    tree_path(&tree, "base/keep", path, sizeof path);
    MoTechVfs *vfs = mount(&tree, nullptr);
    CHECK(open_level(vfs, 1) == MOTECH_ERR_NOT_FOUND);
    static const char *const bad[] = {
        "[]",
        "{\"id\":2,\"sections\":[]}",
        "{\"id\":1.5,\"sections\":[]}",
        "{\"id\":\"1\",\"sections\":[]}",
        "{\"id\":1}",
        "{\"id\":1,\"sections\":{}}",
        "{\"id\":1,\"sections\":[1]}",
        "{\"id\":1,\"sections\":[\"\"]}",
        "{\"id\":1,\"sections\":[\"../a\"]}",
        "{\"id\":1,\"sections\":[\"A\"]}",
        "{\"id\":1,\"sections\":[\"a\",\"a\"]}",
        "{\"id\":1,\"sections\":[],\"geometry\":null}",
        "{\"id\":1,\"sections\":[],\"geometry\":\"levels/0002/level.glb\"}",
    };
    tree_write(&tree, "base/levels/0001/a.bin", "a", 1);
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        put_text(&tree, "base/levels/0001/level.json", bad[i]);
        CHECK(open_level(vfs, 1) == MOTECH_ERR_FORMAT);
    }
    const char *whole = "{\"id\":1,\"sections\":[\"a\"]}";
    for (size_t n = 0; n < strlen(whole); ++n) {
        tree_write(&tree, "base/levels/0001/level.json", whole, n);
        CHECK(open_level(vfs, 1) != MOTECH_OK);
    }
    tree_write(&tree, "base/levels/0001/level.json", "{\"id\":1,\0\"sections\":[]}", 23);
    CHECK(open_level(vfs, 1) != MOTECH_OK);
    put_text(&tree, "base/levels/0001/level.json", "{\"id\":1,\"sections\":[\"a\",\"gone\"]}");
    CHECK(open_level(vfs, 1) == MOTECH_ERR_NOT_FOUND);

    /* the longest section name the level holds, and one more */
    for (size_t length = 63; length <= 64; ++length) {
        char name[65] = {0}, file[128], text[160];
        memset(name, 'n', length);
        Test_Text(file, sizeof file, "base/levels/0001/%s.bin", name);
        tree_write(&tree, file, "x", 1);
        Test_Text(text, sizeof text, "{\"id\":1,\"sections\":[\"%s\"]}", name);
        put_text(&tree, "base/levels/0001/level.json", text);
        CHECK(open_level(vfs, 1) == (length == 63 ? MOTECH_OK : MOTECH_ERR_INVALID));
    }
    put_text(&tree, "base/levels/4294967295/level.json", "{\"id\":4294967295,\"sections\":[]}");
    Pack_Level level;
    CHECK(Pack_LevelOpen(vfs, UINT32_MAX, &level) == MOTECH_OK && level.id == UINT32_MAX);
    CHECK(Pack_LevelGeometry(&level) == nullptr && level.section_count == 0);
    Pack_LevelClose(&level);
    CHECK(Pack_LevelOpen(vfs, 1, nullptr) == MOTECH_ERR_INVALID);
    CHECK(Pack_LevelOpen(nullptr, 1, &level) == MOTECH_ERR_INVALID);
    Pack_LevelClose(nullptr);
    CHECK(Pack_LevelGeometry(nullptr) == nullptr);
    motech_vfs_destroy(vfs);
    tree_drop(&tree);
}

int main(void) {
    test_png_roundtrips();
    test_png_refusals();
    test_texture_layers();
    test_model_values();
    test_model_damage();
    test_level_layers();
    test_level_refusals();
    (void)printf("assets_roundtrip_decoders: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
