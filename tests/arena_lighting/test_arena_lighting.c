/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The arena's coloured light, from the game's light volumes and baked colours to the vertices of a rendered pass. Four
 * walls of one part: one in a blue volume, one in a red volume, one with a baked green and no volume, one with a baked
 * colour inside the blue volume. A fifth keeps the colour its record stores. */
#include "LIGHTING/LIGHTING.H"
#include "LIGHTING/LIT_MODEL.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "assets/pack_model.h"
#include "renderer/r_lights.h"
#include "renderer/r_model.h"
#include "renderer/r_plugin.h"
#include "test_check.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

extern void Graphu64_ConvertMatrixToFixed(f32 *, PackedMatrixWords *);
extern u8 g_sceneLightDirection[];
extern s8 g_lightAnimationOffsetTable[];

enum { WALLS = 5, VERTICES = WALLS * 3, LIT = 12, TARGET = 64 };
enum { BLUE, RED, GREEN, MIXED, KEPT };
/* The first vertex of each wall. */
enum { AT_BLUE = BLUE * 3, AT_RED = RED * 3, AT_GREEN = GREEN * 3, AT_MIXED = MIXED * 3 };

static R_Vertex vertices[VERTICES];
static float normals[VERTICES][3], baked[VERTICES][3];
static uint32_t slots[VERTICES];
static uint16_t indices[VERTICES];
static Pack_ModelPart part = {.index_count = VERTICES, .flags = (unsigned)PACK_PART_CPU_LIT | 0x08u};
static R_MaterialDef material;
static Pack_Model pack = {.vertices = vertices, .normals = normals, .baked = baked, .lit_slots = slots, .lit_count = LIT,
                          .vertex_count = VERTICES, .indices = indices, .index_count = VERTICES, .parts = &part,
                          .part_count = 1, .materials = &material, .material_count = 1};
static SceneLightVolume volumes[2];
static PackedMatrixWords placement;
static union { LitModel lit; uint8_t bytes[sizeof(LitModel) + (size_t)LIT * 7]; } block;

/** Fills a box volume of one colour around a point, whose light runs along -z onto a wall that faces +z. */
static void volume_fill(SceneLightVolume *volume, float x, float red, float green, float blue)
{
    *volume = (SceneLightVolume){.falloff = 0.01f, .flagB9 = 1, .shape = 1};
    volume->direction = (CVector3){red, green, blue}; /* the colour of the light */
    volume->axis = (CVector3){0.0f, 0.0f, -1.0f};
    volume->inverse[0] = volume->inverse[5] = volume->inverse[10] = 1.0f / 40.0f;
    volume->inverse[12] = -x / 40.0f;
    volume->inverse[15] = 1.0f;
    volume->bounds.min = (CVector3){x - 40.0f, -40.0f, -40.0f};
    volume->bounds.max = (CVector3){x + 40.0f, 40.0f, 40.0f};
}

/** Builds the five walls. All face +z and stand 100 units apart, the mixed wall beside the blue one. */
static void walls_fill(void)
{
    static const float x[WALLS] = {0.0f, 100.0f, 200.0f, 10.0f, 5.0f};
    static const float corner[3][2] = {{0, 0}, {8, 0}, {0, 8}};
    float identity[16] = {0};
    identity[0] = identity[5] = identity[10] = identity[15] = 1.0f;
    Graphu64_ConvertMatrixToFixed(identity, &placement);
    for (int i = 0; i < VERTICES; ++i) {
        const int wall = i / 3;
        vertices[i] = (R_Vertex){.position = {x[wall] + corner[i % 3][0], corner[i % 3][1], 0.0f}, .color = {1, 1, 1, 1}};
        indices[i] = (uint16_t)i;
        slots[i] = wall == KEPT ? PACK_LIT_NONE : (uint32_t)i;
        normals[i][2] = wall == KEPT ? 0.0f : 1.0f;
        if (wall == GREEN)
            baked[i][1] = 180.0f;
        if (wall == MIXED) {
            baked[i][0] = 90.0f;
            baked[i][2] = -60.0f;
        }
        if (wall == KEPT) {
            vertices[i].color[0] = 0.5f;
            vertices[i].color[1] = 0.25f;
        }
    }
    volume_fill(&volumes[0], 0.0f, 0.0f, 0.0f, 200.0f);
    volume_fill(&volumes[1], 100.0f, 220.0f, 0.0f, 0.0f);
}

/** Lights the walls with the given setting. */
static LitModel *light(u32 brightness, u32 flags, s32 volume_count, s32 directional)
{
    SceneLightVolume *list[2] = {&volumes[0], &volumes[1]};
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    g_gameSettings.lightingGamma = brightness;
    g_gameSettings.flags = flags;
    memset(&block, 0xEE, sizeof block);
    block.lit.count = LIT;
    Lighting_LightModel(&pack, &placement, 0, list, volume_count, directional, &block.lit);
    return &block.lit;
}

static bool is_colour(const uint8_t colour[3], int red, int green, int blue)
{
    return abs(colour[0] - red) <= 1 && abs(colour[1] - green) <= 1 && abs(colour[2] - blue) <= 1;
}

static void check_colours(void)
{
    LitModel *lit = light(0, 0, 2, 0);
    uint8_t(*colour)[3] = LitModel_Colors(lit);
    for (int k = 0; k < 3; ++k) {
        Test_Check(is_colour(colour[AT_BLUE + k], 5, 5, 200), "a wall in a blue volume is blue");
        Test_Check(is_colour(colour[AT_RED + k], 220, 5, 5), "a wall in a red volume is red");
        Test_Check(is_colour(colour[AT_GREEN + k], 5, 180, 5), "a baked green wall no volume reaches stays green");
        Test_Check(is_colour(colour[AT_MIXED + k], 90, 5, 140), "a baked colour adds to a volume and may take from it");
    }
    Test_Check(!lit->animated, "steady volumes do not flicker");

    colour = LitModel_Colors(light(51, 0, 2, 0));
    Test_Check(is_colour(colour[AT_BLUE], 55, 55, 211), "a fifth of brightness moves a colour a fifth of the way to white");
    colour = LitModel_Colors(light(1000, 0, 2, 0));
    Test_Check(is_colour(colour[AT_RED], 255, 255, 255), "full brightness is white");
    colour = LitModel_Colors(light(0, 0x4000, 2, 0));
    Test_Check(is_colour(colour[AT_RED], 0, 0, 0), "the black setting is black");

    volumes[1].flagB8 = 1;
    colour = LitModel_Colors(light(0, 0, 2, 0));
    Test_Check(is_colour(colour[AT_RED], 5, 5, 5), "a negative volume takes light away");
    volumes[1].flagB8 = 0;

    for (int i = 0; i < 3; ++i)
        normals[AT_RED + i][2] = -1.0f;
    colour = LitModel_Colors(light(0, 0, 2, 0));
    Test_Check(is_colour(colour[AT_RED], 5, 5, 5), "a wall facing away from the light of a volume takes none");
    volumes[1].value = 0.5f;
    colour = LitModel_Colors(light(0, 0, 2, 0));
    Test_Check(is_colour(colour[AT_RED], 110, 5, 5), "the ambient share of a volume reaches it all the same");
    volumes[1].value = 0.0f;
    for (int i = 0; i < 3; ++i)
        normals[AT_RED + i][2] = 1.0f;

    /* a level with no light volume keeps the level's own light, on top of the baked colours */
    const uint8_t before[3] = {g_sceneLightDirection[0], g_sceneLightDirection[1], g_sceneLightDirection[2]};
    g_sceneLightDirection[0] = 0, g_sceneLightDirection[1] = 0, g_sceneLightDirection[2] = 0x81; /* from behind */
    colour = LitModel_Colors(light(0, 0, 0, 1));
    Test_Check(is_colour(colour[AT_RED], 56, 56, 56) && is_colour(colour[AT_GREEN], 56, 236, 56),
               "the ambient of the level's light is grey and leaves the baked green in place");
    memcpy(g_sceneLightDirection, before, sizeof before);
}

static void check_flicker(void)
{
    volumes[1].animatedLight = 1;
    volumes[1].animationSeed = 3;
    LitModel *lit = light(0, 0, 2, 0);
    Test_Check(lit->animated && LitModel_Pulse(lit)[AT_RED] == 0x40 && LitModel_Pulse(lit)[AT_BLUE] == 0,
               "only the vertices of a flickering volume pulse, by the seed of the volume");
    uint8_t(*colour)[3] = LitModel_Colors(lit);
    const uint32_t still = lit->revision;
    Lighting_AnimateModel(lit, 7);
    Test_Check(is_colour(colour[AT_RED], 220, 5, 5) && still != 0 && lit->revision == still, "an odd frame moves nothing");
    Lighting_AnimateModel(lit, 8);
    const uint32_t moved = lit->revision;
    Lighting_AnimateModel(lit, 8);
    Test_Check(moved != still && lit->revision == moved, "other colours have another revision and the same ones keep it");
    /* frame 8 and the seed 16, in the table of 64; the entries are signed */
    const int offset = (int)(float)g_lightAnimationOffsetTable[(8u + 16u) % 64u];
    const int red = 220 + offset > 255 ? 255 : 220 + offset, other = 30 + offset < 0 ? 0 : 30 + offset;
    Test_Check(is_colour(colour[AT_RED], red, other, other), "an even frame moves the colour around its resting colour");
    Test_Check(is_colour(colour[AT_BLUE], 5, 5, 200), "a steady wall keeps its colour");
    volumes[1].animatedLight = 0;
}

static uint32_t size_w, size_h;
static bool fake_size_set(uint32_t w, uint32_t h) { size_w = w, size_h = h; return true; }
static bool fake_size(uint32_t *w, uint32_t *h) { *w = size_w, *h = size_h; return true; }
static bool fake_resources(const R_Mesh *resources, size_t keep) { (void)resources, (void)keep; return true; }
static bool fake_render(const R_CommandList *commands) { return R_Validate(commands); }
static bool fake_present(void) { return true; }
static bool fake_capture(unsigned char **rgb, uint32_t *w, uint32_t *h) { (void)rgb, (void)w, (void)h; return false; }
static void fake_capture_free(unsigned char *rgb) { (void)rgb; }

/** The colours of the walls reach the vertices of the pass, and a draw that does not cover the model is refused. */
static void check_rendered(void)
{
    const R_HostSys sys = {.present = fake_present, .capture_to_memory = fake_capture, .free_capture = fake_capture_free,
                           .render_target_size = fake_size, .update_resources = fake_resources, .render = fake_render,
                           .set_render_size = fake_size_set};
    Test_Check(R_PluginBind(&sys, false) == MOTECH_OK, "the fake platform binds");
    R_ModelShutdown();
    const R_ModelHandle model = R_ModelRegister(&pack);
    Test_Check(model != R_MODEL_INVALID, "the walls register");
    float identity[1][16] = {{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}};
    Test_Check(R_ViewSet(0, identity[0], identity[0]) == MOTECH_OK, "a view is set");
    LitModel *lit = light(0, 0, 2, 0);
    R_ModelState state = {.view = {0, 0, TARGET, TARGET, 0.0f, 1.0f, true}, .prim = {255, 255, 255, 255}, .zbuffer = true};
    state.lights = (R_LightState){.enabled = true, .ambient = {0.2f, 0.2f, 0.2f}, .diffuse_color = {1, 1, 1},
                                  .diffuse_direction = {0, 0, 1}};
    state.vertex_light = (const uint8_t (*)[3])LitModel_Colors(lit);
    state.vertex_light_count = lit->count;
    Test_Check(R_FrameBegin(TARGET, TARGET) == MOTECH_OK, "a frame opens");
    Test_Check(R_ModelDraw(model, 0, (const float (*)[16])identity, 1, &state) == MOTECH_OK, "the walls draw");
    state.vertex_light_count = lit->count - 1;
    Test_Check(R_ModelDraw(model, 0, (const float (*)[16])identity, 1, &state) == MOTECH_ERR_INVALID,
               "a light that does not cover the model is refused, never padded");
    state.vertex_light_count = 0;
    Test_Check(R_ModelDraw(model, 0, (const float (*)[16])identity, 1, &state) == MOTECH_ERR_INVALID, "an empty light");
    state.vertex_light_count = lit->count + 1;
    Test_Check(R_ModelDraw(model, 0, (const float (*)[16])identity, 1, &state) == MOTECH_ERR_INVALID, "a longer light");
    R_FramePacket packet = {0};
    Test_Check(R_FrameEnd(&packet) == MOTECH_OK && packet.list.pass_count == 1, "one pass is recorded");
    const R_Mesh *mesh = &packet.list.passes[0].mesh;
    Test_Check(mesh->vertex_count == VERTICES, "no wall is lost");
    static const float want[WALLS][3] = {{5, 5, 200}, {220, 5, 5}, {5, 180, 5}, {90, 5, 140}, {127.5f, 63.75f, 255}};
    for (int i = 0; i < VERTICES; ++i) {
        const R_Vertex *v = &mesh->vertices[mesh->indices[i]];
        for (int k = 0; k < 3; ++k)
            Test_Check(fabsf(v->color[k] * 255.0f - want[i / 3][k]) <= 1.01f,
                       "the blue, red, green, mixed and kept colours reach the rendered vertices");
    }
    R_FramePacketFree(&packet);
    R_ModelRelease(model);
    R_ModelShutdown();
    R_PluginShutdown();
}

int main(void)
{
    walls_fill();
    check_colours();
    check_flicker();
    check_rendered();
    return 0;
}
