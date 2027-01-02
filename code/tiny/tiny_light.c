/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "tiny/tiny_light.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "motech/scene.h"
#include "motech/shadow.h"
#include "motech/status.h"
#include "renderer/r_lights.h"
#include "renderer/r_normals.h"

/** The lights of a frame: one sun, the lamps that the bake holds, the rest of the light, and the
 * shots. */
enum { LAMPS = 8, SHOTS = 2, SUN = 0, LAMP = 1, REST = LAMP + LAMPS, SHOT = REST + 1 };
enum { LIGHTS = SHOT + SHOTS };
/** The materials of the arena at most, one for each still mesh. */
enum { MAPPED = 4 };
/** The sides of the images and the bytes of a texel. */
enum { BUMP_SIDE = 64, BAKE_SIDE = 256, TEXEL_BYTES = 4 };

static constexpr float FULL_TURN = 6.2831853f;
/** How much room a fighter takes. */
static constexpr float BODY_RADIUS = 110.0f;

struct TinyLight {
    R_TextureHandle bumps, bake, seen;
    MoTechLightRow rows[LIGHTS];
    MoTechShadowPlan plan;
    MoTechShadowCaster casters[MOTECH_SHADOW_MAX_TILES];
    R_BodyLight around;
    R_Material mapped[MAPPED]; /* those of the arena with a normal map */
    R_LightSet set;
};

/** Writes the texel of an image at a place from 0 to 1. */
typedef void (*Painter)(float across, float down, uint8_t out[TEXEL_BYTES]);

/** A share from 0 to 1 as a byte. */
static uint8_t byte_of(float share) {
    return (uint8_t)(fminf(fmaxf(share, 0.0f), 1.0f) * (float)UINT8_MAX);
}

/** The normals of round stones. */
static void paint_bumps(float across, float down, uint8_t out[TEXEL_BYTES]) {
    const float lean[2] = {0.45f * sinf(across * 4.0f * FULL_TURN),
                           0.45f * sinf(down * 4.0f * FULL_TURN)};
    const float up = sqrtf(1.0f - lean[0] * lean[0] - lean[1] * lean[1]);
    const float normal[3] = {lean[0], lean[1], up};
    for (size_t c = 0; c < 3u; c++)
        out[c] = (uint8_t)(128.0f + 127.0f * normal[c]);
    out[3] = UINT8_MAX;
}

/** The pools of light under the lamps. */
static void paint_bake(float across, float down, uint8_t out[TEXEL_BYTES]) {
    const float pool =
        0.5f + 0.5f * sinf(across * 6.0f * FULL_TURN) * cosf(down * 5.0f * FULL_TURN);
    out[0] = byte_of(0.35f + 0.50f * pool);
    out[1] = byte_of(0.35f + 0.42f * pool);
    out[2] = byte_of(0.40f + 0.30f * pool);
    out[3] = UINT8_MAX;
}

/** The share of the sun that the walls let through. */
static void paint_seen(float across, float down, uint8_t out[TEXEL_BYTES]) {
    const float open = 0.5f + sinf(across * 3.0f * FULL_TURN + down * FULL_TURN);
    for (size_t c = 0; c < TEXEL_BYTES; c++)
        out[c] = byte_of(open);
}

/** Paints an image and registers it. */
static R_TextureHandle make_image(uint32_t side, Painter paint) {
    uint8_t *texels = malloc((size_t)side * side * TEXEL_BYTES);
    if (texels == nullptr)
        return R_TEXTURE_NONE;
    for (uint32_t y = 0; y < side; y++)
        for (uint32_t x = 0; x < side; x++)
            paint(((float)x + 0.5f) / (float)side, ((float)y + 0.5f) / (float)side,
                  &texels[((size_t)y * side + x) * TEXEL_BYTES]);
    const R_TextureHandle made = R_RegisterTexture(side, side, texels);
    free(texels);
    return made;
}

TinyLight *Tiny_LightCreate(void) {
    TinyLight *light = calloc(1, sizeof *light);
    if (light == nullptr)
        return nullptr;
    light->bumps = make_image(BUMP_SIDE, paint_bumps);
    light->bake = make_image(BAKE_SIDE, paint_bake);
    light->seen = make_image(BAKE_SIDE, paint_seen);
    const bool held = light->bumps != R_TEXTURE_NONE && light->bake != R_TEXTURE_NONE;
    if (!held || light->seen == R_TEXTURE_NONE) {
        free(light);
        return nullptr;
    }
    light->around.level = 1.0f;
    for (size_t i = 0; i < 6u; i++)
        for (size_t c = 0; c < 3u; c++)
            light->around.air[i][c] = 0.16f + 0.02f * (float)((i + c) % 4u);
    for (size_t i = 0; i < LIGHTS; i++)
        light->around.share[i] = 0.8f;
    return light;
}

void Tiny_LightDestroy(TinyLight *light) {
    free(light);
}

/** A lamp at a place. */
static MoTechLight lamp_at(MoTechVec3 place, float intensity, float range, uint32_t flags) {
    return (MoTechLight){.type = MOTECH_LIGHT_POINT,
                         .flags = flags,
                         .position = place,
                         .color = {1.0f, 0.85f, 0.65f},
                         .intensity = intensity,
                         .attenuation = motech_attenuation_inverse_square(range),
                         .source_radius = 4.0f};
}

/** Places every light of a frame. */
static void place_lights(MoTechLight lights[LIGHTS], uint32_t frame) {
    lights[SUN] =
        (MoTechLight){.type = MOTECH_LIGHT_DIRECTIONAL,
                      .direction = motech_vec3_normalize((MoTechVec3){0.35f, -1.0f, 0.25f}),
                      .color = {1.0f, 0.95f, 0.85f},
                      .intensity = 1.4f};
    for (uint32_t i = 0; i < LAMPS; i++) {
        const float turn = (float)i / (float)LAMPS * FULL_TURN;
        lights[LAMP + i] = lamp_at((MoTechVec3){sinf(turn) * 560.0f, 420.0f, cosf(turn) * 560.0f},
                                   160000.0f, 900.0f, 0);
    }
    lights[REST] = (MoTechLight){.type = MOTECH_LIGHT_DIRECTIONAL,
                                 .direction = {0.0f, -1.0f, 0.0f},
                                 .color = {1.0f, 1.0f, 1.0f},
                                 .intensity = 0.5f};
    for (uint32_t i = 0; i < SHOTS; i++) {
        const float turn = (float)frame * 0.05f + (float)i * 2.5f;
        lights[SHOT + i] = lamp_at((MoTechVec3){sinf(turn) * 500.0f, 130.0f, cosf(turn) * 500.0f},
                                   60000.0f, 600.0f, MOTECH_LIGHT_NO_SHADOW);
    }
}

/** Plans the shadows, by what the highest tier of the game allows. */
static bool plan_shadows(TinyLight *light, const MoTechLight lights[LIGHTS],
                         const TinyLightFrame *frame) {
    for (uint32_t i = 0; i < frame->caster_count; i++)
        light->casters[i] =
            (MoTechShadowCaster){.center = frame->casters[i], .radius = BODY_RADIUS, .id = i + 1u};
    const MoTechShadowRequest request = {.lights = lights,
                                         .casters = light->casters,
                                         .eyes = &frame->eye,
                                         .light_count = LIGHTS,
                                         .caster_count = frame->caster_count,
                                         .eye_count = 1,
                                         .budget = {.atlas_side = 2048,
                                                    .tile_side_max = 256,
                                                    .tile_side_min = 256,
                                                    .tile_count = 64,
                                                    .tiles_per_caster = 4,
                                                    .throw_length = 300.0f}};
    return motech_shadow_plan(&request, &light->plan) == MOTECH_OK;
}

const R_LightSet *Tiny_LightFrameSet(TinyLight *light, const TinyLightFrame *frame) {
    MoTechLight lights[LIGHTS];
    place_lights(lights, frame->number);
    if (!plan_shadows(light, lights, frame))
        return nullptr;
    for (uint32_t i = 0; i < LIGHTS; i++)
        if (motech_light_pack(&lights[i], i, nullptr, &light->plan, &light->rows[i]) != MOTECH_OK)
            return nullptr;
    light->set = (R_LightSet){.lights = light->rows,
                              .light_count = LIGHTS,
                              .world_light_count = LIGHTS,
                              .tiles = light->plan.tiles,
                              .tile_count = light->plan.tile_count,
                              .atlas_side = light->plan.tile_count > 0 ? 2048u : 0u,
                              .camera = {frame->eye.x, frame->eye.y, frame->eye.z},
                              .rig_count = 1,
                              .room_count = LAMPS + 1,
                              .rig_rim = {0.5f, 0.55f, 0.6f},
                              .rig_rim_direction = {0.0f, -1.0f, 0.0f},
                              .rig_ceiling = 0.95f,
                              .rig_on = true,
                              .shadow_quality = R_SHADOW_HIGH,
                              .linear = true,
                              .exposure = 1.0f,
                              .bake_scale = 0.9f,
                              .bake_light = light->bake,
                              .bake_visibility = light->seen};
    return &light->set;
}

/** True for a pass that stands where its vertices are, which the arena alone does. */
static bool stands_still(const R_Pass *pass) {
    float identity[16];
    R_MatrixIdentity(identity);
    return memcmp(pass->model, identity, sizeof identity) == 0;
}

void Tiny_LightPasses(TinyLight *light, R_CommandList *list, const TinyLightFrame *frame) {
    uint32_t bodies = 0;
    size_t mapped = 0;
    for (size_t i = 0; i < list->pass_count; i++) {
        R_Pass *pass = &list->passes[i];
        if (!pass->lit)
            continue;
        pass->rig = true;
        pass->baked = stands_still(pass) && !pass->weapon_pass;
        pass->body_light = pass->baked ? nullptr : &light->around;
        if (pass->body)
            pass->shadow_caster = bodies++ / frame->passes_of_a_caster + 1u;
        if (!pass->baked)
            continue;
        const size_t first = mapped;
        for (size_t m = 0; m < pass->mesh.material_count; m++) {
            if (mapped == MAPPED)
                abort();
            light->mapped[mapped] = pass->mesh.materials[m];
            light->mapped[mapped++].normal_map = light->bumps + 1u;
        }
        pass->mesh.materials = &light->mapped[first];
    }
}

float (*Tiny_LightNormals(const R_Vertex *vertices, size_t count, const uint32_t *indices,
                          size_t index_count))[3] {
    float (*normals)[3] = calloc(count, sizeof *normals);
    if (normals == nullptr)
        return nullptr;
    for (size_t i = 0; i + 2u < index_count; i += 3u) {
        float face[3];
        R_FaceCross(vertices[indices[i]].position, vertices[indices[i + 1u]].position,
                    vertices[indices[i + 2u]].position, face);
        for (size_t corner = 0; corner < 3u; corner++)
            for (size_t axis = 0; axis < 3u; axis++)
                normals[indices[i + corner]][axis] += face[axis];
    }
    R_NormalsFinish(normals, count);
    return normals;
}
