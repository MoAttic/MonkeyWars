/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The arena reader: level.json, the solid mesh and the refusals. */
#include "assets/pack_arena.h"

#include "pack_fixture.h"

#define ARENA "levels/fixture/yard"
#define LEVEL(surfaces, more)                                                                                      \
    "{\"schema\":\"motech.level/1\",\"name\":\"yard\",\"geometry\":\"" ARENA "/level.glb\","                       \
    "\"collision\":\"" ARENA "/collision.bin\",\"surfaces\":[" surfaces "],\"starts\":[],\"instances\":[],"        \
    "\"pickups\":[]" more "}"
#define SURFACES "{\"solid\":true},{\"solid\":false,\"water_y\":-0.5,\"damage\":2}"

/* The parts of the member lighting as MonkeyWarsModInstaller writes them. */
#define NORMALS "{\"form\":\"vertex\"}"
#define LIGHT(type, color, intensity, shadow, direction)                                                           \
    "{\"type\":" type ",\"color\":" color ",\"intensity\":" intensity ",\"shadow\":" shadow                        \
    ",\"direction\":" direction "}"
#define SUN LIGHT("\"directional\"", "[0.5,0.25,0]", "1", "false", "[0.6,-0.8,0]")
#define RIG(ambient, lights) "{\"form\":\"level\",\"ambient\":" ambient ",\"lights\":[" lights "]}"
#define GOOD_RIG RIG("[1,1,1]", SUN)
#define FOG(color, near_at, far_at) "{\"color\":" color ",\"near\":" near_at ",\"far\":" far_at "}"
#define GOOD_FOG FOG("[0,0.5,1]", "2.5", "40")
#define REGION(more) "{\"form\":\"region\",\"fog\":" GOOD_FOG more "}"
#define ABSENT "{\"form\":\"absent\"}"
#define LIGHTING(normals, rig, fog, baked, hints)                                                                  \
    ",\"lighting\":{\"normals\":" normals ",\"light_rig\":" rig ",\"fog\":" fog ",\"baked\":" baked                \
    ",\"dynamic_hints\":" hints "}"
#define WITH_RIG(rig) LEVEL(SURFACES, LIGHTING(NORMALS, rig, REGION(""), ABSENT, ABSENT))
#define WITH_LIGHT(type, color, intensity, shadow, direction)                                                      \
    WITH_RIG(RIG("[1,1,1]", LIGHT(type, color, intensity, shadow, direction)))
#define WITH_FOG(fog) LEVEL(SURFACES, LIGHTING(NORMALS, GOOD_RIG, fog, ABSENT, ABSENT))
static const char *const GLB_JSON =
    "{\"asset\":{\"version\":\"2.0\"},\"buffers\":[{\"byteLength\":44}],"
    "\"bufferViews\":[{\"buffer\":0,\"byteOffset\":0,\"byteLength\":36},"
    "{\"buffer\":0,\"byteOffset\":36,\"byteLength\":6}],"
    "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"},"
    "{\"bufferView\":1,\"componentType\":5123,\"count\":3,\"type\":\"SCALAR\"}],\"materials\":[{}],"
    "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1,\"material\":0}]}],"
    "\"nodes\":[{\"mesh\":0,\"extras\":{\"variation\":0}},"
    "{\"mesh\":0,\"extras\":{\"variation\":0}}]}";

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
    CHECK(load(LEVEL(SURFACES, ",\"nav\":{}"), 2, 1, &file) == MOTECH_OK);
    CHECK(file.surface_count == 2);
    if (file.surface_count != 2) return;
    CHECK(file.surfaces[0].solid && !file.surfaces[0].wet && file.surfaces[0].damage == 0.0f);
    CHECK(!file.surfaces[1].solid && file.surfaces[1].wet && file.surfaces[1].water_y == -0.5f);
    CHECK(file.surfaces[1].damage == 2.0f);
    CHECK(file.solid.vert_count == 3 && file.solid.tri_count == 1 && file.solid.size == 68);
    CHECK(file.solid.verts[2][0] == 1.0f && file.solid.tris[0][2] == 2 && file.solid.surface[0] == 1);
    CHECK(memcmp(file.solid.bytes, "MTLM", 4) == 0);
    CHECK(file.scene.model_count == 1 && file.scene.node_count == 2);
    Pack_ArenaFree(&file);
    CHECK(file.surfaces == nullptr && file.solid.bytes == nullptr);
}

/** A plan takes the solid mesh alone: the drawn scene stays unread, and a broken mesh is refused all the same. */
static void test_solid(void)
{
    Pack_ArenaFile file;
    s_solid = true;
    CHECK(load(LEVEL(SURFACES, ""), 2, 1, &file) == MOTECH_OK);
    CHECK(file.surface_count == 2 && file.solid.tri_count == 1 && file.solid.surface[0] == 1);
    CHECK(file.scene.nodes == nullptr && file.scene.model_count == 0);
    Pack_ArenaFree(&file);
    CHECK(load(LEVEL(SURFACES, ""), 3, 0, &file) == MOTECH_ERR_FORMAT && file.solid.bytes == nullptr);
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
        {LEVEL(SURFACES, ",\"extra\":1"), 2, 0},
        {LEVEL(SURFACES ",{\"solid\":true,\"ice\":true}", ""), 2, 0},
        {LEVEL("{\"damage\":1}", ""), 2, 0},
        /* An arena is static: it has no entity and no surface that moves a fighter, not even an empty list. */
        {LEVEL("{\"solid\":true,\"climb\":true}", ""), 2, 0},
        {LEVEL(SURFACES, ",\"lifts\":[]"), 2, 0},
        {LEVEL(SURFACES, ",\"ladders\":[]"), 2, 0},
        {LEVEL(SURFACES, ",\"teleporters\":[]"), 2, 0},
        {LEVEL(SURFACES, ",\"springs\":[]"), 2, 0},
        {LEVEL(SURFACES, ",\"triggers\":[]"), 2, 0},
        {LEVEL(SURFACES, ""), 3, 0},
        {LEVEL(SURFACES, ""), 2, 2},
        {"{\"schema\":\"motech.level/2\"}", 2, 0},
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        Pack_ArenaFile file;
        CHECK(load(bad[i].level, bad[i].last, bad[i].surface, &file) == MOTECH_ERR_FORMAT);
        CHECK(file.surfaces == nullptr && file.solid.bytes == nullptr && file.scene.nodes == nullptr);
    }
}

/** A whole member lighting is taken, with and without fog under water, by both loaders. */
static void test_lighting(void)
{
    static const char *const good[] = {
        LEVEL(SURFACES, ""),
        LEVEL(SURFACES, LIGHTING(NORMALS, GOOD_RIG, REGION(""), ABSENT, ABSENT)),
        LEVEL(SURFACES, LIGHTING(NORMALS, GOOD_RIG, REGION(",\"underwater\":" GOOD_FOG),
                                 "{\"form\":\"light_volumes\"}", ABSENT)),
    };
    for (size_t i = 0; i < sizeof good / sizeof *good; ++i) {
        for (int solid = 0; solid < 2; ++solid) {
            Pack_ArenaFile file;
            s_solid = solid != 0;
            CHECK(load(good[i], 2, 1, &file) == MOTECH_OK);
            CHECK(file.surface_count == 2 && file.solid.tri_count == 1);
            Pack_ArenaFree(&file);
        }
    }
    s_solid = false;
}

/** Each defect of the member lighting refuses the arena, for both loaders, and leaves it empty. */
static void test_lighting_refusals(void)
{
    static const char *const bad[] = {
        LEVEL(SURFACES, ",\"lighting\":null"),
        LEVEL(SURFACES, ",\"lighting\":[]"),
        LEVEL(SURFACES, ",\"lighting\":{}"),
        /* A part is missing. */
        LEVEL(SURFACES, ",\"lighting\":{\"light_rig\":" GOOD_RIG ",\"fog\":" REGION("") ",\"baked\":" ABSENT
                        ",\"dynamic_hints\":" ABSENT "}"),
        LEVEL(SURFACES, ",\"lighting\":{\"normals\":" NORMALS ",\"fog\":" REGION("") ",\"baked\":" ABSENT
                        ",\"dynamic_hints\":" ABSENT "}"),
        LEVEL(SURFACES, ",\"lighting\":{\"normals\":" NORMALS ",\"light_rig\":" GOOD_RIG ",\"baked\":" ABSENT
                        ",\"dynamic_hints\":" ABSENT "}"),
        LEVEL(SURFACES, ",\"lighting\":{\"normals\":" NORMALS ",\"light_rig\":" GOOD_RIG ",\"fog\":" REGION("")
                        ",\"dynamic_hints\":" ABSENT "}"),
        LEVEL(SURFACES, ",\"lighting\":{\"normals\":" NORMALS ",\"light_rig\":" GOOD_RIG ",\"fog\":" REGION("")
                        ",\"baked\":" ABSENT "}"),
        /* A member too many. */
        LEVEL(SURFACES, ",\"lighting\":{\"normals\":" NORMALS ",\"light_rig\":" GOOD_RIG ",\"fog\":" REGION("")
                        ",\"baked\":" ABSENT ",\"dynamic_hints\":" ABSENT ",\"sky\":{}}"),
        LEVEL(SURFACES, LIGHTING("{\"form\":\"face\"}", GOOD_RIG, REGION(""), ABSENT, ABSENT)),
        LEVEL(SURFACES, LIGHTING("{\"form\":\"vertex\",\"x\":1}", GOOD_RIG, REGION(""), ABSENT, ABSENT)),
        LEVEL(SURFACES, LIGHTING("\"vertex\"", GOOD_RIG, REGION(""), ABSENT, ABSENT)),
        /* The spelling of the catalog is not that of a level. */
        LEVEL(SURFACES, LIGHTING(NORMALS, GOOD_RIG, REGION(""), "{\"form\":\"light-volumes\"}", ABSENT)),
        LEVEL(SURFACES, LIGHTING(NORMALS, GOOD_RIG, REGION(""), "{}", ABSENT)),
        LEVEL(SURFACES, LIGHTING(NORMALS, GOOD_RIG, REGION(""), ABSENT, "{\"form\":\"lights\"}")),
        WITH_RIG("{\"form\":\"game\",\"ambient\":[1,1,1],\"lights\":[" SUN "]}"),
        WITH_RIG("{\"form\":\"level\",\"lights\":[" SUN "]}"),
        WITH_RIG("{\"form\":\"level\",\"ambient\":[1,1,1]}"),
        WITH_RIG("{\"form\":\"level\",\"ambient\":[1,1,1],\"lights\":[" SUN "],\"x\":1}"),
        WITH_RIG(RIG("[1,1]", SUN)),
        WITH_RIG(RIG("[1,1,1.5]", SUN)),
        WITH_RIG(RIG("[1,1,1]", "")),
        WITH_RIG(RIG("[1,1,1]", SUN "," SUN)),
        WITH_LIGHT("\"point\"", "[1,1,1]", "1", "false", "[0,-1,0]"),
        WITH_LIGHT("\"directional\"", "[1,-0.1,1]", "1", "false", "[0,-1,0]"),
        WITH_LIGHT("\"directional\"", "[1,1,1]", "-1", "false", "[0,-1,0]"),
        WITH_LIGHT("\"directional\"", "[1,1,1]", "\"1\"", "false", "[0,-1,0]"),
        WITH_LIGHT("\"directional\"", "[1,1,1]", "1", "0", "[0,-1,0]"),
        WITH_LIGHT("\"directional\"", "[1,1,1]", "1", "false", "[0,0,0]"),
        WITH_LIGHT("\"directional\"", "[1,1,1]", "1", "false", "[0,-1]"),
        WITH_RIG(RIG("[1,1,1]", "{\"type\":\"directional\",\"color\":[1,1,1],\"intensity\":1,\"shadow\":false}")),
        WITH_FOG("{\"form\":\"global\",\"fog\":" GOOD_FOG "}"),
        WITH_FOG("{\"form\":\"region\"}"),
        WITH_FOG(REGION(",\"x\":1")),
        WITH_FOG(REGION(",\"underwater\":null")),
        WITH_FOG(REGION(",\"underwater\":" FOG("[0,0,0]", "5", "5"))),
        WITH_FOG("{\"form\":\"region\",\"fog\":" FOG("[0,0,2]", "1", "2") "}"),
        WITH_FOG("{\"form\":\"region\",\"fog\":" FOG("[0,0,0]", "-1", "2") "}"),
        WITH_FOG("{\"form\":\"region\",\"fog\":" FOG("[0,0,0]", "3", "2") "}"),
        WITH_FOG("{\"form\":\"region\",\"fog\":{\"color\":[0,0,0],\"near\":1}}"),
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        for (int solid = 0; solid < 2; ++solid) {
            Pack_ArenaFile file;
            s_solid = solid != 0;
            CHECK(load(bad[i], 2, 1, &file) == MOTECH_ERR_FORMAT);
            CHECK(file.surfaces == nullptr && file.solid.bytes == nullptr && file.scene.nodes == nullptr);
        }
    }
    s_solid = false;
}

/**
 * Runs the arena reader tests.
 * @return 0 when every check passed.
 */
int main(void)
{
    test_load();
    test_solid();
    test_refusals();
    test_lighting();
    test_lighting_refusals();
    return failures ? 1 : 0;
}
