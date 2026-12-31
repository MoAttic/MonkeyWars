/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Material and batch dedup: every single field makes its own key, repeated draws collapse, signed
 * zero and tiny values, submission order, and a frame reset. */
#include "renderer/r_draw.h"
#include "test_check.h"
#include <math.h>
#include <string.h>

enum { FIELDS = 25, REPEATS = 600 };

static void mutate(R_MaterialSpec *def, int field, R_TextureHandle texture) {
    R_DrawState *s = &def->state;
    switch (field) {
    case 0:
        def->texture = texture;
        break;
    case 1:
        s->depth_test = false;
        break;
    case 2:
        s->depth_write = false;
        break;
    case 3:
        s->cull_mode = R_CULL_BACK;
        break;
    case 4:
        s->blend_mode = R_BLEND_SCREEN;
        break;
    case 5:
        s->alpha_compare = R_ALPHA_COMPARE_DITHER;
        break;
    case 6:
        s->alpha_cutoff = 1e-45f;
        break;
    case 7:
        s->combiner_mode = R_COMBINER_GLYPH;
        break;
    case 8:
        s->glyph_shadow_strength = 1e-45f;
        break;
    case 9:
        s->sampler.wrap_u = R_WRAP_MIRROR;
        break;
    case 10:
        s->sampler.wrap_v = R_WRAP_MIRROR;
        break;
    case 11:
        s->sampler.filter = R_FILTER_LINEAR;
        break;
    case 12:
        s->tile_shift_s = 15;
        break;
    case 13:
        s->tile_shift_t = 15;
        break;
    case 14:
        s->two_cycle = true;
        break;
    case 15:
        s->prim_color[0] = 1e-45f;
        break;
    case 16:
        s->prim_color[3] = 1.0f;
        break;
    case 17:
        s->env_color[0] = 1e-45f;
        break;
    case 18:
        s->env_color[3] = 1.0f;
        break;
    case 19:
        s->combine[0] = R_CI_ONE;
        break;
    case 20:
        s->combine[R_COMBINE_SLOTS - 1] = R_CI_ONE;
        break;
    case 21:
        s->tint_color[0] = 1e-45f;
        break;
    case 22:
        s->tint_color[2] = 1.0f;
        break;
    case 23:
        s->soft = 1e-45f;
        break;
    default:
        s->tint_amount = 1e-45f;
        break;
    }
}

static void test_every_field_is_in_the_key(void) {
    R_RegistryClear();
    static const uint8_t texel[4] = {1, 2, 3, 4};
    const R_TextureHandle texture = R_RegisterTexture(1, 1, texel);
    const R_MaterialSpec base = R_MaterialDefault(R_TEXTURE_NONE);
    const R_MaterialHandle first = R_RegisterMaterial(&base);
    for (int field = 0; field < FIELDS; ++field) {
        R_MaterialSpec def = base;
        mutate(&def, field, texture);
        const R_MaterialHandle handle = R_RegisterMaterial(&def);
        Test_Check(handle == (R_MaterialHandle)field + 1u, "each field makes a new material");
        Test_Check(field == 0 || !R_DrawStateEqual(&base.state, &def.state),
                   "each field breaks equality");
        Test_Check(R_RegisterMaterial(&def) == handle && R_RegisterMaterial(&base) == first,
                   "asking again answers the same handle");
    }
    Test_Check(R_RegistryMaterialCount() == FIELDS + 1, "no duplicate material");

    /* Padding never takes part: two poisoned specs with equal fields are one material. */
    R_MaterialSpec a, b;
    memset(&a, 0xA5, sizeof a);
    memset(&b, 0x5A, sizeof b);
    a.texture = b.texture = base.texture;
    R_MaterialSpec *both[2] = {&a, &b};
    for (int i = 0; i < 2; ++i) {
        R_DrawState *s = &both[i]->state;
        const R_DrawState *from = &base.state;
        s->depth_test = from->depth_test;
        s->depth_write = from->depth_write;
        s->cull_mode = from->cull_mode;
        s->blend_mode = from->blend_mode;
        s->alpha_compare = from->alpha_compare;
        s->alpha_cutoff = from->alpha_cutoff;
        s->combiner_mode = from->combiner_mode;
        s->glyph_shadow_strength = from->glyph_shadow_strength;
        s->sampler = from->sampler;
        s->tile_shift_s = from->tile_shift_s;
        s->tile_shift_t = from->tile_shift_t;
        memcpy(s->prim_color, from->prim_color, sizeof s->prim_color);
        memcpy(s->env_color, from->env_color, sizeof s->env_color);
        memcpy(s->combine, from->combine, sizeof s->combine);
        s->two_cycle = from->two_cycle;
        memcpy(s->tint_color, from->tint_color, sizeof s->tint_color);
        s->tint_amount = from->tint_amount;
        s->soft = from->soft;
    }
    Test_Check(R_RegisterMaterial(&a) == first && R_RegisterMaterial(&b) == first,
               "padding bytes are not part of the key");
    R_RegistryClear();
}

/* Signed zero compares equal in the scalar fields. The registry hashes the bits, so it may keep
 * either one or two materials for the pair. Whichever it keeps, each answer is stable and equal to
 * what was asked for. */
static void test_signed_zero(void) {
    for (int field = 0; field < 3; ++field) {
        R_RegistryClear();
        R_MaterialSpec plus = R_MaterialDefault(R_TEXTURE_NONE);
        R_MaterialSpec minus = plus;
        float *value = field == 0   ? &minus.state.alpha_cutoff
                       : field == 1 ? &minus.state.tint_amount
                                    : &minus.state.glyph_shadow_strength;
        *value = -0.0f;
        Test_Check(R_DrawStateEqual(&plus.state, &minus.state), "signed zero draws alike");
        const R_MaterialHandle a = R_RegisterMaterial(&plus), b = R_RegisterMaterial(&minus);
        R_MaterialSpec got_a, got_b;
        Test_Check(R_MaterialFromHandle(a, &got_a) && R_MaterialFromHandle(b, &got_b) &&
                       R_DrawStateEqual(&got_a.state, &plus.state) &&
                       R_DrawStateEqual(&got_b.state, &minus.state),
                   "both handles hold the state asked for");
        Test_Check(R_RegisterMaterial(&plus) == a && R_RegisterMaterial(&minus) == b,
                   "both answers are stable");
        printf("signed zero scalar %d: %zu material(s) for two equal states\n", field,
               R_RegistryMaterialCount());
    }
    R_RegistryClear();
}

static void test_repeated_and_degenerate_draws(void) {
    R_RegistryClear();
    R_MaterialSpec def = R_MaterialDefault(R_TEXTURE_NONE);
    def.state.depth_test = def.state.depth_write = false;
    const R_MaterialHandle first = R_RegisterMaterial(&def);
    def.state.blend_mode = R_BLEND_ADDITIVE;
    const R_MaterialHandle second = R_RegisterMaterial(&def);
    const R_DrawQuad quads[] = {
        {.width = 8, .height = 8, .color = {1, 1, 1, 1}},
        {.x = -0.0f, .y = -0.0f, .width = 0.0f, .height = 0.0f},
        {.x = 1e-45f, .width = 1e-38f, .height = -0.0f, .color = {-0.0f, 1e-45f, 0, 1}},
    };
    R_Draw *a = R_DrawFromQuads(quads, 3, first, 320.0f, 240.0f, NULL);
    R_Draw *b = R_DrawFromQuads(quads, 1, second, 320.0f, 240.0f, NULL);
    Test_Check(a && b, "tiny, zero and negative zero quads are valid draws");
    Test_Check(!R_DrawFromQuads(quads, 0, first, 320.0f, 240.0f, NULL) &&
                   !R_DrawFromQuads(quads, 1, first, 0.0f, 240.0f, NULL) &&
                   !R_DrawFromQuads(quads, 1, first, 320.0f, -0.0f, NULL) &&
                   !R_DrawFromQuads(quads, 1, first, NAN, 240.0f, NULL) &&
                   !R_DrawFromQuads(quads, 1, R_MATERIAL_NONE, 320.0f, 240.0f, NULL) &&
                   !R_DrawFromQuads(NULL, 1, first, 320.0f, 240.0f, NULL),
               "no quads, no design surface or no material is refused");
    Test_Check(R_DrawQuadsBytes(0) == 0 && R_DrawQuadsBytes(SIZE_MAX) == 0,
               "an unbuildable count has no size");

    static const R_Draw *draws[REPEATS];
    R_CommandList list = {0};
    R_Build build = {0};
    const float clear[4] = {0, 0, 0, 1};
    const R_Vertex *kept = NULL;
    for (int frame = 0; frame < 4; ++frame) {
        for (int i = 0; i < REPEATS; ++i)
            draws[i] = a;
        R_BeginKeep(&list, clear);
        Test_Check(
            R_BuildPasses(&list, &build, draws, REPEATS, 640, 480, clear, R_TEXFILTER_HARDWARE) &&
                R_Validate(&list),
            "repeated draws build");
        Test_Check(list.pass_count == 1 && list.passes[0].mesh.batch_count == 1 &&
                       list.passes[0].mesh.vertex_count == (size_t)REPEATS * 12 &&
                       list.passes[0].mesh.index_count == (size_t)REPEATS * 18,
                   "identical draws are one pass and one batch with nothing dropped");
        if (frame == 1)
            kept = list.passes[0].mesh.vertices;
        if (frame > 1)
            Test_Check(list.passes[0].mesh.vertices == kept,
                       "a reset frame reuses its joined arrays");
    }
    /* Draws are never sorted by state: A B A stays three batches. */
    const R_Draw *mixed[4] = {a, b, b, a};
    R_BeginKeep(&list, clear);
    Test_Check(R_BuildPasses(&list, &build, mixed, 4, 640, 480, clear, R_TEXFILTER_HARDWARE),
               "mixed draws build");
    Test_Check(list.pass_count == 1 && list.passes[0].mesh.batch_count == 3 &&
                   list.passes[0].draw_states[0].blend_mode == R_BLEND_NONE &&
                   list.passes[0].draw_states[1].blend_mode == R_BLEND_ADDITIVE &&
                   list.passes[0].draw_states[2].blend_mode == R_BLEND_NONE &&
                   list.passes[0].mesh.batches[1].index_count == 12,
               "submission order is kept and neighbours join");
    R_BeginKeep(&list, clear);
    R_RenderStats stats;
    R_ComputeStats(&list, &stats);
    Test_Check(list.pass_count == 0 && stats.pass_count == 0 && stats.batch_count == 0,
               "a reset list is empty");
    Test_Check(R_RegistryMaterialCount() == 2, "building registers nothing");
    R_Free(&list);
    R_BuildRelease(&build);
    R_DrawFree(a);
    R_DrawFree(b);
    R_RegistryClear();
}

/* A projection that differs only in the sign of a zero draws alike, so the passes join. */
static void test_signed_zero_pass_join(void) {
    static const R_Vertex triangle[3] = {{{0, 0, 0}, {1, 1, 1, 1}, {0, 0}},
                                         {{1, 0, 0}, {1, 1, 1, 1}, {1, 0}},
                                         {{0, 1, 0}, {1, 1, 1, 1}, {0, 1}}};
    static const uint32_t corners[3] = {0, 1, 2};
    static const R_Material flat = {.texture_index = R_TEXTURE_NONE};
    static const R_Batch whole = {.index_count = 3};
    R_Pass pass;
    R_PassInit(&pass);
    pass.has_mesh = true;
    pass.mesh = (R_Mesh){.vertices = triangle,
                         .vertex_count = 3,
                         .indices = corners,
                         .index_count = 3,
                         .materials = &flat,
                         .material_count = 1,
                         .batches = &whole,
                         .batch_count = 1};
    R_Pass minus = pass;
    minus.projection.matrix[12] = -0.0f;
    R_CommandList list = {0};
    Test_Check(R_SubmitPass(&list, &pass) && R_SubmitPass(&list, &minus) && list.pass_count == 1 &&
                   list.passes[0].mesh.batch_count == 1 &&
                   list.passes[0].mesh.batches[0].index_count == 6,
               "signed zero does not split a pass");
    R_Free(&list);
}

int main(void) {
    test_every_field_is_in_the_key();
    test_signed_zero();
    test_repeated_and_degenerate_draws();
    test_signed_zero_pass_join();
    return 0;
}
