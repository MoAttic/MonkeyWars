// SPDX-License-Identifier: GPL-3.0-or-later
// The in order native mesh and quad draw: a draw the game stored and named with one tagged no-op must land in the colour
// surface the guest draws are drawing into, at its place in the list. Flat draws are compared with the same picture drawn
// by guest GBI (a fill rectangle). Matrices, scissor, textures, depth and dynamic lights are checked against the pixels
// they must produce. Guest triangle lists, textured, shaded and blended, are also extracted once and drawn from the
// stored draws, and compared with the interpreter drawing the same list. Widescreen is off and the guest scissor is the
// whole screen.
#include "../gfx/n64c_dl.h"
#include "../gfx/n64c_dl_tags.h"
#include "../gfx/n64c_lights.h"
#include "n64c_f3d.h"
#include "render/native_render.h"
#include "render/native_extract.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

static int failures = 0;

static void check(bool ok, const char* what)
{
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

constexpr uint32_t kWidth = 320, kHeight = 240;

// The interpreter's pictures of the extracted cases are the oracle the standalone backend is judged against after the
// interpreter is gone. With a directory as the second argument each one is written there as a P6 file named for its
// case, and manifest.txt lists the name, size and a 64 bit hash of the colour bytes.
static const char* oracle_dir = nullptr;
static std::FILE* oracle_manifest = nullptr;

static void write_oracle(const char* name, const std::vector<uint32_t>& picture)
{
    if (!oracle_dir)
        return;
    std::string file;
    for (const char* c = name; *c; ++c)
        file += (*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9') ? *c : (*c == ' ' ? '-' : '\0');
    file.erase(std::remove(file.begin(), file.end(), '\0'), file.end());
    const std::string path = std::string(oracle_dir) + "/" + file + ".ppm";
    std::vector<uint8_t> bytes;
    bytes.reserve(picture.size() * 3);
    uint64_t hash = 1469598103934665603ull;
    for (uint32_t pixel : picture)
        for (int ch = 0; ch < 3; ++ch) {
            const uint8_t value = (uint8_t)(pixel >> (8 * ch));
            bytes.push_back(value);
            hash = (hash ^ value) * 1099511628211ull;
        }
    std::FILE* out = std::fopen(path.c_str(), "wb");
    check(out != nullptr, "open an oracle picture");
    if (!out)
        return;
    std::fprintf(out, "P6\n%u %u\n255\n", kWidth, kHeight);
    check(std::fwrite(bytes.data(), 1, bytes.size(), out) == bytes.size(), "write an oracle picture");
    std::fclose(out);
    if (oracle_manifest)
        std::fprintf(oracle_manifest, "%s %u %u %016llx\n", file.c_str(), kWidth, kHeight, (unsigned long long)hash);
}

struct Rect {
    uint8_t r, g, b, a;
    int l, t, rr, bb;
};

class ListWriter {
public:
    ListWriter(uint8_t* base, uint32_t phys) : base_(base), phys_(phys) {}
    void cmd(uint32_t w0, uint32_t w1)
    {
        const uint32_t pair[2] = {w0, w1};
        std::memcpy(base_ + phys_ + off_, pair, sizeof pair);
        off_ += 8;
    }
    void guest_rect(const Rect& q)
    {
        cmd(0xE7000000u, 0);
        cmd(0xE3000A01u, 0);
        cmd(0xE200001Cu, 0x00504340u);
        cmd(0xFC000000u, 0x000186C3u);
        cmd(0xFA000000u | 0xFFFFu, (uint32_t)q.r << 24 | (uint32_t)q.g << 16 | (uint32_t)q.b << 8 | q.a);
        cmd(0xF6000000u | (uint32_t)q.rr << 14 | (uint32_t)q.bb << 2, (uint32_t)q.l << 14 | (uint32_t)q.t << 2);
    }
    void native_draw(uint64_t id) { cmd(n64c_dl_draw_w0(id), n64c_dl_draw_w1(id)); }

private:
    uint8_t* base_;
    uint32_t phys_;
    uint32_t off_ = 0;
};

struct Rig {
    N64cF3d* f3d = nullptr;
    std::vector<uint8_t> ram = std::vector<uint8_t>(0x100000u, 0);
    N64cGfxMem mem{};
    static constexpr uint32_t kDlPhys = 0x001000u, kFbPhys = 0x040000u;
    static constexpr uint32_t kDlGuest = 0x80000000u | kDlPhys;
    uint32_t serial = 0;

    // Runs the list the writer callback builds and returns the surface as 0xAABBGGRR pixels, rows top to bottom.
    template <class F> std::vector<uint32_t> run(F&& build)
    {
        ListWriter w(ram.data(), kDlPhys);
        w.cmd(0xFF10013Fu, 0x80000000u | kFbPhys);
        w.cmd(0xED000000u, 320u << 14 | 240u << 2);
        w.guest_rect({40, 90, 160, 255, 0, 0, 320, 240}); // the guest background every case draws over
        build(w);
        w.cmd(0xDF000000u, 0);
        N64cDlStats stats{};
        n64c_f3d_group_begin(f3d);
        check(n64c_f3d_run(f3d, &mem, kDlGuest, &stats) > 0 && !stats.bad && !stats.unknown, "list runs");
        n64c_f3d_group_end(f3d);
        std::vector<uint32_t> picture((size_t)kWidth * kHeight, 0);
        check(n64c_f3d_read(f3d, kFbPhys, picture.data(), kWidth, kHeight, kHeight) == 1, "read picture");
        return picture;
    }
};

static unsigned worst_difference(const std::vector<uint32_t>& a, const std::vector<uint32_t>& b, unsigned* over)
{
    unsigned worst = 0;
    *over = 0;
    for (size_t i = 0; i < a.size(); ++i)
        for (int ch = 0; ch < 3; ++ch) {
            const int x = (a[i] >> (8 * ch)) & 0xff, y = (b[i] >> (8 * ch)) & 0xff;
            const unsigned d = (unsigned)(x > y ? x - y : y - x);
            worst = d > worst ? d : worst;
            *over += d > 3;
        }
    return worst;
}

static uint32_t at(const std::vector<uint32_t>& p, uint32_t x, uint32_t y) { return p[(size_t)y * kWidth + x] & 0xffffffu; }

static R_MaterialHandle flat_material(bool blend, bool depth)
{
    R_MaterialDef def = R_MaterialDefault(R_TEXTURE_NONE);
    def.state.depth_test = depth;
    def.state.depth_write = depth;
    def.state.blend_mode = blend ? R_BLEND_ALPHA : R_BLEND_NONE;
    return R_RegisterMaterial(&def);
}

static uint64_t submit_rect_quad(const Rect& q, R_MaterialHandle material, const R_Scissor* scissor = nullptr)
{
    const R_Quad quad = {(float)q.l, (float)q.t, (float)(q.rr - q.l), (float)(q.bb - q.t), 0, 0, 1, 1,
                         {q.r / 255.0f, q.g / 255.0f, q.b / 255.0f, q.a / 255.0f}};
    return n64c_native_render_submit_quads(&quad, 1, material, 320.0f, 240.0f, scissor);
}

// The same rectangle as a mesh: a unit quad, scaled and moved by the model matrix, with a pixel to clip projection.
static uint64_t submit_rect_mesh(const Rect& q, R_MaterialHandle material)
{
    static const R_Vertex vertices[4] = {{{0, 0, 0}, {1, 1, 1, 1}, {0, 0}},
                                         {{1, 0, 0}, {1, 1, 1, 1}, {1, 0}},
                                         {{1, 1, 0}, {1, 1, 1, 1}, {1, 1}},
                                         {{0, 1, 0}, {1, 1, 1, 1}, {0, 1}}};
    static const uint32_t indices[6] = {0, 1, 2, 0, 2, 3};
    R_Vertex colored[4];
    std::memcpy(colored, vertices, sizeof colored);
    for (auto& v : colored) {
        v.color[0] = q.r / 255.0f;
        v.color[1] = q.g / 255.0f;
        v.color[2] = q.b / 255.0f;
        v.color[3] = q.a / 255.0f;
    }
    R_NativeDraw draw;
    R_NativeDrawInit(&draw);
    draw.vertices = colored;
    draw.vertex_count = 4;
    draw.indices = indices;
    draw.index_count = 6;
    draw.material = material;
    draw.model[0] = (float)(q.rr - q.l);
    draw.model[5] = (float)(q.bb - q.t);
    draw.model[12] = (float)q.l;
    draw.model[13] = (float)q.t;
    draw.projection[0] = 2.0f / 320.0f;
    draw.projection[5] = -2.0f / 240.0f;
    draw.projection[12] = -1.0f;
    draw.projection[13] = 1.0f;
    return n64c_native_render_submit_draw(&draw);
}

int main(int argc, char** argv)
{
    if (argc < 2 || argc > 3) {
        std::fprintf(stderr, "usage: test_f3d_native_mesh SETTINGS_JSON [ORACLE_DIRECTORY]\n");
        return EXIT_FAILURE;
    }
    const N64cF3dConfig cfg = {nullptr, argv[1], 320, 240, 320u, 240u, 1, 1, 0};
    if (argc == 3) {
        oracle_dir = argv[2];
        oracle_manifest = std::fopen((std::string(oracle_dir) + "/manifest.txt").c_str(), "wb");
        check(oracle_manifest != nullptr, "open the oracle manifest");
    }
    Rig rig;
    rig.f3d = n64c_f3d_open(&cfg);
    check(rig.f3d != nullptr, "open software offscreen renderer");
    if (!rig.f3d)
        return EXIT_FAILURE;
    n64c_f3d_unlock(rig.f3d, 1);
    rig.mem = {rig.ram.data(), (uint32_t)rig.ram.size() - 1u, 0};

    const R_MaterialHandle opaque = flat_material(false, false);
    const R_MaterialHandle blended = flat_material(true, false);
    check(opaque != R_MATERIAL_NONE && blended != R_MATERIAL_NONE, "register flat materials");

    // Flat draws against the same picture drawn by guest commands. Edges may differ by a row or column.
    const unsigned edge_allowance = 2 * (kWidth + kHeight) * 3;
    struct Parity {
        const char* name;
        Rect rect;
        bool mesh, cover_after;
    };
    const Parity parity[] = {
        {"quad, alpha blended", {255, 255, 255, 200, 40, 30, 200, 180}, false, false},
        {"quad, full screen fade", {200, 50, 20, 128, 0, 0, 320, 240}, false, false},
        {"mesh through model view projection, opaque", {250, 20, 20, 255, 60, 50, 240, 200}, true, false},
        {"mesh through model view projection, blended", {20, 250, 20, 128, 10, 10, 300, 220}, true, false},
        {"later guest draw covers the native draw", {250, 250, 0, 255, 20, 20, 300, 220}, false, true},
    };
    for (const Parity& c : parity) {
        const bool alpha = c.rect.a != 255;
        const uint64_t id = c.mesh ? submit_rect_mesh(c.rect, alpha ? blended : opaque)
                                   : submit_rect_quad(c.rect, alpha ? blended : opaque);
        check(id != 0, "submit draw");
        const Rect cover = {10, 10, 10, 255, 150, 100, 250, 150};
        const auto guest = rig.run([&](ListWriter& w) {
            w.guest_rect(c.rect);
            if (c.cover_after)
                w.guest_rect(cover);
        });
        const auto native = rig.run([&](ListWriter& w) {
            w.native_draw(id);
            if (c.cover_after)
                w.guest_rect(cover);
        });
        unsigned over = 0;
        const unsigned worst = worst_difference(guest, native, &over);
        std::printf("native_mesh: %s worst channel difference %u, pixels over 3: %u\n", c.name, worst, over);
        check(over <= edge_allowance, c.name);
        // A replay of the list draws the same native draw again: the list names it by id.
        const auto again = rig.run([&](ListWriter& w) {
            w.native_draw(id);
            if (c.cover_after)
                w.guest_rect(cover);
        });
        check(again == native, "a replay of the list draws the draw again");
        n64c_native_render_release_before(id + 1);
    }

    // A draw that asks for the guest matrices uses the model view and projection the guest list loaded before its tag
    // and ignores its own. The guest loads an identity projection and a half scale, quarter shift model view, so the
    // clip space quad covers x 120 to 280 and y 60 to 180. Its own matrices scale to nothing, so without the flag it
    // draws nothing.
    {
        auto fixed = [](int32_t* a, int i, int j, float value) {
            const int32_t f = (int32_t)std::lround(value * 65536.0f);
            const int hi = i * 2 + j / 2, lo = 8 + i * 2 + j / 2;
            if (j % 2 == 0) {
                a[hi] |= (int32_t)((uint32_t)f & 0xFFFF0000u);
                a[lo] |= (int32_t)(((uint32_t)f & 0xFFFFu) << 16);
            } else {
                a[hi] |= (int32_t)((uint32_t)f >> 16 & 0xFFFFu);
                a[lo] |= (int32_t)((uint32_t)f & 0xFFFFu);
            }
        };
        int32_t proj[16] = {}, view[16] = {};
        for (int i = 0; i < 4; ++i)
            fixed(proj, i, i, 1.0f);
        fixed(view, 0, 0, 0.5f);
        fixed(view, 1, 1, 0.5f);
        fixed(view, 2, 2, 1.0f);
        fixed(view, 3, 3, 1.0f);
        fixed(view, 3, 0, 0.25f);
        const uint32_t proj_phys = 0x2000u, view_phys = 0x2100u;
        std::memcpy(rig.ram.data() + proj_phys, proj, sizeof proj);
        std::memcpy(rig.ram.data() + view_phys, view, sizeof view);
        const Rect q = {10, 200, 90, 255, 120, 60, 280, 180};
        R_Vertex v[4] = {{{-1, -1, 0}, {q.r / 255.0f, q.g / 255.0f, q.b / 255.0f, 1}, {0, 0}},
                         {{1, -1, 0}, {q.r / 255.0f, q.g / 255.0f, q.b / 255.0f, 1}, {1, 0}},
                         {{1, 1, 0}, {q.r / 255.0f, q.g / 255.0f, q.b / 255.0f, 1}, {1, 1}},
                         {{-1, 1, 0}, {q.r / 255.0f, q.g / 255.0f, q.b / 255.0f, 1}, {0, 1}}};
        static const uint32_t indices[6] = {0, 1, 2, 0, 2, 3};
        auto submit = [&](bool guest) {
            R_NativeDraw draw;
            R_NativeDrawInit(&draw);
            draw.vertices = v;
            draw.vertex_count = 4;
            draw.indices = indices;
            draw.index_count = 6;
            draw.material = opaque;
            draw.model[0] = 0.0f;
            draw.model[5] = 0.0f;
            draw.use_guest_matrices = guest;
            return n64c_native_render_submit_draw(&draw);
        };
        const uint64_t with_id = submit(true), without_id = submit(false);
        auto load_guest_matrices = [&](ListWriter& w) {
            w.cmd(0xDA380000u | ((0x06u ^ 1u) & 0xFFu), 0x80000000u | proj_phys); // projection load
            w.cmd(0xDA380000u | ((0x02u ^ 1u) & 0xFFu), 0x80000000u | view_phys); // model view load
        };
        const auto guest = rig.run([&](ListWriter& w) { w.guest_rect(q); });
        const auto native = rig.run([&](ListWriter& w) {
            load_guest_matrices(w);
            w.native_draw(with_id);
        });
        const auto ignored = rig.run([&](ListWriter& w) {
            load_guest_matrices(w);
            w.native_draw(without_id);
        });
        const auto background = rig.run([&](ListWriter&) {});
        unsigned over = 0;
        const unsigned worst = worst_difference(guest, native, &over);
        std::printf("native_mesh: guest matrices worst channel difference %u, pixels over 3: %u\n", worst, over);
        check(over <= edge_allowance, "the guest model view and projection place the draw");
        check(ignored == background, "without the flag the draw's own matrices apply, and they draw nothing");
        n64c_native_render_release_before(without_id + 1);
    }

    // A scissor cuts the draw: the scissored full screen quad equals a guest rectangle of the scissor.
    {
        const Rect full = {250, 120, 30, 255, 0, 0, 320, 240};
        const Rect clipped = {250, 120, 30, 255, 40, 30, 140, 110};
        const R_Scissor scissor = {40, 30, 100, 80, true};
        const uint64_t id = submit_rect_quad(full, opaque, &scissor);
        const auto guest = rig.run([&](ListWriter& w) { w.guest_rect(clipped); });
        const auto native = rig.run([&](ListWriter& w) { w.native_draw(id); });
        unsigned over = 0;
        const unsigned worst = worst_difference(guest, native, &over);
        std::printf("native_mesh: scissor worst channel difference %u, pixels over 3: %u\n", worst, over);
        check(over <= edge_allowance, "scissor cuts the quad to its rectangle");
        n64c_native_render_release_before(id + 1);
    }

    // A texture is named by content and drawn with its first row on top. Nearest sampling picks the texel.
    {
        const uint8_t texels[2 * 2 * 4] = {255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 0, 255};
        const R_TextureHandle texture = R_RegisterTexture(2, 2, texels);
        check(R_RegisterTexture(2, 2, texels) == texture, "the same texels register once");
        R_MaterialDef def = R_MaterialDefault(texture);
        def.state.depth_test = false;
        def.state.depth_write = false;
        def.state.sampler = {R_WRAP_CLAMP, R_WRAP_CLAMP, R_FILTER_NEAREST};
        const R_MaterialHandle material = R_RegisterMaterial(&def);
        const R_Quad quad = {0, 0, 320, 240, 0, 0, 2, 2, {1, 1, 1, 1}};
        const uint64_t id = n64c_native_render_submit_quads(&quad, 1, material, 320.0f, 240.0f, nullptr);
        const auto native = rig.run([&](ListWriter& w) { w.native_draw(id); });
        check(at(native, 80, 60) == 0x0000ffu, "top left texel is red");
        check(at(native, 240, 60) == 0x00ff00u, "top right texel is green");
        check(at(native, 80, 180) == 0xff0000u, "bottom left texel is blue");
        check(at(native, 240, 180) == 0x00ffffu, "bottom right texel is yellow");
        n64c_native_render_release_before(id + 1);
    }

    // Depth: the draw tests against the depth the guest surface holds and writes its own. A near mesh drawn first hides
    // a far one drawn after it where they overlap, and the far one shows where they do not.
    {
        const R_MaterialHandle solid = flat_material(false, true);
        auto layer = [&](float z, const Rect& q) {
            R_Vertex v[4] = {{{-1, -1, z}, {0, 0, 0, 1}, {0, 0}},
                             {{1, -1, z}, {0, 0, 0, 1}, {1, 0}},
                             {{1, 1, z}, {0, 0, 0, 1}, {1, 1}},
                             {{-1, 1, z}, {0, 0, 0, 1}, {0, 1}}};
            for (auto& vertex : v) {
                vertex.color[0] = q.r / 255.0f;
                vertex.color[1] = q.g / 255.0f;
                vertex.color[2] = q.b / 255.0f;
            }
            static const uint32_t indices[6] = {0, 1, 2, 0, 2, 3};
            R_NativeDraw draw;
            R_NativeDrawInit(&draw);
            draw.vertices = v;
            draw.vertex_count = 4;
            draw.indices = indices;
            draw.index_count = 6;
            draw.material = solid;
            // Clip space left half or right half by the viewport rectangle in surface pixels.
            draw.viewport = {(float)q.l, 0.0f, (float)(q.rr - q.l), 240.0f, 0.0f, 1.0f, true};
            return n64c_native_render_submit_draw(&draw);
        };
        const uint64_t near_id = layer(-0.5f, {255, 0, 0, 255, 0, 0, 200, 0});
        const uint64_t far_id = layer(0.5f, {0, 0, 255, 255, 100, 0, 320, 0});
        const auto native = rig.run([&](ListWriter& w) {
            w.native_draw(near_id);
            w.native_draw(far_id);
        });
        check(at(native, 50, 120) == 0x0000ffu, "near draw alone on the left");
        check(at(native, 150, 120) == 0x0000ffu, "near draw hides the far draw where they overlap");
        check(at(native, 260, 120) == 0xff0000u, "far draw shows where the near draw is not");
        n64c_native_render_release_before(far_id + 1);
    }

    // Lights: the frame's dynamic lights brighten a lit draw and leave an unlit one as it was.
    {
        const R_MaterialHandle material = flat_material(false, false);
        R_Vertex v[4] = {{{0, 0, 0}, {0.4f, 0.4f, 0.4f, 1}, {0, 0}},
                         {{1, 0, 0}, {0.4f, 0.4f, 0.4f, 1}, {1, 0}},
                         {{1, 1, 0}, {0.4f, 0.4f, 0.4f, 1}, {1, 1}},
                         {{0, 1, 0}, {0.4f, 0.4f, 0.4f, 1}, {0, 1}}};
        const float normals[4][3] = {{0, 0, 1}, {0, 0, 1}, {0, 0, 1}, {0, 0, 1}};
        static const uint32_t indices[6] = {0, 1, 2, 0, 2, 3};
        auto submit = [&](bool lit) {
            R_NativeDraw draw;
            R_NativeDrawInit(&draw);
            draw.vertices = v;
            draw.vertex_count = 4;
            draw.normals = normals;
            draw.indices = indices;
            draw.index_count = 6;
            draw.material = material;
            draw.lit = lit;
            draw.model[0] = 320.0f;
            draw.model[5] = 240.0f;
            draw.projection[0] = 2.0f / 320.0f;
            draw.projection[5] = -2.0f / 240.0f;
            draw.projection[12] = -1.0f;
            draw.projection[13] = 1.0f;
            return n64c_native_render_submit_draw(&draw);
        };
        const uint64_t unlit_id = submit(false), lit_id = submit(true);
        const auto dark = rig.run([&](ListWriter& w) { w.native_draw(unlit_id); });
        n64c_lights_set_enabled(1);
        n64c_lights_begin_frame();
        n64c_lights_add(160.0f, 120.0f, 60.0f, 400.0f, 1.0f, 1.0f, 1.0f, 2.0f, N64C_LIGHT_WORLD);
        n64c_lights_commit_frame();
        const auto unlit_with_lights = rig.run([&](ListWriter& w) { w.native_draw(unlit_id); });
        const auto lit = rig.run([&](ListWriter& w) { w.native_draw(lit_id); });
        check(dark == unlit_with_lights, "an unlit draw ignores the lights");
        const uint32_t before = at(dark, 160, 120) & 0xff, after = at(lit, 160, 120) & 0xff;
        std::printf("native_mesh: light red channel %u -> %u\n", before, after);
        check(after > before + 20, "a lit draw is brighter near the light");
        n64c_lights_reset();
        n64c_native_render_release_before(lit_id + 1);
    }

    // Extractor parity: a guest triangle list drawn by the interpreter, against the same list decoded once by
    // n64c_extract_mesh and drawn from the stored native draws. Shading, cull and depth order must agree.
    {
        const uint32_t proj_phys = 0x2000u, view_phys = 0x2100u, vtx_phys = 0x2200u, vp_phys = 0x2600u,
                       mesh_phys = 0x3000u;
        auto fixed = [](int32_t* a, int i, int j, float value) {
            const int32_t f = (int32_t)std::lround(value * 65536.0f);
            const int hi = i * 2 + j / 2, lo = 8 + i * 2 + j / 2;
            if (j % 2 == 0) {
                a[hi] |= (int32_t)((uint32_t)f & 0xFFFF0000u);
                a[lo] |= (int32_t)(((uint32_t)f & 0xFFFFu) << 16);
            } else {
                a[hi] |= (int32_t)((uint32_t)f >> 16 & 0xFFFFu);
                a[lo] |= (int32_t)((uint32_t)f & 0xFFFFu);
            }
        };
        int32_t proj[16] = {}, view[16] = {};
        for (int i = 0; i < 3; ++i)
            fixed(proj, i, i, 1.0f / 256.0f);
        fixed(proj, 3, 3, 1.0f);
        for (int i = 0; i < 4; ++i)
            fixed(view, i, i, 1.0f);
        std::memcpy(rig.ram.data() + proj_phys, proj, sizeof proj);
        std::memcpy(rig.ram.data() + view_phys, view, sizeof view);
        // Viewport over the whole 320 x 240 surface, in quarter pixels, depth 0 to 1023.
        const int16_t viewport[8] = {640, 480, 511, 0, 640, 480, 511, 0};
        std::memcpy(rig.ram.data() + vp_phys, viewport, sizeof viewport);

        struct Vert {
            int16_t x, y, z;
            uint8_t r, g, b;
            uint8_t a = 255;
            int16_t u = 0, v = 0; // texture coordinates in texels times 32
        };
        struct Cmd {
            uint32_t w0, w1;
        };
        // The state a list sets before its triangles. The defaults are a z buffered, shaded, back face culled list that
        // compares and updates depth and shows the shade colour alone.
        struct Style {
            uint32_t geometry = 0x1u | 0x4u | 0x400u;
            uint32_t other_h = 0;
            uint32_t other_l = 0x10u | 0x20u;
            uint32_t combine_w0 = 0xFCFFFFFFu, combine_w1 = 0xFFFE793Cu;
            bool textured = false;
            std::vector<Cmd> extra; // more state commands, written after the combiner
        };
        const uint32_t tex_phys = 0x2800u;
        // A 4 x 4 RGBA16 image in the order the RSP reads it: red, green on top, blue, yellow below, in 2 x 2 blocks.
        {
            const uint8_t red[2] = {0xF8, 0x01}, green[2] = {0x07, 0xC1}, blue[2] = {0x00, 0x3F}, yellow[2] = {0xFF, 0xC1};
            for (int y = 0; y < 4; ++y)
                for (int x = 0; x < 4; ++x)
                    std::memcpy(rig.ram.data() + tex_phys + (y * 4 + x) * 2,
                                y < 2 ? (x < 2 ? red : green) : (x < 2 ? blue : yellow), 2);
        }
        // The resolver the extractor asks for the texture: decodes the RGBA16 image the tile names and registers it.
        static unsigned resolves = 0;
        resolves = 0;
        const N64cExtractHooks hooks = {
            +[](void*, const N64cExtractTex* tex, uint32_t* width, uint32_t* height) -> R_TextureHandle {
                ++resolves;
                if (tex->timg_w0 != 0xFD100003u || !tex->timg_ptr)
                    return R_TEXTURE_NONE;
                const uint8_t* src = reinterpret_cast<const uint8_t*>(tex->timg_ptr);
                uint8_t rgba[4 * 4 * 4];
                for (int i = 0; i < 16; ++i) {
                    const unsigned v = (unsigned)src[i * 2] << 8 | src[i * 2 + 1];
                    const unsigned r = v >> 11 & 31u, g = v >> 6 & 31u, b = v >> 1 & 31u;
                    rgba[i * 4] = (uint8_t)(r << 3 | r >> 2);
                    rgba[i * 4 + 1] = (uint8_t)(g << 3 | g >> 2);
                    rgba[i * 4 + 2] = (uint8_t)(b << 3 | b >> 2);
                    rgba[i * 4 + 3] = (v & 1u) ? 255 : 0;
                }
                *width = 4;
                *height = 4;
                return R_RegisterTexture(4, 4, rgba);
            },
            nullptr, 0, 0, nullptr};
        // The commands of one mesh list, ending with G_ENDDL. tris are index triples into the loaded vertices.
        auto mesh_list = [&](const std::vector<Vert>& verts, const std::vector<std::array<int, 3>>& tris,
                             const Style& style = Style()) {
            for (size_t i = 0; i < verts.size(); ++i) {
                const Vert& v = verts[i];
                const int16_t f[8] = {v.x, v.y, v.z, 0, v.u, v.v, 0, 0};
                uint8_t* rec = rig.ram.data() + vtx_phys + i * 16;
                std::memcpy(rec, f, sizeof f);
                rec[12] = v.r;
                rec[13] = v.g;
                rec[14] = v.b;
                rec[15] = v.a;
            }
            const uint32_t n = (uint32_t)verts.size();
            std::vector<Cmd> list;
            list.push_back({0xDA380000u | ((0x06u ^ 1u) & 0xFFu), 0x80000000u | proj_phys});
            // The mask keeps no bit, so each list sets its mode from nothing and no earlier list's cull carries over.
            list.push_back({0xD9000000u, style.geometry});
            list.push_back({0xEF000000u | style.other_h, style.other_l});
            list.push_back({style.combine_w0, style.combine_w1});
            for (const Cmd& c : style.extra)
                list.push_back(c);
            if (style.textured) {
                list.push_back({0xFD100003u, 0x80000000u | tex_phys}); // G_SETIMG RGBA 16 bit, 4 wide
                list.push_back({0xF5100000u, 0x07000000u});            // load tile 7 at TMEM 0
                list.push_back({0xF3000000u, 0x0700F800u});            // G_LOADBLOCK 16 texels
                list.push_back({0xF5100200u, 0x00008020u});            // render tile 0, line 1, mask 2 both ways
                list.push_back({0xF2000000u, 0x0000C00Cu});            // G_SETTILESIZE 4 x 4
                list.push_back({0xD7000002u, 0xFFFFFFFFu});            // G_TEXTURE on, tile 0, full scale
            }
            list.push_back({0xDA380000u | ((0x02u ^ 1u) & 0xFFu), 0x80000000u | view_phys});
            list.push_back({0x01000000u | n << 12 | n << 1, 0x80000000u | vtx_phys});
            for (const auto& t : tris)
                list.push_back({0x05000000u | (uint32_t)t[0] * 2u << 16 | (uint32_t)t[1] * 2u << 8 | (uint32_t)t[2] * 2u, 0});
            list.push_back({0xDF000000u, 0});
            return list;
        };
        const unsigned mesh_allowance = 2 * edge_allowance;
        const auto background = rig.run([&](ListWriter&) {});
        // Draws the list as guest GBI, then as native draws from the extractor, and compares the two pictures.
        auto parity_case = [&](const char* name, const std::vector<Cmd>& list,
                               const N64cExtractHooks* extract_hooks = nullptr, unsigned block_tolerance = 0) -> unsigned {
            const auto guest = rig.run([&](ListWriter& w) {
                w.cmd(0xDC080008u, 0x80000000u | vp_phys);
                for (const Cmd& c : list)
                    if ((c.w0 >> 24) != 0xDFu)
                        w.cmd(c.w0, c.w1);
            });
            write_oracle(name, guest);
            for (size_t i = 0; i < list.size(); ++i)
                std::memcpy(rig.ram.data() + mesh_phys + i * 8, &list[i], sizeof(Cmd));
            N64cDlArena arena = {};
            N64cDlStats stats = {};
            const uintptr_t* pairs = n64c_dl_translate(&rig.mem, 0x80000000u | mesh_phys, &arena, &stats, nullptr);
            N64cExtractMesh mesh = {};
            uint32_t refused = 0;
            const bool extracted = pairs && n64c_extract_mesh(pairs, stats.commands, extract_hooks, &mesh, &refused);
            if (!extracted)
                std::fprintf(stderr, "native_mesh: %s refused at opcode %x\n", name, refused);
            check(extracted, name);
            std::vector<uint64_t> ids;
            for (size_t i = 0; extracted && i < mesh.count; ++i)
                ids.push_back(n64c_native_render_submit_draw(mesh.draws[i]));
            const auto native = rig.run([&](ListWriter& w) {
                for (uint64_t id : ids)
                    w.native_draw(id);
            });
            unsigned over = 0;
            const unsigned worst = worst_difference(guest, native, &over);
            unsigned drawn = 0;
            worst_difference(guest, background, &drawn);
            std::printf("native_mesh: extracted %s worst channel difference %u, pixels over 3: %u, guest pixels drawn %u\n",
                        name, worst, over, drawn);
            // The mean colour of each 8 x 8 block. A filter that is sharper or softer than the other still agrees on the
            // blocks when both place the texture the same, so a block tolerance checks the mapping and not the filter shape.
            unsigned worst_block = 0;
            for (uint32_t by = 0; by + 8 <= kHeight; by += 8)
                for (uint32_t bx = 0; bx + 8 <= kWidth; bx += 8)
                    for (int ch = 0; ch < 3; ++ch) {
                        unsigned sum_guest = 0, sum_native = 0;
                        for (uint32_t y = by; y < by + 8; ++y)
                            for (uint32_t x = bx; x < bx + 8; ++x) {
                                sum_guest += (guest[(size_t)y * kWidth + x] >> (8 * ch)) & 0xffu;
                                sum_native += (native[(size_t)y * kWidth + x] >> (8 * ch)) & 0xffu;
                            }
                        const unsigned d = (sum_guest > sum_native ? sum_guest - sum_native : sum_native - sum_guest) / 64u;
                        worst_block = d > worst_block ? d : worst_block;
                    }
            const bool agrees = block_tolerance ? worst_block <= block_tolerance : over <= mesh_allowance / 4;
            if (block_tolerance)
                std::printf("native_mesh: extracted %s worst 8 x 8 block mean difference %u\n", name, worst_block);
            check(agrees, name);
            if (!agrees) {
                // Where the two pictures disagree: a grid of guest and native pixels over the middle of the surface.
                for (uint32_t y = 85; y <= 160; y += 25)
                    for (uint32_t x = 100; x <= 220; x += 40)
                        std::printf("native_mesh:   (%u,%u) guest %06x native %06x\n", x, y, at(guest, x, y), at(native, x, y));
            }
            if (!ids.empty())
                n64c_native_render_release_before(ids.back() + 1);
            n64c_extract_mesh_free(&mesh);
            n64c_dl_arena_free(&arena);
            return drawn;
        };

        // Gouraud triangle. Culling back faces keeps one winding, so the two orders tell front from back.
        const std::vector<Vert> triangle = {{-120, -80, 0, 255, 0, 0}, {120, -80, 0, 0, 255, 0}, {0, 100, 0, 0, 0, 255}};
        const unsigned first = parity_case("shaded triangle, first winding", mesh_list(triangle, {std::array<int, 3>{0, 1, 2}}));
        const unsigned second =
            parity_case("shaded triangle, second winding", mesh_list(triangle, {std::array<int, 3>{0, 2, 1}}));
        check((first > 1000) != (second > 1000), "back face culling keeps exactly one winding of the guest triangle");
        // With no cull both windings draw, in the guest and in the native draw.
        Style no_cull;
        no_cull.geometry = 0x1u | 0x4u;
        const unsigned open_first = parity_case("no cull, first winding", mesh_list(triangle, {std::array<int, 3>{0, 1, 2}}, no_cull));
        const unsigned open_second = parity_case("no cull, second winding", mesh_list(triangle, {std::array<int, 3>{0, 2, 1}}, no_cull));
        check(open_first > 1000 && open_second > 1000, "without cull both windings draw in the guest");

        // Lit actors: the list lights its vertices from the normal bytes in the colour slots and the lights the list moves
        // in. The interpreter lights them as it draws, the extractor lights them once. The pictures must agree.
        {
            const uint32_t light_phys = 0x2A00u;
            // One directional light (orange, shining toward the viewer) and a grey ambient light, laid out as the
            // interpreter reads them: colour, copy, direction, each followed by a pad byte.
            const uint8_t light_dir[16] = {255, 128, 0, 0, 255, 128, 0, 0, 0, 0, 127, 0, 0, 0, 0, 0};
            const uint8_t light_amb[16] = {40, 40, 40, 0, 40, 40, 40, 0, 0, 0, 0, 0, 0, 0, 0, 0};
            const uint8_t light_side[16] = {0, 200, 255, 0, 0, 200, 255, 0, 90, 0, 90, 0, 0, 0, 0, 0}; // from the side
            std::memcpy(rig.ram.data() + light_phys, light_dir, 16);
            std::memcpy(rig.ram.data() + light_phys + 16, light_amb, 16);
            std::memcpy(rig.ram.data() + light_phys + 32, light_side, 16);
            auto normal = [](int x, int y, int z) { return std::array<uint8_t, 3>{(uint8_t)(int8_t)x, (uint8_t)(int8_t)y, (uint8_t)(int8_t)z}; };
            auto lit_vert = [&](int16_t x, int16_t y, std::array<uint8_t, 3> n) { return Vert{x, y, 0, n[0], n[1], n[2], 255}; };
            const std::vector<Vert> lit_triangle = {lit_vert(-120, -80, normal(0, 0, 127)), lit_vert(120, -80, normal(80, 0, 98)),
                                                    lit_vert(0, 100, normal(0, 80, 98))};
            Style lit_style;
            lit_style.geometry = 0x1u | 0x4u | 0x400u | 0x20000u;
            // G_MW_NUMLIGHT for one light, light one at offset 48, the ambient light at offset 72.
            lit_style.extra = {{0xDB020000u, 24u},
                               {0xDC08060Au, 0x80000000u | light_phys},
                               {0xDC08090Au, 0x80000000u | (light_phys + 16u)}};
            const unsigned lit_drawn = parity_case("lit triangle, one light and an ambient light",
                                                   mesh_list(lit_triangle, {std::array<int, 3>{0, 1, 2}}, lit_style));
            check(lit_drawn > 1000, "the lit triangle draws in the guest");
            // Two lights: the orange one and the side one, ambient at offset 96 as a three light list would send it.
            Style two_lights = lit_style;
            two_lights.extra = {{0xDB020000u, 48u},
                                {0xDC08060Au, 0x80000000u | light_phys},
                                {0xDC08090Au, 0x80000000u | (light_phys + 32u)},
                                {0xDC080C0Au, 0x80000000u | (light_phys + 16u)}};
            parity_case("lit triangle, two lights and an ambient light",
                        mesh_list(lit_triangle, {std::array<int, 3>{0, 1, 2}}, two_lights));
        }
        const bool front_first = first > 1000;
        auto wind = [&](int a, int b, int c) {
            return front_first ? std::array<int, 3>{a, b, c} : std::array<int, 3>{a, c, b};
        };

        // Depth: a near red triangle and a far blue one overlap. Far drawn after near must not cover it, and far drawn
        // before near must be covered by it.
        const std::vector<Vert> layers = {{-120, -80, -100, 255, 0, 0}, {60, -80, -100, 255, 0, 0}, {-30, 100, -100, 255, 0, 0},
                                          {-60, -100, 100, 0, 0, 255}, {120, -100, 100, 0, 0, 255}, {30, 80, 100, 0, 0, 255}};
        const unsigned near_first = parity_case("depth, near then far", mesh_list(layers, {wind(0, 1, 2), wind(3, 4, 5)}));
        const unsigned far_first = parity_case("depth, far then near", mesh_list(layers, {wind(3, 4, 5), wind(0, 1, 2)}));
        check(near_first > 1000 && far_first > 1000, "both depth orders draw in the guest");

        // Textures. A quad of two triangles shows the 4 x 4 image: the texel colours must land in the same quadrants, under
        // the texel times shade combiner and under texel alone, and the same image registers once however often it is
        // extracted (textures by content hash).
        const std::vector<Vert> quad = {{-100, -80, 0, 255, 255, 255, 255, 0, 0}, {100, -80, 0, 255, 255, 255, 255, 128, 0},
                                        {100, 80, 0, 255, 255, 255, 255, 128, 128}, {-100, 80, 0, 255, 255, 255, 255, 0, 128}};
        const std::vector<Vert> tinted = {{-100, -80, 0, 200, 120, 255, 255, 0, 0}, {100, -80, 0, 200, 120, 255, 255, 128, 0},
                                          {100, 80, 0, 200, 120, 255, 255, 128, 128}, {-100, 80, 0, 200, 120, 255, 255, 0, 128}};
        const std::vector<std::array<int, 3>> quad_tris = {wind(0, 1, 2), wind(0, 2, 3)};
        Style modulate;
        modulate.textured = true;
        modulate.combine_w0 = 0xFC121824u;
        modulate.combine_w1 = 0xFF33FFFFu;
        // The interpreter's own smoothing is switched off so the texture is sampled by point, as the list asks.
        n64c_f3d_advanced_video(rig.f3d, 2, 0, 0);
        const unsigned textures_before = (unsigned)R_RegistryTextureCount();
        const unsigned mod_drawn = parity_case("texel times shade", mesh_list(quad, quad_tris, modulate), &hooks);
        const unsigned tint_drawn = parity_case("texel times tinted shade", mesh_list(tinted, quad_tris, modulate), &hooks);
        check(mod_drawn > 1000 && tint_drawn > 1000, "the textured quads draw in the guest");
        check(resolves == 2, "the resolver is asked once per extracted list");
        check((unsigned)R_RegistryTextureCount() == textures_before + 1, "the same image registered once for two extractions");

        // Texel rgb times shade rgb with the texel's alpha is a modulate with the vertex alpha forced to one. It must
        // match the interpreter drawing the same list.
        {
            Style texel_alpha = modulate;
            texel_alpha.combine_w0 = 0xFC127E24u;
            texel_alpha.combine_w1 = 0xFFFFF3F9u;
            const unsigned drawn = parity_case("texel times shade with texel alpha", mesh_list(quad, quad_tris, texel_alpha), &hooks);
            check(drawn > 1000, "the texel alpha quad draws in the guest");
        }
        // The actor and Trials preview combiners: the environment to primitive lerp by the texel (alone, then times shade,
        // then in both cycles), primitive times shade untextured, and a primitive rgb with the texel alpha. Each must match
        // the interpreter, and the lerp words must register a rewritten texture beside the source image.
        {
            struct Word {
                const char* name;
                uint32_t w0, w1;
                bool textured;
                bool bakes;
            };
            const Word words[] = {
                {"lerp env to prim by texel", 0xFC3097FFu, 0x5FFEFE38u, true, true},
                {"lerp then shade", 0xFC309604u, 0x5FFEFFF8u, true, false}, // the same rewritten image as the lerp alone
                {"lerp in both cycles", 0xFC309661u, 0x552EFF7Fu, true, false},
                {"prim times shade", 0xFC327FFFu, 0xFFFFF638u, false, false},
                {"prim rgb with texel alpha", 0xFCFF97FFu, 0xFFFDFE38u, true, true},
            };
            for (const Word& word : words) {
                Style style = modulate;
                style.textured = word.textured;
                style.combine_w0 = word.w0;
                style.combine_w1 = word.w1;
                // The game runs these in two cycle mode, where the second cycle's equation counts. In one cycle mode the
                // interpreter reads the first cycle alone.
                // The word that repeats its equation in both cycles is the one cycle form.
                style.other_h = word.w0 == 0xFC309661u ? 0u : 0x00100000u;
                style.extra.push_back({0xFA000000u, 0xC87A3CFFu}); // primitive colour
                style.extra.push_back({0xFB000000u, 0x2850B4C8u}); // environment colour
                const unsigned before = (unsigned)R_RegistryTextureCount();
                const unsigned drawn = parity_case(word.name, mesh_list(tinted, quad_tris, style), &hooks);
                check(drawn > 1000, "the actor combiner quad draws in the guest");
                if (word.bakes)
                    check((unsigned)R_RegistryTextureCount() > before, "the rewritten texture registers beside the source");
            }
        }
        // A combiner that reads texel one or the combined colour is still refused.
        {
            Style other_combiner = modulate;
            other_combiner.combine_w0 = 0xFC000000u | 2u << 20 | 4u << 15 | 2u << 12 | 4u << 9 | 2u << 5 | 4u;
            other_combiner.combine_w1 = 0xFFFFFFFFu;
            const auto list = mesh_list(quad, quad_tris, other_combiner);
            for (size_t i = 0; i < list.size(); ++i)
                std::memcpy(rig.ram.data() + mesh_phys + i * 8, &list[i], sizeof(Cmd));
            N64cDlArena arena = {};
            N64cDlStats stats = {};
            const uintptr_t* pairs = n64c_dl_translate(&rig.mem, 0x80000000u | mesh_phys, &arena, &stats, nullptr);
            N64cExtractMesh mesh = {};
            uint32_t refused = 0;
            check(pairs && !n64c_extract_mesh(pairs, stats.commands, &hooks, &mesh, &refused) && mesh.count == 0,
                  "a combiner that is not modelled fails closed");
            n64c_extract_mesh_free(&mesh);
            n64c_dl_arena_free(&arena);
        }
        // Filtering is not compared with the interpreter here. The standalone backend carries the N64's three point filter
        // and its pixels are checked in tests/renderer/test_native_gpu.c, which needs no interpreter.
        n64c_f3d_advanced_video(rig.f3d, 0, 0, 0);

        // Fog. The blender's first source is the fog colour and the vertex alpha is the fog factor, which the RSP makes
        // from depth under G_FOG: factor = clamp(depth * mul + offset, 0, 255). Depth runs from the near vertex to the far one.
        {
            Style fogged;
            fogged.geometry = 0x1u | 0x4u | 0x400u | 0x10000u;
            fogged.other_l = 0xFA000000u | 0x10u | 0x20u; // G_RM_FOG_SHADE_A with depth compare and update
            fogged.extra = {{0xDB08000Cu, 300u << 16 | 128u}, {0xF8000000u, 0x1EDC3CFFu}};
            const std::vector<Vert> deep = {{-120, -80, -100, 255, 0, 0}, {120, -80, 0, 0, 255, 0}, {0, 100, 100, 0, 0, 255}};
            const unsigned fog_drawn = parity_case("fogged triangle", mesh_list(deep, {wind(0, 1, 2)}, fogged));
            check(fog_drawn > 1000, "the fogged triangle draws in the guest");
            Style clear = fogged;
            clear.geometry = 0x1u | 0x4u | 0x400u;
            clear.other_l = 0x10u | 0x20u;
            clear.extra.clear();
            const auto plain_guest = rig.run([&](ListWriter& w) {
                w.cmd(0xDC080008u, 0x80000000u | vp_phys);
                for (const Cmd& c : mesh_list(deep, {wind(0, 1, 2)}, clear))
                    if ((c.w0 >> 24) != 0xDFu)
                        w.cmd(c.w0, c.w1);
            });
            const auto fog_guest = rig.run([&](ListWriter& w) {
                w.cmd(0xDC080008u, 0x80000000u | vp_phys);
                for (const Cmd& c : mesh_list(deep, {wind(0, 1, 2)}, fogged))
                    if ((c.w0 >> 24) != 0xDFu)
                        w.cmd(c.w0, c.w1);
            });
            check(fog_guest != plain_guest, "fog changes the picture in the guest");
        }

        // Blend. Alpha 128 over the guest background under a translucent surface render mode (blend, depth compare only).
        Style translucent;
        translucent.other_l = 0x00504B50u;
        const std::vector<Vert> veil = {{-120, -80, 0, 255, 60, 20, 128}, {120, -80, 0, 255, 60, 20, 128}, {0, 100, 0, 255, 60, 20, 128}};
        const unsigned veil_drawn = parity_case("alpha blended triangle", mesh_list(veil, {wind(0, 1, 2)}, translucent));
        check(veil_drawn > 1000, "the blended triangle draws in the guest");
        Style opaque_style;
        const std::vector<Vert> solid = {{-120, -80, 0, 255, 60, 20, 255}, {120, -80, 0, 255, 60, 20, 255}, {0, 100, 0, 255, 60, 20, 255}};
        const auto solid_guest = rig.run([&](ListWriter& w) {
            w.cmd(0xDC080008u, 0x80000000u | vp_phys);
            for (const Cmd& c : mesh_list(solid, {wind(0, 1, 2)}, opaque_style))
                if ((c.w0 >> 24) != 0xDFu)
                    w.cmd(c.w0, c.w1);
        });
        const auto veil_guest = rig.run([&](ListWriter& w) {
            w.cmd(0xDC080008u, 0x80000000u | vp_phys);
            for (const Cmd& c : mesh_list(veil, {wind(0, 1, 2)}, translucent))
                if ((c.w0 >> 24) != 0xDFu)
                    w.cmd(c.w0, c.w1);
        });
        check(at(veil_guest, 160, 120) != at(solid_guest, 160, 120) && at(veil_guest, 160, 120) != at(background, 160, 120),
              "the translucent triangle lets the background through in the guest");

        // The fog geometry bit without the fog blender, and lighting, are not extracted yet. The extractor must refuse
        // them, so the game keeps drawing the list as guest GBI, and it must hand back no draws.
        auto refused_state = [&](const char* name, uint32_t geometry) {
            Style style;
            style.geometry = geometry;
            const auto list = mesh_list(triangle, {wind(0, 1, 2)}, style);
            for (size_t i = 0; i < list.size(); ++i)
                std::memcpy(rig.ram.data() + mesh_phys + i * 8, &list[i], sizeof(Cmd));
            N64cDlArena arena = {};
            N64cDlStats stats = {};
            const uintptr_t* pairs = n64c_dl_translate(&rig.mem, 0x80000000u | mesh_phys, &arena, &stats, nullptr);
            N64cExtractMesh mesh = {};
            uint32_t refused = 0;
            const bool extracted = pairs && n64c_extract_mesh(pairs, stats.commands, nullptr, &mesh, &refused);
            check(!extracted && mesh.count == 0 && refused != 0, name);
            n64c_extract_mesh_free(&mesh);
            n64c_dl_arena_free(&arena);
        };
        // A fog bit with a blender that does not mix the fog colour is not refused any more: it draws unfogged
        // (test_native_extract.c fog_bit_without_the_fog_blender).
        refused_state("a lit list fails closed", 0x1u | 0x4u | 0x400u | 0x20000u);
    }

    check(n64c_native_render_draw_count() == 0, "every draw was released");
    if (oracle_manifest)
        std::fclose(oracle_manifest);
    std::printf("native_mesh: %d failures\n", failures);
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
