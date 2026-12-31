/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Malformed, truncated, overflowing and odd sized inputs of the PNG, texture, model and level readers, over an in memory
 * VFS so no test reaches the disk. */
#include "assets/pack_level.h"
#include "assets/pack_model.h"
#include "assets/pack_png.h"
#include "assets/pack_texture.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

static void check(int ok, const char *what, int line)
{
    if (ok) return;
    (void)fprintf(stderr, "pack_bounds:%d: %s\n", line, what);
    failures++;
}
#define CHECK(x) check((x) ? 1 : 0, #x, __LINE__)

typedef struct {
    const char *path;
    const void *data;
    size_t size;
} File;

struct MoTechVfs {
    const File *files;
    size_t count;
};

/* The seams the readers call, faked: a file is an exact size heap copy, so a read past it is a sanitizer report. */
int motech_vfs_read(const MoTechVfs *vfs, const char *path, void **data, size_t *size)
{
    for (size_t i = 0; i < vfs->count; ++i) {
        if (strcmp(vfs->files[i].path, path) != 0) continue;
        void *copy = malloc(vfs->files[i].size ? vfs->files[i].size : 1u);
        if (!copy) return MOTECH_ERR_NOMEM;
        if (vfs->files[i].size) memcpy(copy, vfs->files[i].data, vfs->files[i].size);
        *data = copy;
        *size = vfs->files[i].size;
        return MOTECH_OK;
    }
    return MOTECH_ERR_NOT_FOUND;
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
    return name[0] != '\0' && strchr(name, '/') == nullptr && strchr(name, '.') == nullptr;
}

bool motech_pack_path_valid(const char *path)
{
    return path[0] != '\0' && path[0] != '/';
}

/* ---- PNG ---- */

typedef struct {
    uint8_t *bytes;
    size_t at;
} Writer;

static void put(Writer *w, const void *data, size_t size)
{
    if (size) memcpy(w->bytes + w->at, data, size);
    w->at += size;
}

static void put_be32(Writer *w, uint32_t v)
{
    const uint8_t b[4] = {(uint8_t)(v >> 24u), (uint8_t)(v >> 16u), (uint8_t)(v >> 8u), (uint8_t)v};
    put(w, b, sizeof b);
}

static void put_chunk(Writer *w, const char type[static 4], const void *body, size_t size)
{
    put_be32(w, (uint32_t)size);
    put(w, type, 4u);
    put(w, body, size);
    put_be32(w, 0); /* the decoder reads no checksum */
}

typedef struct {
    uint32_t width, height;
    uint8_t ctype, compression;
    size_t scan_size; /* bytes the zlib stream yields, each row a zero filter byte and then x mod 251 */
    size_t row_size;
    bool empty_idat_first;
} Png;

static uint8_t *make_png(const Png *png, size_t *size)
{
    enum { BLOCK = 65535 };
    const size_t blocks = png->scan_size / BLOCK + 1u;
    const size_t zsize = 2u + blocks * 5u + png->scan_size + 4u;
    uint8_t *zlib = calloc(zsize, 1u);
    uint8_t *encoded = malloc(zsize + 128u);
    if (!zlib || !encoded) exit(2);
    Writer w = {encoded, 0};
    Writer z = {zlib, 0};
    const uint8_t head[2] = {0x78, 0x01};
    put(&z, head, sizeof head);
    size_t done = 0;
    for (size_t b = 0; b < blocks; ++b) {
        const size_t len = png->scan_size - done > BLOCK ? BLOCK : png->scan_size - done;
        const uint8_t block[5] = {(uint8_t)(b + 1u == blocks), (uint8_t)len, (uint8_t)(len >> 8u), (uint8_t)~len,
                                  (uint8_t)(~len >> 8u)};
        put(&z, block, sizeof block);
        for (size_t i = 0; i < len; ++i, ++done) {
            const size_t column = done % png->row_size;
            z.bytes[z.at++] = (uint8_t)(column ? (column - 1u) % 251u : 0u);
        }
    }
    z.at += 4u; /* the checksum, which the decoder does not read */

    static const uint8_t signature[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    put(&w, signature, sizeof signature);
    uint8_t header[13] = {0};
    Writer h = {header, 0};
    put_be32(&h, png->width);
    put_be32(&h, png->height);
    header[8] = 8;
    header[9] = png->ctype;
    header[10] = png->compression;
    put_chunk(&w, "IHDR", header, sizeof header);
    if (png->empty_idat_first) put_chunk(&w, "IDAT", nullptr, 0);
    put_chunk(&w, "IDAT", zlib, z.at);
    put_chunk(&w, "IEND", nullptr, 0);
    free(zlib);
    *size = w.at;
    return w.bytes;
}

static int decode_status(const Png *png)
{
    size_t size = 0;
    uint8_t *file = make_png(png, &size);
    Pack_Image image;
    const int status = Pack_PngDecode(file, size, &image);
    CHECK(status == MOTECH_OK || (image.rgba == nullptr && image.width == 0));
    Pack_ImageFree(&image);
    free(file);
    return status;
}

static void test_png_sizes(void)
{
    const uint32_t sizes[2][2] = {{1337, 777}, {419, 1999}};
    for (size_t i = 0; i < 2u; ++i) {
        const uint32_t w = sizes[i][0], h = sizes[i][1];
        const Png png = {w, h, 0, 0, ((size_t)w + 1u) * h, (size_t)w + 1u, false};
        size_t size = 0;
        uint8_t *file = make_png(&png, &size);
        Pack_Image image;
        CHECK(Pack_PngDecode(file, size, &image) == MOTECH_OK);
        CHECK(image.width == w && image.height == h);
        const size_t last = ((size_t)w * h - 1u) * 4u;
        CHECK(image.rgba && image.rgba[last] == (uint8_t)((w - 1u) % 251u) && image.rgba[last + 3u] == 255);
        Pack_ImageFree(&image);
        free(file);
    }
}

static void test_png_refusals(void)
{
    CHECK(decode_status(&(Png){20000, 10984, 0, 0, 64, 64, false}) == MOTECH_ERR_FORMAT);
    CHECK(decode_status(&(Png){UINT32_MAX, UINT32_MAX, 6, 0, 64, 64, false}) == MOTECH_ERR_FORMAT);
    CHECK(decode_status(&(Png){1, 1, 0, 0, 200000, 2, false}) == MOTECH_ERR_FORMAT); /* yields more than one pixel */
    CHECK(decode_status(&(Png){4, 4, 0, 0, 5, 5, false}) == MOTECH_ERR_FORMAT);      /* yields less than the image */
    CHECK(decode_status(&(Png){1, 1, 0, 1, 2, 2, false}) == MOTECH_ERR_FORMAT);      /* no such compression method */
    CHECK(decode_status(&(Png){1, 1, 3, 0, 2, 2, false}) == MOTECH_ERR_FORMAT);      /* palette image, no palette */
    CHECK(decode_status(&(Png){1, 1, 0, 0, 2, 2, true}) == MOTECH_OK);

    const Png small = {3, 2, 0, 0, 8, 4, false};
    size_t size = 0;
    uint8_t *file = make_png(&small, &size);
    for (size_t n = 0; n + 12u < size; ++n) { /* every cut before the end chunk */
        uint8_t *cut = malloc(n ? n : 1u);
        if (!cut) exit(2);
        memcpy(cut, file, n);
        Pack_Image image;
        CHECK(Pack_PngDecode(cut, n, &image) == MOTECH_ERR_FORMAT);
        free(cut);
    }
    memset(file + 8, 0xFF, 4); /* a chunk far longer than the file */
    Pack_Image image;
    CHECK(Pack_PngDecode(file, size, &image) == MOTECH_ERR_FORMAT);
    free(file);
}

/* ---- textures ---- */

static void test_texture_keys(void)
{
    const Png png = {1, 1, 0, 0, 2, 2, false};
    size_t size = 0;
    uint8_t *file = make_png(&png, &size);
    const File files[] = {{"textures/world/ffffffffffffffff_ffffffffffffffff.png", file, size}};
    MoTechVfs vfs = {files, 1};
    Pack_Image image;
    CHECK(Pack_TextureLoad(&vfs, UINT64_MAX, UINT64_MAX, &image) == MOTECH_OK && image.width == 1);
    Pack_ImageFree(&image);
    CHECK(Pack_TextureLoad(&vfs, 0, 0, &image) == MOTECH_ERR_NOT_FOUND && image.rgba == nullptr);
    free(file);
}

/* ---- models ---- */

#define MODEL_JSON(position_count, position_offset, index_count)                                                     \
    "{\"bufferViews\":[{\"buffer\":0,\"byteLength\":36},{\"buffer\":0,\"byteOffset\":36,\"byteLength\":6}],"          \
    "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"type\":\"VEC3\",\"count\":" position_count             \
    ",\"byteOffset\":" position_offset "},{\"bufferView\":1,\"componentType\":5123,\"type\":\"SCALAR\",\"count\":"    \
    index_count "}],\"materials\":[{\"extras\":{\"prim\":[1,2,3,4],\"env\":[5,6,7,8]}}],"                            \
    "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1,\"material\":0}]}]}"

static void put_le32(Writer *w, uint32_t v)
{
    const uint8_t b[4] = {(uint8_t)v, (uint8_t)(v >> 8u), (uint8_t)(v >> 16u), (uint8_t)(v >> 24u)};
    put(w, b, sizeof b);
}

static size_t make_glb(uint8_t *out, const char *json)
{
    const size_t length = strlen(json);
    const size_t padded = (length + 3u) / 4u * 4u;
    uint8_t bin[44] = {0};
    bin[38] = 1; /* indices 0, 1, 2 */
    bin[40] = 2;
    Writer w = {out, 0};
    put_le32(&w, 0x46546C67u);
    put_le32(&w, 2);
    put_le32(&w, (uint32_t)(12u + 8u + padded + 8u + sizeof bin));
    put_le32(&w, (uint32_t)padded);
    put_le32(&w, 0x4E4F534Au);
    memset(out + w.at, ' ', padded);
    for (size_t i = 0; i < length; ++i) out[w.at + i] = (uint8_t)json[i];
    w.at += padded;
    put_le32(&w, (uint32_t)sizeof bin);
    put_le32(&w, 0x004E4942u);
    put(&w, bin, sizeof bin);
    return w.at;
}

static int model_status(const uint8_t *bytes, size_t size)
{
    const File files[] = {{"m.glb", bytes, size}};
    MoTechVfs vfs = {files, 1};
    Pack_Model model;
    const int status = Pack_ModelLoadPath(&vfs, "m.glb", &model);
    CHECK(status == MOTECH_OK || (model.vertices == nullptr && model.part_count == 0));
    Pack_ModelFree(&model);
    return status;
}

static void test_model_bounds(void)
{
    uint8_t file[1024];
    size_t size = make_glb(file, MODEL_JSON("3", "0", "3"));
    CHECK(model_status(file, size) == MOTECH_OK);
    for (size_t n = 0; n < size; ++n) CHECK(model_status(file, n) == MOTECH_ERR_FORMAT);
    static const char *const bad[] = {
        MODEL_JSON("0", "4000000000", "3"), MODEL_JSON("0", "0", "3"),          MODEL_JSON("3", "0", "0"),
        MODEL_JSON("4294967295", "0", "3"), MODEL_JSON("3", "4294967295", "3"), MODEL_JSON("3", "0", "4294967295"),
        MODEL_JSON("3", "4", "3"),
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        size = make_glb(file, bad[i]);
        CHECK(model_status(file, size) == MOTECH_ERR_FORMAT);
    }
}

/* ---- levels ---- */

static int level_status(const char *json, size_t json_size)
{
    const File files[] = {{"levels/4294967295/level.json", json, json_size},
                          {"levels/4294967295/empty.bin", "", 0}};
    MoTechVfs vfs = {files, 2};
    Pack_Level level;
    const int status = Pack_LevelOpen(&vfs, UINT32_MAX, &level);
    if (status == MOTECH_OK) {
        const uint8_t *bytes = nullptr;
        size_t size = 1;
        CHECK(Pack_LevelSection(&level, "empty", &bytes, &size) == MOTECH_OK && size == 0 && bytes != nullptr);
    } else {
        CHECK(level.sections == nullptr && level.section_count == 0);
    }
    Pack_LevelClose(&level);
    return status;
}

static void test_level_bounds(void)
{
    const char *good = "{\"id\":4294967295,\"sections\":[\"empty\"]}";
    CHECK(level_status(good, strlen(good)) == MOTECH_OK);
    for (size_t n = 0; n < strlen(good); ++n) CHECK(level_status(good, n) == MOTECH_ERR_FORMAT);
    const char *twice = "{\"id\":4294967295,\"sections\":[\"empty\",\"empty\"]}";
    CHECK(level_status(twice, strlen(twice)) == MOTECH_ERR_FORMAT);
    const char *escape = "{\"id\":4294967295,\"sections\":[\"../x\"]}";
    CHECK(level_status(escape, strlen(escape)) == MOTECH_ERR_FORMAT);
    const char *absent = "{\"id\":4294967295,\"sections\":[\"empty\",\"gone\"]}";
    CHECK(level_status(absent, strlen(absent)) == MOTECH_ERR_NOT_FOUND);
}

int main(void)
{
    test_png_sizes();
    test_png_refusals();
    test_texture_keys();
    test_model_bounds();
    test_level_bounds();
    return failures ? 1 : 0;
}
