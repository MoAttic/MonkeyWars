/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Mutated PNG, GLB and level documents over a faked file system: every input is an exact size heap
 * block. */
#include "assets/pack_level.h"
#include "assets/pack_model.h"
#include "assets/pack_png.h"
#include "assets/pack_texture.h"

#include "deep_check.h"
#include "pack_fixture.h"
#include "pack_model_fixture.h"
#include "../test_text.h"

typedef struct {
    const char *path;
    const void *data;
    size_t size;
} File;

struct MoTechVfs {
    const File *files;
    size_t count;
};

int motech_vfs_read(const MoTechVfs *vfs, const char *path, void **data, size_t *size) {
    for (size_t i = 0; i < vfs->count; ++i) {
        if (strcmp(vfs->files[i].path, path) != 0)
            continue;
        *data = deep_copy(vfs->files[i].data, vfs->files[i].size);
        *size = vfs->files[i].size;
        return MOTECH_OK;
    }
    return MOTECH_ERR_NOT_FOUND;
}

void motech_vfs_free(void *data) {
    free(data);
}

const char *motech_status_name(int status) {
    return status == MOTECH_OK ? "ok" : "error";
}

bool motech_pack_name_valid(const char *name) {
    return name[0] != '\0' && strchr(name, '/') == nullptr && strchr(name, '.') == nullptr;
}

bool motech_pack_path_valid(const char *path) {
    return path[0] != '\0' && path[0] != '/';
}

/* ---- PNG ---- */

static void put_be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24u);
    p[1] = (uint8_t)(v >> 16u);
    p[2] = (uint8_t)(v >> 8u);
    p[3] = (uint8_t)v;
}

static size_t chunk(uint8_t *out, const char *type, const void *body, size_t size) {
    put_be32(out, (uint32_t)size);
    memcpy(out + 4, type, 4);
    if (size)
        memcpy(out + 8, body, size);
    memset(out + 8 + size, 0, 4);
    return size + 12u;
}

/* A PNG whose IDAT is the given zlib stream. */
static size_t png(uint8_t *out, uint32_t w, uint32_t h, int depth, int color, const uint8_t *zlib,
                  size_t zsize) {
    static const uint8_t signature[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    uint8_t header[13] = {0};
    put_be32(header, w);
    put_be32(header + 4, h);
    header[8] = (uint8_t)depth;
    header[9] = (uint8_t)color;
    memcpy(out, signature, 8);
    size_t at = 8;
    at += chunk(out + at, "IHDR", header, sizeof header);
    static const uint8_t palette[6] = {1, 2, 3, 4, 5, 6};
    static const uint8_t alpha[2] = {9, 8};
    if (color == 3) {
        at += chunk(out + at, "PLTE", palette, sizeof palette);
        at += chunk(out + at, "tRNS", alpha, sizeof alpha);
    }
    at += chunk(out + at, "IDAT", zlib, zsize);
    at += chunk(out + at, "IEND", NULL, 0);
    return at;
}

static int decode(const void *data, size_t size) {
    uint8_t *copy = deep_copy(data, size);
    Pack_Image image;
    const int status = Pack_PngDecode(copy, size, &image);
    if (status == MOTECH_OK) {
        EXPECT(image.width >= 1 && image.width <= 16384u && image.height >= 1 &&
               image.height <= 16384u);
        volatile uint8_t last = image.rgba[(size_t)image.width * image.height * 4u - 1u];
        (void)last;
    } else {
        EXPECT(image.rgba == NULL && image.width == 0 && image.height == 0);
    }
    Pack_ImageFree(&image);
    free(copy);
    return status;
}

/* A stored block of n zero bytes (filter 0 rows of zero samples). */
static size_t stored_zeros(uint8_t *out, size_t n) {
    out[0] = 0x78;
    out[1] = 0x01;
    out[2] = 1;
    out[3] = (uint8_t)n;
    out[4] = (uint8_t)(n >> 8u);
    out[5] = (uint8_t)~n;
    out[6] = (uint8_t)(~n >> 8u);
    memset(out + 7, 0, n + 4u);
    return n + 11u;
}

static void png_shapes(void) {
    static const struct {
        int depth, color;
        size_t stride; /* bytes of a 37 pixel row */
    } shapes[] = {{8, 0, 37},  {8, 2, 111}, {8, 3, 37}, {8, 4, 74},
                  {8, 6, 148}, {4, 0, 19},  {4, 3, 19}};
    uint8_t zlib[1024], file[2048];
    for (size_t i = 0; i < sizeof shapes / sizeof *shapes; ++i) {
        const size_t raw = (shapes[i].stride + 1u) * 5u;
        const size_t zsize = stored_zeros(zlib, raw);
        const size_t size = png(file, 37, 5, shapes[i].depth, shapes[i].color, zlib, zsize);
        EXPECT(decode(file, size) == MOTECH_OK);
        /* One row more or less than the stream holds is refused. */
        EXPECT(decode(file, png(file, 37, 6, shapes[i].depth, shapes[i].color, zlib, zsize)) ==
               MOTECH_ERR_FORMAT);
        EXPECT(decode(file, png(file, 37, 4, shapes[i].depth, shapes[i].color, zlib, zsize)) ==
               MOTECH_ERR_FORMAT);
    }
    static const uint32_t sizes[][2] = {
        {0, 1},         {1, 0},      {16385, 1}, {20000, 10984}, {0xFFFFFFFFu, 0xFFFFFFFFu},
        {16384, 16384}, {1337, 777}, {419, 1999}};
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; ++i) {
        const size_t zsize = stored_zeros(zlib, 2);
        EXPECT(decode(file, png(file, sizes[i][0], sizes[i][1], 8, 0, zlib, zsize)) ==
               MOTECH_ERR_FORMAT);
    }
    EXPECT(decode(file, png(file, 1, 1, 16, 0, zlib, stored_zeros(zlib, 3))) ==
           MOTECH_ERR_UNSUPPORTED);
    EXPECT(decode(file, png(file, 1, 1, 8, 5, zlib, stored_zeros(zlib, 2))) == MOTECH_ERR_FORMAT);
    Pack_Image image;
    EXPECT(Pack_PngDecode(NULL, 100, &image) == MOTECH_ERR_INVALID);
    EXPECT(Pack_PngDecode(file, 100, NULL) == MOTECH_ERR_INVALID);
    EXPECT(Pack_ImageLoad(NULL, "a", &image) == MOTECH_ERR_INVALID);
    EXPECT(Pack_ImageLoad(NULL, "a", NULL) == MOTECH_ERR_INVALID);
    Pack_ImageFree(NULL);
}

static void png_mutation(void) {
    /* A fixed Huffman stream with a back reference: literal 0, then a match of 9 at distance 1. */
    static const uint8_t fixed[] = {0x78, 0x01, 0x63, 0x80, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00};
    uint8_t file[256];
    const size_t size = png(file, 4, 2, 8, 0, fixed, sizeof fixed);
    (void)decode(file, size);
    for (size_t n = 0; n < size; ++n)
        (void)decode(file, n);
    for (size_t at = 0; at < size; ++at) {
        for (unsigned v = 0; v < 256u; ++v) {
            uint8_t bad[256];
            memcpy(bad, file, size);
            bad[at] = (uint8_t)v;
            (void)decode(bad, size);
        }
    }
    /* Random deflate bodies reach the dynamic table reader. */
    uint32_t state = 984;
    uint8_t zlib[96];
    for (int round = 0; round < 20000; ++round) {
        for (size_t i = 0; i < sizeof zlib; ++i)
            zlib[i] = (uint8_t)deep_next(&state);
        zlib[0] = 0x78;
        zlib[1] = 0x01;
        if (round % 2)
            zlib[2] = (uint8_t)((zlib[2] & 0xF8u) | 5u);
        uint8_t body[256];
        (void)decode(body,
                     png(body, 37, 37, 8, round % 3 ? 6 : 3, zlib, 6u + deep_next(&state) % 90u));
    }
}

/* ---- GLB ---- */

static int load(const uint8_t *bytes, size_t size) {
    const File files[] = {{"m.glb", bytes, size}};
    MoTechVfs vfs = {files, 1};
    Pack_Model model;
    const int status = Pack_ModelLoadPath(&vfs, "m.glb", &model);
    if (status == MOTECH_OK) {
        for (uint32_t i = 0; i < model.index_count; ++i)
            EXPECT(model.indices[i] < model.vertex_count);
        for (uint32_t i = 0; i < model.part_count; ++i) {
            const Pack_ModelPart *part = &model.parts[i];
            EXPECT(part->material < model.material_count);
            EXPECT((uint64_t)part->first_index + part->index_count <= model.index_count);
            EXPECT(!model.bone_count || part->bone < model.bone_count);
        }
    } else {
        EXPECT(model.vertices == NULL && model.part_count == 0 && model.materials == NULL);
    }
    Pack_ModelFree(&model);
    return status;
}

static void model_mutation(void) {
    static uint8_t file[4096], bad[4096];
    const size_t size = fx_model(file, 2);
    EXPECT(size > 0);
    if (size == 0)
        return;
    EXPECT(load(file, size) == MOTECH_OK);
    for (size_t n = 0; n < size; ++n)
        EXPECT(load(file, n) == MOTECH_ERR_FORMAT);
    static const char swaps[] = {'0', '9', '-', '.', 'e',  '"',    ',',
                                 '}', ']', ' ', 'x', '\0', '\x7f', '\xff'};
    for (size_t at = 0; at < size; ++at) {
        for (size_t v = 0; v < sizeof swaps; ++v) {
            memcpy(bad, file, size);
            bad[at] = (uint8_t)swaps[v];
            (void)load(bad, size);
        }
    }
    uint32_t state = 37;
    for (int round = 0; round < 3000; ++round) {
        memcpy(bad, file, size);
        for (int k = 0; k < 3; ++k)
            bad[deep_next(&state) % size] ^= (uint8_t)(1u << (deep_next(&state) % 8u));
        (void)load(bad, size);
    }
    EXPECT(fx_model(file, 3) == size && load(file, size) == MOTECH_ERR_FORMAT);
    EXPECT(fx_model(file, 0xFFFF) == size && load(file, size) == MOTECH_ERR_FORMAT);

    Pack_Model model;
    EXPECT(Pack_ModelLoadPath(NULL, "m.glb", &model) == MOTECH_ERR_INVALID);
    EXPECT(Pack_ModelLoadPath(NULL, "m.glb", NULL) == MOTECH_ERR_INVALID);
    MoTechVfs none = {NULL, 0};
    EXPECT(Pack_ModelLoad(&none, UINT32_MAX, &model) == MOTECH_ERR_NOT_FOUND);
    EXPECT(Pack_ModelLoadVariant(&none, UINT32_MAX, UINT32_MAX, &model) == MOTECH_ERR_NOT_FOUND);
    Pack_ModelFree(NULL);
}

/* ---- levels ---- */

static int open_level(const void *json, size_t size) {
    const File files[] = {{"levels/0000/level.json", json, size}, {"levels/0000/a.bin", "xyz", 3}};
    MoTechVfs vfs = {files, 2};
    Pack_Level level;
    const int status = Pack_LevelOpen(&vfs, 0, &level);
    if (status != MOTECH_OK)
        EXPECT(level.sections == NULL && level.section_count == 0);
    Pack_LevelClose(&level);
    return status;
}

static void level_mutation(void) {
    static const char good[] = "{\"id\":0,\"sections\":[\"a\"]}";
    const size_t length = sizeof good - 1u;
    EXPECT(open_level(good, length) == MOTECH_OK);
    for (size_t at = 0; at < length; ++at) {
        for (unsigned v = 0; v < 256u; ++v) {
            char bad[sizeof good];
            memcpy(bad, good, sizeof good);
            bad[at] = (char)v;
            (void)open_level(bad, length);
        }
    }
    static const char *const refused[] = {
        "[]",
        "null",
        "{\"sections\":[]}",
        "{\"id\":-1,\"sections\":[]}",
        "{\"id\":0.0,\"sections\":[]}",
        "{\"id\":\"0\",\"sections\":[]}",
        "{\"id\":4294967296,\"sections\":[]}",
        "{\"id\":0,\"sections\":{}}",
        "{\"id\":0,\"sections\":[1]}",
        "{\"id\":0,\"sections\":[\"\"]}",
        "{\"id\":0,\"sections\":[\"a/b\"]}",
        "{\"id\":0,\"sections\":[],\"geometry\":null}",
        "{\"id\":0,\"sections\":[],\"geometry\":\"levels/0001/level.glb\"}",
    };
    for (size_t i = 0; i < sizeof refused / sizeof *refused; ++i)
        EXPECT(open_level(refused[i], strlen(refused[i])) == MOTECH_ERR_FORMAT);
    char name[256];
    Test_Text(name, sizeof name, "{\"id\":0,\"sections\":[\"%0200d\"]}", 0);
    EXPECT(open_level(name, strlen(name)) == MOTECH_ERR_INVALID);
    const char *geometry = "{\"id\":0,\"sections\":[],\"geometry\":\"levels/0000/level.glb\"}";
    EXPECT(open_level(geometry, strlen(geometry)) == MOTECH_ERR_NOT_FOUND);

    Pack_Level level;
    EXPECT(Pack_LevelOpen(NULL, 0, &level) == MOTECH_ERR_INVALID);
    EXPECT(Pack_LevelOpen(NULL, 0, NULL) == MOTECH_ERR_INVALID);
    const uint8_t *bytes = NULL;
    size_t size = 0;
    EXPECT(Pack_LevelSection(NULL, "a", &bytes, &size) == MOTECH_ERR_INVALID);
    EXPECT(Pack_LevelSection(&level, NULL, &bytes, &size) == MOTECH_ERR_INVALID);
    EXPECT(Pack_LevelSection(&level, "a", &bytes, &size) == MOTECH_ERR_NOT_FOUND);
    EXPECT(Pack_LevelGeometry(NULL) == NULL && Pack_LevelGeometry(&level) == NULL);
    Pack_LevelClose(NULL);
}

int main(void) {
    /* The refusals report each file on stderr, which would bury a failed check. */
    if (!freopen("deep_readers.log", "w", stderr))
        return 2;
    png_shapes();
    png_mutation();
    model_mutation();
    level_mutation();
    Test_Flush(stderr);
    if (deep_failures)
        (void)printf("%d failed checks, see deep_readers.log\n", deep_failures);
    else
        Test_Remove("deep_readers.log");
    return deep_failures || failures ? 1 : 0;
}
