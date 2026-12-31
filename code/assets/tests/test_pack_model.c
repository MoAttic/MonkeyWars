/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The GLB reader: mesh, skin, material by image URI, animation cues, and the refusals of a missing, truncated or
 * inconsistent file. */
#include "assets/pack_model.h"
#include "pack_model_fixture.h"

/**
 * Loads the fixture and checks every array of the model.
 */
static void test_load(void)
{
    char root[64];
    fx_tree(root, sizeof root);
    uint8_t file[4096];
    fx_write(root, "base", "models/0007.glb", file, fx_model(file, 2));
    MoTechVfs *vfs = fx_mount(root, nullptr);
    Pack_Model model;
    CHECK(Pack_ModelLoad(vfs, 7, &model) == MOTECH_OK);
    CHECK(model.vertex_count == 3 && model.index_count == 3 && model.part_count == 1);
    CHECK(model.vertices[1].position[0] == 1.0f && model.vertices[2].position[1] == 1.0f);
    CHECK(model.vertices[2].uv[1] == 1.0f && model.vertices[0].color[3] == 1.0f);
    CHECK(model.normals != nullptr && model.normals[0][2] == 1.0f && model.normals[2][1] == 1.0f);
    CHECK(model.normals != nullptr && model.normals[1][0] == 0.0f && model.normals[1][1] == 0.0f &&
          model.normals[1][2] == 0.0f);
    CHECK(model.indices[2] == 2);
    CHECK(model.parts[0].first_index == 0 && model.parts[0].index_count == 3 && model.parts[0].bone == 0);
    CHECK(model.parts[0].flags == 0x4100);
    CHECK(model.bone_count == 1 && model.bind[0][0] == 1.0f && model.bind[0][5] == 1.0f && model.bind[0][1] == 0.0f);
    CHECK(model.vertex_bones == nullptr);
    CHECK(model.material_count == 1);
    CHECK(model.materials[0].image_count == 2 && model.materials[0].frame_ticks == 5);
    CHECK(model.materials[0].interp == PACK_INTERP_BLEND);
    CHECK(strcmp(model.materials[0].images[0], "textures/ui/skin.png") == 0);
    CHECK(strcmp(model.materials[0].images[1], "textures/ui/skin_1.png") == 0);
    CHECK(model.materials[0].wrap_u == PACK_WRAP_CLAMP && model.materials[0].wrap_v == PACK_WRAP_REPEAT);
    CHECK(model.materials[0].filter == PACK_FILTER_NEAREST && model.materials[0].alpha_mode == PACK_ALPHA_MASK);
    CHECK(model.materials[0].alpha_cutoff == 0.25f && model.materials[0].cull_mode == PACK_CULL_NONE);
    CHECK(model.materials[0].blend_mode == 3);
    CHECK(memcmp(model.materials[0].prim, (const uint8_t[4]){255, 40, 20, 178}, 4) == 0);
    CHECK(memcmp(model.materials[0].env, (const uint8_t[4]){60, 0, 0, 127}, 4) == 0);
    CHECK(model.event_count == 1 && model.events[0].clip == 1 && model.events[0].frame == 4 &&
          model.events[0].cue == 9 && model.events[0].gain == 0.5f);
    Pack_ModelFree(&model);
    CHECK(model.vertices == nullptr && model.vertex_bones == nullptr && model.normals == nullptr && model.part_count == 0);
    Pack_ModelFree(&model);
    motech_vfs_destroy(vfs);
    fx_drop(root);
}

/**
 * Loads a two-bone primitive carrying JOINTS_0 and checks per-vertex bone indices and out-of-range refusal.
 */
static void test_joints(void)
{
    static const char *const json =
        "{\"asset\":{\"version\":\"2.0\"},"
        "\"buffers\":[{\"byteLength\":184}],"
        "\"bufferViews\":[{\"buffer\":0,\"byteOffset\":0,\"byteLength\":36},"
        "{\"buffer\":0,\"byteOffset\":36,\"byteLength\":12},"
        "{\"buffer\":0,\"byteOffset\":48,\"byteLength\":6},"
        "{\"buffer\":0,\"byteOffset\":56,\"byteLength\":128}],"
        "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"},"
        "{\"bufferView\":1,\"componentType\":5121,\"count\":3,\"type\":\"VEC4\"},"
        "{\"bufferView\":2,\"componentType\":5123,\"count\":3,\"type\":\"SCALAR\"},"
        "{\"bufferView\":3,\"componentType\":5126,\"count\":2,\"type\":\"MAT4\"}],"
        "\"skins\":[{\"joints\":[0,1],\"inverseBindMatrices\":3}],"
        "\"materials\":[{\"extras\":{\"prim\":[1,2,3,4],\"env\":[5,6,7,8]}}],"
        "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"JOINTS_0\":1},\"indices\":2,"
        "\"material\":0,\"extras\":{\"bone\":0}}]}]}";
    uint8_t bin[184] = {0};
    const float vertices[9] = {0, 0, 0, 1, 0, 0, 0, 1, 0};
    const uint8_t joints[12] = {0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0};
    const uint16_t indices[3] = {0, 1, 2};
    float bind[2][16] = {0};
    for (int b = 0; b < 2; ++b)
        for (size_t i = 0; i < 4; ++i) bind[b][i * 5] = 1.0f;
    memcpy(bin, vertices, sizeof vertices);
    memcpy(bin + 36, joints, sizeof joints);
    memcpy(bin + 48, indices, sizeof indices);
    memcpy(bin + 56, bind, sizeof bind);

    char root[64];
    fx_tree(root, sizeof root);
    uint8_t file[4096];
    fx_write(root, "base", "models/0010.glb", file, fx_glb(file, json, bin, sizeof bin));
    static const char *const json_mode =
        "{\"asset\":{\"version\":\"2.0\"},"
        "\"buffers\":[{\"byteLength\":184}],"
        "\"bufferViews\":[{\"buffer\":0,\"byteOffset\":0,\"byteLength\":36},"
        "{\"buffer\":0,\"byteOffset\":36,\"byteLength\":12},"
        "{\"buffer\":0,\"byteOffset\":48,\"byteLength\":6},"
        "{\"buffer\":0,\"byteOffset\":56,\"byteLength\":128}],"
        "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"},"
        "{\"bufferView\":1,\"componentType\":5121,\"count\":3,\"type\":\"VEC4\"},"
        "{\"bufferView\":2,\"componentType\":5123,\"count\":3,\"type\":\"SCALAR\"},"
        "{\"bufferView\":3,\"componentType\":5126,\"count\":2,\"type\":\"MAT4\"}],"
        "\"skins\":[{\"joints\":[0,1],\"inverseBindMatrices\":3}],"
        "\"materials\":[{\"extras\":{\"prim\":[1,2,3,4],\"env\":[5,6,7,8]}}],"
        "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"JOINTS_0\":1},\"indices\":2,"
        "\"material\":0,\"extras\":{\"bone\":0,\"flags\":264,\"mode\":59}}]}]}";
    fx_write(root, "base", "models/0010_02.glb", file, fx_glb(file, json_mode, bin, sizeof bin));
    /* a part the game lights: with its baked light, and without it */
    static const char *const json_baked =
        "{\"asset\":{\"version\":\"2.0\"},"
        "\"buffers\":[{\"byteLength\":92}],"
        "\"bufferViews\":[{\"buffer\":0,\"byteOffset\":0,\"byteLength\":36},"
        "{\"buffer\":0,\"byteOffset\":36,\"byteLength\":6},"
        "{\"buffer\":0,\"byteOffset\":44,\"byteLength\":48}],"
        "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"},"
        "{\"bufferView\":1,\"componentType\":5123,\"count\":3,\"type\":\"SCALAR\"},"
        "{\"bufferView\":2,\"componentType\":5126,\"count\":3,\"type\":\"VEC4\"}],"
        "\"materials\":[{\"extras\":{\"prim\":[1,2,3,4],\"env\":[5,6,7,8]}}],"
        "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"_BAKED_LIGHT\":2},\"indices\":1,"
        "\"material\":0,\"extras\":{\"bone\":0,\"flags\":64}}]}]}";
    static const char *const json_bare =
        "{\"asset\":{\"version\":\"2.0\"},"
        "\"buffers\":[{\"byteLength\":92}],"
        "\"bufferViews\":[{\"buffer\":0,\"byteOffset\":0,\"byteLength\":36},"
        "{\"buffer\":0,\"byteOffset\":36,\"byteLength\":6}],"
        "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"},"
        "{\"bufferView\":1,\"componentType\":5123,\"count\":3,\"type\":\"SCALAR\"}],"
        "\"materials\":[{\"extras\":{\"prim\":[1,2,3,4],\"env\":[5,6,7,8]}}],"
        "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1,"
        "\"material\":0,\"extras\":{\"bone\":0,\"flags\":64}}]}]}";
    uint8_t lit_bin[92] = {0};
    const float light[3][4] = {{0, 0, 254, 1}, {128, -32, 0, 1}, {0, 0, 0, 0}};
    memcpy(lit_bin, vertices, sizeof vertices);
    memcpy(lit_bin + 36, indices, sizeof indices);
    memcpy(lit_bin + 44, light, sizeof light);
    fx_write(root, "base", "models/0012.glb", file, fx_glb(file, json_baked, lit_bin, sizeof lit_bin));
    fx_write(root, "base", "models/0013.glb", file, fx_glb(file, json_bare, lit_bin, sizeof lit_bin));
    bin[36 + 4] = 2; /* out-of-range bone index */
    fx_write(root, "base", "models/0011.glb", file, fx_glb(file, json, bin, sizeof bin));

    MoTechVfs *vfs = fx_mount(root, nullptr);
    Pack_Model model;
    CHECK(Pack_ModelLoad(vfs, 10, &model) == MOTECH_OK);
    CHECK(model.vertex_bones != nullptr && model.vertex_bones[0] == 0 && model.vertex_bones[1] == 1 &&
          model.vertex_bones[2] == 0 && model.parts[0].mode == 0);
    Pack_ModelFree(&model);
    CHECK(model.vertex_bones == nullptr);
    CHECK(Pack_ModelLoadVariant(vfs, 10, 2, &model) == MOTECH_OK);
    CHECK(model.parts[0].flags == 264 && model.parts[0].mode == 59);
    Pack_ModelFree(&model);
    CHECK(Pack_ModelLoadVariant(vfs, 10, 3, &model) == MOTECH_ERR_NOT_FOUND);
    CHECK(Pack_ModelLoad(vfs, 11, &model) == MOTECH_ERR_FORMAT);
    CHECK(Pack_ModelLoad(vfs, 12, &model) == MOTECH_OK);
    CHECK(model.lit_count == 2 && model.lit_slots[0] == 0 && model.lit_slots[1] == 1 &&
          model.lit_slots[2] == PACK_LIT_NONE);
    CHECK(model.baked[0][2] == 254.0f && model.baked[1][0] == 128.0f && model.baked[1][1] == -32.0f);
    Pack_ModelFree(&model);
    CHECK(model.baked == nullptr && model.lit_slots == nullptr && model.lit_count == 0);
    CHECK(Pack_ModelLoad(vfs, 13, &model) == MOTECH_ERR_FORMAT); /* a pack from before the baked light */
    motech_vfs_destroy(vfs);
    fx_drop(root);
}

/**
 * Checks the texture variations of a material: a pack from before them, a first image that is not the base color image,
 * a list or an interp mode on an untextured material, a mode with no meaning, images with no time to show and a colour
 * that is missing or no four bytes are all refused. So is a normal map with a strength or coordinates of its own, with no texture behind it or on no image.
 */
static void test_variation_refusals(void)
{
    static const char *const materials[] = {
        "{\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}},\"extras\":{\"prim\":[1,2,3,4],\"env\":[5,6,7,8],\"blend_mode\":0}}",
        "{\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}},\"extras\":{\"prim\":[1,2,3,4],\"env\":[5,6,7,8],\"frame_ticks\":1,\"variations\":[]}}",
        "{\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}},\"extras\":{\"prim\":[1,2,3,4],\"env\":[5,6,7,8],\"frame_ticks\":1,"
        "\"variations\":[\"b.png\",\"a.png\"]}}",
        "{\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}},\"extras\":{\"prim\":[1,2,3,4],\"env\":[5,6,7,8],\"frame_ticks\":0,"
        "\"variations\":[\"a.png\",\"b.png\"]}}",
        "{\"extras\":{\"prim\":[1,2,3,4],\"env\":[5,6,7,8],\"frame_ticks\":1,\"variations\":[\"a.png\"]}}",
        "{\"extras\":{\"prim\":[1,2,3,4],\"env\":[5,6,7,8],\"interp\":\"step\"}}",
        "{\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}},\"extras\":{\"prim\":[1,2,3,4],\"env\":[5,6,7,8],\"frame_ticks\":1,"
        "\"interp\":\"BLEND\",\"variations\":[\"a.png\"]}}",
        "{}", "{\"extras\":{\"prim\":[1,2,3,4]}}", "{\"extras\":{\"prim\":[1,2,3],\"env\":[5,6,7,8]}}",
        "{\"extras\":{\"prim\":[1,2,3,4],\"env\":[5,6,7,256]}}",
        "{\"extras\":{\"prim\":[1,2,3,4],\"env\":[5,6,-1,8]}}",
        "{\"extras\":{\"prim\":[1,2,3.5,4],\"env\":[5,6,7,8]}}",
        "{\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}},\"normalTexture\":{\"index\":0,\"scale\":0.5},\"extras\":{\"prim\":[1,2,3,4],\"env\":[5,6,7,8],\"frame_ticks\":0,"
        "\"variations\":[\"a.png\"]}}",
        "{\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}},\"normalTexture\":{\"index\":0,\"texCoord\":1},\"extras\":{\"prim\":[1,2,3,4],\"env\":[5,6,7,8],\"frame_ticks\":0,"
        "\"variations\":[\"a.png\"]}}",
        "{\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}},\"normalTexture\":{\"index\":7},\"extras\":{\"prim\":[1,2,3,4],\"env\":[5,6,7,8],\"frame_ticks\":0,"
        "\"variations\":[\"a.png\"]}}",
        "{\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}},\"normalTexture\":{},\"extras\":{\"prim\":[1,2,3,4],\"env\":[5,6,7,8],\"frame_ticks\":0,"
        "\"variations\":[\"a.png\"]}}",
        "{\"normalTexture\":{\"index\":0},\"extras\":{\"prim\":[1,2,3,4],\"env\":[5,6,7,8]}}",
        "{\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}},\"normalTexture\":{\"index\":0,\"scale\":1},\"extras\":{\"prim\":[1,2,3,4],\"env\":[5,6,7,8],\"frame_ticks\":0,"
        "\"variations\":[\"a.png\"]}}"};
    enum { CASES = sizeof materials / sizeof *materials };
    char root[64], path[32], json[2048];
    uint8_t file[4096], bin[44] = {0};
    const uint16_t indices[3] = {0, 1, 2};
    memcpy(bin + 36, indices, sizeof indices);
    fx_tree(root, sizeof root);
    for (int i = 0; i < CASES; ++i) {
        CHECK(snprintf(json, sizeof json,
                 "{\"asset\":{\"version\":\"2.0\"},\"buffers\":[{\"byteLength\":44}],"
                 "\"bufferViews\":[{\"buffer\":0,\"byteOffset\":0,\"byteLength\":36},"
                 "{\"buffer\":0,\"byteOffset\":36,\"byteLength\":6}],"
                 "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"},"
                 "{\"bufferView\":1,\"componentType\":5123,\"count\":3,\"type\":\"SCALAR\"}],"
                 "\"images\":[{\"uri\":\"a.png\"}],\"textures\":[{\"source\":0}],\"materials\":[%s],"
                 "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1,\"material\":0}]}]}",
                 materials[i]) > 0);
        CHECK(snprintf(path, sizeof path, "models/%04d.glb", i) > 0);
        fx_write(root, "base", path, file, fx_glb(file, json, bin, sizeof bin));
    }
    MoTechVfs *vfs = fx_mount(root, nullptr);
    Pack_Model model;
    for (uint32_t i = 0; i + 1 < CASES; ++i) CHECK(Pack_ModelLoad(vfs, i, &model) == MOTECH_ERR_FORMAT);
    CHECK(Pack_ModelLoad(vfs, CASES - 1, &model) == MOTECH_OK); /* one image needs no time */
    CHECK(model.materials[0].image_count == 1);
    CHECK(strcmp(model.materials[0].normal_image, "a.png") == 0);
    Pack_ModelFree(&model);
    motech_vfs_destroy(vfs);
    fx_drop(root);
}

/**
 * Checks that each kind of defect fails with its status and leaves the model empty.
 */
static void test_refusals(void)
{
    char root[64];
    fx_tree(root, sizeof root);
    uint8_t file[4096];
    size_t size = fx_model(file, 7);
    fx_write(root, "base", "models/0001.glb", file, size);
    size = fx_model(file, 2);
    fx_write(root, "base", "models/0002.glb", file, size / 2);
    fx_write(root, "base", "models/0003.glb", "glTF but not really a model", 27);
    size = fx_glb(file, "{\"asset\":{\"version\":\"2.0\"}}", nullptr, 0);
    fx_write(root, "base", "models/0004.glb", file, size);
    MoTechVfs *vfs = fx_mount(root, nullptr);
    Pack_Model model = {.part_count = 5};
    CHECK(Pack_ModelLoad(vfs, 1, &model) == MOTECH_ERR_FORMAT);
    CHECK(model.parts == nullptr && model.part_count == 0);
    CHECK(Pack_ModelLoad(vfs, 2, &model) == MOTECH_ERR_FORMAT);
    CHECK(Pack_ModelLoad(vfs, 3, &model) == MOTECH_ERR_FORMAT);
    CHECK(Pack_ModelLoad(vfs, 4, &model) == MOTECH_ERR_FORMAT);
    CHECK(Pack_ModelLoad(vfs, 99, &model) == MOTECH_ERR_NOT_FOUND);
    CHECK(Pack_ModelLoad(nullptr, 1, &model) == MOTECH_ERR_INVALID);
    CHECK(Pack_ModelLoad(vfs, 1, nullptr) == MOTECH_ERR_INVALID);
    motech_vfs_destroy(vfs);
    fx_drop(root);
}

/**
 * Runs the model reader tests.
 * @return 0 when every check passed.
 */
int main(void)
{
    test_load();
    test_joints();
    test_variation_refusals();
    test_refusals();
    return failures ? 1 : 0;
}
