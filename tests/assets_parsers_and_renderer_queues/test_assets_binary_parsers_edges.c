/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Hostile, truncated, empty and huge binary inputs of the pack parsers. Every input is an exact
 * size heap copy, so a read past it is a sanitizer report. */
#include "assets/model_events.h"
#include "assets/pack_level.h"
#include "assets/pack_model.h"
#include "assets/pack_pk3.h"
#include "assets/pack_png.h"
#include "assets/pack_texture.h"
#include "assets/particle_sounds.h"
#include "test_check.h"

#include <errno.h>
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>

#define CHECK(x) Test_Check((x), #x)

#include "anim_clip_pack.h"

typedef struct {
    const char *path;
    const void *data;
    size_t size;
} File;

struct MoTechVfs {
    const File *files;
    size_t count;
};

static uint8_t *exact_copy(const void *data, size_t size) {
    uint8_t *copy = malloc(size ? size : 1u);
    CHECK(copy != nullptr);
    if (size)
        memcpy(copy, data, size);
    return copy;
}

int motech_vfs_read(const MoTechVfs *vfs, const char *path, void **data, size_t *size) {
    for (size_t i = 0; i < vfs->count; ++i) {
        if (strcmp(vfs->files[i].path, path) != 0)
            continue;
        *data = exact_copy(vfs->files[i].data, vfs->files[i].size);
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

static void le16(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8u);
}

static void le32(uint8_t *p, uint32_t v) {
    le16(p, v);
    le16(p + 2, v >> 16u);
}

static void be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24u);
    p[1] = (uint8_t)(v >> 16u);
    p[2] = (uint8_t)(v >> 8u);
    p[3] = (uint8_t)v;
}

/* ---- PNG ---- */

static size_t png_chunk(uint8_t *out, const char *type, const void *body, size_t size) {
    be32(out, (uint32_t)size);
    memcpy(out + 4, type, 4);
    if (size)
        memcpy(out + 8, body, size);
    be32(out + 8 + size, 0xDEADBEEFu); /* a wrong CRC: the decoder reads none */
    return size + 12u;
}

typedef struct {
    uint32_t width, height;
    uint8_t depth, ctype, interlace;
} Header;

static int png_status(Header head, const void *zlib, size_t zlib_size) {
    static const uint8_t signature[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    uint8_t file[256];
    uint8_t header[13] = {0};
    be32(header, head.width);
    be32(header + 4, head.height);
    header[8] = head.depth;
    header[9] = head.ctype;
    header[12] = head.interlace;
    CHECK(zlib_size <= 128u);
    memcpy(file, signature, sizeof signature);
    size_t at = sizeof signature;
    at += png_chunk(file + at, "IHDR", header, sizeof header);
    at += png_chunk(file + at, "IDAT", zlib, zlib_size);
    at += png_chunk(file + at, "IEND", nullptr, 0);
    uint8_t *copy = exact_copy(file, at);
    Pack_Image image;
    const int status = Pack_PngDecode(copy, at, &image);
    CHECK(status == MOTECH_OK || (image.rgba == nullptr && image.width == 0));
    Pack_ImageFree(&image);
    free(copy);
    return status;
}

static void test_png(void) {
    /* One gray pixel: a final stored block of a zero filter byte and the sample. */
    static const uint8_t pixel[] = {0x78, 0x01, 1, 2, 0, 0xFD, 0xFF, 0, 7, 0, 0, 0, 0};
    const Header gray = {1, 1, 8, 0, 0};
    CHECK(png_status(gray, pixel, sizeof pixel) == MOTECH_OK);
    static const uint32_t bad_sizes[][2] = {
        {0, 1},           {1, 0},        {16385, 1}, {1, 16385}, {UINT32_MAX, UINT32_MAX},
        {0x80000000u, 2}, {16384, 16384}};
    for (size_t i = 0; i < sizeof bad_sizes / sizeof *bad_sizes; ++i) {
        const Header rgba = {bad_sizes[i][0], bad_sizes[i][1], 8, 6, 0};
        CHECK(png_status(rgba, pixel, sizeof pixel) == MOTECH_ERR_FORMAT);
    }
    CHECK(png_status((Header){1, 1, 16, 0, 0}, pixel, sizeof pixel) == MOTECH_ERR_UNSUPPORTED);
    CHECK(png_status((Header){1, 1, 8, 0, 1}, pixel, sizeof pixel) == MOTECH_ERR_UNSUPPORTED);
    CHECK(png_status((Header){1, 1, 8, 5, 0}, pixel, sizeof pixel) == MOTECH_ERR_FORMAT);

    static const uint8_t filter5[] = {0x78, 0x01, 1, 2, 0, 0xFD, 0xFF, 5, 7, 0, 0, 0, 0};
    static const uint8_t nlen[] = {0x78, 0x01, 1, 2, 0, 0, 0, 0, 7, 0, 0, 0, 0};
    static const uint8_t block3[] = {0x78, 0x01, 7, 0, 0, 0, 0, 0};
    static const uint8_t back_before_start[] = {0x78, 0x01, 0x03, 0x02, 0, 0, 0, 0, 0};
    static const uint8_t preset_dictionary[] = {0x78, 0x20, 0, 0, 0, 0, 0, 0};
    CHECK(png_status(gray, filter5, sizeof filter5) == MOTECH_ERR_FORMAT);
    CHECK(png_status(gray, nlen, sizeof nlen) == MOTECH_ERR_FORMAT);
    CHECK(png_status(gray, block3, sizeof block3) == MOTECH_ERR_FORMAT);
    CHECK(png_status(gray, back_before_start, sizeof back_before_start) == MOTECH_ERR_FORMAT);
    CHECK(png_status(gray, preset_dictionary, sizeof preset_dictionary) == MOTECH_ERR_FORMAT);
    for (size_t n = 0; n < sizeof pixel - 4u; ++n) /* the stream cut inside its deflate data */
        CHECK(png_status(gray, pixel, n) == MOTECH_ERR_FORMAT);

    /* A first chunk whose length runs far past the file, an empty file and missing arguments. */
    uint8_t huge[24] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A,
                        0,    0,   0,   0,   'I',  'H',  'D',  'R'};
    be32(huge + 8, UINT32_MAX);
    Pack_Image image;
    CHECK(Pack_PngDecode(huge, sizeof huge, &image) == MOTECH_ERR_FORMAT);
    CHECK(Pack_PngDecode(huge, 0, &image) == MOTECH_ERR_FORMAT);
    CHECK(Pack_PngDecode(nullptr, 0, &image) == MOTECH_ERR_INVALID);
    CHECK(Pack_PngDecode(huge, sizeof huge, nullptr) == MOTECH_ERR_INVALID);
}

static void test_texture(void) {
    const File files[] = {{"empty.png", "", 0}, {"junk.png", "not a png at all, only text", 27}};
    MoTechVfs vfs = {files, 2};
    Pack_Image image;
    CHECK(Pack_ImageLoad(&vfs, "empty.png", &image) == MOTECH_ERR_FORMAT);
    CHECK(Pack_ImageLoad(&vfs, "junk.png", &image) == MOTECH_ERR_FORMAT && image.rgba == nullptr);
    CHECK(Pack_ImageLoad(&vfs, "gone.png", &image) == MOTECH_ERR_NOT_FOUND);
    CHECK(Pack_ImageLoad(&vfs, nullptr, &image) == MOTECH_ERR_INVALID);
    CHECK(Pack_ImageLoad(nullptr, "junk.png", &image) == MOTECH_ERR_INVALID);
    Pack_ImageFree(nullptr);
}

/* ---- PK3 ---- */

typedef struct {
    uint8_t bytes[512];
    size_t size;
    size_t central[2]; /* offset of each central record */
    size_t end;        /* offset of the end of central directory record */
} Zip;

/* Two stored entries, "aa" holding "one" and "bb" holding "two". */
static Zip make_zip(void) {
    static const char *const names[2] = {"aa", "bb"};
    static const char *const bodies[2] = {"one", "two"};
    static const uint32_t crcs[2] = {0x7A6C86F1u, 0x11CA8A66u};
    Zip zip = {0};
    size_t local[2];
    size_t at = 0;
    for (int i = 0; i < 2; ++i) {
        local[i] = at;
        uint8_t *p = zip.bytes + at;
        le32(p, 0x04034b50u);
        le32(p + 18, 3);
        le32(p + 22, 3);
        le16(p + 26, 2);
        memcpy(p + 30, names[i], 2);
        memcpy(p + 32, bodies[i], 3);
        at += 35;
    }
    const size_t directory = at;
    for (int i = 0; i < 2; ++i) {
        zip.central[i] = at;
        uint8_t *p = zip.bytes + at;
        le32(p, 0x02014b50u);
        le32(p + 16, crcs[i]);
        le32(p + 20, 3);
        le32(p + 24, 3);
        le16(p + 28, 2);
        le32(p + 42, (uint32_t)local[i]);
        memcpy(p + 46, names[i], 2);
        at += 48;
    }
    zip.end = at;
    uint8_t *p = zip.bytes + at;
    le32(p, 0x06054b50u);
    le16(p + 8, 2);
    le16(p + 10, 2);
    le32(p + 12, (uint32_t)(at - directory));
    le32(p + 16, (uint32_t)directory);
    zip.size = at + 22;
    return zip;
}

static char g_zip_path[] = "pk3_edges_XXXXXX";

static Pack_Pk3 *open_bytes(const void *bytes, size_t size, bool mapped) {
    /* A new file each time: rewriting one in place makes ext4 flush it on close. */
    CHECK(unlink(g_zip_path) == 0 || errno == ENOENT);
    FILE *file = fopen(g_zip_path, "wb");
    CHECK(file != nullptr);
    CHECK(fwrite(bytes, 1, size, file) == size);
    CHECK(fclose(file) == 0);
    char error[128] = "";
    Pack_Pk3 *pk3 = mapped ? Pack_Pk3Open(g_zip_path, error, sizeof error)
                           : Pack_Pk3OpenPread(g_zip_path, error, sizeof error);
    CHECK(pk3 != nullptr || error[0] != '\0');
    return pk3;
}

static bool refused(const Zip *zip) {
    Pack_Pk3 *pk3 = open_bytes(zip->bytes, zip->size, true);
    Pack_Pk3Close(pk3);
    return pk3 == nullptr;
}

static int read_status(const Pack_Pk3 *pk3, const char *name, size_t limit) {
    void *data = nullptr;
    size_t size = 0;
    const int status = Pack_Pk3Read(pk3, name, limit, &data, &size);
    CHECK(status == MOTECH_OK || (data == nullptr && size == 0));
    free(data);
    return status;
}

typedef struct {
    bool central_record; /* else the end record */
    size_t offset;
    unsigned width;
    uint32_t value;
} Patch;

static void test_pk3_directory(void) {
    static const Patch patches[] = {{false, 10, 2, 0xFFFF},
                                    {false, 10, 2, 1000},
                                    {false, 10, 2, 3},
                                    {false, 12, 4, UINT32_MAX},
                                    {false, 12, 4, 0x04000001u},
                                    {false, 16, 4, UINT32_MAX},
                                    {false, 16, 4, 0x7FFFFFFFu},
                                    {false, 0, 4, 0},
                                    {true, 0, 4, 0},
                                    {true, 8, 2, 1},
                                    {true, 10, 2, 8},
                                    {true, 20, 4, 4},
                                    {true, 24, 4, UINT32_MAX},
                                    {true, 28, 2, 0},
                                    {true, 28, 2, 0xFFFF},
                                    {true, 30, 2, 0xFFFF},
                                    {true, 32, 2, 0xFFFF},
                                    {true, 42, 4, UINT32_MAX},
                                    {true, 46, 2, 0x2E2Eu},
                                    {true, 46, 2, 0x612Fu},
                                    {true, 46, 2, 0x615Cu},
                                    {true, 46, 2, 0x6100u},
                                    {true, 46, 2, 0x6262u}};
    for (size_t i = 0; i < sizeof patches / sizeof *patches; ++i) {
        Zip zip = make_zip();
        uint8_t *p =
            zip.bytes + (patches[i].central_record ? zip.central[0] : zip.end) + patches[i].offset;
        if (patches[i].width == 2)
            le16(p, patches[i].value);
        else
            le32(p, patches[i].value);
        CHECK(refused(&zip));
    }
    const Zip zip = make_zip();
    for (size_t n = 0; n < zip.size; ++n)
        CHECK(open_bytes(zip.bytes, n, true) == nullptr);
    uint8_t empty[22] = {'P', 'K', 5, 6};
    Pack_Pk3 *pk3 = open_bytes(empty, sizeof empty, true);
    CHECK(pk3 != nullptr && Pack_Pk3Count(pk3) == 0 && !Pack_Pk3Exists(pk3, "aa"));
    CHECK(Pack_Pk3Verify(pk3, nullptr, 0) == MOTECH_OK);
    Pack_Pk3Close(pk3);
}

static void test_pk3_entries(bool mapped) {
    Zip zip = make_zip();
    Pack_Pk3 *pk3 = open_bytes(zip.bytes, zip.size, mapped);
    CHECK(pk3 != nullptr && Pack_Pk3Count(pk3) == 2 &&
          Pack_Pk3Verify(pk3, nullptr, 0) == MOTECH_OK);
    CHECK(read_status(pk3, "aa", 3) == MOTECH_OK);
    CHECK(read_status(pk3, "aa", 2) == MOTECH_ERR_FORMAT);
    CHECK(read_status(pk3, "cc", 3) == MOTECH_ERR_NOT_FOUND);
    CHECK(read_status(pk3, "", 3) == MOTECH_ERR_NOT_FOUND);
    CHECK(Pack_Pk3Name(pk3, 2) == nullptr && Pack_Pk3Name(pk3, SIZE_MAX) == nullptr);
    char deep[600];
    memset(deep, 'a', sizeof deep - 1u);
    deep[sizeof deep - 1u] = '\0';
    CHECK(!Pack_Pk3HasDir(pk3, deep) && !Pack_Pk3Exists(pk3, deep));
    Pack_Pk3Close(pk3);

    /* Two central records over one local record open and read the same bytes, and the checksum of
     * one is then wrong. */
    le32(zip.bytes + zip.central[1] + 42, 0);
    pk3 = open_bytes(zip.bytes, zip.size, mapped);
    CHECK(pk3 != nullptr && read_status(pk3, "bb", 3) == MOTECH_OK);
    CHECK(Pack_Pk3Verify(pk3, nullptr, 0) == MOTECH_ERR_FORMAT);
    Pack_Pk3Close(pk3);

    /* A record that points back into the directory, and local lengths that run past the file. */
    zip = make_zip();
    le32(zip.bytes + zip.central[0] + 42, (uint32_t)zip.central[0]);
    le16(zip.bytes + 35 + 28, 0xFFFF);
    pk3 = open_bytes(zip.bytes, zip.size, mapped);
    CHECK(pk3 != nullptr);
    CHECK(read_status(pk3, "aa", 3) == MOTECH_ERR_FORMAT);
    CHECK(read_status(pk3, "bb", 3) == MOTECH_ERR_FORMAT);
    CHECK(Pack_Pk3Verify(pk3, nullptr, 0) == MOTECH_ERR_FORMAT);
    Pack_Pk3Close(pk3);
}

static void test_pk3(void) {
    const int fd = mkstemp(g_zip_path);
    CHECK(fd >= 0 && close(fd) == 0);
    test_pk3_directory();
    test_pk3_entries(true);
    test_pk3_entries(false);
    CHECK(unlink(g_zip_path) == 0);
}

/* ---- models ---- */

#define MODEL(views, accessors, primitive, rest)                                                   \
    "{\"bufferViews\":[" views "],\"accessors\":[" accessors                                       \
    "],\"materials\":[{\"extras\":{\"prim\":[1,2,3,4],\"env\":[5,6,7,8]}}],"                       \
    "\"meshes\":[{\"primitives\":[" primitive "]}]" rest "}"
#define VIEWS "{\"buffer\":0,\"byteLength\":36},{\"buffer\":0,\"byteOffset\":36,\"byteLength\":6}"
#define ACCESSORS                                                                                  \
    "{\"bufferView\":0,\"componentType\":5126,\"type\":\"VEC3\",\"count\":3},"                     \
    "{\"bufferView\":1,\"componentType\":5123,\"type\":\"SCALAR\",\"count\":3}"
#define PRIMITIVE "{\"attributes\":{\"POSITION\":0},\"indices\":1,\"material\":0}"

static size_t make_glb(uint8_t *out, const char *json, uint16_t last_index) {
    const size_t length = strlen(json);
    const size_t padded = (length + 3u) & ~(size_t)3u;
    uint8_t bin[44] = {0};
    bin[38] = 1;
    le16(bin + 40, last_index);
    le32(out, 0x46546C67u);
    le32(out + 4, 2);
    le32(out + 8, (uint32_t)(28u + padded + sizeof bin));
    le32(out + 12, (uint32_t)padded);
    le32(out + 16, 0x4E4F534Au);
    memset(out + 20, ' ', padded);
    for (size_t i = 0; i < length; ++i)
        out[20 + i] = (uint8_t)json[i];
    le32(out + 20 + padded, (uint32_t)sizeof bin);
    le32(out + 24 + padded, 0x004E4942u);
    memcpy(out + 28 + padded, bin, sizeof bin);
    return 28u + padded + sizeof bin;
}

static int model_status(const uint8_t *bytes, size_t size) {
    const File files[] = {{"m.glb", bytes, size}};
    MoTechVfs vfs = {files, 1};
    Pack_Model model;
    const int status = Pack_ModelLoadPath(&vfs, "m.glb", &model);
    CHECK(status == MOTECH_OK || (model.vertices == nullptr && model.part_count == 0));
    Pack_ModelFree(&model);
    return status;
}

static void test_model(void) {
    uint8_t file[1024];
    size_t size = make_glb(file, MODEL(VIEWS, ACCESSORS, PRIMITIVE, ""), 2);
    CHECK(model_status(file, size) == MOTECH_OK);
    static const struct {
        size_t offset;
        uint32_t value;
    } headers[] = {{0, 0},           {4, 1},  {8, 0},  {8, 19},
                   {8, UINT32_MAX},  {12, 0}, {12, 3}, {12, UINT32_MAX - 3u},
                   {16, 0x004E4942u}};
    for (size_t i = 0; i < sizeof headers / sizeof *headers; ++i) {
        size = make_glb(file, MODEL(VIEWS, ACCESSORS, PRIMITIVE, ""), 2);
        le32(file + headers[i].offset, headers[i].value);
        CHECK(model_status(file, size) == MOTECH_ERR_FORMAT);
    }
    size = make_glb(file, MODEL(VIEWS, ACCESSORS, PRIMITIVE, ""), 3); /* index past the vertices */
    CHECK(model_status(file, size) == MOTECH_ERR_FORMAT);

    static const char *const bad[] = {
        MODEL(VIEWS, ACCESSORS, "{\"attributes\":{\"POSITION\":2},\"indices\":1,\"material\":0}",
              ""),
        MODEL(VIEWS, ACCESSORS, "{\"attributes\":{\"POSITION\":0},\"indices\":1,\"material\":1}",
              ""),
        MODEL(VIEWS, ACCESSORS,
              "{\"attributes\":{\"POSITION\":0},\"indices\":1,\"material\":0,"
              "\"extras\":{\"bone\":1}}",
              ""),
        MODEL(VIEWS,
              "{\"bufferView\":9,\"componentType\":5126,\"type\":\"VEC3\",\"count\":3}," ACCESSORS,
              PRIMITIVE, ""),
        MODEL("{\"buffer\":0,\"byteLength\":36,\"byteStride\":4},"
              "{\"buffer\":0,\"byteOffset\":36,\"byteLength\":6}",
              ACCESSORS, PRIMITIVE, ""),
        MODEL("{\"buffer\":0,\"byteOffset\":4294967295,\"byteLength\":4294967295},"
              "{\"buffer\":0,\"byteOffset\":36,\"byteLength\":6}",
              ACCESSORS, PRIMITIVE, ""),
        MODEL(VIEWS, ACCESSORS, "", ""),
        MODEL(VIEWS, ACCESSORS, PRIMITIVE, ",\"skins\":[]"),
        MODEL(VIEWS, ACCESSORS, PRIMITIVE,
              ",\"extras\":{\"events\":[{\"clip\":-1,\"frame\":0,\"cue\":0,\"gain\":1}]}"),
        MODEL(VIEWS, ACCESSORS, PRIMITIVE,
              ",\"extras\":{\"events\":[{\"clip\":0,\"frame\":4294967296,\"cue\":0,\"gain\":1}]}"),
        MODEL(VIEWS, ACCESSORS, PRIMITIVE,
              ",\"extras\":{\"events\":[{\"clip\":0,\"frame\":0,\"cue\":0}]}"),
        MODEL(VIEWS, ACCESSORS, PRIMITIVE, ",\"extras\":{\"events\":{}}"),
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        size = make_glb(file, bad[i], 2);
        CHECK(model_status(file, size) == MOTECH_ERR_FORMAT);
    }
}

/* ---- levels ---- */

static int level_status(const char *json) {
    const File files[] = {{"levels/0007/level.json", json, strlen(json)},
                          {"levels/0007/data.bin", "x", 1},
                          {"levels/0007/level.glb", "glTF", 4}};
    MoTechVfs vfs = {files, 3};
    Pack_Level level;
    const int status = Pack_LevelOpen(&vfs, 7, &level);
    if (status != MOTECH_OK)
        CHECK(level.sections == nullptr && level.section_count == 0);
    else
        CHECK(Pack_LevelGeometry(&level) == nullptr);
    Pack_LevelClose(&level);
    return status;
}

static void test_level(void) {
    CHECK(level_status("{\"id\":7,\"sections\":[]}") == MOTECH_OK);
    static const char *const bad[] = {
        "",
        "[]",
        "{\"id\":8,\"sections\":[]}",
        "{\"id\":4294967303,\"sections\":[]}",
        "{\"id\":7.5,\"sections\":[]}",
        "{\"id\":7,\"sections\":{}}",
        "{\"id\":7,\"sections\":[\"data\",5]}",
        "{\"id\":7,\"sections\":[],\"geometry\":\"levels/0008/level.glb\"}",
        "{\"id\":7,\"sections\":[],\"geometry\":null}",
        "{\"id\":7,\"sections\":[\"data\"],\"geometry\":\"levels/0007/level.glb\"}",
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i)
        CHECK(level_status(bad[i]) == MOTECH_ERR_FORMAT);
    char name[65];
    memset(name, 'n', 64);
    name[64] = '\0';
    char json[128];
    CHECK(snprintf(json, sizeof json, "{\"id\":7,\"sections\":[\"%s\"]}", name) > 0);
    CHECK(level_status(json) == MOTECH_ERR_INVALID); /* one byte more than a section name holds */
    Pack_Level level = {0};
    const uint8_t *bytes = nullptr;
    size_t size = 0;
    CHECK(Pack_LevelSection(&level, "data", &bytes, &size) == MOTECH_ERR_NOT_FOUND);
    CHECK(Pack_LevelSection(nullptr, "data", &bytes, &size) == MOTECH_ERR_INVALID);
}

/* ---- animation clips ---- */

static bool clip_decodes(const uint8_t *bytes, size_t size, Pack_AnimByteOrder order) {
    uint8_t *copy = exact_copy(bytes, size);
    Pack_AnimStatus status = PACK_ANIM_OK;
    Pack_AnimClip *clip = pack_anim_clip_decode(copy, size, order, &status);
    CHECK((clip != nullptr) == (status == PACK_ANIM_OK));
    const bool ok = clip != nullptr;
    pack_anim_clip_free(clip);
    Pack_AnimObjectInfo info;
    (void)pack_anim_object_info_decode(copy, size, order, &info);
    free(copy);
    CHECK(pack_anim_live_blocks() == 0);
    return ok;
}

static void test_anim_clip(Pack_AnimByteOrder order) {
    uint8_t pack[2048];
    uint8_t hostile[2048];
    const size_t size = build_pack(pack, sizeof pack, order);
    CHECK(clip_decodes(pack, size, order));
    for (size_t n = 0; n < size; n += 4)
        CHECK(!clip_decodes(pack, n, order));
    /* Every word in turn takes each extreme: any answer is fine as long as nothing is read outside
     * or leaked. */
    static const uint32_t values[] = {0, 1, 3, 0x7FFFFFFFu, 0x80000000u, 0xFFFFFFF8u, UINT32_MAX};
    for (size_t at = 0; at + 4 <= size; at += 4)
        for (size_t v = 0; v < sizeof values / sizeof *values; ++v) {
            memcpy(hostile, pack, size);
            memcpy(hostile + at, &values[v], 4); /* in host order, hostile in either */
            (void)clip_decodes(hostile, size, order);
        }
}

static void test_anim_frames(void) {
    const Pack_AnimClip clip = {.frameCount = 6};
    static const float positions[] = {NAN, INFINITY, -INFINITY, 1e30f, -1e30f, -0.5f, 5.5f};
    static const int32_t counts[] = {INT32_MIN, -1, 0, 1, 6, INT32_MAX};
    static const int32_t loops[] = {INT32_MIN, -1, 0, 5, 0xFFFF, INT32_MAX};
    for (size_t p = 0; p < sizeof positions / sizeof *positions; ++p)
        for (size_t c = 0; c < sizeof counts / sizeof *counts; ++c)
            for (size_t l = 0; l < sizeof loops / sizeof *loops; ++l) {
                const Pack_AnimPlayState state = {positions[p], counts[c], loops[l]};
                Pack_AnimFrames frames;
                CHECK(pack_anim_frame_select(&clip, &state, &frames) == 1);
                CHECK(frames.rotationFirst < 6 && frames.rotationNext < 6);
                CHECK(frames.translationFirst < 6 && frames.translationNext < 6);
            }
    CHECK(pack_anim_clip_translation(&clip, 0, 0) == nullptr);
    CHECK(pack_anim_clip_rotation(&clip, -1, 0) == nullptr);
}

/* ---- model event and particle sound repairs ---- */

static int events_repair(const void *pack, size_t size) {
    uint8_t *copy = exact_copy(pack, size);
    void *out = nullptr;
    size_t out_size = 0;
    const int status = pack_model_events_repair(copy, size, &out, &out_size, nullptr, nullptr);
    CHECK((status == 0) == (out != nullptr));
    free(out);
    free(copy);
    return status;
}

static void test_model_events(void) {
    /* A directory of one empty section: count, two offsets, padding. */
    static const uint32_t good[4] = {1, 16, 16, 0};
    CHECK(events_repair(good, sizeof good) == 0);
    static const uint32_t bad[][4] = {
        {UINT32_MAX, 16, 16, 0}, {65537, 16, 16, 0},          {1, 8, 16, 0},  {1, 16, 8, 0},
        {1, 17, 16, 0},          {1, 16, UINT32_MAX - 7u, 0}, {2, 16, 16, 24}};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i)
        CHECK(events_repair(bad[i], sizeof bad[i]) != 0);
    const size_t size = sizeof good;
    for (size_t n = 0; n < size; ++n)
        CHECK(events_repair(good, n) != 0);
}

static int sounds_repair(const uint32_t *words, size_t size) {
    uint8_t *copy = exact_copy(words, size);
    const int status = pack_particle_sounds_repair(copy, size, nullptr, nullptr);
    free(copy);
    return status;
}

static void test_particle_sounds(void) {
    /* An empty pool, one key that no rule names and its template with no records. */
    uint32_t good[6 + 4 + 18] = {3, 24, 24, 40, 112, 0, 4, 1, 99, 0, 60, 1};
    const size_t size = 112;
    CHECK(sizeof good >= size);
    CHECK(sounds_repair(good, size) == 0);
    for (size_t n = 0; n < size; ++n)
        CHECK(sounds_repair(good, n) != 0);
    static const struct {
        size_t word;
        uint32_t value;
    } bad[] = {{0, 2},          {1, 16}, {1, 25}, {2, UINT32_MAX - 7u},
               {4, 104},        {6, 0},  {7, 0},  {7, 4097},
               {7, UINT32_MAX}, {10, 0}, {11, 2}};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        uint32_t hostile[sizeof good / sizeof *good];
        memcpy(hostile, good, sizeof good);
        hostile[bad[i].word] = bad[i].value;
        CHECK(sounds_repair(hostile, size) != 0);
    }
    /* A rule's key whose record offsets point far outside the empty pool. */
    good[8] = 1029;
    good[12 + 6] = UINT32_MAX - 1u;
    good[12 + 14] = UINT32_MAX - 1u;
    CHECK(sounds_repair(good, size) != 0);
    CHECK(pack_particle_sounds_repair(nullptr, size, nullptr, nullptr) != 0);
}

int main(void) {
    test_png();
    test_texture();
    test_pk3();
    test_model();
    test_level();
    test_anim_clip(PACK_ANIM_ORDER_HOST);
    test_anim_clip(PACK_ANIM_ORDER_BIG);
    test_anim_frames();
    test_model_events();
    test_particle_sounds();
    return 0;
}
