/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Pack_LevelOpen over a generated level: geometry, named sections, a mod section override and the refusals of a
 * missing section file, a wrong id and a missing level. */
#include "assets/pack_level.h"
#include "pack_model_fixture.h"

/** The level.json of level 3 naming two sections. */
#define LEVEL_JSON "{\"id\":3,\"geometry\":\"levels/0003/level.glb\",\"sections\":[\"cols\",\"links\"]}"

/**
 * Writes level 3 into a layer.
 * @param root The tree path.
 * @param layer The layer directory.
 * @param json The level.json text.
 * @param with_links Whether links.bin is written.
 */
static void put_level(const char *root, const char *layer, const char *json, bool with_links)
{
    uint8_t file[4096];
    const size_t size = fx_model(file, 2);
    fx_write(root, layer, "levels/0003/level.glb", file, size);
    fx_write(root, layer, "levels/0003/level.json", json, strlen(json));
    fx_write(root, layer, "levels/0003/cols.bin", "\x01\x02\x03", 3);
    if (with_links) fx_write(root, layer, "levels/0003/links.bin", "LINKS", 5);
}

/**
 * Opens the level, reads both sections and closes it.
 */
static void test_open(void)
{
    char root[64];
    fx_tree(root, sizeof root);
    put_level(root, "base", LEVEL_JSON, true);
    fx_write(root, "mods/mine", "levels/0003/cols.bin", "\x09", 1);
    MoTechVfs *vfs = fx_mount(root, nullptr);
    Pack_Level level;
    CHECK(Pack_LevelOpen(vfs, 3, &level) == MOTECH_OK);
    const Pack_Model *geometry = Pack_LevelGeometry(&level);
    CHECK(geometry && geometry->part_count == 1 && geometry->vertex_count == 3);
    const uint8_t *bytes = nullptr;
    size_t size = 0;
    CHECK(Pack_LevelSection(&level, "cols", &bytes, &size) == MOTECH_OK && size == 3 && bytes[2] == 3);
    CHECK(Pack_LevelSection(&level, "links", &bytes, &size) == MOTECH_OK && size == 5 && memcmp(bytes, "LINKS", 5) == 0);
    CHECK(Pack_LevelSection(&level, "nope", &bytes, &size) == MOTECH_ERR_NOT_FOUND);
    CHECK(Pack_LevelSection(nullptr, "cols", &bytes, &size) == MOTECH_ERR_INVALID);
    Pack_LevelClose(&level);
    CHECK(Pack_LevelGeometry(&level) == nullptr && level.section_count == 0);
    motech_vfs_destroy(vfs);
    vfs = fx_mount(root, "mine");
    CHECK(Pack_LevelOpen(vfs, 3, &level) == MOTECH_OK);
    CHECK(Pack_LevelSection(&level, "cols", &bytes, &size) == MOTECH_OK && size == 1 && bytes[0] == 9);
    Pack_LevelClose(&level);
    motech_vfs_destroy(vfs);
    fx_drop(root);
}

/**
 * Checks each way a level can fail to open.
 */
static void test_refusals(void)
{
    char root[64];
    fx_tree(root, sizeof root);
    put_level(root, "base", LEVEL_JSON, false);
    uint8_t file[4096];
    const size_t size = fx_model(file, 2);
    fx_write(root, "base", "levels/0004/level.glb", file, size);
    const char *wrong = "{\"id\":5,\"geometry\":\"levels/0004/level.glb\",\"sections\":[]}";
    fx_write(root, "base", "levels/0004/level.json", wrong, strlen(wrong));
    MoTechVfs *vfs = fx_mount(root, nullptr);
    Pack_Level level;
    CHECK(Pack_LevelOpen(vfs, 3, &level) == MOTECH_ERR_NOT_FOUND);
    CHECK(level.sections == nullptr && level.geometry.vertices == nullptr);
    CHECK(Pack_LevelOpen(vfs, 4, &level) == MOTECH_ERR_FORMAT);
    CHECK(Pack_LevelOpen(vfs, 9, &level) == MOTECH_ERR_NOT_FOUND);
    CHECK(Pack_LevelOpen(nullptr, 3, &level) == MOTECH_ERR_INVALID);
    CHECK(Pack_LevelOpen(vfs, 3, nullptr) == MOTECH_ERR_INVALID);
    motech_vfs_destroy(vfs);
    fx_drop(root);
}

/**
 * Checks a level whose level.json has no geometry key opens with no geometry, and that a named geometry file that is
 * missing or damaged refuses the open.
 */
static void test_geometry_key(void)
{
    char root[64];
    fx_tree(root, sizeof root);
    const char *plain = "{\"id\":6,\"sections\":[\"cols\"]}";
    fx_write(root, "base", "levels/0006/level.json", plain, strlen(plain));
    fx_write(root, "base", "levels/0006/cols.bin", "\x01", 1);
    const char *missing = "{\"id\":7,\"geometry\":\"levels/0007/level.glb\",\"sections\":[]}";
    fx_write(root, "base", "levels/0007/level.json", missing, strlen(missing));
    const char *damaged = "{\"id\":8,\"geometry\":\"levels/0008/level.glb\",\"sections\":[]}";
    fx_write(root, "base", "levels/0008/level.json", damaged, strlen(damaged));
    fx_write(root, "base", "levels/0008/level.glb", "not a glb", 9);
    MoTechVfs *vfs = fx_mount(root, nullptr);
    Pack_Level level;
    const uint8_t *bytes = nullptr;
    size_t size = 0;
    CHECK(Pack_LevelOpen(vfs, 6, &level) == MOTECH_OK);
    CHECK(Pack_LevelGeometry(&level) == nullptr);
    CHECK(Pack_LevelSection(&level, "cols", &bytes, &size) == MOTECH_OK && size == 1);
    Pack_LevelClose(&level);
    CHECK(Pack_LevelOpen(vfs, 7, &level) == MOTECH_ERR_NOT_FOUND);
    CHECK(Pack_LevelOpen(vfs, 8, &level) != MOTECH_OK);
    CHECK(Pack_LevelGeometry(&level) == nullptr);
    motech_vfs_destroy(vfs);
    fx_drop(root);
}

/**
 * Checks hostile level.json contents, the largest level number and missing arguments of the readers.
 */
static void test_hostile(void)
{
    static const char *const bad[] = {
        "{\"id\":2,\"sections\":[\"../cols\"]}",
        "{\"id\":2,\"sections\":[\"\"]}",
        "{\"id\":2,\"sections\":[\"cols\",\"cols\"]}",
        "{\"id\":2,\"sections\":[7]}",
        "{\"id\":2,\"sections\":\"cols\"}",
        "{\"id\":-2,\"sections\":[]}",
        "{\"id\":2.5,\"sections\":[]}",
        "{\"id\":2,\"geometry\":\"levels/0003/level.glb\",\"sections\":[]}",
        "{\"id\":2,\"geometry\":4,\"sections\":[]}",
        "[]",
        "{",
        "",
    };
    char root[64];
    fx_tree(root, sizeof root);
    fx_write(root, "base", "levels/0002/cols.bin", "\x01", 1);
    Pack_Level level;
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        fx_write(root, "base", "levels/0002/level.json", bad[i], strlen(bad[i]));
        MoTechVfs *vfs = fx_mount(root, nullptr);
        CHECK(Pack_LevelOpen(vfs, 2, &level) == MOTECH_ERR_FORMAT);
        CHECK(level.sections == nullptr && level.section_count == 0);
        motech_vfs_destroy(vfs);
    }
    const char *good = "{\"id\":2,\"sections\":[\"cols\"]}";
    fx_write(root, "base", "levels/0002/level.json", good, strlen(good));
    MoTechVfs *vfs = fx_mount(root, nullptr);
    CHECK(Pack_LevelOpen(vfs, UINT32_MAX, &level) == MOTECH_ERR_NOT_FOUND);
    CHECK(Pack_LevelOpen(vfs, 2, &level) == MOTECH_OK);
    const uint8_t *bytes = nullptr;
    size_t size = 0;
    CHECK(Pack_LevelSection(&level, nullptr, &bytes, &size) == MOTECH_ERR_INVALID);
    CHECK(Pack_LevelSection(&level, "cols", nullptr, &size) == MOTECH_ERR_INVALID);
    CHECK(Pack_LevelSection(&level, "cols", &bytes, nullptr) == MOTECH_ERR_INVALID);
    CHECK(Pack_LevelSection(&level, "", &bytes, &size) == MOTECH_ERR_NOT_FOUND);
    Pack_LevelClose(&level);
    Pack_LevelClose(&level);
    Pack_LevelClose(nullptr);
    CHECK(Pack_LevelGeometry(nullptr) == nullptr);
    motech_vfs_destroy(vfs);
    fx_drop(root);
}

/**
 * Runs the level reader tests.
 * @return 0 when every check passed.
 */
int main(void)
{
    test_open();
    test_refusals();
    test_geometry_key();
    test_hostile();
    return failures ? 1 : 0;
}
