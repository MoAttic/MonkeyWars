/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Bit identical renderer output over repeated runs: the pass list built from draws, with the
 * normals derived for the light shading of vertex coloured world draws, and the dynamic light
 * frame. */
#include "det.h"

#include <math.h>

#include "renderer/r_draw.h"
#include "renderer/r_lights.h"

enum { DRAWS = 4, VERTS = 24, TRIS = VERTS / 3 };

static void det_pass(Det *det, const R_Pass *pass) {
    DET(det, pass->clear_flags);
    DET(det, pass->projection.matrix);
    DET(det, pass->viewport.x);
    DET(det, pass->viewport.y);
    DET(det, pass->viewport.width);
    DET(det, pass->viewport.height);
    det_u64(det, pass->viewport.enabled);
    DET(det, pass->scissor.x);
    DET(det, pass->scissor.y);
    DET(det, pass->scissor.width);
    DET(det, pass->scissor.height);
    det_u64(det, pass->scissor.enabled);
    det_u64(det, pass->lit);
    if (pass->lit)
        DET(det, pass->model);
    const R_Mesh *mesh = &pass->mesh;
    det_u64(det, mesh->vertex_count);
    det_u64(det, mesh->index_count);
    for (size_t i = 0; i < mesh->vertex_count; ++i) {
        DET(det, mesh->vertices[i].position);
        DET(det, mesh->vertices[i].color);
        DET(det, mesh->vertices[i].uv);
        if (pass->lit)
            DET(det, mesh->normals[i]);
    }
    det_bytes(det, mesh->indices, mesh->index_count * sizeof *mesh->indices);
    for (size_t i = 0; i < mesh->batch_count; ++i) {
        DET(det, mesh->batches[i].first_index);
        DET(det, mesh->batches[i].index_count);
        DET(det, mesh->batches[i].material_index);
        DET(det, mesh->batches[i].draw_state_index);
    }
}

static void passes_scenario(Det *det, int poison, uint32_t index) {
    const DetSize size = det_sizes[index];
    R_RegistryClear();
    uint8_t texels[4 * 4 * 4];
    for (size_t i = 0; i < sizeof texels; ++i)
        texels[i] = (uint8_t)(i * 7u);
    const R_TextureHandle texture = R_RegisterTexture(4, 4, texels);
    R_MaterialSpec spec = R_MaterialDefault(texture);
    const R_MaterialHandle material = R_RegisterMaterial(&spec);
    Test_Check(material != R_MATERIAL_NONE, "the material registers");

    static R_Vertex vertices[DRAWS][VERTS];
    static uint32_t indices[VERTS];
    uint32_t state = 41u;
    for (int d = 0; d < DRAWS; ++d) {
        for (int v = 0; v < VERTS; ++v) {
            R_Vertex *vertex = &vertices[d][v];
            for (int k = 0; k < 3; ++k)
                vertex->position[k] = det_unit(&state) * 50.0f;
            for (int k = 0; k < 4; ++k)
                vertex->color[k] = (det_unit(&state) + 1.0f) * 0.5f;
            vertex->uv[0] = det_unit(&state);
            vertex->uv[1] = det_unit(&state);
            indices[v] = (uint32_t)v;
        }
    }
    const R_PointLight light = {.position = {10.0f, 20.0f, 30.0f},
                                .inv_radius = 1.0f / 200.0f,
                                .color = {1.0f, 0.5f, 0.25f},
                                .intensity = 1.0f,
                                .falloff = 2.0f};
    const R_LightSet lights = {.lights = &light, .light_count = 1, .world_light_count = 1};

    R_Draw draws[DRAWS];
    const R_Draw *list_draws[DRAWS];
    for (int d = 0; d < DRAWS; ++d) {
        memset(&draws[d], poison, sizeof draws[d]);
        R_DrawInit(&draws[d]);
        draws[d].vertices = vertices[d];
        draws[d].vertex_count = VERTS;
        draws[d].indices = indices;
        draws[d].index_count = VERTS;
        draws[d].material = material;
        draws[d].world_lit = d != 3;
        draws[d].ref_width = 1280.0f;
        draws[d].ref_height = 960.0f;
        list_draws[d] = &draws[d];
    }
    /* A perspective draw with a panel viewport and scissor, and the weapon over it. */
    for (int d = 1; d < 3; ++d) {
        memset(draws[d].projection, 0, sizeof draws[d].projection);
        draws[d].projection[0] = 1.0f;
        draws[d].projection[5] = 1.333f;
        draws[d].projection[10] = -1.001f;
        draws[d].projection[11] = -1.0f;
        draws[d].projection[14] = -8.0f;
        draws[d].viewport = (R_Viewport){4.0f, 4.0f, 632.0f, 952.0f, 0.0f, 1.0f, true};
        draws[d].scissor = (R_Scissor){4, 4, 632, 952, true};
    }
    draws[2].weapon = true;

    R_Build build = {0};
    R_CommandList list = {0};
    R_BuildSetLights(&build, &lights);
    const float clear[4] = {0.1f, 0.2f, 0.3f, 1.0f};
    const bool built = R_BuildPasses(&list, &build, list_draws, DRAWS, size.width, size.height,
                                     clear, R_TEXFILTER_POINT);
    Test_Check(built, "the passes build");
    Test_Check(list.pass_count > 0, "the list holds passes");
    det_u64(det, list.pass_count);
    for (size_t i = 0; i < list.pass_count; ++i)
        det_pass(det, &list.passes[i]);
    R_Free(&list);
    R_BuildRelease(&build);
    R_RegistryClear();
}

static void lights_scenario(Det *det, int poison, uint32_t index) {
    const uint32_t hz = det_rates[index];
    R_LightsReset();
    R_LightsSetEnabled(1);
    R_LightsSetMode(R_LIGHT_MODE_HYBRID);
    R_LightsSetShadowQuality(R_SHADOW_HIGH);
    uint32_t state = 43u;
    static R_LightFrame frame;
    for (uint32_t tick = 0; tick < hz; ++tick) {
        R_LightsBeginFrame();
        const float eye[3] = {0.0f, 40.0f, 0.0f}, forward[3] = {0.0f, 0.0f, 1.0f};
        R_LightsSetCamera(eye, forward);
        /* More lights than a frame takes, so the ranking runs. */
        const int added = tick % 3u == 0u ? R_MAX_DYNAMIC_LIGHTS + 5 : (int)(tick % 4u);
        for (int i = 0; i < added; ++i) {
            const float x = det_unit(&state), y = det_unit(&state), z = det_unit(&state);
            R_LightsAdd(x * 900.0f, y * 90.0f, z * 900.0f, 100.0f + x * 90.0f, 1.0f, 0.5f, 0.25f,
                        1.0f + z, i % 2 ? R_LIGHT_SPARK : R_LIGHT_WORLD);
        }
        R_LightsAddCaster(det_unit(&state) * 100.0f, 0.0f, 0.0f, 30.0f);
        R_LightsCommitFrame();
        memset(&frame, poison, sizeof frame);
        R_LightsSnapshot(&frame);
        DET(det, frame.count);
        DET(det, frame.caster_count);
        DET(det, frame.mode);
        DET(det, frame.shadow_quality);
        for (int i = 0; i < frame.count; ++i) {
            const R_DynamicLight *light = &frame.lights[i];
            DET(det, light->pos);
            DET(det, light->radius);
            DET(det, light->color);
            DET(det, light->intensity);
            DET(det, light->falloff);
            DET(det, light->wrap);
            DET(det, light->spec_scale);
            DET(det, light->flags);
        }
        for (int i = 0; i < frame.caster_count; ++i)
            det_bytes(det, &frame.casters[i], sizeof frame.casters[i]);
    }
    R_LightsReset();
}

/* The baked light of a tick's vertices: ambient plus diffuse over normals that turn at the tick
 * rate. */
static void shade_scenario(Det *det, int poison, uint32_t index) {
    const uint32_t hz = det_rates[index];
    R_LightState light;
    memset(&light, poison, sizeof light);
    light.enabled = true;
    uint32_t state = 61u;
    for (int k = 0; k < 3; ++k) {
        light.ambient[k] = 0.1f * (float)(k + 1);
        light.diffuse_color[k] = 0.3f * (float)(k + 1);
        light.diffuse_direction[k] = det_unit(&state);
    }
    for (uint32_t tick = 0; tick < hz; ++tick) {
        float normal[3], color[4];
        for (int k = 0; k < 3; ++k)
            normal[k] = tick == 0 ? 0.0f : det_unit(&state);
        for (int k = 0; k < 4; ++k)
            color[k] = (det_unit(&state) + 1.0f) * 0.5f;
        R_LightShadeVertex(&light, normal, color);
        DET(det, color);
    }
}

int main(void) {
    det_sweep("draw pass list", passes_scenario, DET_SIZES);
    det_sweep("dynamic light frame", lights_scenario, DET_RATES);
    det_sweep("vertex light shading", shade_scenario, DET_RATES);
    puts("renderer determinism passed");
    return 0;
}
