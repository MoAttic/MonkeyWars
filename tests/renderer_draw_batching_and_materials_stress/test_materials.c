/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The texture and material registry at size: deduplication, stable handles and pointers across
 * growth, refusals, clear and the texture table a build keeps. */
#include "renderer/r_draw.h"
#include "test_check.h"
#include <math.h>
#include <string.h>

enum { TEXTURES = 1500, MATERIALS = 3000 };

static R_TextureHandle numbered_texture(uint32_t number) {
    uint8_t texels[2 * 2 * 4] = {0};
    memcpy(texels, &number, sizeof number);
    return R_RegisterTexture(2, 2, texels);
}

static R_MaterialSpec numbered_material(uint32_t number) {
    R_MaterialSpec def = R_MaterialDefault(number % TEXTURES);
    const uint32_t round = number / TEXTURES;
    def.state.prim_color[0] = (float)round * 0.25f;
    return def;
}

static void test_textures(void) {
    R_RegistryClear();
    static const R_Texture *held[TEXTURES];
    for (uint32_t i = 0; i < TEXTURES; ++i) {
        Test_Check(numbered_texture(i) == i, "handles count up");
        held[i] = R_TextureFromHandle(i);
    }
    const uint64_t generation = R_RegistryGeneration();
    for (uint32_t i = 0; i < TEXTURES; ++i) {
        uint32_t number;
        Test_Check(numbered_texture(i) == i && R_TextureFromHandle(i) == held[i],
                   "a repeat returns the first handle");
        memcpy(&number, held[i]->rgba8, sizeof number);
        Test_Check(number == i, "the texels stay");
    }
    Test_Check(R_RegistryTextureCount() == TEXTURES && R_RegistryGeneration() == generation,
               "a repeat adds nothing");

    static const uint8_t two[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    const R_TextureHandle wide = R_RegisterTexture(2, 1, two), tall = R_RegisterTexture(1, 2, two);
    Test_Check(wide != tall && R_RegistryTextureCount() == TEXTURES + 2,
               "the size is part of the content");
    Test_Check(R_RegisterTexture(0, 1, two) == R_TEXTURE_NONE &&
                   R_RegisterTexture(1, 0, two) == R_TEXTURE_NONE &&
                   R_RegisterTexture(1, 1, NULL) == R_TEXTURE_NONE &&
                   !R_TextureFromHandle(R_TEXTURE_NONE),
               "a bad size or no texels registers nothing");
}

static void test_materials(void) {
    const uint64_t generation = R_RegistryGeneration();
    for (uint32_t i = 0; i < MATERIALS; ++i) {
        const R_MaterialSpec def = numbered_material(i);
        Test_Check(R_RegisterMaterial(&def) == i, "material handles count up");
    }
    for (uint32_t i = 0; i < MATERIALS; ++i) {
        const R_MaterialSpec def = numbered_material(i);
        R_MaterialSpec read;
        Test_Check(R_RegisterMaterial(&def) == i && R_MaterialFromHandle(i, &read),
                   "a repeat returns the first handle");
        Test_Check(read.texture == def.texture && R_DrawStateEqual(&read.state, &def.state),
                   "the definition stays");
    }
    Test_Check(R_RegistryMaterialCount() == MATERIALS && R_RegistryGeneration() == generation,
               "materials do not move the texture generation");

    R_MaterialSpec bad = R_MaterialDefault(R_TEXTURE_NONE);
    Test_Check(bad.state.combiner_mode == R_COMBINER_UNTEXTURED &&
                   R_RegisterMaterial(&bad) == MATERIALS,
               "an untextured material");
    bad.texture = TEXTURES + 2;
    Test_Check(R_RegisterMaterial(&bad) == R_MATERIAL_NONE, "an unknown texture is refused");
    static const float wrong[] = {NAN, INFINITY, -INFINITY, -1.0f, 2.0f};
    for (size_t i = 0; i < sizeof wrong / sizeof wrong[0]; ++i) {
        bad = R_MaterialDefault(0);
        bad.state.tint_amount = wrong[i];
        Test_Check(R_RegisterMaterial(&bad) == R_MATERIAL_NONE, "a bad tint amount is refused");
    }
    bad = R_MaterialDefault(0);
    bad.state.combine[0] = R_CI_COUNT;
    Test_Check(R_RegisterMaterial(&bad) == R_MATERIAL_NONE &&
                   R_RegisterMaterial(NULL) == R_MATERIAL_NONE,
               "a bad selector or no definition is refused");
    Test_Check(!R_MaterialFromHandle(R_MATERIAL_NONE, NULL) &&
                   R_RegistryMaterialCount() == MATERIALS + 1,
               "a refusal adds nothing");
}

static void test_table_and_clear(void) {
    static const R_Vertex triangle[3] = {{{0, 0, 0}, {1, 1, 1, 1}, {0, 0}},
                                         {{1, 0, 0}, {1, 1, 1, 1}, {1, 0}},
                                         {{0, 1, 0}, {1, 1, 1, 1}, {0, 1}}};
    static const uint32_t corners[3] = {0, 1, 2};
    R_Draw draw;
    R_DrawInit(&draw);
    draw.vertices = triangle;
    draw.vertex_count = 3;
    draw.indices = corners;
    draw.index_count = 3;
    draw.material = 0;
    const R_Draw *draws[1] = {&draw};
    R_Build build = {0};
    R_CommandList list = {0};
    const size_t count = R_RegistryTextureCount();
    Test_Check(R_BuildPasses(&list, &build, draws, 1, 8, 8, NULL, 0) && build.table_changed &&
                   build.first_new == 0 && build.table_count == count,
               "the first build makes the table");
    R_BeginKeep(&list, NULL);
    Test_Check(R_BuildPasses(&list, &build, draws, 1, 8, 8, NULL, 0) && !build.table_changed,
               "the table is kept");
    static const uint8_t fresh[4] = {200, 100, 50, 25};
    Test_Check(R_RegisterTexture(1, 1, fresh) == count, "one more texture");
    R_BeginKeep(&list, NULL);
    Test_Check(R_BuildPasses(&list, &build, draws, 1, 8, 8, NULL, 0) && build.table_changed &&
                   build.first_new == count && build.table_count == count + 1,
               "only the new texture uploads");
    const R_Mesh resources = R_BuildResources(&build);
    Test_Check(resources.texture_count == count + 1 && R_ValidateMesh(&resources),
               "the resource mesh is valid");

    const uint64_t epoch = R_RegistryEpoch();
    R_RegistryClear();
    Test_Check(R_RegistryEpoch() == epoch + 1 && R_RegistryTextureCount() == 0 &&
                   R_RegistryMaterialCount() == 0 && !R_TextureFromHandle(0) &&
                   !R_MaterialFromHandle(0, NULL),
               "a clear ends every handle");
    R_BeginKeep(&list, NULL);
    Test_Check(!R_BuildPasses(&list, &build, draws, 1, 8, 8, NULL, 0) && list.pass_count == 0,
               "a dead material is refused");
    Test_Check(numbered_texture(9) == 0, "handles start again");
    const R_MaterialSpec def = R_MaterialDefault(0);
    Test_Check(R_RegisterMaterial(&def) == 0, "materials start again");
    Test_Check(R_BuildPasses(&list, &build, draws, 1, 8, 8, NULL, 0) && build.first_new == 0 &&
                   build.table_count == 1,
               "a new epoch uploads the whole table");
    R_Free(&list);
    R_BuildRelease(&build);
}

int main(void) {
    test_textures();
    test_materials();
    test_table_and_clear();
    R_RegistryClear();
    return 0;
}
