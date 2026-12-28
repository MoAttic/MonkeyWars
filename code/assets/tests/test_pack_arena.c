/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The arena reader: level.json, the solid mesh, one lift and the refusals. */
#include "assets/pack_arena.h"

#include "pack_fixture.h"

#define ARENA "levels/fixture/yard"
#define LIFT_OF(leaves)                                                                                            \
    "{\"object\":1,\"actor\":2,\"instance\":0,\"node\":\"lift1\",\"collision\":\"" ARENA "/lift1.bin\","           \
    "\"stops\":[[0,0,0],[0,3,0]],\"speed\":1.5,\"rest\":[2,4]" leaves "}"
#define LIFT LIFT_OF(",\"leaves\":[\"ridden\",\"timed\"]")
#define LEVEL(surfaces, lifts, more)                                                                               \
    "{\"schema\":\"motech.level/1\",\"name\":\"yard\",\"geometry\":\"" ARENA "/level.glb\","                       \
    "\"collision\":\"" ARENA "/collision.bin\",\"surfaces\":[" surfaces "],\"starts\":[],\"instances\":[],"        \
    "\"pickups\":[],\"lifts\":[" lifts "]" more "}"
#define SURFACES "{\"solid\":true},{\"solid\":false,\"water_y\":-0.5,\"damage\":2}"

#define TELEPORTER(more) ",\"teleporters\":[{\"low\":[1,0,1],\"high\":[3,2,3]," more "}]"
#define SPRING(more) ",\"springs\":[{\"low\":[1,0,1],\"high\":[3,2,3]," more "}]"

static const char *const GLB_JSON =
    "{\"asset\":{\"version\":\"2.0\"},\"buffers\":[{\"byteLength\":44}],"
    "\"bufferViews\":[{\"buffer\":0,\"byteOffset\":0,\"byteLength\":36},"
    "{\"buffer\":0,\"byteOffset\":36,\"byteLength\":6}],"
    "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"},"
    "{\"bufferView\":1,\"componentType\":5123,\"count\":3,\"type\":\"SCALAR\"}],\"materials\":[{}],"
    "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1,\"material\":0}]}],"
    "\"nodes\":[{\"mesh\":0,\"extras\":{\"variation\":0}},"
    "{\"mesh\":0,\"name\":\"lift1\",\"extras\":{\"variation\":0}}]}";

/**
 * Builds a mesh of one triangle, padded to four bytes as the writer pads it.
 * @param out At least 68 bytes.
 * @param last The third vertex number.
 * @param surface The surface of the triangle.
 * @return The file size.
 */
static size_t mtlm(uint8_t *out, uint32_t last, uint16_t surface)
{
    const uint32_t header[3] = {1, 3, 1}, triangle[3] = {0, 1, last};
    const float vertices[9] = {0, 0, 0, 0, 0, 1, 1, 0, 0};
    memset(out, 0, 68);
    memcpy(out, (const char[4]){'M', 'T', 'L', 'M'}, 4);
    memcpy(out + 4, header, sizeof header);
    memcpy(out + 16, vertices, sizeof vertices);
    memcpy(out + 52, triangle, sizeof triangle);
    memcpy(out + 64, &surface, sizeof surface);
    return 68;
}

static bool s_solid; /* load reads the solid mesh alone */

/**
 * Writes an arena and loads it.
 * @param level The text of level.json.
 * @param last The third vertex number of the solid mesh.
 * @param surface The surface of its triangle.
 * @param file Receives the arena.
 * @return The status of Pack_ArenaLoad.
 */
static int load(const char *level, uint32_t last, uint16_t surface, Pack_ArenaFile *file)
{
    uint8_t mesh[68], bin[44] = {0}, glb[2048];
    const uint16_t indices[3] = {0, 1, 2};
    memcpy(bin + 36, indices, sizeof indices);
    char root[64], why[256] = "";
    fx_tree(root, sizeof root);
    fx_write(root, "base", ARENA "/level.json", level, strlen(level));
    fx_write(root, "base", ARENA "/level.glb", glb, fx_glb(glb, GLB_JSON, bin, sizeof bin));
    fx_write(root, "base", ARENA "/collision.bin", mesh, mtlm(mesh, last, surface));
    fx_write(root, "base", ARENA "/lift1.bin", mesh, mtlm(mesh, 2, 0));
    MoTechVfs *vfs = fx_mount(root, nullptr);
    const int status = s_solid ? Pack_ArenaSolidLoad(vfs, ARENA, file, why, sizeof why)
                               : Pack_ArenaLoad(vfs, ARENA, file, why, sizeof why);
    CHECK((status == MOTECH_OK) == (why[0] == '\0'));
    motech_vfs_destroy(vfs);
    fx_drop(root);
    return status;
}

/** Checks every field of a whole arena. */
static void test_load(void)
{
    Pack_ArenaFile file;
    CHECK(load(LEVEL(SURFACES, LIFT, ",\"nav\":{}"), 2, 1, &file) == MOTECH_OK);
    CHECK(file.surface_count == 2 && file.lift_count == 1);
    if (file.surface_count != 2 || file.lift_count != 1) return;
    CHECK(file.surfaces[0].solid && !file.surfaces[0].wet && file.surfaces[0].damage == 0.0f);
    CHECK(!file.surfaces[1].solid && file.surfaces[1].wet && file.surfaces[1].water_y == -0.5f);
    CHECK(file.surfaces[1].damage == 2.0f);
    CHECK(file.solid.vert_count == 3 && file.solid.tri_count == 1 && file.solid.size == 68);
    CHECK(file.solid.verts[2][0] == 1.0f && file.solid.tris[0][2] == 2 && file.solid.surface[0] == 1);
    CHECK(memcmp(file.solid.bytes, "MTLM", 4) == 0);
    const Pack_Lift *lift = &file.lifts[0];
    CHECK(lift->node == 1 && lift->stops[1][1] == 3.0f && lift->speed == 1.5f);
    CHECK(lift->rest[0] == 2.0f && lift->rest[1] == 4.0f && lift->mesh.tri_count == 1);
    CHECK(lift->ridden && !lift->empty);
    CHECK(file.scene.model_count == 1 && file.scene.node_count == 2);
    Pack_ArenaFree(&file);
    CHECK(file.surfaces == nullptr && file.lifts == nullptr && file.solid.bytes == nullptr);
}

/** A climb surface and its ladders. An arena that names neither has neither. */
static void test_ladders(void)
{
    Pack_ArenaFile file;
    CHECK(load(LEVEL("{\"solid\":true},{\"solid\":true,\"climb\":true}", LIFT,
                     ",\"ladders\":[{\"foot\":[1,0,2],\"head\":[1,6,4]},{\"foot\":[3,1,2],\"head\":[3,2,1]}]"),
               2, 1, &file) == MOTECH_OK);
    CHECK(file.surface_count == 2 && !file.surfaces[0].climb && file.surfaces[1].climb && file.surfaces[1].solid);
    CHECK(file.ladder_count == 2 && file.lift_count == 1);
    if (file.ladder_count == 2) {
        CHECK(file.ladders[0].foot[2] == 2.0f && file.ladders[0].head[1] == 6.0f && file.ladders[1].head[2] == 1.0f);
    }
    Pack_ArenaFree(&file);
    CHECK(file.ladders == nullptr && file.ladder_count == 0);
    CHECK(load(LEVEL(SURFACES, LIFT, ""), 2, 0, &file) == MOTECH_OK);
    CHECK(file.ladders == nullptr && file.ladder_count == 0 && !file.surfaces[0].climb);
    Pack_ArenaFree(&file);
}

/** The two kinds of pads. An arena that names neither has neither. */
static void test_pads(void)
{
    Pack_ArenaFile file;
    CHECK(load(LEVEL(SURFACES, LIFT, TELEPORTER("\"destination\":[9,0,8],\"yaw\":1.5")
                                         SPRING("\"landing\":[1,6,9],\"rise\":0.5")),
               2, 0, &file) == MOTECH_OK);
    CHECK(file.teleporter_count == 1 && file.spring_count == 1);
    if (file.teleporter_count == 1 && file.spring_count == 1) {
        CHECK(file.teleporters[0].low[0] == 1.0f && file.teleporters[0].high[1] == 2.0f);
        CHECK(file.teleporters[0].destination[2] == 8.0f && file.teleporters[0].yaw == 1.5f);
        CHECK(file.springs[0].high[2] == 3.0f && file.springs[0].landing[1] == 6.0f && file.springs[0].rise == 0.5f);
    }
    Pack_ArenaFree(&file);
    CHECK(file.teleporters == nullptr && file.springs == nullptr && file.teleporter_count == 0 && file.spring_count == 0);
    CHECK(load(LEVEL(SURFACES, LIFT, ",\"teleporters\":[],\"springs\":[]"), 2, 0, &file) == MOTECH_OK);
    CHECK(file.teleporters == nullptr && file.springs == nullptr && file.teleporter_count == 0 && file.spring_count == 0);
    Pack_ArenaFree(&file);
}

/** A plan takes the solid mesh alone: the drawn scene stays unread, and a broken mesh is refused all the same. */
static void test_solid(void)
{
    Pack_ArenaFile file;
    s_solid = true;
    CHECK(load(LEVEL(SURFACES, LIFT, ""), 2, 1, &file) == MOTECH_OK);
    CHECK(file.surface_count == 2 && file.solid.tri_count == 1 && file.solid.surface[0] == 1);
    CHECK(file.scene.nodes == nullptr && file.scene.model_count == 0 && file.lifts == nullptr && file.lift_count == 0);
    Pack_ArenaFree(&file);
    CHECK(load(LEVEL(SURFACES, "", ""), 3, 0, &file) == MOTECH_ERR_FORMAT && file.solid.bytes == nullptr);
    s_solid = false;
}

/** Checks that each defect refuses the arena and leaves it empty. */
static void test_refusals(void)
{
    static const struct {
        const char *level;
        uint32_t last;
        uint16_t surface;
    } bad[] = {
        {LEVEL(SURFACES, "", ",\"extra\":1"), 2, 0},
        {LEVEL(SURFACES ",{\"solid\":true,\"ice\":true}", "", ""), 2, 0},
        {LEVEL("{\"damage\":1}", "", ""), 2, 0},
        {LEVEL("{\"solid\":true,\"climb\":1}", "", ""), 2, 0},
        {LEVEL(SURFACES, "", ",\"ladders\":{}"), 2, 0},
        {LEVEL(SURFACES, "", ",\"ladders\":[{\"foot\":[0,0,0]}]"), 2, 0},
        {LEVEL(SURFACES, "", ",\"ladders\":[{\"foot\":[0,2,0],\"head\":[0,2,1]}]"), 2, 0},
        {LEVEL(SURFACES, "", ",\"ladders\":[{\"foot\":[0,0,0],\"head\":[0,2,1],\"rungs\":4}]"), 2, 0},
        {LEVEL(SURFACES, "", ",\"teleporters\":{}"), 2, 0},
        {LEVEL(SURFACES, "", TELEPORTER("\"destination\":[9,0,8]")), 2, 0},
        {LEVEL(SURFACES, "", TELEPORTER("\"destination\":[2,1,2],\"yaw\":0")), 2, 0},
        {LEVEL(SURFACES, "", TELEPORTER("\"destination\":[9,0,8],\"yaw\":0,\"sound\":560")), 2, 0},
        {LEVEL(SURFACES, "", ",\"teleporters\":[{\"low\":[1,0,1],\"high\":[3,0,3],\"destination\":[9,0,8],\"yaw\":0}]"), 2, 0},
        {LEVEL(SURFACES, "", ",\"springs\":3"), 2, 0},
        {LEVEL(SURFACES, "", SPRING("\"landing\":[1,6,9]")), 2, 0},
        {LEVEL(SURFACES, "", SPRING("\"landing\":[1,6,9],\"rise\":0")), 2, 0},
        {LEVEL(SURFACES, "", SPRING("\"landing\":[1,1,1],\"rise\":2")), 2, 0},
        {LEVEL(SURFACES, "{\"node\":\"lift1\"}", ""), 2, 0},
        {LEVEL(SURFACES, LIFT_OF(""), ""), 2, 0},
        {LEVEL(SURFACES, LIFT_OF(",\"leaves\":[\"timed\"]"), ""), 2, 0},
        {LEVEL(SURFACES, LIFT_OF(",\"leaves\":[\"empty\",\"timed\"]"), ""), 2, 0},
        {LEVEL(SURFACES, LIFT_OF(",\"leaves\":[\"timed\",\"ridden\"]"), ""), 2, 0},
        {LEVEL(SURFACES, LIFT, ""), 3, 0},
        {LEVEL(SURFACES, LIFT, ""), 2, 2},
        {"{\"schema\":\"motech.level/2\"}", 2, 0},
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        Pack_ArenaFile file;
        CHECK(load(bad[i].level, bad[i].last, bad[i].surface, &file) == MOTECH_ERR_FORMAT);
        CHECK(file.surfaces == nullptr && file.solid.bytes == nullptr && file.scene.nodes == nullptr);
        CHECK(file.ladders == nullptr && file.teleporters == nullptr && file.springs == nullptr);
    }
}

/**
 * Runs the arena reader tests.
 * @return 0 when every check passed.
 */
int main(void)
{
    test_load();
    test_ladders();
    test_pads();
    test_solid();
    test_refusals();
    return failures ? 1 : 0;
}
