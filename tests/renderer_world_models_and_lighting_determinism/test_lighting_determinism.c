/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The dynamic light sidecar (r_lights.c), the directional vertex shade (R_LightShadeVertex) and the
 * lit world pass with derived normals, the same bits over poisoned fresh runs. Point attenuation
 * itself runs in the lighting shader, so the CPU side is held to the light records it hands over:
 * rank by distance, inverse radius and falloff. */
#include "determinism.h"
#include "renderer/r_draw.h"
#include "renderer/r_lights.h"
#include <math.h>

typedef struct {
    Det_Case at;
    int lights;
} Lighting;

static void lighting_reset(void) {
    R_LightsReset();
    R_RegistryClear();
}

static void det_frame(Det *d, const R_LightFrame *f) {
    det_u64(d, (uint64_t)f->weapon_lighting);
    det_u64(d, (uint64_t)f->prop_lighting);
    det_u64(d, (uint64_t)f->count);
    for (int i = 0; i < f->count; ++i) {
        const R_DynamicLight *l = &f->lights[i];
        det_floats(d, l->pos, 3);
        det_floats(d, l->color, 3);
        const float fields[5] = {l->radius, l->intensity, l->falloff, l->wrap, l->spec_scale};
        det_floats(d, fields, 5);
        det_u64(d, l->flags);
        det_u64(d, l->source);
    }
    det_u64(d, (uint64_t)f->caster_count);
    for (int i = 0; i < f->caster_count; ++i) {
        det_floats(d, f->casters[i].position, 3);
        det_floats(d, &f->casters[i].radius, 1);
    }
    det_floats(d, f->camera_pos, 3);
    det_floats(d, f->camera_fwd, 3);
    det_u64(d, (uint64_t)f->has_camera);
    det_u64(d, (uint64_t)f->mode);
    det_u64(d, (uint64_t)f->shadow_quality);
}

static R_LightFrame snapshot(void) {
    R_LightFrame frame;
    memset(&frame, det_poison, sizeof frame);
    R_LightsSnapshot(&frame);
    return frame;
}

/* Lights far enough apart that none merge and each keeps its own afterglow track. */
static void add_lights(int count, float drift) {
    static const unsigned kinds[] = {
        R_LIGHT_WORLD,  R_LIGHT_SPARK, R_LIGHT_ROCKET, R_LIGHT_MUZZLE,
        R_LIGHT_PICKUP, R_LIGHT_LAVA,  R_LIGHT_MINE,   R_LIGHT_MUZZLE | R_LIGHT_VIEWMODEL};
    for (int i = 0; i < count; ++i)
        R_LightsAddWorld((uintptr_t)i + 1u, (float)i * 200.0f + drift, (float)(i % 3) * 16.0f,
                         -(float)i * 10.0f, 64.0f + (float)i, 1.0f, (float)(i % 4) / 4.0f, 0.25f,
                         0.5f + (float)(i % 5), 2.0f, 0.22f, 0.42f,
                         kinds[i % (int)DET_COUNT(kinds)] | R_LIGHT_SHADOW);
}

/* The snapshot as the records a lit pass carries: the world lights first, then the viewmodel ones.
 */
static R_LightSet light_set(const R_LightFrame *f, R_PointLight lights[R_MAX_DYNAMIC_LIGHTS]) {
    size_t at = 0, world = 0;
    for (int pass = 0; pass < 2; ++pass) {
        for (int i = 0; i < f->count; ++i) {
            const R_DynamicLight *l = &f->lights[i];
            if (((l->flags & R_LIGHT_VIEWMODEL) != 0) != (pass == 1))
                continue;
            lights[at] = (R_PointLight){.position = {l->pos[0], l->pos[1], l->pos[2]},
                                        .inv_radius = 1.0f / l->radius,
                                        .color = {l->color[0], l->color[1], l->color[2]},
                                        .intensity = l->intensity,
                                        .falloff = l->falloff,
                                        .wrap = l->wrap,
                                        .spec_scale = l->spec_scale};
            ++at;
        }
        if (pass == 0)
            world = at;
    }
    return (R_LightSet){.lights = lights,
                        .light_count = at,
                        .world_light_count = world,
                        .casters = f->casters,
                        .caster_count = (size_t)f->caster_count,
                        .camera = {f->camera_pos[0], f->camera_pos[1], f->camera_pos[2]}};
}

/* A vertex coloured wall with a good triangle, one with no area and a vertex no triangle reaches.
 */
static void world_lit_pass(Det *d, const R_LightSet *set, const Det_Case *at) {
    static const R_Vertex wall[7] = {
        {{0, 0, 0}, {1, 1, 1, 1}, {0, 0}},  {{8, 0, 0}, {1, 1, 1, 1}, {1, 0}},
        {{0, 8, 2}, {1, 1, 1, 1}, {0, 1}},  {{4, 4, 4}, {1, 0, 0, 1}, {0, 0}},
        {{4, 4, 4}, {0, 1, 0, 1}, {1, 0}},  {{4, 4, 4}, {0, 0, 1, 1}, {0, 1}},
        {{-3, -3, 0}, {1, 1, 1, 1}, {0, 0}}};
    static const uint32_t corners[6] = {0, 1, 2, 3, 4, 5};
    R_MaterialSpec spec = R_MaterialDefault(R_TEXTURE_NONE);
    R_Draw draw;
    memset(&draw, det_poison, sizeof draw);
    R_DrawInit(&draw);
    draw.vertices = wall;
    draw.vertex_count = DET_COUNT(wall);
    draw.indices = corners;
    draw.index_count = DET_COUNT(corners);
    draw.material = R_RegisterMaterial(&spec);
    draw.world_lit = true;
    const R_Draw *order[1] = {&draw};
    R_Build build = {0};
    R_CommandList list = {0};
    R_BuildSetLights(&build, set);
    const float black[4] = {0, 0, 0, 1};
    R_Begin(&list, black);
    Test_Check(
        R_BuildPasses(&list, &build, order, 1, at->width, at->height, black, R_TEXFILTER_HARDWARE),
        "the lit world pass builds");
    Test_Check(R_Validate(&list) && list.pass_count == 1 &&
                   list.passes[0].lit == (set->light_count > 0),
               "a world draw is lit exactly when the frame has lights");
    if (list.passes[0].lit) {
        const float (*normals)[3] = list.passes[0].mesh.normals;
        for (size_t i = 3; i < DET_COUNT(wall); ++i)
            Test_Check(normals[i][0] == 0.0f && normals[i][1] == 0.0f && normals[i][2] == 1.0f,
                       "a degenerate or unused vertex faces +z");
    }
    det_list(d, &list);
    R_Free(&list);
    R_BuildRelease(&build);
}

static uint64_t lighting_scenario(const void *input) {
    const Lighting *in = input;
    Det d = det_start();
    R_LightsSetMode(R_LIGHT_MODE_DYNAMIC);
    R_LightsSetShadowQuality(99);
    /* A tenth of a second of play, the lights lit for the first half and fading over the rest. */
    const int frames = (int)(in->at.hz / 10) + 2;
    for (int frame = 0; frame < frames; ++frame) {
        const float time = (float)frame / (float)in->at.hz;
        const float eye[3] = {time * 100.0f, 32.0f, 16.0f};
        const float forward[3] = {0.0f, 0.0f, frame % 2 ? -4.0f : 0.0f};
        R_LightsBeginFrame();
        R_LightsSetCamera(eye, forward);
        if (frame < (frames + 1) / 2) {
            add_lights(in->lights, time * 20.0f);
            for (int c = 0; c < 6; ++c)
                R_LightsAddCaster((float)c * 90.0f + time, 0, 0, 4.0f + (float)c * 40.0f);
        }
        R_LightsCommitFrame();
        const R_LightFrame lf = snapshot();
        const int most = in->lights < R_MAX_DYNAMIC_LIGHTS ? in->lights : R_MAX_DYNAMIC_LIGHTS;
        Test_Check(frame != 0 || (lf.count == most && lf.caster_count == R_MAX_SHADOW_CASTERS),
                   "the frame holds the lights it was given, up to the budget");
        Test_Check(lf.count <= R_MAX_DYNAMIC_LIGHTS, "the budget holds");
        det_frame(&d, &lf);
        if (frame == 0 || frame == frames - 1) {
            R_PointLight lights[R_MAX_DYNAMIC_LIGHTS];
            const R_LightSet set = light_set(&lf, lights);
            world_lit_pass(&d, &set, &in->at);
        }
    }

    /* A menu frame commits empty, the switch off hides every light and a reset returns the
     * defaults. */
    R_LightsBeginFrame();
    R_LightsFinishFrame();
    R_LightFrame lf = snapshot();
    Test_Check(lf.count == 0 && lf.caster_count == 0, "a menu frame clears the gameplay lights");
    R_LightsSetWeaponLighting(0);
    R_LightsSetPropLighting(0);
    lf = snapshot();
    Test_Check(!lf.weapon_lighting && !lf.prop_lighting && lf.count == 0, "switched off shows nothing");
    det_frame(&d, &lf);
    R_LightsReset();
    lf = snapshot();
    Test_Check(lf.count == 0 && lf.mode == R_LIGHT_MODE_AUTHENTIC && lf.shadow_quality == R_SHADOW_OFF,
               "a reset returns the defaults");
    det_frame(&d, &lf);
    return d.hash;
}

/* Values no game light should have: each is dropped or clamped to the renderer's span. */
static uint64_t extreme_scenario(const void *input) {
    const float *intensity = input;
    R_LightsBeginFrame();
    R_LightsAdd(0, 0, 0, 100, 1, 1, 1, *intensity, R_LIGHT_WORLD);
    R_LightsAdd(500, 0, 0, 1e30f, -5.0f, 9.0f, 0.5f, 1.0f, R_LIGHT_WORLD);
    R_LightsAdd(900, 0, 0, -100, 1, 1, 1, 1, R_LIGHT_WORLD);
    R_LightsAdd(1300, 0, 0, 100, -1, -1, -1, 1, R_LIGHT_WORLD);
    R_LightsAdd(NAN, 0, 0, 100, 1, 1, 1, 1, R_LIGHT_WORLD);
    R_LightsAdd(1700, 0, 0, INFINITY, 1, 1, 1, 1, R_LIGHT_WORLD);
    R_LightsAddEx(2100, 0, 0, 100, 1, 1, 1, 1, -9.0f, 9.0f, -9.0f, R_LIGHT_WORLD);
    R_LightsCommitFrame();
    const R_LightFrame lf = snapshot();
    const bool shown = *intensity > R_LIGHT_VISIBLE_STEP && isfinite(*intensity);
    Test_Check(lf.count == (shown ? 3 : 2), "only the finite visible lights stay");
    for (int i = 0; i < lf.count; ++i) {
        const R_DynamicLight *l = &lf.lights[i];
        Test_Check(l->intensity > 0 && l->intensity <= R_LIGHT_INTENSITY_MAX &&
                       l->radius >= R_LIGHT_RADIUS_MIN && l->radius <= R_LIGHT_RADIUS_MAX &&
                       l->falloff >= R_LIGHT_FALLOFF_MIN && l->falloff <= R_LIGHT_FALLOFF_MAX &&
                       l->wrap >= R_LIGHT_WRAP_MIN && l->wrap <= R_LIGHT_WRAP_MAX &&
                       l->spec_scale >= R_LIGHT_SPEC_MIN && l->spec_scale <= R_LIGHT_SPEC_MAX,
                   "every field is inside its span");
    }
    Det d = det_start();
    det_frame(&d, &lf);
    return d.hash;
}

static uint64_t shade_scenario(const void *input) {
    const float *diffuse = input;
    const R_LightState light = {.enabled = true,
                                .ambient = {0.25f, 0.125f, 0.0f},
                                .diffuse_color = {*diffuse, 0.5f, 1.0f},
                                .diffuse_direction = {0.0f, 0.6f, 0.8f}};
    Test_Check(R_ValidateLight(&light), "the light is valid");
    static const float normals[][3] = {
        {0, 0, 0},  {1e-30f, 0, 0},         {0, 0.6f, 0.8f},      {0, -0.6f, -0.8f},
        {3, 4, 12}, {1e18f, -1e18f, 1e18f}, {-0.0f, -0.0f, -0.0f}};
    Det d = det_start();
    for (size_t i = 0; i < DET_COUNT(normals); ++i) {
        float color[4] = {1.0f, 0.5f, 1.0f, 0.75f};
        R_LightShadeVertex(&light, normals[i], color);
        for (int k = 0; k < 4; ++k)
            Test_Check(isfinite(color[k]) && color[k] >= 0.0f && color[k] <= 1.0f,
                       "a shaded colour stays in range");
        if (i == 0)
            Test_Check(color[0] == 0.25f && color[1] == 0.0625f && color[2] == 0.0f,
                       "a zero normal gets the ambient term alone");
        det_floats(&d, color, 4);
    }
    return d.hash;
}

int main(void) {
    det_check_poison();
    static const int counts[] = {0, 1, 8, R_MAX_DYNAMIC_LIGHTS, R_MAX_DYNAMIC_LIGHTS * 2 + 8};
    uint64_t digests[DET_COUNT(counts) * DET_RATES];
    size_t n = 0;
    for (size_t c = 0; c < DET_COUNT(counts); ++c)
        for (size_t rate = 0; rate < DET_RATES; ++rate)
            digests[n++] = det_agree(lighting_scenario, lighting_reset,
                                     &(Lighting){det_case(rate % DET_SIZES, rate), counts[c]});
    det_distinct(digests, n, "another light count or rate lights other bits");

    /* The size reaches the lit pass through the build, never the light records. */
    for (size_t size = 0; size < DET_SIZES; ++size)
        (void)det_agree(lighting_scenario, lighting_reset, &(Lighting){det_case(size, 1), 8});

    static const float intensities[] = {-1e38f, 0.0f, 0.5f, 2.0f, 1e38f, INFINITY};
    uint64_t extreme[DET_COUNT(intensities)];
    for (size_t i = 0; i < DET_COUNT(intensities); ++i)
        extreme[i] = det_agree(extreme_scenario, lighting_reset, &intensities[i]);
    Test_Check(extreme[0] == extreme[1] && extreme[1] == extreme[5],
               "negative, zero and infinite intensities are all dropped");
    det_distinct(&extreme[1], 4, "another kept intensity is another light");

    static const float diffuse[] = {0.0f, 0.25f, 1.0f};
    uint64_t shades[DET_COUNT(diffuse)];
    for (size_t i = 0; i < DET_COUNT(diffuse); ++i)
        shades[i] = det_agree(shade_scenario, lighting_reset, &diffuse[i]);
    det_distinct(shades, DET_COUNT(diffuse), "another diffuse colour shades other bits");
    return 0;
}
