/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Test of the renderer plugin on a fake platform, with the r_smp 0 and r_smp 1 checks apart.
 */
#include "renderer/r_draw.h"
#include "renderer/r_plugin.h"
#include "renderer/r_smp.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "sys/sys_thread.h"
#include "test_check.h"
#include "test_matrix.h"

#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_timer.h>
#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { TARGET = 16 };

/* A 9 slice picture whose nine parts each hold one colour of their own, with unlike borders so no part stands in for
 * another: columns of 2, 3 and 1 texels, rows of 1, 2 and 2. SLICE_SCALE target pixels show one border texel. */
enum { SLICE_W = 6, SLICE_H = 5, SLICE_SCALE = 8 };
static const float slice_cut_x[4] = {0, 2, 5, SLICE_W};
static const float slice_cut_y[4] = {0, 1, 3, SLICE_H};

static _Atomic uint32_t rendered, presented, uploads;
static _Atomic size_t last_keep;
static uint32_t size_w, size_h;
/* What the last drawn list was drawn with: the size of its 3D picture, the size of the target, which the platform reads
 * back, and the viewport and scissor of a pass in the picture. A present drains the render thread, so the calling thread
 * reads them after a frame ended. */
static uint32_t drawn_w, drawn_h, shown_w, shown_h;
static R_Viewport drawn_viewport;
static R_Scissor drawn_scissor;
/* The picture calls of the platform. */
static uint32_t samples_set, samples_calls;
static int smooth_set = -1;

/**
 * Fake platform: records the fixed render size.
 *
 * @param width Requested width.
 * @param height Requested height.
 * @return Always true.
 */
static bool fake_set_render_size(uint32_t width, uint32_t height) {
    size_w = width;
    size_h = height;
    return true;
}

/**
 * Fake platform: reports the size last set.
 *
 * @param width Receives the width.
 * @param height Receives the height.
 * @return Always true.
 */
static bool fake_render_target_size(uint32_t *width, uint32_t *height) {
    *width = size_w;
    *height = size_h;
    return true;
}

/** Textures the platform holds, and lists that did not name exactly those with every pass. */
static size_t uploaded_count;
static _Atomic uint32_t strange_tables;

/**
 * Fake platform: counts texture uploads.
 *
 * @param resources Texture table.
 * @param keep Textures kept from the previous table.
 * @return Always true.
 */
static bool fake_update_resources(const R_Mesh *resources, size_t keep) {
    uploaded_count = resources->texture_count;
    atomic_store(&last_keep, keep);
    atomic_fetch_add(&uploads, 1);
    return true;
}

/** While set, the platform refuses every draw and counts it once the refusal is out. */
static _Atomic bool refuse_draws;
static _Atomic uint32_t refusals;

/**
 * Fake platform: counts drawn lists.
 *
 * @param commands List drawn.
 * @return True when the list is valid.
 */
static bool fake_render(const R_CommandList *commands) {
    if (atomic_load(&refuse_draws)) {
        SDL_Delay(5); /* the frame thread is long past its render call when the refusal comes */
        atomic_fetch_add(&refusals, 1);
        return false;
    }
    atomic_fetch_add(&rendered, 1);
    for (size_t i = 0; i < commands->pass_count; ++i)
        if (commands->passes[i].has_mesh && (commands->passes[i].mesh.texture_count != uploaded_count ||
                                             commands->passes[i].mesh.textures != commands->passes[0].mesh.textures))
            atomic_fetch_add(&strange_tables, 1);
    drawn_w = commands->world_width ? commands->world_width : size_w;
    drawn_h = commands->world_height ? commands->world_height : size_h;
    shown_w = size_w;
    shown_h = size_h;
    if (commands->pass_count) {
        /* With a world target the first pass is the world's; without one every pass moves alike. */
        const R_Pass *seen = &commands->passes[commands->world_width ? 0 : commands->pass_count - 1];
        drawn_viewport = seen->viewport;
        drawn_scissor = seen->scissor;
    }
    return R_Validate(commands);
}

/**
 * Fake platform: counts presents.
 *
 * @return Always true.
 */
static bool fake_present(void) {
    atomic_fetch_add(&presented, 1);
    return true;
}

/**
 * Fake platform: a solid grey frame of the render size.
 *
 * @param rgb Receives the pixels.
 * @param width Receives the width.
 * @param height Receives the height.
 * @return True when memory was available.
 */
static bool fake_capture(unsigned char **rgb, uint32_t *width, uint32_t *height) {
    *rgb = malloc((size_t)shown_w * shown_h * 3u);
    if (!*rgb)
        return false;
    memset(*rgb, 0x40, (size_t)shown_w * shown_h * 3u);
    *width = shown_w;
    *height = shown_h;
    return true;
}

/**
 * Fake platform: frees a capture.
 *
 * @param rgb Pixels from fake_capture.
 */
static void fake_free_capture(unsigned char *rgb) {
    free(rgb);
}

/**
 * Finds the texture coordinate a mesh draws at one target pixel position.
 *
 * @param mesh Recorded mesh in clip space.
 * @param target Target width and height in pixels.
 * @param at Position to the right and downward.
 * @param uv Receives the texture coordinate.
 * @return False when no triangle covers the position.
 */
static bool mesh_uv_at(const R_Mesh *mesh, const double target[2], const double at[2], double uv[2]) {
    const double px = at[0], py = at[1];
    for (size_t i = 0; i + 2 < mesh->index_count; i += 3) {
        double x[3], y[3];
        const R_Vertex *corner[3];
        for (size_t k = 0; k < 3; ++k) {
            corner[k] = &mesh->vertices[mesh->indices[i + k]];
            x[k] = ((double)corner[k]->position[0] + 1.0) * 0.5 * target[0];
            y[k] = (1.0 - (double)corner[k]->position[1]) * 0.5 * target[1];
        }
        const double area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
        if (fabs(area) < 0.01)
            continue;
        const double b = ((px - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (py - y[0])) / area;
        const double c = ((x[1] - x[0]) * (py - y[0]) - (px - x[0]) * (y[1] - y[0])) / area;
        if (b < -1e-6 || c < -1e-6 || b + c > 1.0 + 1e-6)
            continue;
        for (size_t k = 0; k < 2; ++k)
            uv[k] = (1.0 - b - c) * (double)corner[0]->uv[k] + b * (double)corner[1]->uv[k] + c * (double)corner[2]->uv[k];
        return true;
    }
    return false;
}

/**
 * Samples an image as a clamped linear sampler does.
 *
 * @param texels RGBA pixels of SLICE_W by SLICE_H.
 * @param uv Texture coordinate.
 * @param rgba Receives the colour.
 */
static void sample_linear(const uint8_t *texels, const double uv[2], double rgba[4]) {
    const double tx = uv[0] * SLICE_W - 0.5, ty = uv[1] * SLICE_H - 0.5;
    const double fx = tx - floor(tx), fy = ty - floor(ty);
    memset(rgba, 0, 4 * sizeof *rgba);
    for (unsigned i = 0; i < 4; ++i) {
        const bool right = i % 2u != 0, below = i / 2u != 0;
        int x = (int)floor(tx) + (right ? 1 : 0), y = (int)floor(ty) + (below ? 1 : 0);
        x = x < 0 ? 0 : x >= SLICE_W ? SLICE_W - 1 : x;
        y = y < 0 ? 0 : y >= SLICE_H ? SLICE_H - 1 : y;
        const double weight = (right ? fx : 1.0 - fx) * (below ? fy : 1.0 - fy);
        for (int ch = 0; ch < 4; ++ch)
            rgba[ch] += weight * texels[(y * SLICE_W + x) * 4 + ch];
    }
}

/**
 * Probes a panel that fills the target: the edges and the middle of every part, half a pixel inside it. A probe is bad
 * when nothing covers it, when it samples another texel than the part mapped onto the target with its outer half texels
 * held, or when the linear sample is not the colour of the part.
 *
 * @param mesh Recorded mesh of the panel.
 * @param texels The picture, nine solid parts.
 * @param colors Colour of each part, row by row.
 * @param size Target size.
 * @return Number of bad probes.
 */
static int bad_slice_probes(const R_Mesh *mesh, const uint8_t *texels, const uint8_t colors[9][4],
                            const TestMatrixSize *size) {
    const double width = size->width, height = size->height;
    const double edge_x[4] = {0, slice_cut_x[1] * SLICE_SCALE,
                              width - (SLICE_W - (double)slice_cut_x[2]) * SLICE_SCALE, width};
    const double edge_y[4] = {0, slice_cut_y[1] * SLICE_SCALE,
                              height - (SLICE_H - (double)slice_cut_y[2]) * SLICE_SCALE, height};
    int bad = 0;
    for (int probe = 0; probe < 9 * 9; ++probe) {
        const int part = probe / 9, column = part % 3, row = part / 3;
        const double w = edge_x[column + 1] - edge_x[column], h = edge_y[row + 1] - edge_y[row];
        const double at_x[3] = {0.5, w * 0.25, w - 0.5}, at_y[3] = {0.5, h * 0.25, h - 0.5};
        const double dx = at_x[probe % 3], dy = at_y[probe % 9 / 3];
        const double target[2] = {width, height}, at[2] = {edge_x[column] + dx, edge_y[row] + dy};
        double uv[2];
        if (!mesh_uv_at(mesh, target, at, uv)) {
            ++bad;
            continue;
        }
        const double left = slice_cut_x[column], right = slice_cut_x[column + 1];
        const double top = slice_cut_y[row], bottom = slice_cut_y[row + 1];
        const double want_x = fmin(fmax(left + (right - left) * dx / w, left + 0.5), right - 0.5);
        const double want_y = fmin(fmax(top + (bottom - top) * dy / h, top + 0.5), bottom - 0.5);
        bool good = fabs(uv[0] * SLICE_W - want_x) < 0.01 && fabs(uv[1] * SLICE_H - want_y) < 0.01;
        double rgba[4];
        sample_linear(texels, uv, rgba);
        for (int ch = 0; ch < 4; ++ch)
            good = good && fabs(rgba[ch] - colors[part][ch]) <= 2.0;
        bad += good ? 0 : 1;
    }
    return bad;
}

/**
 * Counts the visible triangles whose texture coordinate does not change across them on one of the axes. A sampler gets
 * no derivative from such a triangle, and the GPU path then draws nothing for it.
 *
 * @param mesh Recorded mesh of the panel.
 * @param size Target size.
 * @return Number of flat triangles.
 */
static int flat_triangles(const R_Mesh *mesh, const TestMatrixSize *size) {
    const float pixel_x = 2.0f / (float)size->width, pixel_y = 2.0f / (float)size->height;
    int flat = 0;
    for (size_t i = 0; i + 2 < mesh->index_count; i += 3) {
        const R_Vertex *a = &mesh->vertices[mesh->indices[i]], *b = &mesh->vertices[mesh->indices[i + 1]],
                       *c = &mesh->vertices[mesh->indices[i + 2]];
        /* Each triangle is half a rectangle: a to b runs across it and b to c down it. */
        if (fabsf(b->position[0] - a->position[0]) < pixel_x * 0.5f ||
            fabsf(c->position[1] - b->position[1]) < pixel_y * 0.5f)
            continue;
        flat += b->uv[0] != a->uv[0] && c->uv[1] != b->uv[1] ? 0 : 1;
    }
    return flat;
}

/**
 * Records a panel over every matrix size and checks that linear sampling draws each part in its own colour and place, and
 * that the same probes catch a shifted picture, a moved panel, a missing piece and a part painted wrong.
 *
 * @param api The renderer table.
 */
static void nine_slice_linear(const MoTechRendererApi *api) {
    static const uint8_t colors[9][4] = {{255, 0, 0, 255},   {0, 255, 0, 255},   {0, 0, 255, 255},
                                         {255, 255, 0, 255}, {255, 0, 255, 255}, {0, 255, 255, 255},
                                         {255, 255, 255, 255}, {0, 0, 0, 255},   {128, 128, 128, 255}};
    static uint8_t texels[SLICE_W * SLICE_H * 4];
    for (int i = 0; i < SLICE_W * SLICE_H; ++i) {
        const int x = i % SLICE_W, y = i / SLICE_W;
        const int column = (x >= 2) + (x >= 5), row = (y >= 1) + (y >= 3);
        memcpy(&texels[(size_t)i * 4], colors[row * 3 + column], 4);
    }
    const MoTechImage image = {SLICE_W, SLICE_H, texels};
    const MoTechInsets src = {2, 1, 1, 2};
    const MoTechInsets dst = {src.left * SLICE_SCALE, src.top * SLICE_SCALE, src.right * SLICE_SCALE,
                              src.bottom * SLICE_SCALE};
    for (size_t s = 0; s < TEST_MATRIX_SIZE_COUNT; ++s) {
        const TestMatrixSize *size = &test_matrix_sizes[s];
        const MoTech9Slice panel = {{0, 0, (float)size->width, (float)size->height}, dst, &image, src,
                                    {255, 255, 255, 255}};
        R_FramePacket packet = {0};
        Test_Check(R_FrameBegin(size->width, size->height) == MOTECH_OK &&
                       api->draw_9slice(api->self, &panel) == MOTECH_OK && R_FrameEnd(&packet) == MOTECH_OK &&
                       packet.list.pass_count == 1,
                   "a panel over the whole target records one pass");
        const R_Mesh *mesh = &packet.list.passes[0].mesh;
        Test_Check(mesh->materials[0].filter == R_FILTER_LINEAR, "the panel samples linearly");
        Test_Check(bad_slice_probes(mesh, texels, colors, size) == 0, "no part bleeds into another or is out of place");
        Test_Check(flat_triangles(mesh, size) == 0, "every visible piece gives the sampler a derivative");

        R_Vertex shifted[9 * 9 * 4], moved[9 * 9 * 4];
        Test_Check(mesh->vertex_count == sizeof shifted / sizeof *shifted, "nine parts of nine pieces");
        memcpy(shifted, mesh->vertices, sizeof shifted);
        memcpy(moved, mesh->vertices, sizeof moved);
        for (size_t v = 0; v < sizeof shifted / sizeof *shifted; ++v) {
            shifted[v].uv[0] += 1.0f / (float)SLICE_W;
            moved[v].position[0] += 2.0f * 3.0f / (float)size->width;
        }
        R_Mesh wrong = *mesh;
        wrong.vertices = shifted;
        Test_Check(bad_slice_probes(&wrong, texels, colors, size) > 0, "a picture one texel off is caught");
        wrong.vertices = moved;
        Test_Check(bad_slice_probes(&wrong, texels, colors, size) > 0, "a panel three pixels off is caught");
        wrong = *mesh;
        wrong.index_count -= 6;
        Test_Check(bad_slice_probes(&wrong, texels, colors, size) > 0, "a missing piece is caught");
        uint8_t painted[sizeof texels];
        memcpy(painted, texels, sizeof painted);
        memcpy(painted, colors[1], 4);
        Test_Check(bad_slice_probes(mesh, painted, colors, size) > 0, "a corner painted as its edge is caught");
        R_FramePacketFree(&packet);
    }
}

static size_t whole_budget(void) { return SIZE_MAX; }
static size_t no_budget(void) { return 0; }

/**
 * A frame registers each image once, however its draws alternate, and the next frame reads the pixels again: a freed
 * picture can come back at the same address with other pixels.
 *
 * @param api The renderer table.
 */
static void frame_images(const MoTechRendererApi *api) {
    enum { MANY = 70 };
    static uint8_t texels[MANY + 2][4];
    static MoTechImage images[MANY + 2];
    static uint8_t round; /* each run draws pixels the registry has not seen */
    ++round;
    for (int i = 0; i < MANY + 2; ++i) {
        const uint8_t pixel[4] = {(uint8_t)i, round, 77, 255};
        memcpy(texels[i], pixel, sizeof pixel);
        images[i] = (MoTechImage){1, 1, texels[i]};
    }
    const MoTechQuad a = {{0, 0, 1, 1}, {0, 0, 0, 0}, &images[0], {255, 255, 255, 255}};
    const MoTechQuad b = {{1, 0, 1, 1}, {0, 0, 0, 0}, &images[1], {255, 255, 255, 255}};
    const size_t before = R_RegistryTextureCount();
    Test_Check(api->begin_frame(api->self, TARGET, TARGET) == MOTECH_OK && api->draw_quad(api->self, &a) == MOTECH_OK &&
                   api->draw_quad(api->self, &b) == MOTECH_OK,
               "two images are drawn");
    texels[0][2] = 78;
    Test_Check(api->draw_quad(api->self, &a) == MOTECH_OK && api->draw_quad(api->self, &b) == MOTECH_OK,
               "and drawn again in turn");
    Test_Check(R_RegistryTextureCount() == before + 2, "alternating images register each once a frame");
    Test_Check(api->end_frame(api->self) == MOTECH_OK && api->begin_frame(api->self, TARGET, TARGET) == MOTECH_OK &&
                   api->draw_quad(api->self, &a) == MOTECH_OK,
               "the next frame draws the first image");
    Test_Check(R_RegistryTextureCount() == before + 3, "new pixels at the same address are seen in the next frame");
    for (int i = 2; i < MANY + 2; ++i) {
        const MoTechQuad quad = {{0, 0, 1, 1}, {0, 0, 0, 0}, &images[i], {255, 255, 255, 255}};
        Test_Check(api->draw_quad(api->self, &quad) == MOTECH_OK && api->draw_quad(api->self, &quad) == MOTECH_OK,
                   "many images in one frame all draw");
    }
    Test_Check(R_RegistryTextureCount() == before + 3 + MANY && api->end_frame(api->self) == MOTECH_OK,
               "each of them registers once");

    /* Pictures no frame draws are kept while the budget has room, and let go when it has none, however often they were
     * drawn. */
    const size_t drawn = R_RegistryTexelBytes();
    R_PluginImageBudgetSource(whole_budget);
    for (int i = 0; i < 3; ++i)
        Test_Check(api->begin_frame(api->self, TARGET, TARGET) == MOTECH_OK && api->end_frame(api->self) == MOTECH_OK,
                   "a frame with no image");
    Test_Check(R_RegistryTexelBytes() == drawn, "with room they stay");
    R_PluginImageBudgetSource(no_budget);
    for (int i = 0; i < 2; ++i)
        Test_Check(api->begin_frame(api->self, TARGET, TARGET) == MOTECH_OK && api->end_frame(api->self) == MOTECH_OK,
                   "a frame with no image");
    R_PluginImageBudgetSource(nullptr);
    Test_Check(R_RegistryTexelBytes() + (MANY + 2) * sizeof texels[0] <= drawn, "their texels are freed");
}

/**
 * Runs every contract check against one binding of the plugin.
 *
 * @param smp True to draw on the render thread.
 */
static void run(bool smp) {
    const R_HostSys sys = {.present = fake_present,
                           .capture_to_memory = fake_capture,
                           .free_capture = fake_free_capture,
                           .render_target_size = fake_render_target_size,
                           .update_resources = fake_update_resources,
                           .render = fake_render,
                           .set_render_size = fake_set_render_size};
    Test_Check(R_PluginBind(&sys, smp) == MOTECH_OK, "the fake platform binds");
    Test_Check(R_PluginBind(&sys, smp) == MOTECH_ERR_EXISTS, "a second bind is refused");
    const MoTechRendererApi *api = R_RendererApi();
    Test_Check(motech_renderer_api_complete(api), "every callback of the table is set");
    const MoTechPluginInfo info = R_Plugin();
    Test_Check(info.kind == MOTECH_PLUGIN_RENDERER && info.api == api, "the plugin names the renderer table");

    const MoTechQuad dot = {{0, 0, 1, 1}, {0, 0, 0, 0}, nullptr, {1, 2, 3, 255}};
    Test_Check(api->draw_quad(api->self, &dot) != MOTECH_OK, "a draw outside a frame is refused");
    Test_Check(api->end_frame(api->self) != MOTECH_OK, "end outside a frame is refused");
    Test_Check(api->begin_frame(api->self, 0, 8) != MOTECH_OK, "an empty target is refused");
    Test_Check(api->readback_rgba(api->self, nullptr, 0, nullptr, nullptr) != MOTECH_OK, "no readback before a frame");

    const uint32_t before = atomic_load(&rendered);
    Test_Check(api->begin_frame(api->self, TARGET, TARGET) == MOTECH_OK, "a frame begins");
    Test_Check(api->begin_frame(api->self, TARGET, TARGET) != MOTECH_OK, "a second begin is refused");
    Test_Check(api->clear(api->self, (MoTechColor){10, 20, 30, 255}) == MOTECH_OK, "clear");
    Test_Check(api->draw_quad(api->self, &dot) == MOTECH_OK, "a flat quad");

    const uint8_t texels[2 * 2 * 4] = {255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 0, 255};
    const MoTechImage image = {2, 2, texels};
    const MoTechQuad textured = {{2, 2, 4, 4}, {0, 0, 0, 0}, &image, {255, 255, 255, 255}};
    Test_Check(api->draw_quad(api->self, &textured) == MOTECH_OK, "a textured quad");
    const MoTech9Slice panel = {{0, 8, 8, 8}, {1, 1, 1, 1}, &image, {1, 1, 1, 1}, {255, 255, 255, 255}};
    Test_Check(api->draw_9slice(api->self, &panel) == MOTECH_OK, "a 9 slice panel");
    const MoTech9Slice no_image = {{0, 0, 8, 8}, {1, 1, 1, 1}, nullptr, {1, 1, 1, 1}, {255, 255, 255, 255}};
    Test_Check(api->draw_9slice(api->self, &no_image) != MOTECH_OK, "a 9 slice without an image is refused");
    const MoTechCamera bad_zoom = {0, 0, 0};
    Test_Check(api->set_camera(api->self, &bad_zoom) != MOTECH_OK, "a zoom of zero is refused");
    const MoTechCamera zoom = {0, 0, 2};
    Test_Check(api->set_camera(api->self, &zoom) == MOTECH_OK, "a camera zoom");
    Test_Check(api->set_viewport(api->self, (MoTechViewport){8, 8, 8, 8}) == MOTECH_OK, "a viewport");
    static const MoTechVertex tri[3] = {{0, 0, {255, 255, 0, 255}}, {4, 0, {0, 0, 0, 255}}, {0, 4, {0, 0, 0, 255}}};
    const MoTechMesh mesh = {tri, 3, nullptr, 0};
    Test_Check(api->draw_mesh(api->self, &mesh) == MOTECH_OK, "a flat triangle");
    static const MoTechVertex pair[2] = {{0, 0, {1, 1, 1, 255}}, {1, 0, {1, 1, 1, 255}}};
    const MoTechMesh odd = {pair, 2, nullptr, 0};
    Test_Check(api->draw_mesh(api->self, &odd) != MOTECH_OK, "two corners are refused");
    const uint32_t outside[3] = {0, 1, 7};
    const MoTechMesh stray = {tri, 3, outside, 3};
    Test_Check(api->draw_mesh(api->self, &stray) != MOTECH_OK, "an index past the vertices is refused");
    Test_Check(api->end_frame(api->self) == MOTECH_OK, "the frame ends and presents");
    Test_Check(api->draw_quad(api->self, &dot) != MOTECH_OK, "a draw after the end is refused");

    uint32_t w = 0, h = 0;
    uint8_t tiny[4];
    Test_Check(api->readback_rgba(api->self, nullptr, 0, &w, &h) == MOTECH_ERR_FULL && w == TARGET && h == TARGET,
               "readback reports the size first");
    Test_Check(api->readback_rgba(api->self, tiny, sizeof tiny, &w, &h) == MOTECH_ERR_FULL, "a small buffer is refused");
    uint8_t picture[TARGET * TARGET * 4];
    Test_Check(api->readback_rgba(api->self, picture, sizeof picture, &w, &h) == MOTECH_OK && picture[0] == 0x40 &&
                   picture[3] == 255,
               "readback returns RGBA with an opaque alpha");

    /* The same recording leaves as an immutable packet through R_FrameEnd. */
    R_FramePacket packet = {0};
    Test_Check(R_FrameEnd(&packet) != MOTECH_OK, "R_FrameEnd outside a frame is refused");
    Test_Check(R_FrameBegin(TARGET, TARGET) == MOTECH_OK && api->draw_quad(api->self, &textured) == MOTECH_OK,
               "a second frame records a textured quad");
    R_Pass late;
    R_PassInit(&late);
    Test_Check(R_FramePass(&late) != MOTECH_OK, "a native pass after a 2D draw is refused");
    Test_Check(R_FrameEnd(&packet) == MOTECH_OK && packet.list.pass_count == 1, "R_FrameEnd captures one pass");
    R_FramePacketFree(&packet);

    Test_Check(R_FrameBegin(TARGET, TARGET) == MOTECH_OK, "a frame with a native pass first");
    R_Pass world;
    R_PassInit(&world);
    world.clear_flags = R_CLEAR_ALL;
    Test_Check(R_FramePass(&world) == MOTECH_OK && api->draw_quad(api->self, &dot) == MOTECH_OK,
               "a native pass then a 2D draw");
    Test_Check(R_FrameEnd(&packet) == MOTECH_OK && packet.list.pass_count == 2, "the packet holds both passes");
    R_FramePacketFree(&packet);

    /* A preview is recorded with the world and drawn over the menu, whatever was recorded after it. */
    Test_Check(R_FrameBegin(TARGET, TARGET) == MOTECH_OK, "a frame with an overlay");
    R_Pass preview, above;
    R_PassInit(&preview);
    preview.clear_flags = R_CLEAR_NONE;
    preview.overlay = true;
    R_PassInit(&above);
    above.clear_flags = R_CLEAR_NONE;
    Test_Check(R_FramePass(&world) == MOTECH_OK && R_FramePass(&preview) == MOTECH_OK && R_FramePass(&above) == MOTECH_OK &&
                   R_FramePass(&preview) == MOTECH_OK && api->draw_quad(api->self, &dot) == MOTECH_OK,
               "the world, a preview, another world pass, a second part of the preview and a 2D draw");
    Test_Check(R_FrameEnd(&packet) == MOTECH_OK && packet.list.pass_count == 5 && !packet.list.passes[0].overlay &&
                   !packet.list.passes[1].overlay && packet.list.passes[1].clear_flags == R_CLEAR_NONE &&
                   packet.list.passes[2].has_mesh && packet.list.passes[3].overlay && packet.list.passes[4].overlay,
               "the preview is drawn last, over the 2D draw");
    Test_Check(packet.list.passes[3].clear_flags == R_CLEAR_DEPTH && packet.list.passes[4].clear_flags == R_CLEAR_NONE,
               "the parts of a preview share one depth, cleared of the world");
    R_FramePacketFree(&packet);

    /* The panel geometry is recorded the same way on either binding, so one of them covers it. */
    if (!smp)
        nine_slice_linear(api);
    frame_images(api);

    R_PluginShutdown();
    Test_Check(atomic_load(&rendered) > before && atomic_load(&presented) >= 1 && atomic_load(&uploads) >= 1,
               "the platform drew, presented and uploaded");
}

/**
 * Draws and presents one frame with a textured quad.
 *
 * @param api The renderer table.
 */
static void textured_frame(const MoTechRendererApi *api) {
    static const uint8_t texels[2 * 2 * 4] = {255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 0, 255};
    static const MoTechImage image = {2, 2, texels};
    const MoTechQuad quad = {{2, 2, 4, 4}, {0, 0, 0, 0}, &image, {255, 255, 255, 255}};
    Test_Check(api->begin_frame(api->self, TARGET, TARGET) == MOTECH_OK, "a live frame begins");
    Test_Check(api->draw_quad(api->self, &quad) == MOTECH_OK, "a live textured quad");
    Test_Check(api->end_frame(api->self) == MOTECH_OK, "a live frame ends");
}

/**
 * Switches the render thread on and off on a bound plugin, then marks the texture table dirty and checks that the next
 * frame uploads every texture again from the first.
 *
 * @param start_smp The setting the plugin binds with.
 */
static void live_switch(bool start_smp) {
    const R_HostSys sys = {.present = fake_present,
                           .capture_to_memory = fake_capture,
                           .free_capture = fake_free_capture,
                           .render_target_size = fake_render_target_size,
                           .update_resources = fake_update_resources,
                           .render = fake_render,
                           .set_render_size = fake_set_render_size};
    char error[128] = "";
    Test_Check(R_PluginBind(&sys, start_smp) == MOTECH_OK, "the live platform binds");
    Test_Check(R_PluginSmp() == start_smp, "the plugin reports the binding it started with");
    const MoTechRendererApi *api = R_RendererApi();
    textured_frame(api);

    uint32_t drawn = atomic_load(&rendered);
    Test_Check(R_PluginSetSmp(!start_smp, error, sizeof error) == MOTECH_OK, "the render thread switches live");
    Test_Check(R_PluginSmp() == !start_smp, "the plugin follows the switch");
    textured_frame(api);
    textured_frame(api);
    R_SmpDrain();
    Test_Check(atomic_load(&rendered) == drawn + 2, "both frames after the switch were drawn");

    drawn = atomic_load(&rendered);
    Test_Check(R_PluginSetSmp(start_smp, error, sizeof error) == MOTECH_OK && R_PluginSmp() == start_smp,
               "the render thread switches back");
    textured_frame(api);
    R_SmpDrain();
    Test_Check(atomic_load(&rendered) == drawn + 1, "the frame after switching back was drawn");
    Test_Check(R_PluginSetSmp(start_smp, error, sizeof error) == MOTECH_OK, "the same setting is a no-op");

    /* A frame in flight refuses the switch. */
    Test_Check(api->begin_frame(api->self, TARGET, TARGET) == MOTECH_OK, "a frame is open");
    Test_Check(R_PluginSetSmp(!start_smp, error, sizeof error) == MOTECH_ERR_INVALID && R_PluginSmp() == start_smp,
               "a switch inside a frame is refused and changes nothing");
    Test_Check(error[0] != '\0', "the refusal says why");
    Test_Check(api->end_frame(api->self) == MOTECH_OK, "the frame ends");

    /* A new device or a remount marks the table dirty: the next frame uploads from the first texture. */
    const uint32_t uploaded = atomic_load(&uploads);
    textured_frame(api);
    Test_Check(atomic_load(&uploads) == uploaded, "a clean table uploads nothing");
    R_PluginTexturesDirty();
    textured_frame(api);
    R_SmpDrain();
    Test_Check(atomic_load(&uploads) == uploaded + 1 && atomic_load(&last_keep) == 0,
               "the dirty table uploads every texture again on the next frame");
    textured_frame(api);
    Test_Check(atomic_load(&uploads) == uploaded + 1, "the table is clean again after the upload");
    R_PluginShutdown();
}

/**
 * A frame whose draw the platform refuses fails itself, and nothing of it is in flight when it ends. The next is whole.
 *
 * @param smp True to draw on the render thread.
 */
static void refused_frame(bool smp) {
    const R_HostSys sys = {.present = fake_present,
                           .capture_to_memory = fake_capture,
                           .free_capture = fake_free_capture,
                           .render_target_size = fake_render_target_size,
                           .update_resources = fake_update_resources,
                           .render = fake_render,
                           .set_render_size = fake_set_render_size};
    Test_Check(R_PluginBind(&sys, smp) == MOTECH_OK, "the platform binds");
    const MoTechRendererApi *api = R_RendererApi();
    textured_frame(api);
    const MoTechQuad dot = {{0, 0, 1, 1}, {0, 0, 0, 0}, nullptr, {1, 2, 3, 255}};
    for (uint32_t round = 1; round <= 3; ++round) {
        atomic_store(&refusals, 0);
        atomic_store(&refuse_draws, true);
        Test_Check(api->begin_frame(api->self, TARGET, TARGET) == MOTECH_OK && api->draw_quad(api->self, &dot) == MOTECH_OK,
                   "a frame is recorded");
        Test_Check(api->end_frame(api->self) == MOTECH_ERR_IO, "the frame that was refused is the one that fails");
        Test_Check(atomic_load(&refusals) == 1, "and its draw is over when it ends");
        atomic_store(&refuse_draws, false);
        textured_frame(api);
    }
    R_PluginShutdown();
}

enum { LATE_TEXTURES = 4000 };
static _Atomic bool textures_done;

/** Registers textures as fast as it can, while the frame thread builds its lists. */
static int register_textures(void *context) {
    (void)context;
    for (uint32_t i = 0; i < LATE_TEXTURES; ++i) {
        const uint8_t pixel[4] = {(uint8_t)i, (uint8_t)(i >> 8u), 201, 9};
        Test_Check(R_RegisterTexture(1, 1, pixel) != R_TEXTURE_NONE, "a texture registers from another thread");
    }
    atomic_store(&textures_done, true);
    return 0;
}

/**
 * Another thread registers textures while frames of a native pass under 2D draws are built. Every pass of a list names the
 * one table the platform took.
 *
 * @param smp True to draw on the render thread.
 */
static void growing_registry(bool smp) {
    const R_HostSys sys = {.present = fake_present,
                           .capture_to_memory = fake_capture,
                           .free_capture = fake_free_capture,
                           .render_target_size = fake_render_target_size,
                           .update_resources = fake_update_resources,
                           .render = fake_render,
                           .set_render_size = fake_set_render_size};
    Test_Check(R_PluginBind(&sys, smp) == MOTECH_OK, "the platform binds");
    const MoTechRendererApi *api = R_RendererApi();
    static const uint8_t texels[4] = {7, 7, 7, 255};
    static const MoTechImage image = {1, 1, texels};
    const MoTechQuad quad = {{2, 2, 4, 4}, {0, 0, 0, 0}, &image, {255, 255, 255, 255}};
    const uint32_t corners[3] = {0, 1, 2};
    const R_Vertex triangle[3] = {{.color = {1, 1, 1, 1}}, {.color = {1, 1, 1, 1}}, {.color = {1, 1, 1, 1}}};
    const R_Material flat = {.texture_index = R_TEXTURE_NONE};
    const R_Batch batch = {.index_count = 3};
    R_RegistryClear();
    atomic_store(&strange_tables, 0);
    atomic_store(&textures_done, false);
    Sys_Thread *worker = Sys_ThreadStart("textures", register_textures, nullptr);
    Test_Check(worker != nullptr, "the other thread starts");
    for (bool last = false; !last;) {
        last = atomic_load(&textures_done);
        Test_Check(api->begin_frame(api->self, TARGET, TARGET) == MOTECH_OK, "a frame begins");
        R_Pass world;
        R_PassInit(&world);
        world.clear_flags = R_CLEAR_ALL;
        world.has_mesh = true;
        world.mesh = (R_Mesh){.vertices = triangle,
                              .vertex_count = 3,
                              .indices = corners,
                              .index_count = 3,
                              .materials = &flat,
                              .material_count = 1,
                              .batches = &batch,
                              .batch_count = 1};
        Test_Check(R_FrameTextures(&world.mesh.textures, &world.mesh.texture_count) == MOTECH_OK &&
                       R_FramePass(&world) == MOTECH_OK && api->draw_quad(api->self, &quad) == MOTECH_OK,
                   "a native pass and a 2D draw are recorded");
        Test_Check(api->end_frame(api->self) == MOTECH_OK, "the frame is drawn");
    }
    (void)Sys_ThreadJoin(worker);
    Test_Check(atomic_load(&strange_tables) == 0, "every pass of a list names the table the platform holds");
    R_PluginShutdown();
    R_RegistryClear();
}

/** SDL's allocator as it was before startup_thread_failure replaced it. */
static SDL_malloc_func sdl_malloc;
static SDL_calloc_func sdl_calloc;

/** Set once SDL copied the render thread's name, which SDL_CreateThread does before it allocates the thread. */
static bool render_thread_asked;

/**
 * SDL malloc that notes the copy of the render thread's name.
 *
 * @param size Bytes asked for.
 * @return What SDL's own allocator gives.
 */
static void *SDLCALL watch_malloc(size_t size) {
    render_thread_asked = render_thread_asked || size == sizeof "render";
    return sdl_malloc(size);
}

/**
 * SDL calloc that refuses everything after the render thread's name was copied, so that thread is not created.
 *
 * @param count Elements asked for.
 * @param size Bytes of one element.
 * @return NULL after the name was copied, else what SDL's own allocator gives.
 */
static void *SDLCALL refuse_render_thread(size_t count, size_t size) {
    return render_thread_asked ? nullptr : sdl_calloc(count, size);
}

/**
 * Binds with r_smp 1 while SDL cannot create the render thread, then again once it can.
 */
static void startup_thread_failure(void) {
    const R_HostSys sys = {.present = fake_present,
                           .capture_to_memory = fake_capture,
                           .free_capture = fake_free_capture,
                           .render_target_size = fake_render_target_size,
                           .update_resources = fake_update_resources,
                           .render = fake_render,
                           .set_render_size = fake_set_render_size};
    SDL_realloc_func sdl_realloc;
    SDL_free_func sdl_free;
    SDL_GetMemoryFunctions(&sdl_malloc, &sdl_calloc, &sdl_realloc, &sdl_free);
    Test_Check(SDL_SetMemoryFunctions(watch_malloc, refuse_render_thread, sdl_realloc, sdl_free),
               "the render thread is made to fail");
    Test_Check(R_PluginBind(&sys, true) == MOTECH_OK, "the platform binds without a render thread");
    Test_Check(!R_PluginSmp(), "a render thread that did not start is not reported");
    const uint32_t drawn = atomic_load(&rendered);
    textured_frame(R_RendererApi());
    Test_Check(atomic_load(&rendered) == drawn + 1, "the frame is drawn on the calling thread");
    R_PluginShutdown();
    Test_Check(SDL_SetMemoryFunctions(sdl_malloc, sdl_calloc, sdl_realloc, sdl_free), "threads can start again");
    Test_Check(R_PluginBind(&sys, true) == MOTECH_OK && R_PluginSmp(), "a started render thread is reported");
    R_PluginShutdown();
}

/** The pictures of the replay parity test: what the platform was asked to draw, laid out draw by draw. */
static struct {
    R_Vertex vertices[64];
    float projection[64][16];
    size_t count;
    size_t passes;
    bool clears_depth;
} shown;

/**
 * Fake platform: validates a list and writes down its triangles in order, each corner with the matrix that draws it.
 *
 * @param commands List drawn.
 * @return True when the list is valid.
 */
static bool fake_render_shown(const R_CommandList *commands) {
    if (!R_Validate(commands))
        return false;
    shown.count = 0;
    shown.passes = commands->pass_count;
    shown.clears_depth = false;
    for (size_t p = 0; p < commands->pass_count; ++p) {
        const R_Pass *pass = &commands->passes[p];
        shown.clears_depth = shown.clears_depth || (p > 0 && (pass->clear_flags & (uint32_t)R_CLEAR_DEPTH) != 0);
        for (size_t i = 0; pass->has_mesh && i < pass->mesh.index_count; ++i, ++shown.count) {
            Test_Check(shown.count < 64, "the parity picture fits");
            shown.vertices[shown.count] = pass->mesh.vertices[pass->mesh.indices[i]];
            memcpy(shown.projection[shown.count], pass->projection.matrix, sizeof shown.projection[0]);
        }
    }
    return true;
}

/**
 * Every replay of a frame draws the corners of its first picture in the same order, bit for bit: passes that join, passes
 * that do not, an overlay over the 2D draws and a texture that joins the table between two replays. A late latch turns the
 * world of its own picture and leaves the next one as built.
 */
static void replay_parity(void) {
    const R_HostSys sys = {.present = fake_present,
                           .capture_to_memory = fake_capture,
                           .free_capture = fake_free_capture,
                           .render_target_size = fake_render_target_size,
                           .update_resources = fake_update_resources,
                           .render = fake_render_shown,
                           .set_render_size = fake_set_render_size};
    Test_Check(R_PluginBind(&sys, false) == MOTECH_OK, "the parity platform binds");
    const MoTechRendererApi *api = R_RendererApi();
    const MoTechQuad dot = {{0, 0, 1, 1}, {0, 0, 0, 0}, nullptr, {1, 2, 3, 255}};
    const uint32_t indices[3] = {0, 1, 2};
    const R_Batch batch = {.index_count = 3};
    const R_Material material = {.texture_index = R_TEXTURE_NONE};
    static R_Vertex corners[6][3];
    Test_Check(R_FrameBegin(TARGET, TARGET) == MOTECH_OK, "a frame begins");
    for (int i = 0; i < 6; ++i) {
        for (int k = 0; k < 3; ++k)
            corners[i][k] = (R_Vertex){.position = {(float)i, (float)k, 0.5f}, .color = {1, 1, 1, 1}};
        R_Pass pass;
        R_PassInit(&pass);
        /* A perspective matrix, so the latch turns it. Passes 0 to 2 and 3 to 4 join, pass 5 is an overlay. */
        pass.projection.matrix[11] = 1.0f;
        pass.projection.matrix[15] = i < 3 ? 0.0f : 0.5f;
        pass.view = 1;
        pass.overlay = i == 5;
        pass.has_mesh = true;
        pass.mesh = (R_Mesh){.vertices = corners[i], .vertex_count = 3, .indices = indices, .index_count = 3,
                             .materials = &material, .material_count = 1, .batches = &batch, .batch_count = 1};
        Test_Check(R_FramePass(&pass) == MOTECH_OK, "a native pass is recorded");
    }
    Test_Check(api->draw_quad(api->self, &dot) == MOTECH_OK && api->end_frame(api->self) == MOTECH_OK, "the frame presents");
    static typeof(shown) first;
    first = shown;
    Test_Check(first.passes == 4 && first.count == 18 + 6 && first.clears_depth,
               "two joined worlds, the 2D and an overlay on a clear depth");
    for (int i = 0; i < 40; ++i) {
        const bool turned = i % 3 == 1;
        Test_Check(R_FrameReplay(TARGET, TARGET) == MOTECH_OK && api->draw_quad(api->self, &dot) == MOTECH_OK, "a replay begins");
        if (i == 20) {
            const uint8_t texel[4] = {1, 2, 3, 4};
            Test_Check(R_RegisterTexture(1, 1, texel) != R_TEXTURE_NONE, "a texture joins the table");
        }
        if (turned)
            Test_Check(R_FrameLatch(0, 0.1, 0.05) == MOTECH_OK, "a replay latches a turn");
        Test_Check(api->end_frame(api->self) == MOTECH_OK, "a replay presents");
        Test_Check(shown.passes == first.passes && shown.count == first.count && shown.clears_depth &&
                       memcmp((const unsigned char *)shown.vertices, (const unsigned char *)first.vertices,
                              sizeof first.vertices) == 0,
                   "a replay draws the corners of the first picture, bit for bit");
        const size_t world = 15, same = turned ? world : 0;
        Test_Check(memcmp((const unsigned char *)shown.projection[same], (const unsigned char *)first.projection[same],
                          (first.count - same) * sizeof first.projection[0]) == 0,
                   "a picture that is not latched has the first picture's view, and a latch leaves the 2D and the overlay");
        Test_Check(!turned || memcmp((const unsigned char *)shown.projection[0],
                                     (const unsigned char *)first.projection[0], sizeof first.projection[0]) != 0,
                   "a latch turns the world");
    }
    R_PluginShutdown();
}

/**
 * Replays the passes of a finished frame at any number of presents a second: every replay draws and presents once, the
 * 2D draws of each replay are its own, a changed target is refused and a frame ended into a packet keeps nothing.
 *
 * @param smp True to draw on the render thread.
 */
static void replay(bool smp) {
    const R_HostSys sys = {.present = fake_present,
                           .capture_to_memory = fake_capture,
                           .free_capture = fake_free_capture,
                           .render_target_size = fake_render_target_size,
                           .update_resources = fake_update_resources,
                           .render = fake_render,
                           .set_render_size = fake_set_render_size};
    Test_Check(R_PluginBind(&sys, smp) == MOTECH_OK, "the replay platform binds");
    const MoTechRendererApi *api = R_RendererApi();
    const MoTechQuad dot = {{0, 0, 1, 1}, {0, 0, 0, 0}, nullptr, {1, 2, 3, 255}};
    Test_Check(R_FrameReplay(TARGET, TARGET) != MOTECH_OK, "no replay before a frame finished");
    Test_Check(R_FrameBegin(TARGET, TARGET) == MOTECH_OK, "a frame begins");
    R_Pass world;
    R_PassInit(&world);
    world.clear_flags = R_CLEAR_ALL;
    Test_Check(R_FramePass(&world) == MOTECH_OK && api->draw_quad(api->self, &dot) == MOTECH_OK, "a pass and a quad");
    Test_Check(!R_FrameReplayable(), "a frame in flight is not replayable");
    Test_Check(api->end_frame(api->self) == MOTECH_OK, "the frame presents");
    Test_Check(R_FrameReplayable(), "a finished frame is replayable");
    R_SmpDrain();
    /* the display rates of the cartridge frame, the odd ones and a very fast one: each replay is one more present */
    const unsigned counts[] = {30, 37, 60, 120, 240, 984};
    for (size_t c = 0; c < sizeof counts / sizeof counts[0]; ++c) {
        const uint32_t drawn = atomic_load(&rendered);
        for (unsigned i = 0; i < counts[c]; ++i) {
            Test_Check(R_FrameReplay(TARGET, TARGET) == MOTECH_OK, "a replay begins");
            Test_Check(R_FrameReplay(TARGET, TARGET) != MOTECH_OK, "a second replay inside a frame is refused");
            Test_Check(api->draw_quad(api->self, &dot) == MOTECH_OK, "a replay draws its own 2D");
            Test_Check(api->end_frame(api->self) == MOTECH_OK, "a replay presents");
        }
        R_SmpDrain();
        /* Inline every replay draws. The render thread may replace a frame it did not take yet, so it draws one to all. */
        const uint32_t made = atomic_load(&rendered) - drawn;
        Test_Check(smp ? (made >= 1 && made <= counts[c]) : made == counts[c], "every replay drew one frame");
    }
    Test_Check(R_FrameReplay(TARGET + 1, TARGET) != MOTECH_OK && R_FrameReplay(TARGET, 1999) != MOTECH_OK,
               "a changed target size is refused");
    /* A menu only frame has no native pass, and it replays all the same so the menus present at every display rate. */
    Test_Check(R_FrameBegin(TARGET, TARGET) == MOTECH_OK && api->draw_quad(api->self, &dot) == MOTECH_OK &&
                   api->end_frame(api->self) == MOTECH_OK,
               "a menu only frame presents");
    Test_Check(R_FrameReplayable(), "a menu only frame is replayable");
    for (unsigned i = 0; i < 120; ++i)
        Test_Check(R_FrameReplay(TARGET, TARGET) == MOTECH_OK && api->draw_quad(api->self, &dot) == MOTECH_OK &&
                       api->end_frame(api->self) == MOTECH_OK,
                   "a menu only frame replays at any rate");
    R_FramePacket packet = {0};
    Test_Check(R_FrameBegin(TARGET, TARGET) == MOTECH_OK && R_FrameEnd(&packet) == MOTECH_OK, "a packet frame ends");
    R_FramePacketFree(&packet);
    Test_Check(R_FrameReplay(TARGET, TARGET) != MOTECH_OK, "a frame ended into a packet keeps no passes");
    R_PluginShutdown();
}

/**
 * Fake platform: records the sample count.
 *
 * @param samples Samples of each pixel.
 * @return Always true.
 */
static bool fake_set_msaa(uint32_t samples) {
    samples_set = samples;
    ++samples_calls;
    return true;
}

/**
 * Fake platform: records the output filter.
 *
 * @param on 1 for the smooth filter.
 * @return Always true.
 */
static bool fake_set_world_smooth(int on) {
    smooth_set = on;
    return true;
}

/**
 * Draws one frame of a size whose last quad fills the right half of it.
 *
 * @param width Frame width.
 * @param height Frame height.
 * @return The status of the end of the frame.
 */
static int half_frame(uint32_t width, uint32_t height) {
    static const R_Vertex corners[3] = {{.position = {0.0f, 0.0f, 0.0f}},
                                        {.position = {1.0f, 0.0f, 0.0f}},
                                        {.position = {0.0f, 1.0f, 0.0f}}};
    static const uint32_t order[3] = {0, 1, 2};
    static const R_Material material = {.texture_index = R_TEXTURE_NONE};
    static const R_Batch batch = {.index_count = 3};
    const uint32_t left = width / 2u, right = width - left;
    R_Pass world;
    R_PassInit(&world);
    world.viewport = (R_Viewport){(float)left, 0.0f, (float)right, (float)height, 0.0f, 1.0f, true};
    world.scissor = (R_Scissor){(int32_t)left, 0, right, height, true};
    world.has_mesh = true;
    world.mesh = (R_Mesh){.vertices = corners,
                          .vertex_count = 3,
                          .indices = order,
                          .index_count = 3,
                          .materials = &material,
                          .material_count = 1,
                          .batches = &batch,
                          .batch_count = 1};
    const MoTechRendererApi *api = R_RendererApi();
    const MoTechQuad full = {{0, 0, (float)width, (float)height}, {0, 0, 0, 0}, nullptr, {9, 9, 9, 255}};
    Test_Check(api->begin_frame(api->self, width, height) == MOTECH_OK && R_FramePass(&world) == MOTECH_OK,
               "a picture frame begins with its world");
    Test_Check(api->set_viewport(api->self, (MoTechViewport){(int32_t)(width / 2), 0, (int32_t)(width - width / 2),
                                                             (int32_t)height}) == MOTECH_OK &&
                   api->draw_quad(api->self, &full) == MOTECH_OK,
               "a quad in the right half");
    return api->end_frame(api->self);
}

/** A size in pixels. */
typedef struct Extent {
    uint32_t w, h;
} Extent;

/**
 * Checks that a frame of a size is drawn at a target size, with its right half scaled to it and the frame size put back.
 *
 * @param size Frame size.
 * @param target Size the picture is drawn at.
 */
static void draws_at(Extent size, Extent target) {
    const uint32_t width = size.w, height = size.h, target_w = target.w, target_h = target.h;
    Test_Check(half_frame(width, height) == MOTECH_OK, "the picture frame presents");
    if (drawn_w != target_w || drawn_h != target_h)
        (void)fprintf(stderr, "%ux%u drew at %ux%u, wanted %ux%u\n", width, height, drawn_w, drawn_h, target_w, target_h);
    Test_Check(drawn_w == target_w && drawn_h == target_h, "the picture has the size its settings ask");
    /* The first pixel whose centre does not lie before the scaled edge of the half. */
    const uint32_t left = (uint32_t)ceil((double)(width / 2) * target_w / width - 0.5);
    Test_Check(drawn_scissor.x == (int32_t)left && (uint32_t)drawn_scissor.x + drawn_scissor.width == target_w &&
                   drawn_scissor.y == 0 && drawn_scissor.height == target_h,
               "the scissor follows the target");
    Test_Check(fabsf(drawn_viewport.x + drawn_viewport.width - (float)target_w) < 0.01f &&
                   fabsf(drawn_viewport.height - (float)target_h) < 0.01f,
               "the viewport follows the target");
    Test_Check(size_w == width && size_h == height, "the frame size is back after the present");
    uint32_t read_w = 0, read_h = 0;
    Test_Check(R_RendererApi()->readback_rgba(nullptr, nullptr, 0, &read_w, &read_h) == MOTECH_ERR_FULL &&
                   read_w == shown_w && read_h == shown_h,
               "the readback has the size of the target");
}

/**
 * Sets one cvar of the engine.
 *
 * @param engine The engine.
 * @param name Cvar name.
 * @param value Cvar text.
 */
static void set_cvar(MoTechEngine *engine, const char *name, const char *value) {
    Test_Check(motech_cvar_set(motech_engine_cvars(engine), name, value) == MOTECH_OK, "a picture cvar sets");
}

/**
 * The four picture settings on a bound engine: render resolution, anti-aliasing method and level and the output blur.
 *
 * @param smp True to draw on the render thread.
 */
static void picture_settings(bool smp) {
    const R_HostSys sys = {.present = fake_present,
                           .capture_to_memory = fake_capture,
                           .free_capture = fake_free_capture,
                           .render_target_size = fake_render_target_size,
                           .update_resources = fake_update_resources,
                           .render = fake_render,
                           .set_msaa = fake_set_msaa,
                           .set_world_smooth = fake_set_world_smooth,
                           .set_render_size = fake_set_render_size};
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine != nullptr && Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK, "an engine with cvars");
    Sys_EngineBind(engine);
    Test_Check(R_PluginBind(&sys, smp) == MOTECH_OK, "the picture platform binds");
    samples_calls = 0;
    smooth_set = -1;

    /* The defaults draw at the frame's own size, unsmoothed, and leave the samples to the live settings. */
    draws_at((Extent){1337, 777}, (Extent){1337, 777});
    Test_Check(samples_calls == 0 && smooth_set == 0, "the defaults touch no sample count");

    /* 240 lines keep the aspect of the frame, whatever its size. */
    set_cvar(engine, "r_renderLines", "240");
    draws_at((Extent){1337, 777}, (Extent){413, 240});
    draws_at((Extent){419, 1999}, (Extent){50, 240});
    draws_at((Extent){20000, 10984}, (Extent){437, 240});
    Test_Check(samples_calls == 0 && smooth_set == 0, "the resolution changes no other setting");

    /* The blur is the output filter alone: the size stays. */
    set_cvar(engine, "r_renderScaleSmooth", "1");
    draws_at((Extent){1337, 777}, (Extent){413, 240});
    Test_Check(smooth_set == 1 && samples_calls == 0, "the blur changes no other setting");

    /* A level under msaa is the platform's: the live settings hold it, the size stays. */
    set_cvar(engine, "r_aaMethod", "msaa");
    set_cvar(engine, "r_msaa", "4");
    draws_at((Extent){1337, 777}, (Extent){413, 240});
    Test_Check(samples_calls == 0, "msaa leaves the samples to the live settings");

    /* Supersampling draws level times the pixels with one sample each, over the chosen lines. */
    set_cvar(engine, "r_aaMethod", "ssaa");
    draws_at((Extent){1337, 777}, (Extent){826, 480});
    Test_Check(samples_set == 1 && smooth_set == 1, "supersampling draws one sample and keeps the blur");
    set_cvar(engine, "r_renderLines", "0");
    draws_at((Extent){1337, 777}, (Extent){2674, 1554});
    set_cvar(engine, "r_renderScaleSmooth", "0");
    draws_at((Extent){1337, 777}, (Extent){2674, 1554});
    Test_Check(smooth_set == 1, "a supersampled picture past the frame is averaged down with the blur off");
    set_cvar(engine, "r_renderLines", "240");
    draws_at((Extent){1337, 777}, (Extent){826, 480});
    Test_Check(smooth_set == 0, "a supersampled picture under the frame follows the blur");
    set_cvar(engine, "r_renderLines", "0");
    set_cvar(engine, "r_msaa", "2");
    draws_at((Extent){1337, 777}, (Extent){1891, 1099});
    set_cvar(engine, "r_msaa", "8");
    draws_at((Extent){3840, 2160}, (Extent){8192, 4608});       /* the longest side stops at the supersample limit */
    draws_at((Extent){20000, 10984}, (Extent){20000, 10984});   /* a frame past the limit keeps its own size */
    set_cvar(engine, "r_msaa", "0");
    draws_at((Extent){419, 1999}, (Extent){419, 1999});

    /* Leaving supersampling gives the platform its level back once. */
    set_cvar(engine, "r_msaa", "4");
    set_cvar(engine, "r_aaMethod", "msaa");
    const uint32_t calls = samples_calls;
    draws_at((Extent){1337, 777}, (Extent){1337, 777});
    Test_Check(samples_calls == calls + 1 && samples_set == 4, "msaa takes the level back");
    draws_at((Extent){1337, 777}, (Extent){1337, 777});
    Test_Check(samples_calls == calls + 1, "and only once");

    /* A replay at any present rate draws the recorded passes at the chosen lines, never scaling them twice. */
    set_cvar(engine, "r_renderLines", "240");
    const MoTechRendererApi *api = R_RendererApi();
    Test_Check(half_frame(1337, 777) == MOTECH_OK, "a world frame presents");
    const unsigned rates[] = {37, 984};
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r)
        for (unsigned i = 0; i < rates[r]; ++i)
            Test_Check(R_FrameReplay(1337, 777) == MOTECH_OK && api->end_frame(api->self) == MOTECH_OK &&
                           drawn_w == 413 && drawn_h == 240 && size_w == 1337,
                       "a replay draws at the chosen lines");
    R_PluginShutdown();

    /* A platform that cannot set samples refuses supersampling and draws nothing. */
    R_HostSys bare = sys;
    bare.set_msaa = nullptr;
    set_cvar(engine, "r_aaMethod", "ssaa");
    Test_Check(R_PluginBind(&bare, smp) == MOTECH_OK, "a platform with no sample call binds");
    uint32_t before = atomic_load(&rendered);
    Test_Check(half_frame(64, 48) == MOTECH_ERR_UNSUPPORTED, "supersampling is refused");
    R_SmpDrain();
    Test_Check(atomic_load(&rendered) == before, "a refused frame is not drawn");
    R_PluginShutdown();
    Sys_EngineBind(nullptr);
    motech_engine_destroy(engine);

    /* A registry without the table's checks can hold a bad value: the plugin refuses it, and a missing cvar too. */
    engine = motech_engine_create(nullptr);
    Test_Check(engine != nullptr, "a bare engine");
    Sys_EngineBind(engine);
    MoTechCvarRegistry *cvars = motech_engine_cvars(engine);
    Test_Check(R_PluginBind(&sys, smp) == MOTECH_OK, "the platform binds again");
    Test_Check(half_frame(64, 48) == MOTECH_ERR_NOT_FOUND, "a missing picture cvar is named");
    static const char *const names[] = {"r_renderLines", "r_aaMethod", "r_msaa", "r_renderScaleSmooth"};
    static const char *const good[] = {"0", "0", "0", "0"};
    static const struct {
        int setting;
        const char *value;
    } bad[] = {{0, "119"}, {0, "4321"}, {0, "-240"}, {0, "240p"}, {0, ""},  {0, "99999999999"},
               {1, "taa"},  {1, ""},    {2, "3"},    {2, "16"},   {3, "2"}, {3, "on"}};
    for (size_t i = 0; i < sizeof names / sizeof names[0]; ++i)
        Test_Check(motech_cvar_register(cvars, names[i], good[i], 0) != nullptr, "a bare picture cvar");
    before = atomic_load(&rendered);
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        set_cvar(engine, names[bad[i].setting], bad[i].value);
        Test_Check(half_frame(64, 48) == MOTECH_ERR_INVALID, "a bad value is refused");
        set_cvar(engine, names[bad[i].setting], good[bad[i].setting]);
    }
    R_SmpDrain();
    Test_Check(atomic_load(&rendered) == before, "no refused frame is drawn");
    Test_Check(half_frame(64, 48) == MOTECH_OK, "the good values draw again");
    R_PluginShutdown();
    Sys_EngineBind(nullptr);
    motech_engine_destroy(engine);
}

/**
 * Runs one half of the checks: "inline" draws on the calling thread alone, "smp" starts real render threads.
 */
int main(int argc, char **argv) {
    const bool inline_half = argc == 2 && strcmp(argv[1], "inline") == 0;
    Test_Check(inline_half || (argc == 2 && strcmp(argv[1], "smp") == 0), "usage: r_test_plugin inline|smp");
    if (inline_half) {
        picture_settings(false);
        replay(false);
        replay_parity();
        run(false);
        refused_frame(false);
        return 0;
    }
    startup_thread_failure();
    picture_settings(true);
    replay(true);
    run(true);
    refused_frame(true);
    growing_registry(false);
    growing_registry(true);
    live_switch(false);
    live_switch(true);
    return 0;
}
