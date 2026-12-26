/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The GLB model reader: a many part model read field by field, one hostile edit per refusal, every
 * truncation and byte corruption of the file and every failed allocation, each leaving an empty
 * model and no live block. */
#include <stdio.h>
#include <string.h>

#include "assets/pack_model.h"
#include "fixtures.h"
#include "support.h"
#include "../test_text.h"

/* Whether the last load reached its failed allocation, and the digest of what it parsed. */
static bool injected;
static uint64_t parsed;

/* Loads the bytes as m.glb. A refusal must leave the model empty, and no load may keep a block
 * after the free. */
static int load(const uint8_t *bytes, size_t size, size_t fail_at) {
    const MemFile files[] = {{"m.glb", bytes, size}};
    MemVfs vfs = {MEM_VFS_MAGIC, files, 1, nullptr};
    const long before = Heap_Live();
    Pack_Model model;
    memset(&model, 0x5A, sizeof model);
    Heap_FailAt(fail_at);
    const int status = Pack_ModelLoadPath(Mem_Handle(&vfs), "m.glb", &model);
    injected = Heap_Failed();
    Heap_FailAt(0);
    static const Pack_Model empty;
    parsed = Fx_ModelDigest(DIGEST_SEED, &model);
    if (status != MOTECH_OK)
        CHECK(parsed == Fx_ModelDigest(DIGEST_SEED, &empty));
    Pack_ModelFree(&model);
    CHECK(Heap_Live() == before);
    return status;
}

static void test_valid(void) {
    uint8_t file[FX_GLB_CAP];
    const size_t size = Fx_Model(file);
    const MemFile files[] = {{"models/0007.glb", file, size}, {"models/0007_03.glb", file, size}};
    MemVfs vfs = {MEM_VFS_MAGIC, files, 2, nullptr};
    Pack_Model m;
    CHECK(Pack_ModelLoad(Mem_Handle(&vfs), 7, &m) == MOTECH_OK);
    CHECK(m.vertex_count == 12 && m.index_count == 12 && m.part_count == 3 &&
          m.material_count == 2);
    CHECK(m.bone_count == 2 && m.event_count == 2 && m.lit_count == 2);
    if (m.vertex_count == 12 && m.part_count == 3 && m.material_count == 2 && m.bone_count == 2) {
        static const uint16_t indices[12] = {0, 1, 2, 2, 1, 3, 4, 5, 6, 9, 10, 11};
        static const uint16_t bones[12] = {0, 0, 0, 0, 0, 1, 1, 0, 1, 1, 1, 1};
        CHECK(memcmp(m.indices, indices, sizeof indices) == 0);
        CHECK(m.vertex_bones && memcmp(m.vertex_bones, bones, sizeof bones) == 0);
        CHECK(m.parts[1].first_index == 6 && m.parts[1].index_count == 3 &&
              m.parts[1].material == 1);
        CHECK(m.parts[1].bone == 1 && m.parts[1].flags == 64 && m.parts[1].mode == 2);
        CHECK(m.parts[2].first_index == 9 && m.parts[2].material == 0 && m.parts[2].flags == 0);
        CHECK(m.lit_slots[4] == 0 && m.lit_slots[5] == PACK_LIT_NONE && m.lit_slots[6] == 1);
        CHECK(m.lit_slots[7] == PACK_LIT_NONE); /* baked but drawn by no index */
        CHECK(m.vertices[7].color[0] == 0.2f && m.vertices[7].color[3] == 0.8f &&
              m.vertices[0].color[1] == 1.0f);
        CHECK(m.vertices[9].uv[0] == 21845.0f / 65535.0f && m.vertices[9].uv[1] == 1.0f);
        CHECK(m.vertices[4].uv[0] == 0.0f && m.normals[4][2] == 0.0f && m.normals[2][1] == 1.0f);
        CHECK(m.baked[7][0] == -255.0f && m.baked[0][0] == 0.0f);
        CHECK(m.bind[1][12] == 2.5f);
        const R_MaterialDef *a = &m.materials[0], *c = &m.materials[1];
        CHECK(a->image_count == 2 && strcmp(a->images[1], "textures/fx/b.png") == 0 &&
              a->frame_ticks == 5);
        CHECK(a->wrap_u == PACK_WRAP_CLAMP && a->wrap_v == PACK_WRAP_MIRROR &&
              a->filter == PACK_FILTER_NEAREST);
        CHECK(a->alpha_mode == PACK_ALPHA_MASK && a->alpha_cutoff == 0.25f &&
              a->cull_mode == PACK_CULL_NONE);
        CHECK(a->blend_mode == 3 && a->prim[3] == 178 && a->env[0] == 60);
        CHECK(c->wrap_u == PACK_WRAP_REPEAT && c->filter == PACK_FILTER_LINEAR &&
              c->cull_mode == PACK_CULL_BACK);
        CHECK(c->alpha_mode == PACK_ALPHA_BLEND && c->alpha_cutoff == 0.5f && c->blend_mode == 0);
        CHECK(m.events[1].clip == 2 && m.events[1].cue == 3 && m.events[1].gain == 1.0f);
    }
    Pack_ModelFree(&m);
    Pack_ModelFree(&m);
    Pack_ModelFree(nullptr);

    CHECK(Pack_ModelLoadVariant(Mem_Handle(&vfs), 7, 3, &m) == MOTECH_OK && m.part_count == 3);
    Pack_ModelFree(&m);
    CHECK(Pack_ModelLoadVariant(Mem_Handle(&vfs), 7, 4, &m) == MOTECH_ERR_NOT_FOUND);
    CHECK(Pack_ModelLoad(Mem_Handle(&vfs), UINT32_MAX, &m) == MOTECH_ERR_NOT_FOUND && !m.vertices);
    CHECK(Pack_ModelLoadVariant(Mem_Handle(&vfs), UINT32_MAX, UINT32_MAX, &m) ==
          MOTECH_ERR_NOT_FOUND);
    CHECK(Pack_ModelLoad(nullptr, 7, &m) == MOTECH_ERR_INVALID);
    CHECK(Pack_ModelLoadPath(Mem_Handle(&vfs), nullptr, &m) == MOTECH_ERR_INVALID);
    CHECK(Pack_ModelLoad(Mem_Handle(&vfs), 7, nullptr) == MOTECH_ERR_INVALID);
}

typedef struct {
    const char *needle;
    const char *replacement;
} Edit;

static void test_hostile_edits(void) {
    static const Edit refused[] = {
        /* missing and mistyped members */
        {"\"meshes\"", "\"other\""},
        {"\"primitives\"", "\"other\""},
        {"\"accessors\"", "\"other\""},
        {"\"bufferViews\"", "\"other\""},
        {"\"materials\"", "\"other\""},
        {"\"textures\":", "\"other\":"},
        {"\"images\"", "\"other\""},
        {"\"samplers\"", "\"other\""},
        {"\"POSITION\"", "\"other\""},
        {"\"indices\":2", "\"other\":2"},
        {"\"material\":0", "\"other\":0"},
        {"\"prim\"", "\"other\""},
        {"\"env\"", "\"other\""},
        {"\"frame_ticks\":5", "\"other\":5"},
        {"\"variations\"", "\"other\""},
        {"\"bone\":0", "\"other\":0"},
        {"\"gain\":0.5", "\"gain\":\"loud\""},
        {"\"clip\":1", "\"clip\":-1"},
        {"\"events\":[", "\"events\":7,\"other\":["},
        /* counts and indices out of range */
        {"\"indices\":2", "\"indices\":11"},
        {"\"indices\":2", "\"indices\":4294967295"},
        {"\"indices\":2", "\"indices\":4294967296"},
        {"\"material\":0", "\"material\":2"},
        {"\"material\":0", "\"material\":-1"},
        {"\"POSITION\":0", "\"POSITION\":99"},
        {"\"NORMAL\":7", "\"NORMAL\":0.5"},
        {"\"bone\":0", "\"bone\":2"},
        {"\"inverseBindMatrices\":6", "\"inverseBindMatrices\":0"},
        {"\"joints\":[0,1]", "\"joints\":[0]"},
        {"\"joints\":[0,1]", "\"joints\":[]"},
        {"\"index\":0", "\"index\":2"},
        {"\"source\":0", "\"source\":2"},
        {"\"sampler\":0", "\"sampler\":1"},
        {"\"bufferView\":0", "\"bufferView\":11"},
        {"\"count\":6", "\"count\":7"},
        {"\"count\":6", "\"count\":0"},
        {"\"count\":6", "\"count\":4294967295"},
        {"\"count\":4,\"type\":\"VEC3\"", "\"count\":0,\"type\":\"VEC3\""},
        {"\"count\":4,\"type\":\"VEC3\"", "\"count\":5,\"type\":\"VEC3\""},
        {"\"count\":4,\"type\":\"VEC2\"", "\"count\":3,\"type\":\"VEC2\""},
        {"\"byteStride\":8", "\"byteStride\":2"},
        {"\"byteStride\":8", "\"byteStride\":4294967295"},
        {"\"byteLength\":48", "\"byteLength\":413"},
        {"\"byteOffset\":0,", "\"byteOffset\":4294967295,"},
        {"\"buffer\":0", "\"buffer\":1"},
        /* wrong component types, shapes and enums */
        {"\"componentType\":5126", "\"componentType\":5124"},
        {"\"componentType\":5126", "\"componentType\":5121"},
        {"\"componentType\":5123", "\"componentType\":5122"},
        {"\"type\":\"VEC3\"", "\"type\":\"MAT3\""},
        {"\"type\":\"VEC3\"", "\"type\":3"},
        {"\"normalized\":true", "\"normalized\":false"},
        {"\"mode\":4", "\"mode\":1"},
        {"\"flags\":64", "\"flags\":-64"},
        {"\"mode\":2", "\"mode\":\"two\""},
        {",\"_BAKED_LIGHT\":5", ""},
        {"\"_BAKED_LIGHT\":5", "\"_BAKED_LIGHT\":0"},
        {"\"JOINTS_0\":4", "\"JOINTS_0\":1"},
        {"\"wrapS\":33071", "\"wrapS\":1"},
        {"\"magFilter\":9728", "\"magFilter\":9984"},
        {"\"MASK\"", "\"mask\""},
        {"\"alphaCutoff\":0.25", "\"alphaCutoff\":null"},
        {"\"blend_mode\":3", "\"blend_mode\":1.5"},
        {"[255,40,20,178]", "[256,40,20,178]"},
        {"[255,40,20,178]", "[255,40,20]"},
        {"[255,40,20,178]", "[255,40,20,-1]"},
        {"[255,40,20,178]", "[255,40,20,0.5]"},
        {"\"frame_ticks\":5", "\"frame_ticks\":0"},
        {"\"textures/fx/a.png\",\"textures/fx/b.png\"",
         "\"textures/fx/b.png\",\"textures/fx/a.png\""},
        {"\"textures/fx/b.png\"", "\"../b.png\""},
        {"\"textures/fx/b.png\"", "7"},
    };
    uint8_t file[FX_GLB_CAP];
    for (size_t i = 0; i < sizeof refused / sizeof *refused; ++i) {
        const size_t size = Fx_ModelWith(file, refused[i].needle, refused[i].replacement);
        const int status = load(file, size, 0);
        if (status != MOTECH_ERR_FORMAT)
            (void)fprintf(stderr, "edit %zu (%s): status %d\n", i, refused[i].replacement, status);
        CHECK(status == MOTECH_ERR_FORMAT);
    }
    /* Absent optional members take their glTF defaults. */
    static const Edit accepted[] = {
        {"\"skins\":", "\"other\":"},    {"\"extras\":{\"events\"", "\"extras\":{\"other\""},
        {"\"alphaMode\":\"MASK\",", ""}, {",\"NORMAL\":7", ""},
        {"\"sampler\":0,", ""},
    };
    /* Without a skin a part may not name joints or a bone other than 0. */
    CHECK(load(file, Fx_ModelWith(file, accepted[0].needle, accepted[0].replacement), 0) ==
          MOTECH_ERR_FORMAT);
    for (size_t i = 1; i < sizeof accepted / sizeof *accepted; ++i)
        CHECK(load(file, Fx_ModelWith(file, accepted[i].needle, accepted[i].replacement), 0) ==
              MOTECH_OK);

    /* A name one byte too long for a material image path. */
    char path[PACK_IMAGE_PATH_BYTES + 4];
    Test_Text(path, sizeof path, "\"textures/%0*d\"", PACK_IMAGE_PATH_BYTES - 9, 0);
    CHECK(load(file, Fx_ModelWith(file, "\"textures/fx/b.png\"", path), 0) == MOTECH_ERR_FORMAT);
    Test_Text(path, sizeof path, "\"textures/%0*d\"", PACK_IMAGE_PATH_BYTES - 10, 0);
    CHECK(load(file, Fx_ModelWith(file, "\"textures/fx/b.png\"", path), 0) == MOTECH_OK);

    /* An index value past its part's vertices, in each index width. */
    static const size_t index_bytes[] = {80, 364, 368};
    for (size_t i = 0; i < 3; ++i) {
        uint8_t bin[FX_BIN_BYTES];
        Fx_ModelBin(bin);
        bin[index_bytes[i]] = 4;
        CHECK(load(file, Fx_Glb(file, FX_MODEL_JSON, bin, sizeof bin), 0) == MOTECH_ERR_FORMAT);
    }
    /* A joint past the skin. */
    uint8_t bin[FX_BIN_BYTES];
    Fx_ModelBin(bin);
    bin[108] = 2;
    CHECK(load(file, Fx_Glb(file, FX_MODEL_JSON, bin, sizeof bin), 0) == MOTECH_ERR_FORMAT);
}

static void test_corruption(void) {
    uint8_t file[FX_GLB_CAP];
    const size_t size = Fx_Model(file);
    CHECK(load(file, size, 0) == MOTECH_OK);
    for (size_t n = 0; n < size; ++n)
        CHECK(load(file, n, 0) == MOTECH_ERR_FORMAT);
    /* The container header byte by byte, then every third byte of the rest to stay quick. */
    for (size_t i = 0; i < size; i += i < 24u ? 1u : 3u) {
        file[i] ^= 0xFFu;
        const int status = load(file, size, 0);
        CHECK(status == MOTECH_OK || status == MOTECH_ERR_FORMAT);
        file[i] ^= 0xFFu;
    }
}

/* Every allocation of a load fails in turn. The JSON reader cannot tell a full heap from bad text,
 * so a failure inside it reads as a format error. A load may still succeed, where the JSON reader
 * can do without the block, and must then have parsed all of the model. */
static void test_allocation_failures(void) {
    uint8_t file[FX_GLB_CAP];
    const size_t size = Fx_Model(file);
    CHECK(load(file, size, 0) == MOTECH_OK);
    const uint64_t whole = parsed;
    size_t nth = 1, out_of_memory = 0;
    for (; nth < 4096; ++nth) {
        const int status = load(file, size, nth);
        if (!injected)
            break;
        CHECK(status == MOTECH_OK || status == MOTECH_ERR_NOMEM || status == MOTECH_ERR_FORMAT);
        if (status == MOTECH_OK)
            CHECK(parsed == whole);
        if (status == MOTECH_ERR_NOMEM)
            out_of_memory++;
    }
    CHECK(nth > 20 && nth < 4096 && out_of_memory > 10);
}

int main(void) {
    test_valid();
    Stderr_Mute(true);
    test_hostile_edits();
    test_corruption();
    test_allocation_failures();
    Stderr_Mute(false);
    return Check_Result();
}
