/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The baked light reader over packs that the test writes: a whole bake of a cartridge level and of a pack arena, what the
 * lookups give, and every refusal. */
#include "assets/pack_light.h"

#include <math.h>

#include "assets/pack_additive.h"
#include "pack_fixture.h"
#include "qcommon/com_sha256.h"

static const Pack_Arena arena = {.level = PACK_LEVEL_FIRST, .name = "moon:c2", .directory = "levels/moon/c2"};

const Pack_Arena *Pack_ArenaByLevel(uint32_t level) { return level == arena.level ? &arena : nullptr; }

static const MoTechLightStyle plain = {{1, 1, 1}, {1, 1, 1}, {1, 1, 1}, {1, 1, 1}, 1.0f, 1.0f};

static bool near(float a, float b) { return fabsf(a - b) < 1e-2f; }

/** A file under construction. */
typedef struct Bytes {
    uint8_t data[1024];
    size_t size;
} Bytes;

static void put_word(Bytes *out, uint32_t value) {
    for (unsigned shift = 0; shift < 32u; shift += 8u)
        out->data[out->size++] = (uint8_t)(value >> shift);
}

static void put_real(Bytes *out, float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    put_word(out, bits);
}

static void put_tag(Bytes *out, const char *tag) {
    memcpy(out->data + out->size, tag, 4);
    out->size += 4;
}

/** Two pieces, the second one first, so the reader has to sort them. */
static Bytes corners_file(void) {
    Bytes out = {0};
    put_tag(&out, "MTBL");
    put_word(&out, 1);
    put_word(&out, 2);
    put_word(&out, 6);
    static const uint32_t pieces[2][6] = {{4, 1, 9, 0, 3, 3}, {2, 5, 7, 1, 0, 3}};
    for (int i = 0; i < 2; ++i)
        for (int k = 0; k < 6; ++k)
            put_word(&out, pieces[i][k]);
    for (int i = 0; i < 6; ++i) {
        put_real(&out, (float)i * 0.1f);
        put_real(&out, 0.25f);
    }
    return out;
}

/** Three probes in a row, 2 metres apart. The one in the middle lies inside a wall. The bounce is black. */
static Bytes probes_file(void) {
    Bytes out = {0};
    put_tag(&out, "MTLP");
    put_word(&out, 1);
    for (int k = 0; k < 3; ++k)
        put_real(&out, 10.0f);
    for (int k = 0; k < 3; ++k)
        put_real(&out, 2.0f);
    put_word(&out, 3);
    put_word(&out, 1);
    put_word(&out, 1);
    put_real(&out, 4.0f);
    put_real(&out, 1.0f);
    static const uint8_t valid[3] = {1, 0, 1}, stored[3] = {255, 255, 0};
    for (int i = 0; i < 3; ++i) {
        out.data[out.size++] = valid[i];
        memset(out.data + out.size, stored[i], 18);
        out.size += 18;
        memset(out.data + out.size, 0, 18);
        out.size += 18;
    }
    return out;
}

/** Writes an RGBA image of 2 by 2 texels of one colour. */
static void write_image(const char *root, const char *path, const uint8_t color[4]) {
    uint8_t scan[2 * 9], file[256];
    for (size_t y = 0; y < 2; ++y) {
        scan[y * 9] = 0;
        for (size_t x = 0; x < 2; ++x)
            memcpy(scan + y * 9 + 1 + x * 4, color, 4);
    }
    fx_write(root, "base", path, file, fx_png(file, &(FxImage){2, 2, 8, 6, 0}, nullptr, 0, scan, sizeof scan));
}

static const char document[] =
    "{\"schema\":\"motech.baked-light/1\",\"level\":\"%s\",\"source\":{\"%s\":\"%s\"},"
    "\"profile\":\"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\",\"width\":2,\"height\":2,"
    "\"texels_per_metre\":8,\"corners\":\"levels/room/corners.bin\",\"probes\":\"levels/room/probes.bin\",\"parts\":{"
    "\"lamps\":{\"image\":\"textures/room/lamps.png\",\"scale\":4},\"sky\":{\"image\":\"textures/room/sky.png\",\"scale\":1},"
    "\"bounce\":{\"image\":\"textures/room/bounce.png\",\"scale\":2}},\"visibility\":{\"image\":\"textures/room/visibility.png\","
    "\"channels\":{\"room-01\":\"r\",\"room-02\":\"a\"}},\"exposure\":1.5,\"ceiling\":0.9}";

/** Fills a tree with a whole bake. from and to change one piece of the document, or are null. */
static void write_bake(const char *root, const char *folder, const char *name, const char *source, const char *from,
                       const char *to) {
    char digest[PACK_LIGHT_DIGEST_BYTES], text[2048], changed[2048], path[256];
    uint8_t scene[128];
    const size_t scene_size = fx_glb(scene, "{\"asset\":{\"version\":\"2.0\"}}", nullptr, 0);
    Com_SHA256(scene, scene_size, digest);
    CHECK(snprintf(text, sizeof text, document, name, source, digest) < (int)sizeof text);
    CHECK(snprintf(changed, sizeof changed, "%s", text) < (int)sizeof changed);
    if (from) {
        const char *at = strstr(text, from);
        CHECK(at != nullptr);
        if (at)
            CHECK(snprintf(changed, sizeof changed, "%.*s%s%s", (int)(at - text), text, to, at + strlen(from)) <
                  (int)sizeof changed);
    }
    const Bytes corners = corners_file(), probes = probes_file();
    fx_write(root, "base", source, scene, scene_size);
    CHECK(snprintf(path, sizeof path, "%s/baked-light.json", folder) < (int)sizeof path);
    fx_write(root, "base", path, changed, strlen(changed));
    fx_write(root, "base", "levels/room/corners.bin", corners.data, corners.size);
    fx_write(root, "base", "levels/room/probes.bin", probes.data, probes.size);
    write_image(root, "textures/room/lamps.png", (const uint8_t[4]){255, 0, 0, 255});
    write_image(root, "textures/room/sky.png", (const uint8_t[4]){0, 255, 0, 255});
    write_image(root, "textures/room/bounce.png", (const uint8_t[4]){0, 0, 255, 255});
    write_image(root, "textures/room/visibility.png", (const uint8_t[4]){10, 20, 30, 40});
}

static char last_why[256];

/** Loads level from a tree and drops the tree. */
static int load(char *root, uint32_t level, const MoTechLightStyle *style, Pack_BakedLight *out) {
    char why[256];
    MoTechVfs *vfs = fx_mount(root, nullptr);
    const int status = Pack_BakedLightLoad(vfs, level, style, out, why, sizeof why);
    CHECK((status == MOTECH_OK) == (why[0] == '\0'));
    CHECK(snprintf(last_why, sizeof last_why, "%s", why) < (int)sizeof last_why);
    motech_vfs_destroy(vfs);
    fx_drop(root);
    return status;
}

static void test_whole_bake(void) {
    char root[64];
    fx_tree(root, sizeof root);
    write_bake(root, "levels/ragewars-light/0007", "ragewars:0007", "levels/0007/scene_index.bin", nullptr, nullptr);
    Pack_BakedLight light;
    if (load(root, 7, &plain, &light) != MOTECH_OK) {
        (void)fprintf(stderr, "a whole bake is refused: %s\n", last_why);
        ++failures;
        return;
    }
    CHECK(near(light.exposure, 1.5f) && near(light.ceiling, 0.9f) && light.profile[0] == '0');

    CHECK(light.piece_count == 2 && light.corner_count == 6);
    const Pack_LightPiece *piece = Pack_BakedLightPiece(&light, 2, 5);
    CHECK(piece && piece->object == 7 && piece->variant == 1 && piece->first_corner == 0);
    piece = Pack_BakedLightPiece(&light, 4, 1);
    CHECK(piece && piece->object == 9 && piece->first_corner == 3 && near(light.corners[piece->first_corner][0], 0.3f));
    CHECK(Pack_BakedLightPiece(&light, 2, 1) == nullptr);

    CHECK(Pack_BakedLightChannel(&light, "room-01") == 0 && Pack_BakedLightChannel(&light, "room-02") == 3);
    CHECK(Pack_BakedLightChannel(&light, "room-03") == -1);
    CHECK(light.visibility.rgba && light.visibility.rgba[3] == 40);

    /* Red 4 from the lamps, green 1 from the sky and blue 2 from the bounce, under the scale of the brightest. */
    CHECK(near(light.light_scale, 4.0f));
    const float wanted[3] = {4.0f, 1.0f, 2.0f};
    for (int k = 0; k < 3; ++k) {
        const float root_of = (float)light.light.rgba[k] / 255.0f;
        CHECK(fabsf(light.light_scale * root_of * root_of - wanted[k]) < 0.03f);
    }

    /* Beside the first probe and half way to the wall: the probe in the wall never counts. */
    Pack_LightCube cube;
    Pack_LightAirAt(&light.air, (const float[3]){11.0f, 10.0f, 10.0f}, &cube);
    CHECK(near(cube.sky[2][1], 4.0f) && near(cube.bounce[2][1], 0.0f));
    /* On the probe in the wall itself, and far outside the grid. */
    Pack_LightAirAt(&light.air, (const float[3]){12.0f, 10.0f, 10.0f}, &cube);
    CHECK(near(cube.sky[0][0], 4.0f));
    Pack_LightAirAt(&light.air, (const float[3]){900.0f, -900.0f, 0.0f}, &cube);
    CHECK(near(cube.sky[0][0], 0.0f));
    Pack_BakedLightFree(&light);
    CHECK(light.pieces == nullptr && light.piece_count == 0);
}

static void test_arena_and_style(void) {
    char root[64];
    fx_tree(root, sizeof root);
    write_bake(root, "levels/moon/c2", "moon:c2", "levels/moon/c2/level.glb", nullptr, nullptr);
    MoTechLightStyle dark = plain;
    dark.lamps = (MoTechVec3){0.5f, 0.5f, 0.5f};
    dark.sky = (MoTechVec3){0.0f, 0.0f, 0.0f};
    Pack_BakedLight light;
    if (load(root, PACK_LEVEL_FIRST, &dark, &light) != MOTECH_OK) {
        (void)fprintf(stderr, "a whole bake is refused: %s\n", last_why);
        ++failures;
        return;
    }
    CHECK(near(light.light_scale, 2.0f) && light.light.rgba[0] == 255 && light.light.rgba[1] == 0);
    Pack_BakedLightFree(&light);
}

static void test_cube_faces(void) {
    float faces[PACK_LIGHT_FACES][3] = {0};
    faces[0][0] = 1.0f; /* +x red */
    faces[3][1] = 1.0f; /* -y green */
    float out[3];
    Pack_LightCubeFacing(faces, (const float[3]){0.6f, -0.8f, 0.0f}, out);
    CHECK(near(out[0], 0.36f) && near(out[1], 0.64f) && near(out[2], 0.0f));
    Pack_LightCubeFacing(faces, (const float[3]){-1.0f, 0.0f, 0.0f}, out);
    CHECK(near(out[0], 0.0f));
}

static void test_refusals(void) {
    static const struct {
        const char *from, *to;
    } rows[] = {{"baked-light/1", "baked-light/2"},
                {"ragewars:0007", "ragewars:0008"},
                {"\"width\":2", "\"width\":3"},
                {"\"width\":2", "\"width\":0"},
                {"\"height\":2", "\"height\":2.5"},
                {"\"exposure\":1.5", "\"exposure\":0"},
                {"\"ceiling\":0.9", "\"ceiling\":1.1"},
                {"\"ceiling\":0.9", "\"ceiling\":0.9,\"more\":1"},
                {"\"room-02\":\"a\"", "\"room-02\":\"x\""},
                {"\"scale\":4", "\"scale\":-1"},
                {"\"sky\":{", "\"suns\":{"},
                {"room/probes.bin", "room/absent.bin"},
                {"room/probes.bin", "room/corners.bin"},
                {"room/corners.bin", "room/probes.bin"},
                {"room/visibility.png", "room/absent.png"},
                {"levels/0007/scene_index.bin", "levels/0007/other.bin"},
                {"{\"schema\"", "[\"schema\""}};
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i) {
        char root[64];
        fx_tree(root, sizeof root);
        write_bake(root, "levels/ragewars-light/0007", "ragewars:0007", "levels/0007/scene_index.bin", rows[i].from,
                   rows[i].to);
        Pack_BakedLight light;
        const int status = load(root, 7, &plain, &light);
        if (status == MOTECH_OK || status == MOTECH_ERR_NOT_FOUND)
            (void)fprintf(stderr, "row %zu gave %d\n", i, status);
        CHECK(status != MOTECH_OK && status != MOTECH_ERR_NOT_FOUND);
        CHECK(light.pieces == nullptr && light.light.rgba == nullptr && light.air.probes == nullptr);
    }

    /* The level was built again after the bake. */
    char root[64];
    fx_tree(root, sizeof root);
    write_bake(root, "levels/ragewars-light/0007", "ragewars:0007", "levels/0007/scene_index.bin", nullptr, nullptr);
    fx_write(root, "base", "levels/0007/scene_index.bin", "another build", 13);
    Pack_BakedLight light;
    CHECK(load(root, 7, &plain, &light) == MOTECH_ERR_FORMAT);

    /* A level without a bake is no fault of the bake. */
    fx_tree(root, sizeof root);
    CHECK(load(root, 7, &plain, &light) == MOTECH_ERR_NOT_FOUND);
    fx_tree(root, sizeof root);
    CHECK(load(root, PACK_LEVEL_FIRST + 1u, &plain, &light) == MOTECH_ERR_NOT_FOUND);
    MoTechLightStyle broken = plain;
    broken.saturation = NAN;
    fx_tree(root, sizeof root);
    CHECK(load(root, 7, &broken, &light) == MOTECH_ERR_INVALID);
}

/** Corner files whose numbers do not fit. */
static void test_corner_files(void) {
    static const struct {
        size_t at;
        uint32_t value;
    } rows[] = {{4, 2},           /* the version */
                {8, 3},           /* more pieces than the file holds */
                {12, UINT32_MAX}, /* more corners than the file holds */
                {16 + 20, 2},     /* no whole triangle */
                {16 + 16, 4},     /* past the last corner */
                {16 + 0, 2}};     /* with the next row, the same piece twice */
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i) {
        char root[64];
        fx_tree(root, sizeof root);
        write_bake(root, "levels/ragewars-light/0007", "ragewars:0007", "levels/0007/scene_index.bin", nullptr, nullptr);
        Bytes file = corners_file();
        for (unsigned b = 0; b < 4u; ++b) {
            file.data[rows[i].at + b] = (uint8_t)(rows[i].value >> (b * 8u));
            if (rows[i].at == 16)
                file.data[20 + b] = (uint8_t)(5u >> (b * 8u));
        }
        fx_write(root, "base", "levels/room/corners.bin", file.data, file.size);
        Pack_BakedLight light;
        CHECK(load(root, 7, &plain, &light) == MOTECH_ERR_FORMAT);
    }
}

/** A grid that holds no probe, or none outside a wall, gives no light and is never read. */
static void test_empty_air(void) {
    uint8_t walled[2 * 37], open[2 * 37];
    memset(walled, 255, sizeof walled);
    memset(open, 255, sizeof open);
    walled[0] = walled[37] = 0;
    open[0] = open[37] = 1;
    const Pack_LightProbes whole = {.step = {2.0f, 2.0f, 2.0f},
                                    .count = {2, 1, 1},
                                    .sky_scale = 1.0f,
                                    .bounce_scale = 1.0f,
                                    .probes = open};
    const Pack_LightProbes none = {0};
    Pack_LightProbes unread = whole, inside = whole, flat[3] = {whole, whole, whole};
    unread.probes = nullptr;
    inside.probes = walled;
    for (size_t k = 0; k < 3; ++k)
        flat[k].count[k] = 0;
    const Pack_LightProbes *const rows[] = {nullptr, &none, &unread, &inside, &flat[0], &flat[1], &flat[2]};
    Pack_LightCube cube;
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i) {
        memset(&cube, 255, sizeof cube);
        Pack_LightAirAt(rows[i], (const float[3]){1.0f, 0.0f, 0.0f}, &cube);
        for (size_t face = 0; face < PACK_LIGHT_FACES; ++face)
            for (size_t k = 0; k < 3; ++k)
                CHECK(cube.sky[face][k] == 0.0f && cube.bounce[face][k] == 0.0f);
    }
    Pack_LightAirAt(&whole, (const float[3]){1.0f, 0.0f, 0.0f}, &cube);
    CHECK(near(cube.sky[0][0], 1.0f) && near(cube.bounce[5][2], 1.0f));
}

int main(void) {
    test_empty_air();
    test_whole_bake();
    test_arena_and_style();
    test_cube_faces();
    test_refusals();
    test_corner_files();
    if (failures)
        (void)fprintf(stderr, "%d checks failed\n", failures);
    return failures ? 1 : 0;
}
