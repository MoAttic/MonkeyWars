// SPDX-License-Identifier: GPL-3.0-or-later
// End-to-end renderer checks for the three GPU/render bottlenecks on real offscreen OpenGL:
// 1. Zero per-tick SDL_GL_MakeCurrent ping-pong across steady-state frames, replays, and presents.
// 2. Zero mid-frame glGetIntegerv/glIsEnabled/glGetFloatv readbacks and cached rock texture (zero redundant
//    glBlitFramebuffer) across repeated rock menu frames and interpolated replays.
// 3. Zero throwaway full-res GPU renders on moving unlocked 3D menu and world ticks, cached translated display lists
//    across interpolated sub-frames, and pixel-exact lazy materialization for alpha 1.0, present, read, and check.
#define GL_GLEXT_PROTOTYPES
#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>

#include "../gfx/n64c_dl.h"
#include "n64c_f3d.h"
#include "renderer/r_interp.h"
#include "ui/n64c_hud.h"
#include "ui/n64c_menu.h"
#include "f3d_marker_calls.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <vector>

namespace {
int failures = 0;
int checks = 0;

void check(bool ok, const char* what)
{
    ++checks;
    if (!ok) {
        ++failures;
        std::fprintf(stderr, "FAIL: %s\n", what);
    }
}

uint32_t g_make_current_calls = 0;
uint32_t g_gl_get_int_calls = 0;
uint32_t g_gl_is_enabled_calls = 0;
uint32_t g_gl_get_float_calls = 0;
uint32_t g_gl_blit_calls = 0;
uint32_t g_gl_draw_arrays_calls = 0;
uint32_t g_dl_translate_calls = 0;
uint32_t g_gl_tex_uploads = 0; // glTexImage2D calls that upload pixels (not storage allocations)
// Which texture object each unit has bound, the first texel last uploaded into each small texture object (the
// preview's 8x8 pictures), and every object bound since the tick began.
GLenum g_gl_unit = GL_TEXTURE0;
std::map<GLenum, GLuint> g_gl_bound;
std::map<GLuint, uint32_t> g_gl_small_content;
GLuint g_gl_last_draw_texture = 0; // the object on unit 0 at the latest draw call

void reset_counters()
{
    g_make_current_calls = 0;
    g_gl_get_int_calls = 0;
    g_gl_is_enabled_calls = 0;
    g_gl_get_float_calls = 0;
    g_gl_blit_calls = 0;
    g_gl_draw_arrays_calls = 0;
    g_dl_translate_calls = 0;
}
} // namespace

extern "C" {
bool SDLCALL __real_SDL_GL_MakeCurrent(SDL_Window* window, SDL_GLContext context);
bool SDLCALL __wrap_SDL_GL_MakeCurrent(SDL_Window* window, SDL_GLContext context)
{
    ++g_make_current_calls;
    return __real_SDL_GL_MakeCurrent(window, context);
}

void APIENTRY __real_glGetIntegerv(GLenum pname, GLint* data);
void APIENTRY __wrap_glGetIntegerv(GLenum pname, GLint* data)
{
    ++g_gl_get_int_calls;
    __real_glGetIntegerv(pname, data);
}

GLboolean APIENTRY __real_glIsEnabled(GLenum cap);
GLboolean APIENTRY __wrap_glIsEnabled(GLenum cap)
{
    ++g_gl_is_enabled_calls;
    return __real_glIsEnabled(cap);
}

void APIENTRY __real_glGetFloatv(GLenum pname, GLfloat* data);
void APIENTRY __wrap_glGetFloatv(GLenum pname, GLfloat* data)
{
    ++g_gl_get_float_calls;
    __real_glGetFloatv(pname, data);
}

void APIENTRY __real_glBlitFramebuffer(GLint srcX0, GLint srcY0, GLint srcX1, GLint srcY1, GLint dstX0, GLint dstY0,
                                       GLint dstX1, GLint dstY1, GLbitfield mask, GLenum filter);
void APIENTRY __wrap_glBlitFramebuffer(GLint srcX0, GLint srcY0, GLint srcX1, GLint srcY1, GLint dstX0, GLint dstY0,
                                       GLint dstX1, GLint dstY1, GLbitfield mask, GLenum filter)
{
    ++g_gl_blit_calls;
    __real_glBlitFramebuffer(srcX0, srcY0, srcX1, srcY1, dstX0, dstY0, dstX1, dstY1, mask, filter);
}

void APIENTRY __real_glTexImage2D(GLenum target, GLint level, GLint internalformat, GLsizei width, GLsizei height,
                                  GLint border, GLenum format, GLenum type, const void* pixels);
void APIENTRY __wrap_glTexImage2D(GLenum target, GLint level, GLint internalformat, GLsizei width, GLsizei height,
                                  GLint border, GLenum format, GLenum type, const void* pixels)
{
    if (pixels) {
        ++g_gl_tex_uploads;
        if (target == GL_TEXTURE_2D && level == 0 && width * height <= 256 && format == GL_RGBA &&
            type == GL_UNSIGNED_BYTE) {
            uint32_t first = 0;
            std::memcpy(&first, pixels, sizeof first);
            g_gl_small_content[g_gl_bound[g_gl_unit]] = first;
        } else {
            g_gl_small_content.erase(g_gl_bound[g_gl_unit]);
        }
    }
    __real_glTexImage2D(target, level, internalformat, width, height, border, format, type, pixels);
}

void APIENTRY __real_glActiveTexture(GLenum unit);
void APIENTRY __wrap_glActiveTexture(GLenum unit)
{
    g_gl_unit = unit;
    __real_glActiveTexture(unit);
}

void APIENTRY __real_glBindTexture(GLenum target, GLuint name);
void APIENTRY __wrap_glBindTexture(GLenum target, GLuint name)
{
    if (target == GL_TEXTURE_2D) {
        g_gl_bound[g_gl_unit] = name;
    }
    __real_glBindTexture(target, name);
}

void APIENTRY __real_glDrawArrays(GLenum mode, GLint first, GLsizei count);
void APIENTRY __wrap_glDrawArrays(GLenum mode, GLint first, GLsizei count)
{
    ++g_gl_draw_arrays_calls;
    g_gl_last_draw_texture = g_gl_bound[GL_TEXTURE0];
    __real_glDrawArrays(mode, first, count);
}

const uintptr_t* __real_n64c_dl_translate(const N64cGfxMem* mem, uint32_t dl, N64cDlArena* arena, N64cDlStats* stats,
                                          const N64cDlHooks* hooks);
const uintptr_t* __wrap_n64c_dl_translate(const N64cGfxMem* mem, uint32_t dl, N64cDlArena* arena, N64cDlStats* stats,
                                          const N64cDlHooks* hooks)
{
    ++g_dl_translate_calls;
    return __real_n64c_dl_translate(mem, dl, arena, stats, hooks);
}
}

namespace {
void encode_mtx(uint8_t* base, uint32_t phys, const float mf[4][4])
{
    int32_t words[16] = {};
    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 4; j += 2) {
            const int32_t a = static_cast<int32_t>(std::lround(mf[i][j] * 65536.0f));
            const int32_t b = static_cast<int32_t>(std::lround(mf[i][j + 1] * 65536.0f));
            words[i * 2 + j / 2] = static_cast<int32_t>((static_cast<uint32_t>(a) & 0xffff0000u) |
                                                        ((static_cast<uint32_t>(b) >> 16) & 0x0000ffffu));
            words[8 + i * 2 + j / 2] = static_cast<int32_t>(((static_cast<uint32_t>(a) & 0x0000ffffu) << 16) |
                                                            (static_cast<uint32_t>(b) & 0x0000ffffu));
        }
    }
    std::memcpy(base + phys, words, sizeof words);
}

void yaw_matrix(float degrees, float out[4][4])
{
    const float rad = degrees * 0.01745329252f;
    const float c = std::cos(rad), s = std::sin(rad);
    std::memset(out, 0, sizeof(float) * 16);
    out[0][0] = c;
    out[0][2] = -s;
    out[1][1] = 1.0f;
    out[2][0] = s;
    out[2][2] = c;
    out[3][3] = 1.0f;
}

uint32_t rect_coords(uint32_t x, uint32_t y) { return ((x * 4u) << 12) | (y * 4u); }
} // namespace

int main(int argc, char** argv)
{
    check(argc == 2, "usage: test_f3d_clean_render SETTINGS_JSON");
    if (argc != 2)
        return 1;

    const N64cF3dConfig cfg = {nullptr, argv[1], 320, 240, 640, 360, 1, 1, 0};
    N64cF3d* f3d = n64c_f3d_open(&cfg);
    check(f3d != nullptr, "open offscreen software renderer");
    if (!f3d)
        return 1;

    n64c_f3d_widescreen(f3d, 1);
    n64c_f3d_unlock(f3d, 1);

    constexpr uint32_t kRamSize = 0x100000u;
    std::vector<uint8_t> ram(kRamSize, 0);
    uint8_t* const base = ram.data();
    const N64cGfxMem mem = {base, kRamSize - 1u, 0};

    constexpr uint32_t kDlPhys = 0x001000u;
    constexpr uint32_t kMtxPhys = 0x002000u;
    constexpr uint32_t kFbPhys1 = 0x040000u;
    constexpr uint32_t kFbPhys2 = 0x060000u;
    constexpr uint32_t kDlGuest = 0x80000000u | kDlPhys;
    constexpr uint32_t kMtxGuest = 0x80000000u | kMtxPhys;

    // -------------------------------------------------------------------------
    // Part A: 3D Rock Menu (Character Select, owner = 7) with rotating model matrix.
    // -------------------------------------------------------------------------
    R_InterpGlobalReset();
    int menu_actor = 0;
    const auto build_menu_dl = [&](uint32_t fb_phys, float angle_deg, uint32_t rock_rgba) {
        constexpr uint32_t nw = 284, nh = 222;
        R_InterpGlobalBeginTick();
        float mtx[4][4];
        yaw_matrix(angle_deg, mtx);
        encode_mtx(base, kMtxPhys, mtx);
        R_InterpGlobalRecord((uint64_t)(uintptr_t)&menu_actor, R_INTERP_ACTOR_BONE, 0, 1,
                             (uintptr_t)(base + kMtxPhys), &mtx[0][0], R_INTERP_FLAG_NONE);

        std::vector<uint32_t> cmds;
        auto push = [&](uint32_t w0, uint32_t w1) {
            cmds.push_back(w0);
            cmds.push_back(w1);
        };
        push(0xFF100000u | (nw - 1u), 0x80000000u | fb_phys); // G_SETCIMG
        push(0xED000000u, rect_coords(nw, nh));               // G_SETSCISSOR
        const size_t menu_begin_bytes = cmds.size() * 4;
        const size_t rock_begin_bytes = cmds.size() * 4;
        push(0xE7000000u, 0);                                 // G_RDPPIPESYNC
        push(0xEF000000u, 0x00504340u);                       // G_RDPSETOTHERMODE (1CYCLE, XLU_SURF)
        push(0xFCFFFFFFu, 0xFFFDF6FBu);                       // G_SETCOMBINE (PRIMITIVE)
        push(0xFA000000u, rock_rgba);                         // G_SETPRIMCOLOR
        push(0xF6000000u | rect_coords(nw, 201), rect_coords(0, 18)); // rock fill
        const size_t rock_end_bytes = cmds.size() * 4;
        // 3D model matrix load + foreground widget rect
        push(0xDA380003u, kMtxGuest);                         // G_MTX (modelview | load | nopush)
        push(0xFA000000u, 0xE0C040FFu);                       // widget prim color
        push(0xF6000000u | rect_coords(220, 160), rect_coords(120, 60));
        const size_t menu_end_bytes = cmds.size() * 4;
        push(0xDF000000u, 0);                                 // G_ENDDL

        std::memcpy(base + kDlPhys, cmds.data(), cmds.size() * sizeof(uint32_t));
        const uint8_t* root = base + kDlPhys;
        n64c_menu_context_with_owner(N64C_MENU_MAIN, 7, 7, 7);
        n64c_f3d_menu_section(root, root + menu_begin_bytes, 1);
        n64c_f3d_menu_art(root + rock_begin_bytes, root + rock_end_bytes, N64C_MENU_ART_ROCK_IMAGE, 18, 201, 0, 284,
                          255);
        n64c_f3d_menu_section(root, root + menu_end_bytes, 0);
    };

    // Warmup tick 1 (populates rock cover cache and establishes prior menu frame).
    build_menu_dl(kFbPhys1, 0.0f, 0xA07850FFu);
    n64c_f3d_group_begin(f3d);
    N64cDlStats stats = {};
    check(n64c_f3d_run(f3d, &mem, kDlGuest, &stats) > 0 && !stats.bad && !stats.unknown, "menu tick 1 runs");
    check(n64c_f3d_group_end(f3d) == 1, "menu tick 1 records baseline group");
    check(n64c_f3d_present(f3d, kFbPhys1) == 1, "menu tick 1 presents");

    // Steady-state moving 3D menu tick 2 (matrices rotated -> replay_is_static == false).
    reset_counters();
    build_menu_dl(kFbPhys2, 12.0f, 0xA07850FFu);
    n64c_f3d_group_begin(f3d);
    stats = {};
    check(n64c_f3d_run(f3d, &mem, kDlGuest, &stats) > 0 && !stats.bad && !stats.unknown, "menu tick 2 runs");
    const uint32_t menu_tick2_draws = g_gl_draw_arrays_calls;
    const uint32_t menu_tick2_blits = g_gl_blit_calls;
    check(n64c_f3d_group_end(f3d) == 3, "menu tick 2 activates interpolation");
    check(n64c_f3d_interp_select(f3d, kFbPhys2, 0) != 0, "menu tick 2 replay selected");

    const uint32_t translate_before_subs = g_dl_translate_calls;
    uint32_t menu_cover_blits = menu_tick2_blits;
    const float alphas[] = {0.25f, 0.5f, 0.75f};
    for (float a : alphas) {
        const uint32_t blits_before = g_gl_blit_calls;
        check(n64c_f3d_interp_draw(f3d, a) == 1, "menu sub-frame interp_draw succeeds");
        menu_cover_blits += g_gl_blit_calls - blits_before;
        check(n64c_f3d_interp_present(f3d) == 1, "menu sub-frame interp_present succeeds");
    }
    const uint32_t menu_sub_translates = g_dl_translate_calls - translate_before_subs;
    const uint32_t menu_make_current = g_make_current_calls;
    const uint32_t menu_gl_gets = g_gl_get_int_calls + g_gl_is_enabled_calls + g_gl_get_float_calls;

    std::printf("clean_render (menu): make_current=%u gl_gets=%u (int=%u enabled=%u float=%u) cover_blits=%u "
                "(tick2=%u) tick2_draws=%u sub_translates=%u\n",
                menu_make_current, menu_gl_gets, g_gl_get_int_calls, g_gl_is_enabled_calls, g_gl_get_float_calls,
                menu_cover_blits, menu_tick2_blits, menu_tick2_draws, menu_sub_translates);

    // Bottleneck 1: Zero MakeCurrent calls in steady state.
    check(menu_make_current == 0, "menu steady state performs zero SDL_GL_MakeCurrent calls");
    // Bottleneck 2: Zero synchronous GL state readbacks and zero redundant full-res blits for unchanged rock art.
    check(menu_gl_gets == 0, "menu steady state performs zero glGet*/glIsEnabled readbacks");
    check(menu_cover_blits == 0, "cached rock cover performs zero redundant glBlitFramebuffer calls");
    // Bottleneck 3: Deferred moving tick (0 throwaway GPU draws) and zero sub-frame DL re-translations.
    check(menu_tick2_draws == 0, "moving unlocked 3D menu tick defers throwaway GPU draws");
    check(menu_sub_translates == 0, "interpolated 3D menu sub-frames perform zero display-list re-translations");

    // Lazy materialization parity: alpha 1.0 + interp_check on deferred menu surface must have 0 differing pixels.
    check(n64c_f3d_interp_draw(f3d, 1.0f) == 1, "menu alpha 1.0 materializes deferred surface");
    check(n64c_f3d_interp_check(f3d, 160, 120, nullptr, nullptr) == 0,
          "menu deferred surface matches interpolated alpha 1.0 pixel-for-pixel");
    std::vector<uint32_t> readback(160 * 120, 0);
    check(n64c_f3d_read(f3d, kFbPhys2, readback.data(), 160, 120, 222) == 1, "n64c_f3d_read succeeds on menu surface");

    // Cache invalidation check: changing the rock art color must recapture cleanly (blit count >= 1).
    reset_counters();
    build_menu_dl(kFbPhys1, 24.0f, 0x4080C0FFu);
    n64c_f3d_group_begin(f3d);
    stats = {};
    check(n64c_f3d_run(f3d, &mem, kDlGuest, &stats) > 0, "menu tick 3 with changed rock runs");
    check(n64c_f3d_group_end(f3d) == 3, "menu tick 3 activates interpolation");
    check(n64c_f3d_interp_select(f3d, kFbPhys1, 0) != 0, "menu tick 3 selected");
    check(n64c_f3d_interp_draw(f3d, 0.5f) == 1, "menu tick 3 sub-frame renders");
    std::printf("clean_render (menu cache invalidate): blits=%u\n", g_gl_blit_calls);
    check(g_gl_blit_calls >= 1, "changed rock art invalidates rock cover cache and recaptures");

    // -------------------------------------------------------------------------
    // Part B: Moving 3D World (rotating camera projection).
    // -------------------------------------------------------------------------
    n64c_menu_context_with_owner(0, -1, -1, -1);
    R_InterpGlobalReset();
    int dummy_camera = 0;
    const auto build_world_dl = [&](uint32_t fb_phys, float yaw_deg) {
        constexpr uint32_t nw = 320, nh = 240;
        R_InterpGlobalBeginTick();
        float proj[4][4];
        yaw_matrix(yaw_deg, proj);
        encode_mtx(base, kMtxPhys, proj);
        R_InterpGlobalRecord((uint64_t)(uintptr_t)&dummy_camera, R_INTERP_CAMERA_PROJ, 0, 1,
                             (uintptr_t)(base + kMtxPhys), &proj[0][0], R_INTERP_FLAG_NONE);

        std::vector<uint32_t> cmds;
        auto push = [&](uint32_t w0, uint32_t w1) {
            cmds.push_back(w0);
            cmds.push_back(w1);
        };
        push(0xFF100000u | (nw - 1u), 0x80000000u | fb_phys); // G_SETCIMG
        push(0xED000000u, rect_coords(nw, nh));               // G_SETSCISSOR
        push(0xDA380007u, kMtxGuest);                         // G_MTX (projection | load | nopush)
        push(0xE7000000u, 0);
        push(0xEF000000u, 0x00504340u);
        push(0xFCFFFFFFu, 0xFFFDF6FBu);
        push(0xFA000000u, 0x30A050FFu);
        push(0xF6000000u | rect_coords(200, 180), rect_coords(60, 40));
        push(0xDF000000u, 0);

        std::memcpy(base + kDlPhys, cmds.data(), cmds.size() * sizeof(uint32_t));
        const uint8_t* root = base + kDlPhys;
        n64c_f3d_world_range(root, root, root + cmds.size() * 4, &dummy_camera, base + kMtxPhys);
    };

    // World tick 1 (baseline).
    build_world_dl(kFbPhys1, 0.0f);
    n64c_f3d_group_begin(f3d);
    stats = {};
    check(n64c_f3d_run(f3d, &mem, kDlGuest, &stats) > 0, "world tick 1 runs");
    check(n64c_f3d_group_end(f3d) == 1, "world tick 1 baseline");

    // World tick 2 (camera turned -> moving unlocked 3D frame).
    reset_counters();
    build_world_dl(kFbPhys2, 6.0f);
    n64c_f3d_group_begin(f3d);
    stats = {};
    check(n64c_f3d_run(f3d, &mem, kDlGuest, &stats) > 0, "world tick 2 runs");
    const uint32_t world_tick2_draws = g_gl_draw_arrays_calls;
    check(n64c_f3d_group_end(f3d) == 3, "world tick 2 activates interpolation");
    check(n64c_f3d_interp_select(f3d, kFbPhys2, 0) != 0, "world tick 2 selected");

    const uint32_t world_t0 = g_dl_translate_calls;
    for (float a : alphas) {
        check(n64c_f3d_interp_draw(f3d, a) == 1, "world sub-frame interp_draw succeeds");
        check(n64c_f3d_interp_present(f3d) == 1, "world sub-frame interp_present succeeds");
    }
    const uint32_t world_sub_translates = g_dl_translate_calls - world_t0;
    const uint32_t world_make_current = g_make_current_calls;
    const uint32_t world_gl_gets = g_gl_get_int_calls + g_gl_is_enabled_calls + g_gl_get_float_calls;

    std::printf("clean_render (world): make_current=%u gl_gets=%u tick2_draws=%u sub_translates=%u\n",
                world_make_current, world_gl_gets, world_tick2_draws, world_sub_translates);

    check(world_make_current == 0, "world steady state performs zero SDL_GL_MakeCurrent calls");
    check(world_gl_gets == 0, "world steady state performs zero glGet*/glIsEnabled readbacks");
    check(world_tick2_draws == 0, "moving unlocked 3D world tick defers throwaway GPU draws");
    check(world_sub_translates == 0, "interpolated 3D world sub-frames perform zero display-list re-translations");

    // Lazy materialization via direct n64c_f3d_present + n64c_f3d_read + n64c_f3d_interp_check.
    check(n64c_f3d_present(f3d, kFbPhys2) == 1, "direct present materializes deferred world surface");
    check(n64c_f3d_interp_draw(f3d, 1.0f) == 1, "world alpha 1.0 uses materialized surface");
    check(n64c_f3d_interp_check(f3d, 160, 120, nullptr, nullptr) == 0,
          "world deferred surface matches interpolated alpha 1.0 pixel-for-pixel");

    // -------------------------------------------------------------------------
    // Part C: Real cartridge-style moving 3D rock menu (Z-clear before G_SETCIMG ->
    // draws_before_color_image=1, writes_inherited_color=0) plus a brand-new unrelated
    // foreground texture upload on tick 2. Must still defer throwaway live draws AND
    // must not bust F3dMenuCover cache on unrelated new texture insertions.
    // -------------------------------------------------------------------------
    constexpr uint32_t kZbufPhys = 0x080000u;
    constexpr uint32_t kTex1Phys = 0x090000u;
    constexpr uint32_t kTex2Phys = 0x091000u;
    // Two distinct 8x8 RGBA16 textures (128 bytes each) in RDRAM.
    for (uint32_t i = 0; i < 64; ++i) {
        base[kTex1Phys + i * 2] = 0xF8;
        base[kTex1Phys + i * 2 + 1] = 0x01; // red
        base[kTex2Phys + i * 2] = 0x07;
        base[kTex2Phys + i * 2 + 1] = 0xC1; // green
    }
    R_InterpGlobalReset();
    int zclear_actor = 0;
    const auto build_zclear_menu_dl = [&](uint32_t fb_phys, float angle_deg, uint32_t fg_tex_phys) {
        constexpr uint32_t nw = 284, nh = 222;
        R_InterpGlobalBeginTick();
        float mtx[4][4];
        yaw_matrix(angle_deg, mtx);
        encode_mtx(base, kMtxPhys, mtx);
        R_InterpGlobalRecord((uint64_t)(uintptr_t)&zclear_actor, R_INTERP_ACTOR_BONE, 0, 1,
                             (uintptr_t)(base + kMtxPhys), &mtx[0][0], R_INTERP_FLAG_NONE);

        std::vector<uint32_t> cmds;
        auto push = [&](uint32_t w0, uint32_t w1) {
            cmds.push_back(w0);
            cmds.push_back(w1);
        };
        // Z-buffer clear before color image (matches real cartridge frontend menus).
        push(0xFE000000u, 0x80000000u | kZbufPhys);           // G_SETZIMG
        push(0xFF100000u | (nw - 1u), 0x80000000u | kZbufPhys); // G_SETCIMG (depth target)
        push(0xED000000u, rect_coords(nw, nh));               // G_SETSCISSOR
        push(0xF7000000u, 0xFFFCFFFCu);                       // G_SETFILLCOLOR
        push(0xEF000000u, 0x00300000u);                       // G_RDPSETOTHERMODE (FILL)
        push(0xF6000000u | rect_coords(nw - 1u, nh - 1u), rect_coords(0, 0)); // Z-clear G_FILLRECT
        push(0xE7000000u, 0);                                 // G_RDPPIPESYNC
        push(0xFF100000u | (nw - 1u), 0x80000000u | fb_phys); // G_SETCIMG (color target)
        push(0xED000000u, rect_coords(nw, nh));               // G_SETSCISSOR
        const size_t menu_begin_bytes = cmds.size() * 4;
        const size_t rock_begin_bytes = cmds.size() * 4;
        push(0xE7000000u, 0);
        push(0xEF000000u, 0x00504340u);
        push(0xFCFFFFFFu, 0xFFFDF6FBu);
        push(0xFA000000u, 0x907050FFu);
        push(0xF6000000u | rect_coords(nw, 201), rect_coords(0, 18));
        const size_t rock_end_bytes = cmds.size() * 4;
        // 3D model matrix load + textured foreground widget using fg_tex_phys
        push(0xDA380003u, kMtxGuest);
        push(0xFD100000u, 0x80000000u | fg_tex_phys);         // G_SETTIMG RGBA16 w=1
        push(0xF5100000u, 0x07000000u);                       // G_SETTILE tile 7 load
        push(0xE6000000u, 0);                                 // G_RDPLOADSYNC
        push(0xF3000000u, 0x0703F400u);                       // G_LOADBLOCK 64 texels
        push(0xE7000000u, 0);
        push(0xF5100800u, 0x00000000u);                       // G_SETTILE tile 0 RGBA16 line=2
        push(0xF2000000u, 0x0001C01Cu);                       // G_SETTILESIZE 8x8
        push(0xFC127FFFu, 0xFFFFF838u);                       // G_SETCOMBINE TEXEL0
        push(0xE4000000u | rect_coords(136, 86), rect_coords(120, 70)); // G_TEXRECT
        push(0x00000000u, 0x04000400u);                       // s,t=0, dsdx=1, dtdy=1
        const size_t menu_end_bytes = cmds.size() * 4;
        push(0xDF000000u, 0);

        std::memcpy(base + kDlPhys, cmds.data(), cmds.size() * sizeof(uint32_t));
        const uint8_t* root = base + kDlPhys;
        n64c_menu_context_with_owner(N64C_MENU_MAIN, 7, 7, 7);
        n64c_f3d_menu_section(root, root + menu_begin_bytes, 1);
        n64c_f3d_menu_art(root + rock_begin_bytes, root + rock_end_bytes, N64C_MENU_ART_ROCK_IMAGE, 18, 201, 0, 284,
                          255);
        n64c_f3d_menu_section(root, root + menu_end_bytes, 0);
    };

    // Tick 1: warmup rock cache with texture 1 through n64c_f3d_run_task (the real frame.c entry point).
    build_zclear_menu_dl(kFbPhys1, 0.0f, kTex1Phys);
    n64c_f3d_group_begin(f3d);
    stats = {};
    check(n64c_f3d_run_task(f3d, &mem, kDlGuest, 0, &stats) > 0 && !stats.bad && !stats.unknown,
          "zclear menu tick 1 runs through n64c_f3d_run_task");
    check(stats.draws_before_color_image == 1 && stats.writes_inherited_color == 0,
          "zclear menu sets draws_before_color_image=1 without writing inherited color");
    check(n64c_f3d_group_end(f3d) == 1, "zclear menu tick 1 baseline");
    check(n64c_f3d_present(f3d, kFbPhys1) == 1, "zclear menu tick 1 presents");

    // Tick 2: rotated matrix + brand-new unrelated foreground texture kTex2Phys through n64c_f3d_run_task.
    reset_counters();
    build_zclear_menu_dl(kFbPhys2, 15.0f, kTex2Phys);
    n64c_f3d_group_begin(f3d);
    stats = {};
    check(n64c_f3d_run_task(f3d, &mem, kDlGuest, 0, &stats) > 0 && !stats.bad && !stats.unknown,
          "zclear menu tick 2 runs through n64c_f3d_run_task");
    check(n64c_f3d_last_deferred(f3d) == 1, "n64c_f3d_last_deferred reports deferred moving 3D menu tick");
    const uint32_t zclear_tick2_draws = g_gl_draw_arrays_calls;
    check(n64c_f3d_group_end(f3d) == 3, "zclear menu tick 2 activates interpolation");
    check(n64c_f3d_interp_select(f3d, kFbPhys2, 0) != 0, "zclear menu tick 2 selected");
    const uint32_t zclear_blits_before = g_gl_blit_calls;
    check(n64c_f3d_interp_draw(f3d, 0.5f) == 1, "zclear menu tick 2 sub-frame draws");
    const uint32_t zclear_cover_blits = g_gl_blit_calls - zclear_blits_before;
    std::printf("clean_render (zclear+newtex menu): tick2_draws=%u cover_blits=%u\n",
                zclear_tick2_draws, zclear_cover_blits);
    check(zclear_tick2_draws == 0,
          "moving unlocked 3D menu with Z-clear before G_SETCIMG defers throwaway GPU draws");
    check(zclear_cover_blits == 0,
          "brand-new unrelated foreground texture does not bust cached F3dMenuCover rock texture");

    // -------------------------------------------------------------------------
    // Part F: Character Select on Random. Every tick the game loads another preview character into resource cache
    // memory the previous ones left, so the preview texture's address holds new bytes every tick, and the pictures
    // come back at other addresses. The rock cover must stay cached, a picture seen before must draw with no upload,
    // and every tick must still show the character it loaded.
    // -------------------------------------------------------------------------
    {
        constexpr uint32_t kPreviewPhys[2] = {0x092000u, 0x093000u};
        const uint16_t kPatterns[3] = {0x07C1u, 0x003Fu, 0x07FFu}; // green, blue, cyan RGBA16 (A=1)
        const auto load_character = [&](uint32_t phys, int pattern) {
            for (uint32_t i = 0; i < 64; ++i) {
                base[phys + i * 2] = (uint8_t)(kPatterns[pattern] >> 8);
                base[phys + i * 2 + 1] = (uint8_t)(kPatterns[pattern] & 0xFF);
            }
        };
        // The Character Select page: rock, then the preview texture drawn with G_CC_DECALRGBA so the surface shows
        // the loaded picture's own colour.
        const auto build_preview_dl = [&](uint32_t fb_phys, uint32_t tex_phys) {
            constexpr uint32_t nw = 284, nh = 222;
            std::vector<uint32_t> cmds;
            auto push = [&](uint32_t w0, uint32_t w1) {
                cmds.push_back(w0);
                cmds.push_back(w1);
            };
            push(0xFF100000u | (nw - 1u), 0x80000000u | fb_phys);
            push(0xED000000u, rect_coords(nw, nh));
            const size_t menu_begin_bytes = cmds.size() * 4;
            const size_t rock_begin_bytes = cmds.size() * 4;
            push(0xE7000000u, 0);
            push(0xEF000000u, 0x00504340u);
            push(0xFCFFFFFFu, 0xFFFDF6FBu);
            push(0xFA000000u, 0x907050FFu);
            push(0xF6000000u | rect_coords(nw, 201), rect_coords(0, 18));
            const size_t rock_end_bytes = cmds.size() * 4;
            push(0xFD100000u, 0x80000000u | tex_phys);         // G_SETTIMG RGBA16 w=1
            push(0xF5100000u, 0x07000000u);                    // G_SETTILE tile 7 load
            push(0xE6000000u, 0);                              // G_RDPLOADSYNC
            push(0xF3000000u, 0x0703F400u);                    // G_LOADBLOCK 64 texels
            push(0xE7000000u, 0);
            push(0xF5100400u, 0x00000000u);                    // G_SETTILE tile 0 RGBA16 line=2 (8 texels)
            push(0xF2000000u, 0x0001C01Cu);                    // G_SETTILESIZE 8x8
            push(0xFC121824u, 0xFF33FFFFu);                    // G_SETCOMBINE G_CC_DECALRGBA
            push(0xE4000000u | rect_coords(160, 110), rect_coords(120, 70)); // G_TEXRECT (gSPTextureRectangle)
            push(0xE1000000u, 0x00000000u);                    // G_RDPHALF_1: s, t = 0
            push(0xF1000000u, 0x01000100u);                    // G_RDPHALF_2: dsdx = dtdy = 1/4 (8 texels, 32 px)
            const size_t menu_end_bytes = cmds.size() * 4;
            push(0xDF000000u, 0);
            std::memcpy(base + kDlPhys, cmds.data(), cmds.size() * sizeof(uint32_t));
            const uint8_t* root = base + kDlPhys;
            n64c_menu_context_with_owner(N64C_MENU_MAIN, 7, 7, 7);
            n64c_f3d_menu_section(root, root + menu_begin_bytes, 1);
            n64c_f3d_menu_art(root + rock_begin_bytes, root + rock_end_bytes, N64C_MENU_ART_ROCK_IMAGE, 18, 201, 0,
                              284, 255);
            n64c_f3d_menu_section(root, root + menu_end_bytes, 0);
        };
        constexpr int kTicks = 14, kWarmup = 4;
        uint32_t random_blits = 0, random_uploads = 0;
        int wrong_character_ticks = 0;
        // Each picture's texel decoded to RGBA8 (red in the low byte): green, blue, cyan, all opaque.
        const uint32_t kDecoded[3] = {0xFF00FF00u, 0xFFFF0000u, 0xFFFFFF00u};
        for (int tick = 0; tick < kTicks; ++tick) {
            const uint32_t phys = kPreviewPhys[tick % 2];
            const int pattern = tick % 3;
            const uint32_t fb = (tick % 2) ? kFbPhys2 : kFbPhys1;
            load_character(phys, pattern);
            build_preview_dl(fb, phys);
            reset_counters();
            g_gl_tex_uploads = 0;
            g_gl_last_draw_texture = 0;
            n64c_f3d_group_begin(f3d);
            stats = {};
            check(n64c_f3d_run_task(f3d, &mem, kDlGuest, 0, &stats) > 0 && !stats.bad && !stats.unknown,
                  "Random preview tick runs through n64c_f3d_run_task");
            (void)n64c_f3d_group_end(f3d);
            if (tick >= kWarmup) {
                random_blits += g_gl_blit_calls;
                random_uploads += g_gl_tex_uploads;
            }
            // The preview rectangle is the task's last draw: the texture object on unit 0 then must hold the picture
            // this tick loaded (its first texel as RGBA8 in memory order).
            const auto content = g_gl_small_content.find(g_gl_last_draw_texture);
            const bool right = content != g_gl_small_content.end() && content->second == kDecoded[pattern];
            if (!right) {
                ++wrong_character_ticks;
                std::printf("clean_render (Random preview tick %d): loaded %d, drew texture %u holding %08x\n", tick,
                            pattern, g_gl_last_draw_texture,
                            content == g_gl_small_content.end() ? 0u : content->second);
            }
        }
        std::printf("clean_render (Random preview churn over %d ticks): cover_blits=%u texture_uploads=%u "
                    "wrong_character_ticks=%d\n",
                    kTicks - kWarmup, random_blits, random_uploads, wrong_character_ticks);
        check(random_blits == 0, "Random preview textures reloaded into recycled memory keep the rock cover cached");
        check(random_uploads == 0, "Random preview pictures seen before draw again with zero texture uploads");
        check(wrong_character_ticks == 0, "every Random preview tick shows exactly the character it loaded");
    }

    // -------------------------------------------------------------------------
    // Part D: a solid backdrop page (owner 20002, Video options, N64C_NEEDS_SOLID_BACKDROP) over a 3D world
    // range must skip SealInPlace on the completely occluded 3D world.
    // -------------------------------------------------------------------------
    const auto build_pause_tab_dl = [&](uint32_t fb_phys) {
        constexpr uint32_t nw = 284, nh = 222;
        float proj[4][4];
        yaw_matrix(0.0f, proj);
        encode_mtx(base, kMtxPhys, proj);

        std::vector<uint32_t> cmds;
        auto push = [&](uint32_t w0, uint32_t w1) {
            cmds.push_back(w0);
            cmds.push_back(w1);
        };
        push(0xFF100000u | (nw - 1u), 0x80000000u | fb_phys);
        push(0xED000000u, rect_coords(nw, nh));
        const size_t world_begin_bytes = cmds.size() * 4;
        push(0xDA380007u, kMtxGuest);
        push(0xE7000000u, 0);
        push(0xEF000000u, 0x00504340u);
        push(0xFCFFFFFFu, 0xFFFDF6FBu);
        push(0xFA000000u, 0x208040FFu);
        push(0xF6000000u | rect_coords(nw, nh), rect_coords(0, 0));
        const size_t world_end_bytes = cmds.size() * 4;
        const size_t menu_begin_bytes = cmds.size() * 4;
        const size_t rock_begin_bytes = cmds.size() * 4;
        push(0xFA000000u, 0x886848FFu);
        push(0xF6000000u | rect_coords(nw, 201), rect_coords(0, 18));
        const size_t rock_end_bytes = cmds.size() * 4;
        const size_t menu_end_bytes = cmds.size() * 4;
        push(0xDF000000u, 0);

        std::memcpy(base + kDlPhys, cmds.data(), cmds.size() * sizeof(uint32_t));
        const uint8_t* root = base + kDlPhys;
        n64c_menu_context_with_owner(N64C_MENU_MAIN, 1, 20002, 1);
        n64c_f3d_world_range(root, root + world_begin_bytes, root + world_end_bytes, &dummy_camera, base + kMtxPhys);
        n64c_f3d_menu_section(root, root + menu_begin_bytes, 1);
        n64c_f3d_menu_art(root + rock_begin_bytes, root + rock_end_bytes, N64C_MENU_ART_ROCK_IMAGE, 18, 201, 0, 284,
                          255);
        n64c_f3d_menu_section(root, root + menu_end_bytes, 0);
    };
    // Warmup rock cover cache for owner 22, then measure steady-state blits.
    build_pause_tab_dl(kFbPhys1);
    n64c_f3d_group_begin(f3d);
    stats = {};
    check(n64c_f3d_run(f3d, &mem, kDlGuest, &stats) > 0, "pause tab warmup runs");
    (void)n64c_f3d_group_end(f3d);
    reset_counters();
    build_pause_tab_dl(kFbPhys2);
    n64c_f3d_group_begin(f3d);
    stats = {};
    check(n64c_f3d_run(f3d, &mem, kDlGuest, &stats) > 0, "pause tab steady runs");
    (void)n64c_f3d_group_end(f3d);
    const uint32_t pause_tab_blits = g_gl_blit_calls;
    std::printf("clean_render (pause tab solid backdrop): blits=%u\n", pause_tab_blits);
    check(pause_tab_blits == 0,
          "solid-backdrop pause menu skips redundant SealInPlace blit on occluded 3D world");

    // -------------------------------------------------------------------------
    // Part E: Brightness blit + scanout present must perform zero glGet*/glIsEnabled stalls.
    // -------------------------------------------------------------------------
    n64c_f3d_brightness(f3d, 65);
    reset_counters();
    check(n64c_f3d_present(f3d, kFbPhys2) == 1, "brightness blit present succeeds");
    const uint32_t bright_gets = g_gl_get_int_calls + g_gl_is_enabled_calls + g_gl_get_float_calls;
    std::printf("clean_render (brightness present): gl_gets=%u (int=%u enabled=%u float=%u)\n",
                bright_gets, g_gl_get_int_calls, g_gl_is_enabled_calls, g_gl_get_float_calls);
    check(bright_gets == 0, "brightness/area blit present performs zero glGet*/glIsEnabled readbacks");
    n64c_f3d_brightness(f3d, 50);

    n64c_f3d_close(f3d);
    std::printf("f3d_clean_render: %s (%d checks, %d failures)\n", failures ? "FAIL" : "ok", checks, failures);
    return failures ? 1 : 0;
}
