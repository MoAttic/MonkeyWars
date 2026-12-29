/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The level GLB reader: nested nodes, world boxes, the two material lists, plain materials and the refusals. */
#include "assets/pack_scene.h"

#include "pack_fixture.h"
#include "qcommon/com_format.h"
#include "renderer/r_model.h"

/* The VFS reads a level model below levels/ and nowhere else. */
#define LEVEL_FILE "levels/fixture/yard/level.glb"

/* One triangle of u32 indices used by two meshes: a plain tinted one and one with images. */
#define SCENE_JSON(materials, nodes)                                                                               \
    "{\"asset\":{\"version\":\"2.0\"},\"buffers\":[{\"byteLength\":48}],"                                          \
    "\"bufferViews\":[{\"buffer\":0,\"byteOffset\":0,\"byteLength\":36},"                                          \
    "{\"buffer\":0,\"byteOffset\":36,\"byteLength\":12}],"                                                         \
    "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"},"                      \
    "{\"bufferView\":1,\"componentType\":5125,\"count\":3,\"type\":\"SCALAR\"}],"                                  \
    "\"materials\":[" materials "],\"meshes\":["                                                                   \
    "{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1,\"material\":0}]},"                           \
    "{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1,\"material\":1}]}],"                          \
    "\"nodes\":[" nodes "]}"

#define PLAIN "{\"pbrMetallicRoughness\":{\"baseColorFactor\":[0.5,1,0,1]}}"
#define TEXTURED(extras) "{\"extras\":{\"image\":\"a.png\"," extras "}}"
#define TWO "\"variations\":[\"a.png\",\"b.png\"]"
#define IMAGES TEXTURED(TWO ",\"frame_ticks\":3,\"mirror_s\":true")
#define MOVED "[1,0,0,0,0,1,0,0,0,0,1,0,10,0,0,1]"
#define SHOWS(variation) ",\"extras\":{\"variation\":" variation "}}"
#define TREE                                                                                                       \
    "{\"mesh\":0,\"matrix\":" MOVED SHOWS("0") ",{\"mesh\":1,\"name\":\"lift1\"" SHOWS("1") ","                      \
    "{\"children\":[0,1],\"matrix\":" MOVED "}"

#define NODES(nodes) SCENE_JSON(PLAIN "," PLAIN, nodes)
#define REMAKE " names no variation. An older ModInstaller made this pack. Make the pack again"

/**
 * Writes one level file and loads it.
 * @param json The glTF JSON.
 * @param scene Receives the scene.
 * @param why Receives the refusal, empty on success.
 * @param capacity Size of why.
 * @return The status of Pack_SceneLoad.
 */
static int load(const char *json, Pack_Scene *scene, char *why, size_t capacity)
{
    uint8_t bin[48] = {0}, file[4096];
    const float vertices[9] = {0, 0, 0, 1, 0, 0, 0, 2, 0};
    const uint32_t indices[3] = {0, 1, 2};
    memcpy(bin, vertices, sizeof vertices);
    memcpy(bin + 36, indices, sizeof indices);
    char root[64];
    why[0] = '\0';
    fx_tree(root, sizeof root);
    fx_write(root, "base", LEVEL_FILE, file, fx_glb(file, json, bin, sizeof bin));
    MoTechVfs *vfs = fx_mount(root, nullptr);
    const int status = Pack_SceneLoad(vfs, LEVEL_FILE, scene, why, capacity);
    CHECK((status == MOTECH_OK) == (why[0] == '\0'));
    motech_vfs_destroy(vfs);
    fx_drop(root);
    return status;
}

/** Checks the models, the multiplied matrices, the boxes and the variations. */
static void test_load(void)
{
    Pack_Scene scene;
    char why[256];
    CHECK(load(SCENE_JSON(PLAIN "," IMAGES, TREE), &scene, why, sizeof why) == MOTECH_OK);
    CHECK(scene.model_count == 2 && scene.node_count == 2);
    if (scene.node_count != 2) return;
    CHECK(scene.nodes[0].matrix[12] == 20.0f && scene.nodes[1].matrix[12] == 10.0f);
    CHECK(scene.nodes[0].low[0] == 20.0f && scene.nodes[0].high[0] == 21.0f && scene.nodes[0].high[1] == 2.0f);
    CHECK(scene.nodes[0].variation == 0 && scene.nodes[1].variation == 1);
    CHECK(scene.nodes[0].name[0] == '\0' && strcmp(scene.nodes[1].name, "lift1") == 0);
    const R_MaterialDef *plain = &scene.models[0].materials[0];
    CHECK(scene.models[0].material_count == 1 && plain->image_count == 0 && plain->prim[0] == 255);
    CHECK(plain->env[0] == 0 && plain->env[3] == 255);
    CHECK(scene.models[0].vertices[0].color[0] == 0.5f && scene.models[0].vertices[0].color[2] == 0.0f);
    const R_MaterialDef *textured = &scene.models[1].materials[0];
    CHECK(textured->image_count == 2 && textured->frame_ticks == 3);
    CHECK(textured->wrap_u == PACK_WRAP_MIRROR && textured->wrap_v == PACK_WRAP_REPEAT);
    Pack_SceneFree(&scene);
}

/** Checks each way from one image to the next that a material may name, and that no name means auto. */
static void test_interp_modes(void)
{
    static const struct {
        const char *json;
        uint32_t interp;
    } modes[] = {
        {SCENE_JSON(PLAIN "," TEXTURED(TWO ",\"frame_ticks\":3"), TREE), PACK_INTERP_AUTO},
        {SCENE_JSON(PLAIN "," TEXTURED(TWO ",\"frame_ticks\":3,\"interp\":\"auto\""), TREE), PACK_INTERP_AUTO},
        {SCENE_JSON(PLAIN "," TEXTURED(TWO ",\"frame_ticks\":3,\"interp\":\"blend\""), TREE), PACK_INTERP_BLEND},
        {SCENE_JSON(PLAIN "," TEXTURED(TWO ",\"frame_ticks\":3,\"interp\":\"step\""), TREE), PACK_INTERP_STEP},
    };
    for (size_t i = 0; i < sizeof modes / sizeof *modes; ++i) {
        Pack_Scene scene;
        char why[256];
        CHECK(load(modes[i].json, &scene, why, sizeof why) == MOTECH_OK && scene.model_count == 2);
        if (scene.model_count != 2) return;
        CHECK(scene.models[1].materials[0].interp == modes[i].interp);
        Pack_SceneFree(&scene);
    }
}

/** Checks that two nodes of one mesh keep their own pick: a wall stands still on an image while water runs through all. */
static void test_still_beside_moving(void)
{
    Pack_Scene scene;
    char why[256];
    const char *const nodes = SCENE_JSON(PLAIN "," IMAGES, "{\"mesh\":1" SHOWS("0") ",{\"mesh\":1" SHOWS("-1"));
    CHECK(load(nodes, &scene, why, sizeof why) == MOTECH_OK && scene.node_count == 2);
    if (scene.node_count != 2) return;
    CHECK(scene.nodes[0].model == scene.nodes[1].model);
    CHECK(scene.nodes[0].variation == 0 && scene.nodes[1].variation == R_VARIATION_CYCLE);
    Pack_SceneFree(&scene);
}

/**
 * Loads a level file that must be refused, and checks that the scene is left empty.
 * @param json The glTF JSON.
 * @param why Receives the refusal.
 * @param capacity Size of why.
 */
static void refused(const char *json, char *why, size_t capacity)
{
    Pack_Scene scene;
    CHECK(load(json, &scene, why, capacity) == MOTECH_ERR_FORMAT);
    CHECK(scene.models == nullptr && scene.nodes == nullptr);
}

/** Checks that each defect of a material list refuses the file. */
static void test_material_refusals(void)
{
    static const char *const bad[] = {
        SCENE_JSON(PLAIN ",{\"extras\":{\"image\":\"a.png\"}}", TREE),
        SCENE_JSON(PLAIN ",{\"extras\":{\"variations\":[\"a.png\"]}}", TREE),
        SCENE_JSON(PLAIN ",{\"extras\":{\"frame_ticks\":1}}", TREE),
        SCENE_JSON(PLAIN ",{\"extras\":{\"interp\":\"blend\"}}", TREE),
        SCENE_JSON(PLAIN "," TEXTURED(TWO ",\"frame_ticks\":3,\"interp\":\"smooth\""), TREE),
        SCENE_JSON(PLAIN "," TEXTURED(TWO ",\"frame_ticks\":3,\"interp\":1"), TREE),
        SCENE_JSON(PLAIN "," TEXTURED(TWO), TREE),
        SCENE_JSON(PLAIN "," TEXTURED(TWO ",\"frame_ticks\":0"), TREE),
        SCENE_JSON(PLAIN ",{\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}}}", TREE),
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        char why[256];
        refused(bad[i], why, sizeof why);
        CHECK(strstr(why, LEVEL_FILE ": not a readable level model (") == why);
    }
}

/** Checks that a material extra the reader does not know, such as the removed frames list, is named in the reason. */
static void test_unknown_extra_refusals(void)
{
    static const struct {
        const char *json, *extra;
    } bad[] = {
        {SCENE_JSON(PLAIN "," TEXTURED(TWO ",\"frame_ticks\":3,\"frames\":[\"a.png\",\"b.png\"]"), TREE), "frames"},
        {SCENE_JSON(PLAIN ",{\"extras\":{\"prim\":[1,2,3,4]}}", TREE), "prim"},
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        char why[256], expected[256];
        refused(bad[i].json, why, sizeof why);
        CHECK(Com_Format(expected, sizeof expected,
                         "%s: material 1 has the extra \"%s\" that this game does not read. Make the pack again with "
                         "the current ModInstaller",
                         LEVEL_FILE, bad[i].extra));
        CHECK(strcmp(why, expected) == 0);
    }
}

/** Checks that each defect of the node tree refuses the file and says which node and why. */
static void test_node_refusals(void)
{
    static const struct {
        const char *json, *reason;
    } bad[] = {
        {NODES("{\"mesh\":0}"), "node 0" REMAKE},
        {NODES("{\"name\":\"pad\"},{\"mesh\":0,\"name\":\"wall\"}"), "node 1 \"wall\"" REMAKE},
        {NODES("{\"mesh\":0" SHOWS("-2")), "node 0 names a variation out of range"},
        {NODES("{\"mesh\":0" SHOWS("0.5")), "node 0 names a variation that is no whole number"},
        {NODES("{\"mesh\":0,\"translation\":[1,0,0]" SHOWS("0")), "node 0 has a translation in place of a matrix"},
        {NODES("{\"mesh\":0,\"rotation\":[0,0,0,1]" SHOWS("0")), "node 0 has a rotation in place of a matrix"},
        {NODES("{\"mesh\":0" SHOWS("0") ",{\"name\":\"root\",\"scale\":[1,1,1],\"children\":[0]}"),
         "node 1 \"root\" has a scale in place of a matrix"},
        {NODES("{\"mesh\":0,\"matrix\":[1]" SHOWS("0")), "node 0 has a matrix that is not 16 finite numbers"},
        {NODES("{\"mesh\":0" SHOWS("0") ",{\"children\":[0]},{\"children\":[0]}"),
         "node 0 is listed as a child more than once"},
        {NODES("{\"mesh\":0,\"children\":[1]" SHOWS("0") ",{\"children\":[0]}"), "node 0 sits in a ring of parents"},
        {NODES("{\"mesh\":0" SHOWS("0") ",{\"children\":[2]}"), "node 1 names a child that does not exist"},
        {NODES("{\"mesh\":0" SHOWS("0") ",{\"children\":0}"), "node 1 has children that are no list"},
        {NODES("{\"mesh\":0" SHOWS("0") ",7"), "node 1 is no object"},
        {NODES("{\"mesh\":2" SHOWS("0")), "node 0 names a mesh that does not exist"},
        {NODES("{\"mesh\":0,\"name\":7" SHOWS("0")), "node 0 has a name that is no text"},
        {NODES("{\"mesh\":0,\"name\":\"abcdefghijklmnopqrstuvwxyz012345\"" SHOWS("0")),
         "node 0 \"abcdefghijklmnopqrstuvwxyz01234\" has a name that is too long"},
        {NODES("{\"name\":\"empty\"}"), "the file holds no drawn node"},
        {NODES(""), "the file holds no node"},
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        char why[256], expected[256];
        refused(bad[i].json, why, sizeof why);
        CHECK(Com_Format(expected, sizeof expected, "%s: %s", LEVEL_FILE, bad[i].reason));
        CHECK(strcmp(why, expected) == 0);
    }
}

/**
 * Runs the scene reader tests.
 * @return 0 when every check passed.
 */
int main(void)
{
    test_load();
    test_interp_modes();
    test_still_beside_moving();
    test_material_refusals();
    test_unknown_extra_refusals();
    test_node_refusals();
    return failures ? 1 : 0;
}
