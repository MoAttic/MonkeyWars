/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Fog ranges and colours at their limits, the fog levels, and viewport and scissor edges, on the
 * validators, on the submitted passes and on the passes the pass builder makes. */
#include "scene.h"

#include <float.h>
#include <math.h>

static void test_fog_ranges(void) {
    static const struct {
        float near_plane, far_plane;
        bool linear, volumetric;
    } rows[] = {
        {0.0f, 1.0f, true, true},        {0.5f, 0.5f, false, true},
        {1.0f, 0.0f, false, true},       {-10.0f, -5.0f, true, false},
        {-5.0f, -10.0f, false, false},   {-FLT_MAX, FLT_MAX, true, false},
        {FLT_MAX, FLT_MAX, false, true}, {0.0f, FLT_MIN, true, true},
        {0.0f, INFINITY, false, false},  {-INFINITY, 0.0f, false, false},
        {NAN, 1.0f, false, false},       {0.0f, NAN, false, false},
    };
    for (size_t i = 0; i < sizeof rows / sizeof *rows; ++i) {
        R_FogState fog = scene_fog(rows[i].near_plane, rows[i].far_plane);
        Test_Check(R_ValidateFog(&fog) == rows[i].linear, "a linear range needs finite near < far");
        fog.mode = R_FOG_VERTEX_FACTOR;
        Test_Check(R_ValidateFog(&fog) == rows[i].linear, "vertex factor takes the same ranges");
        fog.mode = R_FOG_VOLUMETRIC;
        Test_Check(R_ValidateFog(&fog) == rows[i].volumetric,
                   "density and falloff are finite and not negative");
        fog.enabled = false;
        Test_Check(R_ValidateFog(&fog), "a disabled fog ignores its range");
    }
}

static void test_fog_colors(void) {
    static const float refused[] = {-0.001f, 1.001f, NAN, INFINITY, -INFINITY};
    for (int channel = 0; channel < 4; ++channel) {
        for (size_t i = 0; i < sizeof refused / sizeof *refused; ++i) {
            R_FogState fog = scene_fog(0.0f, 1.0f);
            fog.color[channel] = refused[i];
            Test_Check(!R_ValidateFog(&fog), "a colour outside 0 to 1 is refused, never clamped");
        }
        R_FogState fog = scene_fog(0.0f, 1.0f);
        fog.color[channel] = 0.0f;
        Test_Check(R_ValidateFog(&fog), "0 is inside");
        fog.color[channel] = 1.0f;
        Test_Check(R_ValidateFog(&fog), "1 is inside");
    }
    R_FogState fog = scene_fog(0.0f, 1.0f);
    fog.mix = R_FOG_MIX_ALPHA + 1u;
    Test_Check(!R_ValidateFog(&fog), "an unknown mix is refused");
    fog.mix = R_FOG_MIX_COLOR;
    fog.mode = R_FOG_VOLUMETRIC + 1u;
    Test_Check(!R_ValidateFog(&fog), "an unknown mode is refused");
}

static void test_fog_levels(void) {
    const R_FogState linear = scene_fog(0.25f, 0.75f);
    R_FogState factor = linear;
    factor.mode = R_FOG_VERTEX_FACTOR;
    Test_Check(R_FogSetLevel(R_FOG_LEVEL_OFF) && !R_FogResolve(&linear).enabled, "off draws none");
    Test_Check(R_FogSetLevel(R_FOG_LEVEL_LINEAR), "linear is set");
    R_FogState got = R_FogResolve(&linear);
    Test_Check(got.enabled && got.near_plane == 0.25f && got.far_plane == 0.75f &&
                   got.mode == R_FOG_LINEAR_DEPTH,
               "linear keeps the fog");
    Test_Check(!R_FogSetLevel(-1) && !R_FogSetLevel(R_FOG_LEVEL_VOLUMETRIC + 1) &&
                   R_FogGetLevel() == R_FOG_LEVEL_LINEAR,
               "a level outside the three is refused and the level stays");
    Test_Check(R_FogSetLevel(R_FOG_LEVEL_VOLUMETRIC), "volumetric is set");
    got = R_FogResolve(&linear);
    Test_Check(got.enabled && got.mode == R_FOG_VOLUMETRIC && R_ValidateFog(&got) &&
                   got.mix == linear.mix,
               "volumetric replaces the range and keeps the mix");
    for (int channel = 0; channel < 4; ++channel)
        Test_Check(scene_same_bits(got.color[channel], linear.color[channel]),
                   "volumetric keeps the colour");
    got = R_FogResolve(&factor);
    Test_Check(got.enabled && got.mode == R_FOG_VERTEX_FACTOR, "a vertex factor fog stays");
    Test_Check(R_FogSetLevel(R_FOG_LEVEL_OFF), "off is set");
}

/* A bad fog refuses its draw and leaves the frame as it was. */
static void test_refused_draw_leaves_frame(void) {
    const Scene scene = scene_open(R_FOG_LEVEL_LINEAR);
    const FrameInput in = {419, 1999, 37, 2, false};
    R_FramePacket packet = {0};
    scene_record(&scene, &in);
    scene_end(&packet);
    const uint64_t clean = digest_list(&packet.list);

    Test_Check(R_FrameBegin(in.width, in.height) == MOTECH_OK, "a frame opens");
    scene_publish(in.tick_rate);
    for (uint32_t player = 0; player < in.players; ++player) {
        scene_player(&scene, &in, player);
        static const float ranges[][2] = {
            {0.5f, 0.5f}, {0.9f, 0.1f}, {NAN, 1.0f}, {0.0f, INFINITY}};
        float world[16];
        R_MatrixIdentity(world);
        for (size_t i = 0; i < sizeof ranges / sizeof *ranges; ++i) {
            R_ModelState s = scene_state(scene_split(&in, player));
            s.fog = scene_fog(ranges[i][0], ranges[i][1]);
            Test_Check(R_ModelDrawStatic(scene.solid, world, &s) == MOTECH_ERR_INVALID,
                       "a bad fog range refuses the draw");
        }
    }
    scene_hud(&in);
    scene_end(&packet);
    Test_Check(digest_list(&packet.list) == clean, "refused draws leave no trace");
    R_FramePacketFree(&packet);
    scene_shutdown();
}

/* Extreme fog reaches the pass bit for bit, and a fog change starts a pass. */
static void test_fog_passes(void) {
    const Scene scene = scene_open(R_FOG_LEVEL_LINEAR);
    static const float ranges[][2] = {{-FLT_MAX, FLT_MAX}, {-10.0f, -5.0f}, {0.0f, FLT_MIN}};
    enum { COUNT = sizeof ranges / sizeof *ranges };
    float identity[16];
    R_MatrixIdentity(identity);
    Test_Check(R_FrameBegin(1337, 777) == MOTECH_OK, "a frame opens");
    Test_Check(R_ViewSet(0, identity, identity) == MOTECH_OK, "a view is set");
    R_ModelState s = scene_state((MoTechViewport){0, 0, 1337, 777});
    for (size_t i = 0; i < COUNT; ++i) {
        s.fog = scene_fog(ranges[i][0], ranges[i][1]);
        Test_Check(R_ModelDrawStatic(scene.solid, identity, &s) == MOTECH_OK &&
                       R_ModelDrawStatic(scene.masked, identity, &s) == MOTECH_OK,
                   "an extreme fog draws");
    }
    s.fog.enabled = false;
    Test_Check(R_ModelDrawStatic(scene.solid, identity, &s) == MOTECH_OK, "no fog draws");
    R_FramePacket packet = {0};
    scene_end(&packet);
    Test_Check(packet.list.pass_count == COUNT + 1, "each fog is its own pass, alike ones join");
    for (size_t i = 0; i < COUNT; ++i) {
        const R_FogState *fog = &packet.list.passes[i].fog;
        Test_Check(fog->enabled && scene_same_bits(fog->near_plane, ranges[i][0]) &&
                       scene_same_bits(fog->far_plane, ranges[i][1]),
                   "the planes reach the pass unchanged");
    }
    Test_Check(!packet.list.passes[COUNT].fog.enabled, "the last pass has no fog");
    R_FramePacketFree(&packet);
    scene_shutdown();
}

static void test_edges(void) {
    static const struct {
        R_Scissor scissor;
        bool ok;
    } rows[] = {
        {{0, 0, 1, 1, true}, true},
        {{INT32_MAX - 1, 0, 1, 1, true}, true},
        {{INT32_MAX - 1, 0, 2, 1, true}, false},
        {{0, INT32_MAX, 1, 1, true}, false},
        {{0, 0, INT32_MAX, INT32_MAX, true}, true},
        {{0, 0, (uint32_t)INT32_MAX + 1u, 1, true}, false},
        {{-1, 0, 1, 1, true}, false},
        {{0, -1, 1, 1, true}, false},
        {{0, 0, 0, 1, true}, false},
        {{0, 0, 1, 0, true}, false},
        {{-1, -1, 0, 0, false}, true},
    };
    for (size_t i = 0; i < sizeof rows / sizeof *rows; ++i)
        Test_Check(R_ValidateScissor(&rows[i].scissor) == rows[i].ok, "a scissor edge");

    const R_Viewport good = {0, 0, 20000, 10984, 0.0f, 1.0f, true};
    Test_Check(R_ValidateViewport(&good), "a huge viewport");
    R_Viewport bad = good;
    bad.width = 0.0f;
    Test_Check(!R_ValidateViewport(&bad), "an empty viewport is refused");
    bad = good;
    bad.x = -0.5f;
    Test_Check(!R_ValidateViewport(&bad), "a negative origin is refused");
    bad = good;
    bad.min_depth = 0.75f;
    bad.max_depth = 0.25f;
    Test_Check(!R_ValidateViewport(&bad), "a reversed depth range is refused");
    bad.max_depth = 0.75f;
    Test_Check(R_ValidateViewport(&bad), "an empty depth range is allowed");

    R_Pass pass;
    R_PassInit(&pass);
    Test_Check(R_ValidatePass(&pass), "a clear free pass");
    pass.clear_depth = 1.0f + FLT_EPSILON;
    Test_Check(!R_ValidatePass(&pass), "a clear depth past 1 is refused");
}

/* A scissored quad through the pass builder, in a 320 by 240 design on a 1337 by 777 target. */
static void test_built_scissors(void) {
    R_RegistryClear();
    R_MaterialSpec def = R_MaterialDefault(R_TEXTURE_NONE);
    def.state.depth_test = def.state.depth_write = false;
    const R_MaterialHandle material = R_RegisterMaterial(&def);
    const R_DrawQuad quad = {.width = 320, .height = 240, .color = {1, 1, 1, 1}};
    static const struct {
        R_Scissor in;
        R_Scissor out; /* disabled: the draw is dropped */
        bool limit;
    } rows[] = {
        {{10, 20, 100, 50, true}, {41, 64, 419, 163, true}, false},
        {{-100, 0, 50, 240, true}, {0, 0, 0, 0, false}, false},
        {{-10, -10, 20, 20, true}, {0, 0, 42, 33, true}, false},
        {{0, 0, 320, 240, true}, {0, 0, 1337, 777, true}, false},
        {{319, 239, 1, 1, true}, {1332, 773, 5, 4, true}, false},
        /* The limit box [50.5, 60.5, 100.5, 120.5] rounds inward. */
        {{0, 0, 320, 240, true}, {51, 61, 49, 59, true}, true},
    };
    for (size_t i = 0; i < sizeof rows / sizeof *rows; ++i) {
        R_Draw *draw = R_DrawFromQuads(&quad, 1, material, 320.0f, 240.0f, &rows[i].in);
        Test_Check(draw != nullptr, "a scissored draw builds");
        if (rows[i].limit) {
            draw->has_scissor_limit = true;
            memcpy(draw->scissor_limit, (const float[4]){50.5f, 60.5f, 100.5f, 120.5f},
                   sizeof draw->scissor_limit);
        }
        R_CommandList list = {0};
        R_Build build = {0};
        const R_Draw *draws[1] = {draw};
        Test_Check(R_BuildPasses(&list, &build, draws, 1, 1337, 777, nullptr, R_TEXFILTER_HARDWARE),
                   "the pass builds");
        const R_Scissor *want = &rows[i].out;
        if (!want->enabled) {
            Test_Check(list.pass_count == 0, "a scissor left of the surface draws nothing");
        } else {
            const R_Scissor *got = &list.passes[0].scissor;
            Test_Check(list.pass_count == 1 && got->enabled && got->x == want->x &&
                           got->y == want->y && got->width == want->width &&
                           got->height == want->height && R_Validate(&list),
                       "the scissor scales to surface pixels");
        }
        R_Free(&list);
        R_BuildRelease(&build);
        R_DrawFree(draw);
    }
    R_RegistryClear();
}

int main(void) {
    test_fog_ranges();
    test_fog_colors();
    test_fog_levels();
    test_refused_draw_leaves_frame();
    test_fog_passes();
    test_edges();
    test_built_scissors();
    return 0;
}
