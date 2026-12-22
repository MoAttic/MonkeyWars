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
    uint8_t file[2048];
    fx_write(root, "base", "models/0007.glb", file, fx_model(file, 2));
    MoTechVfs *vfs = fx_mount(root, nullptr);
    Pack_Model model;
    CHECK(Pack_ModelLoad(vfs, 7, &model) == MOTECH_OK);
    CHECK(model.vertex_count == 3 && model.index_count == 3 && model.part_count == 1);
    CHECK(model.vertices[1].position[0] == 1.0f && model.vertices[2].position[1] == 1.0f);
    CHECK(model.vertices[2].uv[1] == 1.0f && model.vertices[0].color[3] == 1.0f);
    CHECK(model.indices[2] == 2);
    CHECK(model.parts[0].first_index == 0 && model.parts[0].index_count == 3 && model.parts[0].bone == 0);
    CHECK(model.parts[0].flags == 0x4100);
    CHECK(model.bone_count == 1 && model.bind[0][0] == 1.0f && model.bind[0][5] == 1.0f && model.bind[0][1] == 0.0f);
    CHECK(model.material_count == 1);
    CHECK(strcmp(model.materials[0].image_path, "images/ui/skin.png") == 0);
    CHECK(model.materials[0].wrap_u == PACK_WRAP_CLAMP && model.materials[0].wrap_v == PACK_WRAP_REPEAT);
    CHECK(model.materials[0].filter == PACK_FILTER_NEAREST && model.materials[0].alpha_mode == PACK_ALPHA_MASK);
    CHECK(model.materials[0].alpha_cutoff == 0.25f && model.materials[0].cull_mode == PACK_CULL_NONE);
    CHECK(model.materials[0].blend_mode == 3);
    CHECK(model.event_count == 1 && model.events[0].clip == 1 && model.events[0].frame == 4 &&
          model.events[0].cue == 9 && model.events[0].gain == 0.5f);
    Pack_ModelFree(&model);
    CHECK(model.vertices == nullptr && model.part_count == 0);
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
    uint8_t file[2048];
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
    test_refusals();
    return failures ? 1 : 0;
}
