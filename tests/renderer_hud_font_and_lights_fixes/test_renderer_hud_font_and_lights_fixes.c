/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Regressions and edge cases of the HUD, font, glyph, console, lava light, particle light
 * and model units, on a fake platform. Every failed check is reported, so one run names every
 * broken case.
 */
#include "renderer/r_console.h"
#include "renderer/r_font.h"
#include "renderer/r_glyph.h"
#include "renderer/r_hud.h"
#include "renderer/r_lava_lights.h"
#include "renderer/r_model.h"
#include "renderer/r_particle_lights.h"
#include "renderer/r_plugin.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures;
static uint32_t size_w, size_h;

/**
 * Reports a failed check and counts it.
 * @param ok The condition.
 * @param what What the condition stands for.
 */
static void check(bool ok, const char *what) {
    if (!ok) {
        ++failures;
        (void)fprintf(stderr, "FAIL: %s\n", what);
    }
}

static bool fake_set_render_size(uint32_t width, uint32_t height) {
    size_w = width;
    size_h = height;
    return true;
}

static bool fake_render_target_size(uint32_t *width, uint32_t *height) {
    *width = size_w;
    *height = size_h;
    return true;
}

static bool fake_update_resources(const R_Mesh *resources, size_t keep) {
    (void)resources;
    (void)keep;
    return true;
}

static bool fake_render(const R_CommandList *commands) {
    return R_Validate(commands);
}

static bool fake_present(void) {
    return true;
}

static bool fake_capture(unsigned char **rgb, uint32_t *width, uint32_t *height) {
    (void)rgb;
    (void)width;
    (void)height;
    return false;
}

static void fake_free_capture(unsigned char *rgb) {
    (void)rgb;
}

/** Binds the fake platform. */
static void bind(void) {
    static const R_HostSys sys = {.present = fake_present,
                                  .capture_to_memory = fake_capture,
                                  .free_capture = fake_free_capture,
                                  .render_target_size = fake_render_target_size,
                                  .update_resources = fake_update_resources,
                                  .render = fake_render,
                                  .set_render_size = fake_set_render_size};
    check(R_PluginBind(&sys, false) == MOTECH_OK, "the fake platform binds");
}

/**
 * Remembers an 8 by 2 glyph of one intensity.
 * @param code Character.
 * @param level Both nibbles of every texel byte.
 */
static void remember(unsigned code, uint8_t level) {
    uint8_t texels[8];
    memset(texels, level, sizeof texels);
    R_FontRemember(0, code, texels, 8, 2);
}

/**
 * Finds the alpha of the first texel of the 8 by 2 glyph texture a frame draws.
 * @param packet Frame.
 * @return The alpha, or -1 when no batch draws a glyph.
 */
static int glyph_alpha(const R_FramePacket *packet) {
    for (size_t p = 0; p < packet->list.pass_count; ++p) {
        const R_Mesh *mesh = &packet->list.passes[p].mesh;
        for (size_t i = 0; i < mesh->material_count; ++i) {
            const uint32_t t = mesh->materials[i].texture_index;
            if (t != R_TEXTURE_NONE && t < mesh->texture_count && mesh->textures[t].width == 8 &&
                mesh->textures[t].height == 2)
                return mesh->textures[t].rgba8[3];
        }
    }
    return -1;
}

/**
 * Draws the HUD text "7" in a frame of its own.
 * @return The alpha of the glyph texture drawn.
 */
static int hud_seven(void) {
    const R_Viewport view = {0.0f, 0.0f, 64.0f, 64.0f, 0.0f, 1.0f, true};
    const uint8_t white[4] = {255, 255, 255, 255};
    R_FramePacket packet = {0};
    check(R_FrameBegin(64, 64) == MOTECH_OK && R_HudBegin(0, &view) == MOTECH_OK &&
              R_HudText("7", 1.0f, 1.0f, 1.0f, white) == MOTECH_OK && R_HudEnd() == MOTECH_OK &&
              R_FrameEnd(&packet) == MOTECH_OK,
          "a HUD digit draws");
    const int alpha = glyph_alpha(&packet);
    R_FramePacketFree(&packet);
    return alpha;
}

/**
 * Draws the fully open console in a frame of its own.
 * @param console Console.
 * @param now Clock of the frame.
 * @return The alpha of the glyph texture drawn.
 */
static int console_frame(R_Console *console, double now) {
    const R_Viewport view = {0.0f, 0.0f, 640.0f, 480.0f, 0.0f, 1.0f, true};
    R_FramePacket packet = {0};
    check(R_FrameBegin(640, 480) == MOTECH_OK && R_HudBegin(0, &view) == MOTECH_OK &&
              R_ConsoleEmit(console, 640.0f, 480.0f, now) == MOTECH_OK && R_HudEnd() == MOTECH_OK &&
              R_FrameEnd(&packet) == MOTECH_OK,
          "a console frame draws");
    const int alpha = glyph_alpha(&packet);
    R_FramePacketFree(&packet);
    return alpha;
}

/** A glyph remembered after R_FontClear is the one the HUD and the console draw. */
static void font_clear_checks(void) {
    R_FontClear();
    remember('7', 0xff);
    check(hud_seven() == 255, "the HUD draws the glyph");
    R_Console *console = R_ConsoleOpen();
    R_ConsoleSet(true, "7");
    (void)console_frame(console, 1.0);
    check(console_frame(console, 2.0) == 255, "the console draws the glyph");

    R_FontClear();
    remember('7', 0x11);
    check(hud_seven() == 17, "after R_FontClear the HUD draws the new glyph");
    check(console_frame(console, 3.0) == 17, "after R_FontClear the console draws the new glyph");
    R_ConsoleSet(false, "");
    R_ConsoleClose(console);
}

/** A HUD pass left open when its frame or the plugin goes away does not block the next one. */
static void abandoned_pass_checks(void) {
    const R_Viewport view = {0.0f, 0.0f, 64.0f, 64.0f, 0.0f, 1.0f, true};
    const uint8_t red[4] = {255, 0, 0, 255};
    R_FramePacket packet = {0};
    check(R_FrameBegin(64, 64) == MOTECH_OK && R_HudBegin(0, &view) == MOTECH_OK &&
              R_HudFill(0.0f, 0.0f, 4.0f, 4.0f, red) == MOTECH_OK &&
              R_FrameEnd(&packet) == MOTECH_OK,
          "a frame ends over an open pass");
    R_FramePacketFree(&packet);
    check(R_FrameBegin(64, 64) == MOTECH_OK && R_HudBegin(0, &view) == MOTECH_OK,
          "the next frame opens a HUD pass after an abandoned one");
    check(R_HudFill(0.0f, 0.0f, 4.0f, 4.0f, red) == MOTECH_OK && R_HudEnd() == MOTECH_OK &&
              R_FrameEnd(&packet) == MOTECH_OK && packet.list.pass_count == 1 &&
              packet.list.passes[0].mesh.vertex_count == 4,
          "and nothing of the abandoned pass is drawn");
    R_FramePacketFree(&packet);

    check(R_FrameBegin(64, 64) == MOTECH_OK && R_HudBegin(0, &view) == MOTECH_OK, "a pass opens");
    R_PluginShutdown();
    bind();
    check(R_HudFill(0.0f, 0.0f, 4.0f, 4.0f, red) == MOTECH_ERR_CONTRACT,
          "no HUD pass survives a shutdown");
}

/** An authored normal that is huge keeps its direction, and one that is not finite counts as none.
 */
static void model_normal_checks(void) {
    static const struct {
        float normal[3];
        float light[3];
        float want;
        const char *what;
    } rows[] = {
        {{1.0e30f, 0.0f, 0.0f},
         {1.0f, 0.0f, 0.0f},
         1.0f,
         "a huge normal facing the light is fully lit"},
        {{-3.0e38f, -3.0e38f, -3.0e38f},
         {-1.0f, -1.0f, -1.0f},
         1.0f,
         "a largest normal keeps its direction"},
        {{INFINITY, 0.0f, 0.0f},
         {1.0f, 0.0f, 0.0f},
         1.0f,
         "an infinite normal keeps the stored colour"},
        {{NAN, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, 1.0f, "a NaN normal keeps the stored colour"},
        {{0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, 1.0f, "a zero normal keeps the stored colour"},
        {{0.0f, 0.0f, 2.0f},
         {1.0f, 0.0f, 0.0f},
         0.0f,
         "a normal facing away from the light is dark"},
    };
    float identity[16];
    R_MatrixIdentity(identity);
    for (size_t r = 0; r < sizeof rows / sizeof *rows; ++r) {
        R_Vertex vertices[3] = {0};
        float normals[3][3];
        for (int i = 0; i < 3; ++i) {
            vertices[i].position[0] = i == 1 ? 1.0f : 0.0f;
            vertices[i].position[1] = i == 2 ? 1.0f : 0.0f;
            for (int c = 0; c < 4; ++c)
                vertices[i].color[c] = 1.0f;
            memcpy(normals[i], rows[r].normal, sizeof normals[i]);
        }
        uint16_t indices[3] = {0, 1, 2};
        Pack_ModelPart part = {.index_count = 3};
        R_MaterialDef material = {0};
        const Pack_Model pack = {.vertices = vertices,
                                 .vertex_count = 3,
                                 .indices = indices,
                                 .index_count = 3,
                                 .parts = &part,
                                 .part_count = 1,
                                 .materials = &material,
                                 .material_count = 1,
                                 .normals = normals};
        const R_ModelHandle model = R_ModelRegister(&pack);
        R_ModelState state = {0};
        state.view = (R_Viewport){0.0f, 0.0f, 64.0f, 64.0f, 0.0f, 1.0f, true};
        memset(state.prim, 255, sizeof state.prim);
        state.lights.enabled = true;
        memcpy(state.lights.diffuse_color, (const float[3]){1.0f, 1.0f, 1.0f},
               sizeof state.lights.diffuse_color);
        const float scale = rows[r].light[1] != 0.0f ? 0.57735026f : 1.0f;
        for (int k = 0; k < 3; ++k)
            state.lights.diffuse_direction[k] = rows[r].light[k] * scale;
        R_FramePacket packet = {0};
        check(model != R_MODEL_INVALID && R_FrameBegin(64, 64) == MOTECH_OK &&
                  R_ViewSet(0, identity, identity) == MOTECH_OK &&
                  R_ModelDrawStatic(model, identity, &state) == MOTECH_OK &&
                  R_FrameEnd(&packet) == MOTECH_OK && packet.list.pass_count == 1,
              rows[r].what);
        if (packet.list.pass_count == 1)
            check(fabsf(packet.list.passes[0].mesh.vertices[0].color[0] - rows[r].want) < 1e-4f,
                  rows[r].what);
        R_FramePacketFree(&packet);
        R_ModelRelease(model);
    }
    check(R_ModelRegister(&(Pack_Model){0}) == R_MODEL_INVALID,
          "a model of no vertices or parts is refused");
}

/** Odd, sliver and empty views of the HUD and the console. */
static void viewport_checks(void) {
    static const float sizes[][2] = {{1.0f, 1.0f}, {1337.0f, 777.0f}, {419.0f, 1999.0f}};
    const uint8_t red[4] = {255, 0, 0, 255};
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; ++i) {
        const float w = sizes[i][0], h = sizes[i][1];
        const R_Viewport view = {0.0f, 0.0f, w, h, 0.0f, 1.0f, true};
        R_Console *console = R_ConsoleOpen();
        R_FramePacket packet = {0};
        R_ConsoleSet(true, "A_\n]");
        check(R_FrameBegin((uint32_t)w, (uint32_t)h) == MOTECH_OK &&
                  R_HudBegin(0, &view) == MOTECH_OK &&
                  R_ConsoleEmit(console, w, h, 1.0) == MOTECH_OK &&
                  R_ConsoleEmit(console, w, h, 2.0) == MOTECH_OK && R_HudEnd() == MOTECH_OK &&
                  R_FrameEnd(&packet) == MOTECH_OK,
              "the console draws into an odd view");
        R_FramePacketFree(&packet);
        R_ConsoleSet(false, "");
        R_ConsoleClose(console);
    }
    const R_Viewport empty[] = {{0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, true},
                                {0.0f, 0.0f, 1.0f, -1.0f, 0.0f, 1.0f, true},
                                {0.0f, 0.0f, NAN, 1.0f, 0.0f, 1.0f, true},
                                {INFINITY, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f, true}};
    for (size_t i = 0; i < sizeof empty / sizeof *empty; ++i)
        check(R_HudBegin(0, &empty[i]) == MOTECH_ERR_INVALID,
              "an empty or non finite view is refused");
    check(R_HudFill(0.0f, 0.0f, 1.0f, 1.0f, red) == MOTECH_ERR_CONTRACT, "and leaves no pass open");
}

/** Null pointers, bad text and empty glyphs. */
static void font_and_glyph_checks(void) {
    size_t count = 7;
    check(R_FontLayout(0, "", 0.0f, 0.0f, 1.0f, NULL, 0, &count) == MOTECH_OK && count == 0,
          "an empty line");
    check(R_FontLayout(0, NULL, 0.0f, 0.0f, 1.0f, NULL, 0, &count) == MOTECH_ERR_INVALID,
          "no text");
    check(R_FontLayout(0, "\xC0\xAF", 0.0f, 0.0f, 1.0f, NULL, 0, &count) == MOTECH_ERR_INVALID,
          "overlong UTF-8");
    check(R_FontLayout(0, "\xE2\x82", 0.0f, 0.0f, 1.0f, NULL, 0, &count) == MOTECH_ERR_INVALID,
          "cut UTF-8");
    check(R_FontLayout(0, "\n", 0.0f, 0.0f, 1.0f, NULL, 0, &count) == MOTECH_ERR_NOT_FOUND,
          "a control character");
    uint8_t rgba[4];
    const uint8_t texel = 0xf0;
    check(!R_GlyphExpandI4(NULL, 1, 1, rgba) && !R_GlyphExpandI4(&texel, 0, 1, rgba) &&
              !R_GlyphExpandI4(&texel, 1, -1, rgba) && !R_GlyphExpandI4(&texel, 1, 1, NULL),
          "no image is expanded from nothing");
    float rect[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    R_GlyphQuadRect(NULL, rect);
    check(rect[0] == 0.0f && rect[3] == 0.0f, "no glyph has no rectangle");
}

/** Broken and crowded lava, and flare decay over values that are not numbers. */
static void light_checks(void) {
    R_LavaScanBegin(1u);
    const float bad[3] = {NAN, 0.0f, 0.0f}, far_out[3] = {1.0e38f, 0.0f, 0.0f};
    const float zero[3] = {0.0f, 0.0f, 0.0f}, unit[3] = {0.0f, 0.0f, 10.0f};
    R_LavaAddTriangle(zero, unit, bad);
    R_LavaAddTriangle(zero, unit, far_out);
    R_LavaAddTriangle(zero, zero, zero);
    check(R_LavaScannedTriangles() == 0, "broken and empty lava is left out");
    for (int i = 0; i < R_LAVA_MAX_CLUSTERS + 8; ++i) {
        const float x = (float)i * R_LAVA_CELL;
        const float a[3] = {x, 0.0f, 0.0f}, b[3] = {x, 0.0f, 10.0f}, c[3] = {x + 10.0f, 0.0f, 0.0f};
        R_LavaAddTriangle(a, b, c);
    }
    R_LavaScanEnd();
    int clusters = 0, picked[R_LAVA_MAX_LIGHTS];
    (void)R_LavaClusters(&clusters);
    check(clusters == R_LAVA_MAX_CLUSTERS && R_LavaMergedTriangles() == 8,
          "a full table merges the rest");
    check(R_LavaSelect(0.0f, 0.0f, 0.0f, picked) <= R_LAVA_MAX_LIGHTS &&
              R_LavaSelect(1.0e38f, 0.0f, 0.0f, picked) == 0 &&
              R_LavaSelect(NAN, 0.0f, 0.0f, picked) == 0,
          "selection stays in bounds");
    R_LavaReset();

    float intensity = 0.0f, radius = 0.0f;
    R_FlareLifetimeDecay(NAN, 10.0f, &intensity, &radius);
    check(intensity == 1.0f && radius == 1.0f, "a flare with no age does not decay");
    R_FlareLifetimeDecay(1.0e38f, 10.0f, &intensity, &radius);
    check(intensity == 0.0f && radius == 0.25f, "a very old flare is out");
}

int main(void) {
    bind();
    font_clear_checks();
    model_normal_checks();
    viewport_checks();
    font_and_glyph_checks();
    light_checks();
    abandoned_pass_checks();
    R_PluginShutdown();
    R_FontClear();
    if (failures) {
        (void)fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    puts("renderer hud, font and lights ok");
    return 0;
}
