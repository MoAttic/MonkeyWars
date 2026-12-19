// SPDX-License-Identifier: GPL-3.0-or-later
// n64c_f3d: wiring of the pinned Fast3D interpreter for the port (see n64c_f3d.h). The interpreter
// takes its collaborators by injection (Interpreter::Init): the port's window, LUS's OpenGL backend,
// a console-variable store and a resource manager that holds only Fast3D's shader archive. Colour
// images become Fast3D framebuffers through n64c_dl's colour-image hook (OTR_G_SETFB after each
// G_SETCIMG). A list that draws before G_SETCIMG inherits the previous guest color target.
#ifdef _WIN32
#include <GL/glew.h>
#endif
#include "n64c_f3d.h"
#include "ui/n64c_menu_pointer.h"
#include "ui/n64c_steel_caps.h"
#include "renderer/r_interp.h"
#include "ui/n64c_menu.h"
#include <atomic>
#include <unordered_set>
#include "f3d_window.h"
#include "f3d_target_sync.h"
#include "f3d_surface.h"
#include "f3d_scanout_blit.h"
#include "f3d_scoped_setting.h"
#include "f3d_group.h"
#include "f3d_tmem.h"
#include "f3d_native_raster.h"
#include "f3d_widescreen.h"
#include "f3d_menu_font.h"
#include "f3d_dynamic_lights.h"
#include "f3d_2d_enhance.h"
#include "ui/n64c_hud.h"
#include "f3d_menu_theme.h"
#include "menu_frame_sides.h"
#include "stb_image.h"
#include "f3d_pak_wide.h"
extern "C" {
void n64c_gu_set_cull_widening(float widening);
void n64c_gu_set_cull_heightening(float heightening);
}
#include "fast/interpreter.h"
#include "fast/backends/gfx_opengl.h"
#include "fast/debug/GfxDebugger.h"
#include "ship/config/Config.h"
#include "ship/config/ConsoleVariable.h"
#include "ship/resource/ResourceManager.h"
#include "ship/thread/ThreadPool.h"
#ifndef N64C_F3D_NO_EGL
#include <EGL/egl.h>
#include <EGL/eglext.h>
#endif
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_opengl.h>
#include "f3d_area_blit.h"
#include "f3d_brightness.h"
#include "f3d_brightness_blit.h"
#include "f3d_title_compose.h"
#include "f3d_menu_cover.h"
#include "f3d_overlay_hold.h"
#include "f3d_present_policy.h"
#include "render/native_render.h"
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>
#include "f3d_world_target.h"
static_assert(N64c::kAspectAuto == N64C_ASPECT_AUTO && N64c::kAspect4x3 == N64C_ASPECT_4_3 &&
              N64c::kAspect16x9 == N64C_ASPECT_16_9 && N64c::kAspect16x10 == N64C_ASPECT_16_10 &&
              N64c::kAspect21x9 == N64C_ASPECT_21_9,
              "Fast3D aspect constants match N64C_ASPECT_*");
static thread_local N64c::F3dTargetSync* world_target_sync = nullptr;
// The passes of a task timed on the GPU where the context has timer queries (f3d_pass_timer.h), reported with the
// boot-f3d-tasks line. The graphics thread alone touches it.
using N64c::F3dPass;
static N64c::F3dGlTimerBackend g_pass_timer_backend;
static N64c::F3dPassTimer g_pass_timer(&g_pass_timer_backend);

namespace Fast {
void GfxSetInstance(std::shared_ptr<Interpreter> gfx);
}

// Frame-rate unlock (see n64c_f3d.h): per-task summary and retained translated render frame.
// Simulation ticks publish engine transforms into r_interp; each unlock tick translates once into
// a self-contained RenderFrame and sub-frames evaluate interpolated transforms directly without
// RDRAM snapshots or display-list re-translation.
struct TaskRec {
    uint32_t dl, other_mode_h, scissor_lry;
    uint32_t zimg_phys;
    int zimg_known;
    bool writes_inherited_color;
    uint32_t commands, lists;
    uint32_t inherited_surface = 0;
};
struct MenuSpan {
    size_t begin, end;
    N64c::MenuKey key;
};
// The draws of one part of the Controller Pak page, by byte offset from the section's start (n64c_pak_part.h).
struct PakSpan {
    size_t begin, end;
    uint8_t part;
};
struct HudSection {
    size_t begin; // byte offset from the guest root list
    std::vector<uint8_t> source;
    std::vector<MenuSpan> items{};
    N64c::MenuFrameEdges frame_edges{};
    std::vector<PakSpan> pak_spans{};
    int cursor_x = -1, cursor_y = -1; // the selected choice's published position, menu pixels (-1: none)
    // A view span (a HUD element or a view border) replays with its own markers: the begin marker names the edge the
    // game declared. Zero for the sections whose caller names the markers.
    uintptr_t begin_marker = 0, end_marker = 0;
    // A split screen panel's begin or end (n64c_f3d_panel_begin): a point in the list, no commands of its own. A begin
    // carries the panel's x span in native pixels; the run's panel table gets it and the marker names its slot.
    enum class Panel : uint8_t { None, Begin, End } panel = Panel::None;
    N64c::WidePanel panel_span{};
    int panel_player = -1;
    std::vector<N64c::MenuArtTag> art{}; // the tagged rock and inset draws, first and end in bytes from the section's start
};
using HudSections = std::vector<HudSection>;
struct Group : N64c::F3dGroup<int, TaskRec> {
};
struct RenderFrame {
    struct FbBind {
        uintptr_t* slot = nullptr;
        uint32_t phys = 0;
        uint32_t width = 0;
        uint32_t height = 0;
        bool vi_raster = false;
    };
    struct InterpSlot {
        const Mtx* target = nullptr;
        float prev[16] = {};
        float curr[16] = {};
        uint32_t kind = 0;
        bool moved = false;
    };

    N64cDlArena dl_arena = {};
    const uintptr_t* root = nullptr;
    N64cDlStats stats = {};
    uint64_t serial = 0;
    uint32_t surface = 0;
    uint32_t inherited_surface = 0;
    uint32_t drawable_w = 0, drawable_h = 0;
    int render_scale = 0;
    unsigned advanced_video = 0;
    int aspect_ratio = N64C_ASPECT_AUTO;
    unsigned hud_corners_mask = 0;
    N64c::WidePanelTable panels{};
    N64c::MenuBackdrop rock{};
    N64c::MenuFrameEdges frame_edges{};
    uint64_t rock_dl_hash = 0;
    float menu_zoom = 1.0f;
    bool extend_frame = false;
    bool title_backdrop = false;
    bool world_candidate = false;
    bool world_ineligible = false;
    uint32_t world_color = 0;
    std::set<uint32_t> world_textures;
    std::array<int, 2> cursor{{-1, -1}};
    N64cMenuPresentation menu_presentation{};
    const uint8_t* tex_mem_lo = nullptr;
    const uint8_t* tex_mem_hi = nullptr;
    bool textures_checked = false;
    Fast::RDP rdp;
    Fast::RSP rsp;
    std::vector<FbBind> fb_binds;
    std::vector<InterpSlot> interp_slots;
    bool has_continuous_track = false;
    bool has_camera_track = false;
    bool has_motion = false;
    bool surface_rendered = true;

    RenderFrame() = default;
    ~RenderFrame() { n64c_dl_arena_free(&dl_arena); }
    RenderFrame(const RenderFrame&) = delete;
    RenderFrame& operator=(const RenderFrame&) = delete;

    void ResetForReuse()
    {
        n64c_dl_arena_reset(&dl_arena);
        root = nullptr;
        stats = {};
        serial = 0;
        surface = 0;
        inherited_surface = 0;
        drawable_w = drawable_h = 0;
        render_scale = 0;
        advanced_video = 0;
        aspect_ratio = N64C_ASPECT_AUTO;
        hud_corners_mask = 0;
        panels = {};
        rock = {};
        frame_edges = {};
        rock_dl_hash = 0;
        menu_zoom = 1.0f;
        extend_frame = title_backdrop = false;
        world_candidate = world_ineligible = false;
        world_color = 0;
        world_textures.clear();
        cursor = {{-1, -1}};
        menu_presentation = {};
        tex_mem_lo = tex_mem_hi = nullptr;
        textures_checked = false;
        fb_binds.clear();
        interp_slots.clear();
        has_continuous_track = has_camera_track = has_motion = false;
        surface_rendered = true;
    }

    void SwapWith(RenderFrame& other)
    {
        std::swap(dl_arena, other.dl_arena);
        std::swap(root, other.root);
        std::swap(stats, other.stats);
        std::swap(serial, other.serial);
        std::swap(surface, other.surface);
        std::swap(inherited_surface, other.inherited_surface);
        std::swap(drawable_w, other.drawable_w);
        std::swap(drawable_h, other.drawable_h);
        std::swap(render_scale, other.render_scale);
        std::swap(advanced_video, other.advanced_video);
        std::swap(aspect_ratio, other.aspect_ratio);
        std::swap(hud_corners_mask, other.hud_corners_mask);
        std::swap(panels, other.panels);
        std::swap(rock, other.rock);
        std::swap(frame_edges, other.frame_edges);
        std::swap(rock_dl_hash, other.rock_dl_hash);
        std::swap(menu_zoom, other.menu_zoom);
        std::swap(extend_frame, other.extend_frame);
        std::swap(title_backdrop, other.title_backdrop);
        std::swap(world_candidate, other.world_candidate);
        std::swap(world_ineligible, other.world_ineligible);
        std::swap(world_color, other.world_color);
        world_textures.swap(other.world_textures);
        std::swap(cursor, other.cursor);
        std::swap(menu_presentation, other.menu_presentation);
        std::swap(tex_mem_lo, other.tex_mem_lo);
        std::swap(tex_mem_hi, other.tex_mem_hi);
        std::swap(textures_checked, other.textures_checked);
        std::swap(rdp, other.rdp);
        std::swap(rsp, other.rsp);
        fb_binds.swap(other.fb_binds);
        interp_slots.swap(other.interp_slots);
        std::swap(has_continuous_track, other.has_continuous_track);
        std::swap(has_camera_track, other.has_camera_track);
        std::swap(has_motion, other.has_motion);
        std::swap(surface_rendered, other.surface_rendered);
    }
};
struct N64cF3d {
    N64cF3dConfig config;
    std::shared_ptr<Ship::Config> settings;
    std::shared_ptr<Ship::ConsoleVariable> cvars;
    std::shared_ptr<Ship::ResourceManager> resources;
    std::shared_ptr<Fast::Interpreter> interpreter;
    N64c::F3dWindow* window = nullptr;            // the interpreter keeps raw pointers to both;
    Fast::GfxRenderingAPIOGL* renderer = nullptr; // they are freed after it in n64c_f3d_close
    N64c::F3dTargetSync* target_sync = nullptr;   // what the interpreter draws through (f3d_target_sync.h)
    N64cDlArena arena = {};
    std::map<uint32_t, int> surfaces;           // colour image physical address -> Fast3D framebuffer
    uint32_t surface = 0;                       // latest colour image bound by the latest run
    uintptr_t wrapper[8] = {};
    std::string gl_renderer;
    std::atomic<unsigned> advanced_video{0}; // texture mode in the low byte, MSAA samples above it
    std::atomic<int> brightness{N64c::kBrightnessDefault};
    unsigned tested_msaa = 0, supported_msaa = 0;
    bool unlock = false, in_sub = false, have_cur = false, interp = false;
    bool interp_uses_game_surface = false;
    unsigned gl_check_frames = 0;
    bool drew_native_raster = false;
    bool pending_deferred = false;
    bool last_live_deferred = false;
    bool in_materialize = false;
    RenderFrame pending_frame;
    RenderFrame* capture_frame = nullptr;
    std::unordered_set<const Mtx*> capture_targets;
    uint32_t build_tick16 = 0;       // the low 16 bits of the game tick that built the list being translated
    bool build_tick_known = false;   // set by the list's build tick tag, kept for a list that carries none
    // The guest display ring has three color images (COMMON/DISPLAY.H).
    N64c::F3dReplayRing<RenderFrame, 3> replays;
    RenderFrame* active_replay = nullptr;
    uint64_t replay_serial = 0;
    // The last interpolated picture drawn: the retained frame, its serial and alpha, and the draw epoch right after it.
    // A picture asked for with the same three and no draw since is the picture already in the sub surface.
    const RenderFrame* last_replay = nullptr;
    uint64_t last_replay_serial = 0, last_replay_epoch = 0;
    float last_replay_alpha = -1.0f;
    size_t active_interp_transforms = 0;
    bool trace_cursor = false;
    std::array<uint64_t, N64C_TRACE_TILES_X * N64C_TRACE_TILES_Y> tile_hashes{};
    std::array<int, 2> cursor{}, shown_cursor{{-1, -1}};
    std::map<uint32_t, std::array<int, 2>> surface_cursors;
    // The rock cover fill (draw_menu_cover): the rock copied out of the surface, then zoomed back over all of it.
    N64c::F3dMenuCover menu_cover;
    uint64_t cover_last_rock_hash = 0, cover_last_key = 0;
    // The console's side assets (draw_menu_frame_sides): the program and one texture per asset.
    GLuint menu_side_program = 0, menu_side_vao = 0, menu_side_texture[3] = {};
    GLint menu_side_rect = -1, menu_side_fill = -1, menu_side_fill_alpha = -1, menu_side_alpha = -1;
    N64cMenuPresentation traced_menu{};
    N64c::F3dWorldTarget world_target;
    std::set<uint32_t> world_textures;
    uint32_t world_color = 0;
    int world_id = -1;
    bool world_candidate = false, world_ineligible = false;
    struct NativeOverlayTex {
        GLuint id = 0;
        uint32_t width = 0, height = 0;
    };
    GLuint native_overlay_program = 0, native_overlay_vao = 0, native_overlay_vbo = 0, native_overlay_ebo = 0;
    GLint native_overlay_use_tex = -1, native_overlay_tex_loc = -1, native_overlay_alpha_cutoff = -1;
    GLint native_overlay_flip_y = -1; // -1 for a game surface, whose rows the interpreter stores from the bottom
    std::unordered_map<const uint8_t*, NativeOverlayTex> native_overlay_textures;
    // The native mesh draw (r_native.h): its program, uniform locations and buffers.
    struct NativeMesh {
        GLuint program = 0, vao = 0, vbo = 0, nbo = 0, ebo = 0;
        GLint model = -1, view = -1, proj = -1, flip_y = -1, tex = -1, use_tex = -1, combiner = -1;
        GLint alpha_compare = -1, alpha_cutoff = -1, fog_mode = -1, fog_color = -1, fog_range = -1;
        GLint dyn_enabled = -1, dyn_count = -1, dyn_pos_rad = -1, dyn_col_int = -1, dyn_params = -1;
        GLint dyn_caster_count = -1, dyn_casters = -1, dyn_camera = -1, dyn_weapon = -1;
    } native_mesh;
    Group pending, cur, prev;
    std::map<uint32_t, int> sub_surfaces;       // reusable scratch framebuffer(s) for interpolated sub-frame draws
    uint32_t sub_surface = 0;
    uint32_t sub_surface_key = 0;
    int aspect_ratio = N64C_ASPECT_AUTO;
    bool widescreen = true;
    N64cF3dScanout scanout = {};
    N64c::F3dAreaBlit scanout_area;
    N64c::F3dBrightnessBlit brightness_blit;
    N64c::F3dTitleCompose title_compose;
    GLuint native_raster_texture = 0;
    // The window overlays (transition fade) of the game frame on screen, drawn over every present of it.
    N64c::OverlayHold<N64cNativeOverlay> overlay_hold;
    // Presents left whose whole window is cleared after an aspect swap (every swapchain image).
    int aspect_swap_clears = 0;
    std::string overlay;                       // the options screen's text, drawn over every presented picture
    int overlay_selected = -1, overlay_scale = 3;
    std::string window_shot;                    // a file the next presented window picture (overlay included) is written to
    bool window_capture_armed = false;          // retain the next presented window picture for readback
    bool window_capture_valid = false;          // true when the retained picture presented a rendered surface
    uint32_t window_capture_phys = 0;
    uint32_t window_capture_w = 0, window_capture_h = 0;
    std::vector<uint32_t> window_capture_rgba;  // top row first, RGBA8 (red in the low byte)
    uint64_t texture_task_serial = 0;           // monotonic live-task counter for once-per-task texture hash checks
    uint32_t max_surface_w = 0, max_surface_h = 0;
};
// The game surfaces presented since the cartridge last drew into them: the next draw into one starts a new frame there,
// and its pillars (outside the centred 4:3 frame) are cleared to black so they hold only that frame's hor+ extension.
// A surface new or resized since it was last bound holds undefined pixels there, so it is cleared too.
static std::set<int> g_presented_surfaces;
static std::set<int> g_native_resized_surfaces;
struct SurfaceView {
    uint32_t width = 0, height = 0;
    float aspect_scale = 1.0f;
    uint32_t world_width = 0, world_height = 0;
    // The menu presentation the last draw into this surface ran under: present shows the surface under that, not under
    // whatever the game's screen owner is by the time the picture reaches the window.
    N64cMenuPresentation presentation{};
    bool has_presentation = false;
    float menu_zoom = 1.0f; // the zoom the last menu section drew with, for the pointer's map back to the game
    // The last draw into this surface drew the cartridge's rock panel (a pause with no world behind it).
    bool rock_page = false;
    // The last draw into this surface placed Controller Pak parts across the widened frame.
    bool pak_wide = false;
    // Full-screen fill/fade transform drawn onto this surface after draw_menu_cover captured the rock.
    N64c::CoverFade cover_fade{};
    // The last draw into this surface uploaded RGB5551 dithered pixels from the native raster shadow pass.
    bool native_dither = false;
    // The aspect mode the last draw into this surface ran under (N64C_ASPECT_*, negative before any): present shows the
    // surface under that mode, not under a mode swapped since (PresentAspectMode).
    int aspect_mode = -1;
};
// The aspect mode of the drawable the running task draws for, set with it (update_drawable).
static int g_render_aspect_mode = -1;
static std::map<int, SurfaceView> g_surface_views;
// The surfaces the running task has bound, latched with its presentation when the task finishes drawing.
static std::set<int> g_drawn_surfaces;
static thread_local Fast::GfxRenderingAPIOGL* g_wide_renderer = nullptr;
static void wide_surface_begun(int fb, uint32_t width, uint32_t height, float k)
{
    const bool presented = g_presented_surfaces.erase(fb) > 0;
    const bool native_resized = g_native_resized_surfaces.erase(fb) > 0;
    auto& view = g_surface_views[fb];
    const bool resized = view.width != width || view.height != height;
    view.aspect_scale = k;
    view.aspect_mode = g_render_aspect_mode;
    if (!presented && !resized && !native_resized)
        return;
    const auto presentation = view.presentation;
    const bool has_presentation = view.has_presentation;
    const float zoom = view.menu_zoom;
    const bool rock_page = view.rock_page;
    const auto cover_fade = view.cover_fade;
    view = {width, height, k, width, height};
    view.presentation = presentation;
    view.has_presentation = has_presentation;
    view.menu_zoom = zoom;
    view.rock_page = rock_page;
    view.cover_fade = cover_fade;
    view.aspect_mode = g_render_aspect_mode;
    // The scratch target was cleared as it was bound. This callback otherwise
    // uses drawable coordinates directly against the GL framebuffer.
    if (world_target_sync && world_target_sync->WorldBound()) return;
    if (native_resized) {
        GLboolean scissoring = GL_FALSE;
        if (g_wide_renderer) {
            scissoring = g_wide_renderer->GetTrackedGlState().scissor_enabled ? GL_TRUE : GL_FALSE;
        } else {
            scissoring = glIsEnabled(GL_SCISSOR_TEST);
        }
        if (scissoring)
            glDisable(GL_SCISSOR_TEST);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        if (scissoring)
            glEnable(GL_SCISSOR_TEST);
        return;
    }
    const GLsizei pillar = (GLsizei)std::floor(N64c::WidePillar((float)width, k));
    const GLsizei margin = (GLsizei)std::floor(N64c::WideVerticalMargin((float)height, k));
    if (pillar <= 0 && margin <= 0)
        return;
    GLint box[4] = {0, 0, 0, 0};
    GLboolean scissoring = GL_FALSE;
    if (g_wide_renderer) {
        const auto gl = g_wide_renderer->GetTrackedGlState();
        for (int i = 0; i < 4; ++i) box[i] = gl.scissor[i];
        scissoring = gl.scissor_enabled ? GL_TRUE : GL_FALSE;
    } else
    {
        glGetIntegerv(GL_SCISSOR_BOX, box);
        scissoring = glIsEnabled(GL_SCISSOR_TEST);
    }
    glEnable(GL_SCISSOR_TEST);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    if (pillar > 0) {
        glScissor(0, 0, pillar, (GLsizei)height);
        glClear(GL_COLOR_BUFFER_BIT);
        glScissor((GLint)width - pillar, 0, pillar, (GLsizei)height);
        glClear(GL_COLOR_BUFFER_BIT);
    }
    if (margin > 0) {
        glScissor(0, 0, (GLsizei)width, margin);
        glClear(GL_COLOR_BUFFER_BIT);
        glScissor(0, (GLint)height - margin, (GLsizei)width, margin);
        glClear(GL_COLOR_BUFFER_BIT);
    }
    glScissor(box[0], box[1], box[2], box[3]);
    if (!scissoring)
        glDisable(GL_SCISSOR_TEST);
}

// n64c_dl hook: the framebuffer of this colour image, created on first use at the game's size (its
// scissor's height; the configured one until the game has set a scissor).
extern "C" unsigned n64c_vi_retrace_count(void);
static unsigned g_presents = 0; // graphics-thread view of the host present count
static constexpr uint32_t kSubScratchPrimary = 1u;
static constexpr uint32_t kSubScratchInherited = 2u;
static int color_image(void* user, uint32_t phys, uint32_t width, uint32_t height, uintptr_t extra[2])
{
    auto* f3d = static_cast<N64cF3d*>(user);
    if (!f3d->in_sub && !f3d->in_materialize && f3d->unlock)
        f3d->replays.Invalidate(phys);
    const uint32_t surface_key = f3d->in_sub ? kSubScratchPrimary : phys;
    auto& surface_map = f3d->in_sub ? f3d->sub_surfaces : f3d->surfaces;
    uint32_t prev_orig_w = 0, prev_orig_h = 0;
    bool had_surface = false;
    if (const auto existing = surface_map.find(surface_key); existing != surface_map.end()) {
        if (const auto fb_it = f3d->interpreter->mFrameBuffers.find(existing->second);
            fb_it != f3d->interpreter->mFrameBuffers.end()) {
            prev_orig_w = fb_it->second.orig_width;
            prev_orig_h = fb_it->second.orig_height;
            had_surface = true;
        }
    }
    const int fb = N64c::ColorImageSurface(*f3d->interpreter, *f3d->target_sync,
                                          surface_map,
                                          surface_key, width, height ? height : f3d->config.fb_h,
                                          width != 0 && width == f3d->scanout.source_width);
    const auto& info = f3d->interpreter->mFrameBuffers.at(fb);
    if (had_surface && (prev_orig_w != info.orig_width || prev_orig_h != info.orig_height))
        g_native_resized_surfaces.insert(fb);
    f3d->target_sync->TrackColorSurface(fb, info.applied_width, info.applied_height, info.orig_width, info.orig_height);
    g_drawn_surfaces.insert(fb);
    if (f3d->world_candidate) {
        if (f3d->world_id == -1) {
            f3d->world_id = fb;
            f3d->world_color = phys;
        } else if (f3d->world_id != fb) {
            f3d->world_ineligible = true;
        }
    }
    if (f3d->in_sub) {
        f3d->sub_surface = phys;
        f3d->sub_surface_key = surface_key;
    } else {
        f3d->surface = phys;
    }
    extra[0] = (uintptr_t)(uint8_t)Fast::OTR_G_SETFB << 24;
    extra[1] = (uintptr_t)fb;
    return 1;
}

static void color_image_slot(void* user, uintptr_t* fb_slot, uint32_t phys, uint32_t width, uint32_t height)
{
    auto* f3d = static_cast<N64cF3d*>(user);
    if (!f3d->capture_frame || !fb_slot)
        return;
    f3d->capture_frame->fb_binds.push_back(
        {fb_slot, phys, width, height, width != 0 && width == f3d->scanout.source_width});
}

// Where matrix loads end between two boot-f3d-interp lines: the first test each one fails, or tracked when the
// track is continuous.
static struct {
    unsigned loads = 0, no_capture = 0, no_address = 0, repeated = 0, unknown_address = 0, snapped = 0, tracked = 0;
} g_matrix_why;

static void build_tick_seen(void* user, uint32_t tick16)
{
    auto* f3d = static_cast<N64cF3d*>(user);
    f3d->build_tick16 = tick16;
    f3d->build_tick_known = true;
}

// The tick the list being translated was built on. The graphics work can run a tick behind the game, so this is the
// current tick or the one before, whichever carries the list's 16 bit stamp.
static uint64_t list_build_tick(const N64cF3d* f3d)
{
    const uint64_t now = R_InterpTick(R_InterpGlobal());
    if (!f3d->build_tick_known)
        return now;
    uint64_t tick = (now & ~0xFFFFull) | f3d->build_tick16;
    if (tick > now)
        tick -= 0x10000ull;
    return tick;
}

static void matrix_bound(void* user, const uintptr_t cmd[2], uintptr_t guest_addr)
{
    auto* f3d = static_cast<N64cF3d*>(user);
    ++g_matrix_why.loads;
    if (!f3d->capture_frame) {
        ++g_matrix_why.no_capture;
        return;
    }
    if (!guest_addr || !cmd[1]) {
        ++g_matrix_why.no_address;
        return;
    }
    const auto* target = reinterpret_cast<const Mtx*>(cmd[1]);
    if (!f3d->capture_targets.insert(target).second) {
        ++g_matrix_why.repeated;
        return;
    }
    R_InterpSample sample{};
    if (!R_InterpGlobalLookupAddrAt(guest_addr, list_build_tick(f3d), &sample)) {
        ++g_matrix_why.unknown_address;
        return;
    }
    if (sample.snapped) ++g_matrix_why.snapped;
    else ++g_matrix_why.tracked;
    RenderFrame::InterpSlot slot{};
    slot.target = target;
    std::memcpy(slot.prev, sample.prev, sizeof(slot.prev));
    std::memcpy(slot.curr, sample.curr, sizeof(slot.curr));
    slot.kind = sample.kind;
    slot.moved = sample.moved != 0;
    f3d->capture_frame->interp_slots.push_back(slot);
    if (!sample.snapped) {
        f3d->capture_frame->has_continuous_track = true;
        if (sample.kind == R_INTERP_CAMERA_PROJ || sample.kind == R_INTERP_CAMERA_WEAPON_PROJ)
            f3d->capture_frame->has_camera_track = true;
    }
    if (sample.moved)
        f3d->capture_frame->has_motion = true;
}
// SDL's offscreen driver takes the first EGL device that initialises; pick Mesa's software device
// instead so results do not depend on the host GPU.
static void prefer_software_device()
{
#ifdef N64C_F3D_NO_EGL
    return; // Windows: SDL's windows driver creates the context through WGL (Mesa's opengl32.dll on a host without a GPU)
#else
    auto query = (PFNEGLQUERYDEVICESEXTPROC)eglGetProcAddress("eglQueryDevicesEXT");
    auto query_string = (PFNEGLQUERYDEVICESTRINGEXTPROC)eglGetProcAddress("eglQueryDeviceStringEXT");
    EGLDeviceEXT devices[16];
    EGLint count = 0;
    if (!query || !query_string || !query(16, devices, &count))
        return;
    for (EGLint i = 0; i < count; i++) {
        const char* extensions = query_string(devices[i], EGL_EXTENSIONS);
        if (extensions && std::strstr(extensions, "EGL_MESA_device_software")) {
            SDL_SetHint("SDL_HINT_EGL_DEVICE", std::to_string(i).c_str());
            return;
        }
    }
#endif
}

extern "C" int n64c_fp_traps_mask(void);
extern "C" void n64c_fp_traps_restore(int enabled);
namespace {
// Host code (this renderer, the graphics driver) runs with the guest's floating point traps masked (n64c_system.h).
struct FpMasked {
    int enabled = n64c_fp_traps_mask();
    ~FpMasked() { n64c_fp_traps_restore(enabled); }
};
} // namespace
static bool prepare_native_overlay(N64cF3d* f3d);
static bool prepare_menu_sides(N64cF3d* f3d);
extern "C" N64cF3d* n64c_f3d_open(const N64cF3dConfig* config)
{
    FpMasked fp_masked;
    if (!config || !config->window_w || !config->window_h || !config->fb_w || !config->fb_h)
        return nullptr;
    N64c::F3dContextScope context; // Restore prior context on early error; keep bound on the host thread on success.
    auto f3d = std::make_unique<N64cF3d>();
    f3d->config = *config;
    N64c::g_opcode_timing = std::getenv("N64C_OPCODE_TIMING") != nullptr;
    f3d->trace_cursor = config->trace_cursor != 0;
    std::string shaders = config->shaders ? config->shaders : "", settings = config->settings ? config->settings : "";
    try {
        // The program folder on every platform (SDL resolves the running executable).
        const char* base = SDL_GetBasePath();
        const std::filesystem::path exe = base ? std::filesystem::path(base) : std::filesystem::current_path();
        if (shaders.empty())
            shaders = (exe / "fast3d-shaders.o2r").string();
        if (settings.empty())
            settings = (exe / "fast3d-settings.json").string();
        f3d->settings = std::make_shared<Ship::Config>(settings);
        f3d->cvars = std::make_shared<Ship::ConsoleVariable>(f3d->settings);
        // The resource manager loads through a thread pool even for synchronous loads.
        f3d->resources = std::make_shared<Ship::ResourceManager>(std::make_shared<Ship::ThreadPool>(1));
        f3d->resources->Init(nlohmann::json{{"archivePaths", std::vector<std::string>{shaders}}});
    } catch (const std::exception& e) {
        std::fprintf(stderr, "n64c_f3d: %s: %s\n", shaders.c_str(), e.what());
        return nullptr;
    }
    if (config->offscreen)
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    if (config->software)
        prefer_software_device();
    f3d->interpreter = std::make_shared<Fast::Interpreter>();
    N64c::g_wide_surface_begun = wide_surface_begun;
    Fast::GfxSetInstance(f3d->interpreter);
    f3d->interpreter->SetGfxDebugger(std::make_shared<Fast::GfxDebugger>());
    f3d->window = new N64c::F3dWindow();
    f3d->window->SetHeadless(config->offscreen != 0);
    f3d->window->SetBackendChoice(config->renderer ? config->renderer : "auto", config->adapter ? config->adapter : "auto");
    f3d->renderer = new Fast::GfxRenderingAPIOGL(f3d->cvars, f3d->resources);
    const auto create_color_target = [renderer = f3d->renderer] {
        // Creating a companion during a draw must preserve the interpreter's cached texture binding.
        GLint bound_texture = 0;
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound_texture);
        const int id = renderer->CreateFramebuffer();
        glBindTexture(GL_TEXTURE_2D, (GLuint)bound_texture);
        return id;
    };
    const auto color_target_complete = [] {
        const bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
        if (!complete) std::fprintf(stderr, "boot-gl: MSAA target incomplete; drawing single-sampled\n");
        return complete;
    };
    f3d->target_sync = new N64c::F3dTargetSync(*f3d->renderer, create_color_target, color_target_complete);
    f3d->target_sync->SetPassTimer(&g_pass_timer);
    // The pass timer's GPU stamps are for a measured run: the harness turns them on (n64c_f3d_time_passes) and
    // RAGE_PASS_TIMER=1 turns them on for a played game. Off, a frame issues no timer query and creates no query
    // object, and the passes are timed on the CPU clock alone (boot-f3d-passes reports timer=wall).
    const char* pass_timer = std::getenv("RAGE_PASS_TIMER");
    g_pass_timer.SetGpuTiming(pass_timer && std::strcmp(pass_timer, "1") == 0);
    // RAGE_SEAL_CACHE=0 seals every range every frame, to compare the two on one build.
    const char* seal_cache = std::getenv("RAGE_SEAL_CACHE");
    f3d->target_sync->SetSealCache(!seal_cache || std::strcmp(seal_cache, "0") != 0);
    f3d->world_target.SetGlStateReader(
        [](void* user, N64c::F3dWorldGlState* out) -> bool {
            const auto gl = static_cast<Fast::GfxRenderingAPIOGL*>(user)->GetTrackedGlState();
            out->draw_fbo = gl.draw_fbo;
            out->program = gl.program;
            out->vao = gl.vao;
            out->tex0 = gl.tex0;
            out->tex1 = gl.tex1;
            out->active_unit = gl.active_unit;
            for (int i = 0; i < 4; ++i) {
                out->viewport[i] = gl.viewport[i];
                out->scissor[i] = gl.scissor[i];
            }
            out->blend = gl.blend;
            out->depth = gl.depth;
            out->cull = false;
            out->scissor_enabled = gl.scissor_enabled;
            return true;
        },
        f3d->renderer);
    f3d->world_target.SetColorSwapper(
        [](void* user, GLuint fbo, GLuint old_tex, GLuint new_tex, int samples) -> bool {
            return static_cast<Fast::GfxRenderingAPIOGL*>(user)->SwapFramebufferColorTexture(fbo, old_tex, new_tex,
                                                                                             samples);
        },
        f3d->renderer);
    f3d->interpreter->Init(f3d->window, f3d->target_sync, "MonkeyWars", false, config->window_w, config->window_h, 0, 0,
                           f3d->cvars, f3d->resources);
    // The VI scales the game's colour image onto the screen: map that size onto the window.
    f3d->interpreter->mNativeDimensions.width = config->fb_w;
    f3d->interpreter->mNativeDimensions.height = config->fb_h;
    const char* name = (const char*)glGetString(GL_RENDERER);
    f3d->gl_renderer = name ? name : "";
    extern char n64c_f3d_recorded_renderer[256];
    std::snprintf(n64c_f3d_recorded_renderer, sizeof n64c_f3d_recorded_renderer, "%s", f3d->gl_renderer.c_str());
    GLint max_tex = 0, max_vp[2] = {0, 0};
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &max_tex);
    glGetIntegerv(GL_MAX_VIEWPORT_DIMS, max_vp);
    const int lim_w = (max_tex > 0 && max_vp[0] > 0) ? std::min(max_tex, max_vp[0])
                    : (max_tex > 0 ? max_tex : max_vp[0]);
    const int lim_h = (max_tex > 0 && max_vp[1] > 0) ? std::min(max_tex, max_vp[1])
                    : (max_tex > 0 ? max_tex : max_vp[1]);
    f3d->max_surface_w = lim_w > 0 ? (uint32_t)lim_w : 0u;
    f3d->max_surface_h = lim_h > 0 ? (uint32_t)lim_h : 0u;
    if (!config->offscreen) {
        // Pre-warm fixed helper shaders while the window opens so first menu/overlay/blit transitions do not stall.
        (void)prepare_native_overlay(f3d.get());
        (void)f3d->scanout_area.Warmup();
        (void)f3d->menu_cover.Warmup();
        (void)prepare_menu_sides(f3d.get());
        (void)f3d->brightness_blit.Warmup();
        (void)f3d->title_compose.Warmup();
        (void)f3d->world_target.Warmup();
    }
    context.Keep();
    return f3d.release();
}

// A failed GL call leaves only its error flag: name the stage that raised it. Each stage and error is reported once, never
// one line per frame, and a new fault always speaks whatever came before it.
static void gl_check(const char* stage)
{
    static N64c::ReportOnce reported;
    GLenum error;
    for (int drained = 0; drained < 8 && (error = glGetError()) != GL_NO_ERROR; drained++) {
        char message[160];
        std::snprintf(message, sizeof message, "%s raised glGetError 0x%04x", stage, (unsigned)error);
        if (reported.First(message))
            std::fprintf(stderr, "boot-gl: %s\n", message);
    }
}
static void gl_check_hot(N64cF3d* f3d, const char* stage)
{
#ifndef NDEBUG
    (void)f3d;
    gl_check(stage);
#else
    if (f3d->gl_check_frames < 4)
        gl_check(stage);
#endif
}
// An interpolated picture the replay cannot draw is refused for a named cause. The unlock rate for that picture falls to
// the game's rate, so each cause says so once and is counted (n64c_f3d_replay_refusals).
static std::atomic<unsigned long> replay_refusal_total{0};
static N64c::ReportOnce replay_causes;
static int replay_refused(const char* cause, int code = -2)
{
    ++replay_refusal_total;
    if (replay_causes.First(cause))
        std::fprintf(stderr, "boot-gl: frame-rate unlock refused a picture: %s\n", cause);
    return code;
}
extern "C" unsigned long n64c_f3d_replay_refusals(void) { return replay_refusal_total; }
extern "C" void n64c_f3d_set_progress_hook(N64cF3dProgressHook hook) { N64c::g_progress_hook = hook; }

// The scheduler consumes ranges when it submits their root list.
static std::mutex hud_sections_mutex;
static std::map<uintptr_t, HudSections> hud_sections, world_sections, menu_sections, full_wide_sections, menu_font_sections;

extern "C" void n64c_f3d_full_wide_range(const void* list, const void* first, const void* last)
{
    const uintptr_t root = (uintptr_t)list, begin = (uintptr_t)first, end = (uintptr_t)last;
    if (!root || begin < root || end <= begin || (begin - root) % 8 || (end - begin) % 8) return;
    const auto* start = (const uint8_t*)begin;
    HudSection section = {begin - root, std::vector<uint8_t>(start, (const uint8_t*)end)};
    std::lock_guard<std::mutex> lock(hud_sections_mutex);
    auto& sections = full_wide_sections[root];
    if (!sections.empty() && section.begin < sections.back().begin + sections.back().source.size())
        sections.clear();
    sections.push_back(std::move(section));
}

extern "C" void n64c_f3d_menu_font_range(const void* list, const void* first, const void* last)
{
    const uintptr_t root = (uintptr_t)list, begin = (uintptr_t)first, end = (uintptr_t)last;
    if (!root || begin < root || end <= begin || (begin - root) % 8 || (end - begin) % 8) return;
    const auto* start = (const uint8_t*)begin;
    HudSection section = {begin - root, std::vector<uint8_t>(start, (const uint8_t*)end)};
    std::lock_guard<std::mutex> lock(hud_sections_mutex);
    auto& sections = menu_font_sections[root];
    if (!sections.empty() && section.begin < sections.back().begin + sections.back().source.size())
        sections.clear();
    sections.push_back(std::move(section));
}

extern "C" void n64c_f3d_world_range(const void* list, const void* first, const void* last,
                                    const void* camera, const void* projection)
{
    (void)camera;
    (void)projection;
    const uintptr_t root = (uintptr_t)list, begin = (uintptr_t)first, end = (uintptr_t)last;
    if (!root || begin < root || end <= begin || (begin - root) % 8 || (end - begin) % 8) return;
    const auto* start = (const uint8_t*)begin;
    HudSection section = {begin - root, std::vector<uint8_t>(start, (const uint8_t*)end)};
    std::lock_guard<std::mutex> lock(hud_sections_mutex);
    auto& sections = world_sections[root];
    if (!sections.empty() && section.begin < sections.back().begin + sections.back().source.size())
        sections.clear();
    sections.push_back(std::move(section));
}

// Mark a camera owner as cut/teleported/respawned in the engine interpolation registry so its next tick snaps cleanly.
extern "C" void n64c_f3d_camera_cut(const void* camera)
{
    if (!camera) return;
    R_InterpGlobalCutOwner(static_cast<uint64_t>(reinterpret_cast<uintptr_t>(camera)));
}

static void world_dependency(void* user, uint32_t phys, int conditional_branch)
{
    auto* f3d = static_cast<N64cF3d*>(user);
    if (conditional_branch) f3d->world_ineligible = true;
    else f3d->world_textures.insert(phys);
}

// The native draws a list marker names (n64c_dl_tags.h) are drawn into the surface the guest draws are drawing into, at
// the marker's place in the list. The run's task sets the frame it belongs to, RunScope clears it.
static thread_local N64cF3d* native_draw_f3d = nullptr;
static void draw_native_fill(uint64_t payload);

static void draw_world_boundary(bool begin)
{
    if (begin) {
        world_target_sync->BeginWorld();
        return;
    }
    const auto result = world_target_sync->EndWorld();
    if (result.id < 0) return;
    auto& view = g_surface_views[result.id];
    view.world_width = result.width;
    view.world_height = result.height;
}

static HudSections take_sections(std::map<uintptr_t, HudSections>& ranges, const N64cGfxMem* mem, uint32_t dl)
{
    std::lock_guard<std::mutex> lock(hud_sections_mutex);
    auto entry = ranges.find(dl);
    if (entry == ranges.end() && mem && mem->base && !mem->replay) {
        const uint32_t phys = dl & 0x00ffffffu;
        if (phys <= mem->mask)
            entry = ranges.find(reinterpret_cast<uintptr_t>(mem->base) + phys);
    }
    if (entry == ranges.end())
        return {};
    HudSections sections = std::move(entry->second);
    ranges.erase(entry);
    return sections;
}

// A dropped frame can leave a range behind when the command buffer is reused. A section counts only when its bytes are
// the ones submitted at the same place, and it starts after the section before it.
static bool section_submitted(const N64cGfxMem* mem, uint32_t phys, size_t limit, const HudSection& section,
                              size_t previous_end)
{
    return section.begin >= previous_end && section.begin < limit && section.source.size() < limit - section.begin &&
           std::memcmp(mem->base + phys + section.begin, section.source.data(), section.source.size()) == 0;
}

// The rock and inset draws the menu code tagged in the submitted sections, as command indexes from the start of the list.
static std::vector<N64c::MenuArtTag> menu_art_tags(const N64cGfxMem* mem, uint32_t dl, const HudSections& sections)
{
    if (sections.empty() || !mem->base || mem->replay)
        return {};
    const uint32_t phys = dl & 0x00ffffffu;
    if (phys > mem->mask)
        return {};
    constexpr size_t guest_cmd_bytes = 8;
    const size_t bytes = (size_t)mem->mask - phys + 1;
    const size_t limit = bytes - bytes % guest_cmd_bytes;
    std::vector<N64c::MenuArtTag> tags;
    size_t previous_end = 0;
    for (const HudSection& section : sections) {
        if (!section_submitted(mem, phys, limit, section, previous_end))
            continue;
        for (auto tag : section.art) {
            tag.first = (section.begin + tag.first) / guest_cmd_bytes;
            tag.end = (section.begin + tag.end) / guest_cmd_bytes;
            tags.push_back(tag);
        }
        previous_end = section.begin + section.source.size();
    }
    return tags;
}

static std::vector<N64cDlMarker> draw_markers(const N64cGfxMem* mem, uint32_t dl, const HudSections& sections,
                                              uintptr_t begin, uintptr_t end_marker,
                                              std::vector<N64cDlMarker>* pak = nullptr)
{
    if (sections.empty() || !mem->base || mem->replay)
        return {};
    const uint32_t phys = dl & 0x00ffffffu;
    if (phys > mem->mask)
        return {};
    constexpr size_t guest_cmd_bytes = 8;
    const size_t bytes = (size_t)mem->mask - phys + 1;
    const size_t limit = bytes - bytes % guest_cmd_bytes;
    std::vector<N64cDlMarker> markers;
    size_t previous_end = 0;
    for (const HudSection& section : sections) {
        if (!section_submitted(mem, phys, limit, section, previous_end))
            continue;
        const size_t end = section.begin + section.source.size();
        // The frame can branch past cached geometry before it reaches either HUD boundary.
        markers.push_back({phys + (uint32_t)section.begin, N64c::kHudMarker,
                           section.begin_marker ? section.begin_marker : begin});
        markers.push_back({phys + (uint32_t)end, N64c::kHudMarker,
                           section.end_marker ? section.end_marker : end_marker});
        if (pak) {
            // A part's marker begins its draws, a part-none marker ends them (none when the next part follows at once).
            for (size_t i = 0; i < section.pak_spans.size(); ++i) {
                const PakSpan& span = section.pak_spans[i];
                const uint32_t at = phys + (uint32_t)(section.begin + span.begin);
                const uint32_t stop = phys + (uint32_t)(section.begin + span.end);
                pak->push_back({at, N64c::kHudMarker, N64C_PAK_PART_MARKER + (uint32_t)span.part});
                const bool chained = i + 1 < section.pak_spans.size() &&
                                     phys + (uint32_t)(section.begin + section.pak_spans[i + 1].begin) == stop;
                if (!chained) pak->push_back({stop, N64c::kHudMarker, N64C_PAK_PART_MARKER + N64C_PAK_NONE});
            }
        }
        previous_end = end;
    }
    return markers;
}

extern "C" void n64c_f3d_advanced_video(N64cF3d* f3d, int filter, int msaa, int upscale_smooth)
{
    const unsigned options = (unsigned)filter | ((unsigned)msaa << 8) | ((unsigned)upscale_smooth << 16);
    f3d->advanced_video.store(options, std::memory_order_relaxed);
}

extern "C" void n64c_f3d_brightness(N64cF3d* f3d, int percent)
{
    if (!f3d)
        return;
    f3d->brightness.store(N64c::ClampBrightnessPercent(percent), std::memory_order_relaxed);
}

static bool probe_msaa(N64cF3d* f3d, int samples)
{
    auto context = f3d->window->TryUseContext();
    if (!context)
        return false;
    gl_check("before MSAA capability probe");
    GLint max_samples = 0;
    glGetIntegerv(GL_MAX_SAMPLES, &max_samples);
    if (samples > max_samples) return 0;

    // Drivers may round a sample request up, and the two attachment formats must agree.
    GLint draw_binding = 0, renderbuffer_binding = 0;
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &draw_binding);
    glGetIntegerv(GL_RENDERBUFFER_BINDING, &renderbuffer_binding);
    GLuint framebuffer, buffers[2];
    glGenFramebuffers(1, &framebuffer);
    glGenRenderbuffers(2, buffers);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, framebuffer);
#if USE_OPENGLES
    constexpr GLenum color_format = GL_RGBA8; // f3d_gles_rgba.h
#else
    constexpr GLenum color_format = GL_RGB8;
#endif
    const GLenum formats[] = {color_format, GL_DEPTH24_STENCIL8};
    const GLenum attachments[] = {GL_COLOR_ATTACHMENT0, GL_DEPTH_STENCIL_ATTACHMENT};
    bool exact = true;
    for (unsigned i = 0; i < 2; i++) {
        GLint actual = 0;
        glBindRenderbuffer(GL_RENDERBUFFER, buffers[i]);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, formats[i], 4, 4);
        glGetRenderbufferParameteriv(GL_RENDERBUFFER, GL_RENDERBUFFER_SAMPLES, &actual);
        glFramebufferRenderbuffer(GL_DRAW_FRAMEBUFFER, attachments[i], GL_RENDERBUFFER, buffers[i]);
        exact &= actual == samples;
    }
    const bool complete = glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)draw_binding);
    glBindRenderbuffer(GL_RENDERBUFFER, (GLuint)renderbuffer_binding);
    glDeleteFramebuffers(1, &framebuffer);
    glDeleteRenderbuffers(2, buffers);
    const GLenum error = glGetError();
    return exact && complete && error == GL_NO_ERROR;
}

extern "C" int n64c_f3d_msaa_supported(N64cF3d* f3d, int samples)
{
    if (!f3d || (samples != 2 && samples != 4 && samples != 8)) return 0;
    const unsigned bit = 1u << samples;
    if (!(f3d->tested_msaa & bit)) {
        if (probe_msaa(f3d, samples)) f3d->supported_msaa |= bit;
        f3d->tested_msaa |= bit;
    }
    return (f3d->supported_msaa & bit) != 0;
}

struct MenuCoverDraw {
    N64cF3d* renderer;
    N64c::MenuBackdrop rock;
    N64c::MenuFrameEdges frame_edges;
    int owner = -1;
    bool enhanced = false;
    bool solid = false;                    // the page declares N64C_NEEDS_SOLID_BACKDROP
    bool title_backdrop = false;           // CropOriginalPage: capture clean rock into the cover's texture only
    N64c::DrawContext* context = nullptr; // what the task's own draws found so far (panel_3d, whole_view_3d, cover_fade)
    uint64_t rock_dl_hash = 0;            // FNV-1a hash of the guest rock display-list bytes [first, layer_end)
};

static void draw_menu_cover(const MenuCoverDraw& draw);
static void draw_menu_frame_sides(const MenuCoverDraw& draw);
static thread_local MenuCoverDraw menu_cover_draw;

static void draw_menu_boundary(bool begin)
{
    if (begin) {
        if (menu_cover_draw.rock)
            draw_menu_cover(menu_cover_draw);
    } else if (menu_cover_draw.frame_edges.Any()) {
        draw_menu_frame_sides(menu_cover_draw);
    }
}

static void trace_menu_config(N64cF3d* f3d, N64cMenuPresentation menu, const N64c::MenuRenderConfig& config)
{
    if (menu.context == f3d->traced_menu.context && menu.owner == f3d->traced_menu.owner &&
        menu.enhanced == f3d->traced_menu.enhanced && menu.remastered_look == f3d->traced_menu.remastered_look)
        return;
    f3d->traced_menu = menu;
    bool trace = f3d->trace_cursor;
#ifndef NDEBUG
    trace |= !config.registered;
#endif
    if (trace)
        std::fprintf(stderr, "boot-gl: menu context=%u owner=%d enhanced=%d remastered=%d %s\n",
                     menu.context, menu.owner, menu.enhanced, menu.remastered_look, config.name);
}

static void apply_video_for_draw(N64cF3d* f3d)
{
    const unsigned options = f3d->advanced_video.load(std::memory_order_relaxed);
    constexpr Fast::FilteringMode modes[] = {Fast::FILTER_THREE_POINT, Fast::FILTER_LINEAR, Fast::FILTER_NONE};
    const auto mode = modes[options & 0xff];
    if (mode != f3d->renderer->GetTextureFilter()) {
        f3d->renderer->SetTextureFilter(mode);
        auto reload = [](Fast::RDP& rdp) { rdp.textures_changed[0] = rdp.textures_changed[1] = true; };
        reload(*f3d->interpreter->mRdp);
    }
    f3d->target_sync->SetColorSamples((options >> 8) & 0xff);
    f3d->world_target.SetSmooth((options >> 16) != 0);
}
static void update_drawable(N64cF3d* f3d)
{
    auto& size = f3d->interpreter->mCurDimensions;
    int32_t x, y;
    f3d->window->GetDimensions(&size.width, &size.height, &x, &y);
    // The mode the dimensions were fitted under: every surface this task draws is latched with it.
    g_render_aspect_mode = f3d->window->AspectRatio();
    // The game's picture is the whole drawable: the port presents its colour images itself (present) and has no GUI
    // around them. With the viewport matching the render size Fast3D draws no window sized game framebuffer of its
    // own, which would cost every task a full clear of colour and depth that nothing ever shows.
    f3d->interpreter->mGameWindowViewport = {0, 0, size.width, size.height};
    // The game thread culls its camera for the full drawable aspect (Hor+ wide, Vert+ portrait).
    const float wide_k = f3d->widescreen ? N64c::WideScaleX(size.width, size.height) : 1.0f;
    n64c_gu_set_cull_widening(wide_k);
    n64c_gu_set_cull_heightening(f3d->widescreen ? N64c::WideScaleY(size.width, size.height) : 1.0f);
    n64c_menu_wide_pak_extend(N64c::PakExtend(wide_k));
}

// The draw state the display list itself sets while Interpreter::Run draws a task (the markers the shim wrote into it:
// zoom in force, Controller Pak part, HUD anchor, world boundary). What the caller says about the task travels in the
// DrawContext Run takes. This scope puts the markers' state back when the run ends, on every way out: an early return
// or an exception cannot leave a menu page, a Controller Pak page or a world boundary set for the next draw.
struct RunScope {
    ~RunScope()
    {
        N64c::g_pak_draw = false;
        N64c::g_pak_part = N64C_PAK_NONE;
        N64c::g_pak_biased = false;
        N64c::g_menu_zoom = 1.0f;
        menu_cover_draw = {};
        N64c::g_texture_seen.clear();
        N64c::g_task_draws = 0;
        N64c::g_rock_suppress = false;
        N64c::g_rock_redo = false;
        N64c::g_texture_prev_hashed = false;
        draw_world_boundary(false);
        N64c::g_world_boundary = nullptr;
        N64c::g_menu_boundary = nullptr;
        N64c::g_native_fill = nullptr;
        native_draw_f3d = nullptr;
        world_target_sync = nullptr;
        N64c::EndDynamicLightFrame();
        N64c::ResetDraw2DState();
        N64c::g_wide_hud_anchor = N64c::g_wide_border = N64c::WideNone;
        N64c::g_wide_full_rect = false;
        N64c::g_menu_font = false;
        N64c::g_wide_panels = {};
        N64c::g_wide_panel = {};
        N64c::g_wide_hud_panel = false;
        g_wide_renderer = nullptr;
    }
};
static uint64_t fnv1a_bytes(const void* data, size_t size, uint64_t hash = 14695981039346656037ull)
{
    const auto* bytes = static_cast<const uint8_t*>(data);
    for (size_t i = 0; i < size; ++i) {
        hash ^= bytes[i];
        hash *= 1099511628211ull;
    }
    return hash;
}
template <typename T>
static uint64_t fnv1a_value(const T& v, uint64_t hash)
{
    return fnv1a_bytes(&v, sizeof v, hash);
}
static bool materialize_replay(N64cF3d* f3d, RenderFrame& frame);

// Where the host time of the graphics work goes between two boot-f3d-tasks lines, in milliseconds: translating the
// lists, running the interpreter (Fast3D's CPU work and the GL calls it makes) and presenting.
static struct {
    double translate = 0, run = 0, present = 0;
} g_task_cost;

// The same time since the run began, in nanoseconds with the number of timings, for the harness report
// (n64c_f3d_stage_stats). The window above restarts every 300 tasks and these never do.
// Copy and swap are the two parts of the present that are timed on their own: the picture drawn into the window, and the
// buffer swap. They are inside the present time, not beside it.
enum F3dStage { StageTranslate, StageRun, StagePresent, StageCopy, StageSwap, StageCount };
static uint64_t g_stage_ns[StageCount], g_stage_calls[StageCount];
static void cost_add(F3dStage stage, double ms)
{
    if (stage <= StagePresent)
        (stage == StageTranslate ? g_task_cost.translate : stage == StageRun ? g_task_cost.run : g_task_cost.present) += ms;
    __atomic_add_fetch(&g_stage_ns[stage], (uint64_t)(ms * 1e6), __ATOMIC_RELAXED);
    __atomic_add_fetch(&g_stage_calls[stage], 1, __ATOMIC_RELAXED);
}

// How the frame groups ended between two boot-f3d-tasks lines: shown interpolated (usable) or the first condition that
// kept a group from it (n64c_f3d_group_end).
static struct {
    unsigned groups = 0, usable = 0, multi_task = 0, no_frame = 0, bad_commands = 0, inherited_colour = 0,
             no_track = 0, no_surface = 0;
} g_interp_why;
static unsigned g_groups_total, g_usable_total; // the same two counts since the run began, never reset
// The interpolated pictures not drawn because the sub surface already held them (n64c_f3d_interp_draw), and the count of
// draws made so far, which a skip needs unchanged since the picture it repeats. The epoch is the graphics thread's alone.
static unsigned long long g_replay_skips;
static uint64_t g_draw_epoch;
static std::atomic<bool> g_replay_skip_on{true};

static double ms_since(std::chrono::steady_clock::time_point start)
{
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
}

static void rebind_frame_surfaces(N64cF3d* f3d, const RenderFrame& frame, bool to_sub, uint32_t& out_surface,
                                  uint32_t& out_surface_key, int& out_world_id)
{
    auto& gfx = *f3d->interpreter;
    auto& target_map = to_sub ? f3d->sub_surfaces : f3d->surfaces;
    out_surface = 0;
    out_surface_key = 0;
    out_world_id = -1;
    for (const auto& bind : frame.fb_binds) {
        const uint32_t surface_key = to_sub ? kSubScratchPrimary : bind.phys;
        uint32_t prev_orig_w = 0, prev_orig_h = 0;
        bool had_surface = false;
        if (const auto existing = target_map.find(surface_key); existing != target_map.end()) {
            if (const auto fb_it = gfx.mFrameBuffers.find(existing->second); fb_it != gfx.mFrameBuffers.end()) {
                prev_orig_w = fb_it->second.orig_width;
                prev_orig_h = fb_it->second.orig_height;
                had_surface = true;
            }
        }
        const int fb = N64c::ColorImageSurface(gfx, *f3d->target_sync, target_map, surface_key, bind.width,
                                               bind.height ? bind.height : f3d->config.fb_h, bind.vi_raster);
        const auto& info = gfx.mFrameBuffers.at(fb);
        if (had_surface && (prev_orig_w != info.orig_width || prev_orig_h != info.orig_height))
            g_native_resized_surfaces.insert(fb);
        f3d->target_sync->TrackColorSurface(fb, info.applied_width, info.applied_height, info.orig_width,
                                            info.orig_height);
        g_drawn_surfaces.insert(fb);
        *bind.slot = (uintptr_t)fb;
        out_surface = bind.phys;
        out_surface_key = surface_key;
        if (frame.world_candidate && bind.phys == frame.world_color && out_world_id == -1)
            out_world_id = fb;
    }
}

static unsigned hud_corners_mask_now()
{
    unsigned mask = 0;
    for (int p = 0; p < 4; ++p)
        if (n64c_hud_corners_for(p) != 0)
            mask |= 1u << p;
    return mask;
}

static bool execute_render_frame(N64cF3d* f3d, RenderFrame& frame, bool to_sub, float alpha)
{
    if (!frame.root || frame.stats.bad || frame.stats.unknown || frame.stats.commands == 0)
        return false;
    N64c::F3dPassScope replay_timed(&g_pass_timer, N64c::F3dPass::Replay);
    ++g_draw_epoch;
    auto& gfx = *f3d->interpreter;
    update_drawable(f3d);
    apply_video_for_draw(f3d);
    const int scale = f3d->window->RenderScale();
    const unsigned hud_mask_now = hud_corners_mask_now();
    const unsigned advanced_video_now = f3d->advanced_video.load(std::memory_order_relaxed);
    if (to_sub && (frame.drawable_w != gfx.mCurDimensions.width || frame.drawable_h != gfx.mCurDimensions.height ||
                   frame.render_scale != scale || frame.advanced_video != advanced_video_now ||
                   frame.aspect_ratio != f3d->aspect_ratio || frame.hud_corners_mask != hud_mask_now)) {
        return false;
    }

    g_drawn_surfaces.clear();
    f3d->drew_native_raster = false;

    uint32_t target_surface = 0, target_surface_key = 0;
    int world_id = -1;
    rebind_frame_surfaces(f3d, frame, to_sub, target_surface, target_surface_key, world_id);
    if (to_sub) {
        f3d->sub_surface = target_surface;
        f3d->sub_surface_key = target_surface_key;
        f3d->cursor = frame.cursor;
    } else if (target_surface) {
        f3d->surface = target_surface;
    }

    int inherited_fb = -1;
    if (frame.stats.draws_before_color_image) {
        const auto real = f3d->surfaces.find(frame.inherited_surface);
        if (real == f3d->surfaces.end()) {
            if (to_sub)
                replay_refused("the colour image the frame before left on the RDP is unknown", -3);
            return false;
        }
        if (to_sub) {
            const auto& info = gfx.mFrameBuffers.at(real->second);
            const uint32_t width = info.orig_width, height = info.orig_height;
            inherited_fb = N64c::ColorImageSurface(gfx, *f3d->target_sync, f3d->sub_surfaces, kSubScratchInherited,
                                                   width, height, width != 0 && width == f3d->scanout.source_width);
            const auto& sub = gfx.mFrameBuffers.at(inherited_fb);
            f3d->target_sync->TrackColorSurface(inherited_fb, sub.applied_width, sub.applied_height, sub.orig_width,
                                                sub.orig_height);
            if (!f3d->sub_surface) {
                f3d->sub_surface = frame.inherited_surface;
                f3d->sub_surface_key = kSubScratchInherited;
            }
        } else {
            inherited_fb = real->second;
        }
    }

    std::unordered_map<Mtx*, MtxF> replacements;
    if (to_sub) {
        size_t active = 0;
        replacements.reserve(frame.interp_slots.size());
        for (const auto& slot : frame.interp_slots) {
            if (!slot.moved)
                continue;
            MtxF evaluated{};
            R_InterpEvalMatrix(slot.prev, slot.curr, alpha, slot.kind, &evaluated.mf[0][0]);
            replacements.emplace(const_cast<Mtx*>(slot.target), evaluated);
            ++active;
        }
        f3d->active_interp_transforms = active;
    }

    auto* wrapper = f3d->wrapper;
    if (inherited_fb >= 0) {
        *wrapper++ = ((uintptr_t)(uint8_t)Fast::OTR_G_SETFB << 24) | 1u;
        *wrapper++ = (uintptr_t)inherited_fb;
    }
    *wrapper++ = (uintptr_t)0xDE << 24;
    *wrapper++ = (uintptr_t)frame.root;
    *wrapper++ = (uintptr_t)(uint8_t)Fast::OTR_G_RESETFB << 24;
    *wrapper++ = 0;
    *wrapper++ = (uintptr_t)0xDF << 24;
    *wrapper = 0;

    const auto& menu_config = N64c::MenuConfig(frame.menu_presentation.context, frame.menu_presentation.owner);
    N64c::BeginDynamicLightFrame();
    gfx.StartFrame();
    gl_check_hot(f3d, "interpreter StartFrame");
    bool pak_wide = false;
    int cover_fb = -1;
    N64c::CoverFade cover_fade{};
    {
        N64c::DrawContext draw;
        const RunScope run_scope;
        N64c::g_wide_hud_anchor = N64c::g_wide_border = N64c::WideNone;
        N64c::g_wide_full_rect = false;
        N64c::g_wide_panels = frame.panels;
        N64c::g_wide_panel = {};
        N64c::g_wide_hud_panel = false;
        bool split = frame.world_candidate && !frame.world_ineligible && world_id >= 0 && !frame.stats.bad;
        if (split) {
            const auto& info = gfx.mFrameBuffers.at(world_id);
            const uint32_t image_bytes = info.orig_width * info.orig_height * 2;
            auto texture = frame.world_textures.lower_bound(frame.world_color);
            split = texture == frame.world_textures.end() || *texture >= frame.world_color + image_bytes;
        }
        const bool occluded_world = frame.rock && frame.menu_presentation.enhanced &&
                                    (menu_config.needs & N64C_NEEDS_SOLID_BACKDROP) != 0;
        f3d->target_sync->ConfigureWorldPass((frame.stats.bad || occluded_world) ? nullptr : &f3d->world_target,
                                             world_id, scale, split);
        world_target_sync = f3d->target_sync;
        N64c::g_world_boundary = draw_world_boundary;
        N64c::g_menu_boundary = nullptr;
        native_draw_f3d = f3d;
        N64c::g_native_fill = draw_native_fill;
        g_wide_renderer = f3d->renderer;
        if ((frame.rock || frame.extend_frame) && !frame.stats.bad) {
            menu_cover_draw = {f3d, frame.rock, frame.extend_frame ? frame.frame_edges : N64c::MenuFrameEdges{},
                               frame.menu_presentation.owner, frame.menu_presentation.enhanced != 0,
                               (menu_config.needs & N64C_NEEDS_SOLID_BACKDROP) != 0, frame.title_backdrop, &draw,
                               frame.rock_dl_hash};
            N64c::g_menu_boundary = draw_menu_boundary;
        }
        gfx.mN64cTexUseRecord = 0;
        if (!frame.textures_checked && frame.tex_mem_lo && frame.tex_mem_hi > frame.tex_mem_lo) {
            gfx.mN64cTexMemLo = frame.tex_mem_lo;
            gfx.mN64cTexMemHi = frame.tex_mem_hi;
            gfx.mN64cTexTaskSerial = ++f3d->texture_task_serial;
            frame.textures_checked = true;
        } else {
            gfx.mN64cTexTaskSerial = 0;
        }
        draw.menu_zoom_factor = frame.menu_zoom;
        draw.wide_menu_page = N64c::MenuFrontendPage(frame.menu_presentation.context, bool(frame.rock));
        draw.wide_menu_bottom = draw.wide_menu_page || (frame.menu_presentation.enhanced && frame.frame_edges.Any());
        draw.pak_wide = N64c::PakWideActive(frame.menu_presentation.enhanced, f3d->widescreen, draw.wide_menu_page,
                                            bool(frame.rock), frame.menu_presentation.owner);
        pak_wide = draw.pak_wide;
        draw.shadow = nullptr;
        const auto run_start = std::chrono::steady_clock::now();
        gfx.Run((Gfx*)f3d->wrapper, replacements, draw);
        f3d->target_sync->EndTask();
        cost_add(StageRun, ms_since(run_start));
        gfx.mN64cTexTaskSerial = 0;
        cover_fb = draw.cover_fb;
        cover_fade = draw.cover_fade;
    }
    gl_check_hot(f3d, "interpreter Run");
    f3d->renderer->FinishRender();
    gl_check_hot(f3d, "renderer FinishRender");
    for (const int drawn : g_drawn_surfaces) {
        auto& view = g_surface_views[drawn];
        view.presentation = frame.menu_presentation;
        view.has_presentation = true;
        view.menu_zoom = frame.menu_zoom;
        view.rock_page = bool(frame.rock);
        view.pak_wide = pak_wide;
        view.cover_fade = drawn == cover_fb ? cover_fade : N64c::CoverFade{};
        view.native_dither = f3d->drew_native_raster;
    }
    g_drawn_surfaces.clear();
    return true;
}

static int render(N64cF3d* f3d, const N64cGfxMem* mem, uint32_t dl, N64cDlArena* arena, N64cDlStats* stats
                  , const HudSections& hud, const HudSections& world, const HudSections& menu,
                  const HudSections& full_wide, const HudSections& menu_font, N64c::Preset21RasterPass* shadow,
                  RenderFrame* retain_frame = nullptr, bool allow_defer = false, bool* deferred_out = nullptr
                  )
{
    ++g_draw_epoch;
    auto& gfx = *f3d->interpreter;
    // A game frame that queued no window overlay ends the fade the held ones draw (f3d_overlay_hold.h).
    f3d->overlay_hold.FrameBegan(n64c_native_render_has_pending());
    update_drawable(f3d);
    apply_video_for_draw(f3d);
    g_drawn_surfaces.clear();
    const int scale = f3d->window->RenderScale();
    const auto presentation = n64c_menu_presentation();
    const auto& menu_config = N64c::MenuConfig(presentation.context, presentation.owner);
    trace_menu_config(f3d, presentation, menu_config);

    N64c::WidePanelTable panels;
    N64c::MenuBackdrop rock;
    N64c::MenuFrameEdges frame_edges;
    uint64_t rock_dl_hash = 0;
    bool extend_frame = false;
    bool title_backdrop = false;
    float menu_zoom = 1.0f;
    const unsigned hud_mask_now = hud_corners_mask_now();
    const unsigned advanced_video_now = f3d->advanced_video.load(std::memory_order_relaxed);
    f3d->drew_native_raster = false;
    const auto inherited = f3d->surfaces.find(f3d->surface);

    HudSections spans;
    int active_panel_player = -1;
    for (const HudSection& span : hud) {
        if (span.panel != HudSection::Panel::None) {
            if (span.panel == HudSection::Panel::Begin) {
                active_panel_player = span.panel_player >= 0 ? span.panel_player : (int)panels.count;
            } else {
                active_panel_player = -1;
            }
            if (!f3d->widescreen)
                continue;
            if (span.panel == HudSection::Panel::Begin) {
                if (panels.count >= N64c::kPanelSlots)
                    continue;
                spans.push_back(span);
                spans.back().begin_marker = spans.back().end_marker = N64c::kPanelBeginBase + panels.count;
                panels.panel[panels.count++] = span.panel_span;
                continue;
            }
            spans.push_back(span);
            continue;
        }
        const int hud_player = active_panel_player >= 0 && active_panel_player < 4 ? active_panel_player : 0;
        const bool hud_corners_now = (hud_mask_now & (1u << hud_player)) != 0;
        if (N64c::IsBorderBegin(span.begin_marker) || (f3d->widescreen && hud_corners_now))
            spans.push_back(span);
    }
    auto markers = draw_markers(mem, dl, spans, 0, 0);
    f3d->world_candidate = false;
    f3d->world_ineligible = false;
    f3d->world_id = -1;
    f3d->world_color = 0;
    f3d->world_textures.clear();
    // Every 3D view is bracketed at every scale: its seams are sealed where it was drawn (F3dTargetSync::EndWorld).
    // At a render scale other than native every view, alone or in a split screen, is drawn into the world target at
    // that scale and composited back over its own clip: the scale is one setting and means the same for every layout.
    const auto views = draw_markers(mem, dl, world, N64c::kWorldBegin, N64c::kWorldEnd);
    f3d->world_candidate = scale != 100 && !views.empty();
    if (!views.empty()) {
        markers.insert(markers.end(), views.begin(), views.end());
        std::stable_sort(markers.begin(), markers.end(), [](const auto& a, const auto& b) {
            return a.phys < b.phys;
        });
    }
    f3d->cursor = {{-1, -1}};
    bool tagged_menu = false;
    title_backdrop = presentation.enhanced && N64c::CropOriginalPage(menu_config);
    const bool cover = N64c::FillMenuBackdrop(menu_config, presentation.enhanced, presentation.remastered_look,
                                              f3d->widescreen) ||
                       N64c::FillOriginalPage(menu_config, presentation.enhanced, presentation.remastered_look,
                                              f3d->widescreen) ||
                       title_backdrop ||
                       N64c::FillMenuFrame(menu_config, presentation.enhanced) ||
                       (presentation.enhanced && f3d->widescreen && presentation.context == N64C_MENU_MAIN &&
                        !menu_config.registered);
    std::vector<N64cDlMarker> sections;
    std::vector<N64cDlMarker> pak_marks;
    if (presentation.enhanced) {
        for (const auto& section : menu)
            frame_edges.Merge(section.frame_edges);
        sections = draw_markers(mem, dl, menu, N64C_DL_MENU_BEGIN, N64C_DL_MENU_END, &pak_marks);
        if (f3d->trace_cursor)
            for (const auto& section : menu)
                if (section.cursor_x >= 0) {
                    f3d->cursor = {{section.cursor_x, section.cursor_y}};
                    break;
                }
        if (!sections.empty()) {
            tagged_menu = true;
            markers.insert(markers.end(), pak_marks.begin(), pak_marks.end());
            menu_zoom = N64c::PauseRootZoom(menu_config, true);
            if (menu_zoom != 1.0f) {
                const auto zoom_marks = draw_markers(mem, dl, menu, N64c::kMenuZoomBegin, N64c::kMenuZoomEnd);
                markers.insert(markers.end(), zoom_marks.begin(), zoom_marks.end());
            }
        }
    }
    // A pause page keeps what the cartridge draws: its own rock panel inside the frame and black outside it. Every other
    // rock page, a metallic console page too, takes the window wide rock cover: the cartridge's own black margins are
    // the VI's 4:3 frame, and left black they cut the page off at the 4:3 edge as a hard pillarbox. The console's side
    // assets (draw_menu_frame_sides) then feather that edge into the rock.
    if (!f3d->world_candidate && cover && N64c::MenuTakesRockCover(presentation.context) && mem->base &&
        (dl & 0x00ffffffu) <= mem->mask) {
        const uint32_t phys = dl & 0x00ffffffu;
        const auto art = menu_art_tags(mem, dl, menu);
        rock = N64c::MenuBackdropFromArt(art);
        if (rock && f3d->menu_cover.Warmup()) {
            frame_edges.DropBefore(rock.layer_end * 8);
            if (presentation.enhanced && (menu_config.needs & N64C_NEEDS_SOLID_BACKDROP))
                rock = N64c::SolidBackdrop(rock, frame_edges);
            if (f3d->trace_cursor)
                std::fprintf(stderr, "boot-gl: menu cover owner=%d art=%zu top=%u bottom=%u plugged=%d pane=%d\n",
                             presentation.owner, art.size(), rock.top, rock.bottom, (int)rock.plugged,
                             (int)rock.console_pane);
            const size_t rock_start_off = (size_t)phys + rock.first * 8;
            const size_t rock_end_off = (size_t)phys + rock.layer_end * 8;
            const size_t mem_bytes = (size_t)mem->mask + 1;
            if (rock_end_off > rock_start_off && rock_end_off <= mem_bytes) {
                rock_dl_hash = fnv1a_bytes(mem->base + rock_start_off, rock_end_off - rock_start_off);
                if (!rock_dl_hash) rock_dl_hash = 1;
            }
            // The picture before copied this very rock and its copy is still held: the rock's draws wait for the
            // cover, which checks the copy against the full key and plays the rock again when it differs.
            if (rock_dl_hash && !title_backdrop && rock.alpha >= 1.0f && f3d->cover_last_key &&
                f3d->cover_last_rock_hash == rock_dl_hash && f3d->menu_cover.CachedKey() == f3d->cover_last_key)
                markers.push_back({phys + (uint32_t)rock.first * 8, N64c::kHudMarker, N64c::kRockSkipBegin});
            markers.push_back({phys + (uint32_t)rock.layer_end * 8,
                               N64c::kHudMarker, N64c::kMenuCoverBegin});
        } else {
            rock = {};
        }
    }
    if (N64c::MenuExtendsFrameSides(tagged_menu, f3d->world_candidate, f3d->widescreen, frame_edges.Any(),
                                    !full_wide.empty()) &&
        f3d->menu_cover.Warmup()) {
        extend_frame = true;
        markers.push_back({sections.back().phys, N64c::kHudMarker, N64c::kMenuCoverEnd});
    }
    if (!full_wide.empty()) {
        auto wide_marks = draw_markers(mem, dl, full_wide, N64c::kFullWideBegin, N64c::kFullWideEnd);
        markers.insert(markers.end(), wide_marks.begin(), wide_marks.end());
    }
    if (!menu_font.empty()) {
        auto font_marks = draw_markers(mem, dl, menu_font, N64c::kMenuFontBegin, N64c::kMenuFontEnd);
        markers.insert(markers.end(), font_marks.begin(), font_marks.end());
    }
    N64c::BeginDynamicLightFrame();
    if (markers.size() > 1) {
        std::stable_sort(markers.begin(), markers.end(), [](const auto& a, const auto& b) {
            return a.phys < b.phys;
        });
    }

    if (retain_frame) {
        f3d->capture_frame = retain_frame;
        f3d->capture_targets.clear();
    } else {
        f3d->capture_frame = nullptr;
    }
    const N64cDlHooks hooks = {color_image, f3d, nullptr, nullptr, markers.data(), markers.size(),
                               f3d->world_candidate ? world_dependency : nullptr, nullptr, 0, nullptr,
                               retain_frame ? 1 : 0, retain_frame ? matrix_bound : nullptr,
                               retain_frame ? color_image_slot : nullptr,
                               retain_frame ? build_tick_seen : nullptr};
    const auto translate_start = std::chrono::steady_clock::now();
    const uintptr_t* root = n64c_dl_translate(mem, dl, arena, stats, &hooks);
    cost_add(StageTranslate, ms_since(translate_start));
    f3d->capture_frame = nullptr;
    f3d->capture_targets.clear();
    if (!root)
        return -1;

    if (retain_frame) {
        const uint8_t* lo = mem->base ? mem->base : (const uint8_t*)(uintptr_t)0x80000000u;
        retain_frame->root = root;
        retain_frame->stats = *stats;
        retain_frame->surface = f3d->surface;
        retain_frame->inherited_surface = inherited != f3d->surfaces.end() ? inherited->first : 0;
        retain_frame->drawable_w = gfx.mCurDimensions.width;
        retain_frame->drawable_h = gfx.mCurDimensions.height;
        retain_frame->render_scale = scale;
        retain_frame->advanced_video = advanced_video_now;
        retain_frame->aspect_ratio = f3d->aspect_ratio;
        retain_frame->hud_corners_mask = hud_mask_now;
        retain_frame->panels = panels;
        retain_frame->rock = rock;
        retain_frame->frame_edges = frame_edges;
        retain_frame->rock_dl_hash = rock_dl_hash;
        retain_frame->menu_zoom = menu_zoom;
        retain_frame->extend_frame = extend_frame;
        retain_frame->title_backdrop = title_backdrop;
        retain_frame->world_candidate = f3d->world_candidate;
        retain_frame->world_ineligible = f3d->world_ineligible;
        retain_frame->world_color = f3d->world_color;
        retain_frame->world_textures = f3d->world_textures;
        retain_frame->cursor = f3d->cursor;
        retain_frame->menu_presentation = presentation;
        retain_frame->tex_mem_lo = lo;
        retain_frame->tex_mem_hi = lo + (size_t)mem->mask + 1;
        retain_frame->textures_checked = false;
        retain_frame->surface_rendered = false;
    }

    // Moving unlocked tick: defer the throwaway live GPU draw into f3d->surfaces.
    // Interpolated sub-frames execute retain_frame directly into sub_surfaces, while
    // alpha 1.0 / present / read / check materialize f3d->surfaces lazily on demand.
    if (retain_frame && allow_defer && deferred_out && retain_frame->has_motion &&
        !stats->bad && !stats->unknown && stats->commands > 0 &&
        !stats->writes_inherited_color && !title_backdrop && f3d->surface) {
        *deferred_out = true;
        return (int)stats->commands;
    }

    // If a live task writes onto an inherited color image whose prior unlocked tick was deferred,
    // materialize that surface first so the inherited pixels are present on the GPU.
    if (stats->writes_inherited_color && inherited != f3d->surfaces.end()) {
        if (auto* prev_pic = f3d->replays.Find(inherited->first); prev_pic && !prev_pic->surface_rendered) {
            const auto saved_world_candidate = f3d->world_candidate;
            const auto saved_world_ineligible = f3d->world_ineligible;
            const auto saved_world_id = f3d->world_id;
            const auto saved_world_color = f3d->world_color;
            auto saved_world_textures = std::move(f3d->world_textures);
            const auto saved_cursor = f3d->cursor;
            (void)materialize_replay(f3d, *prev_pic);
            f3d->world_candidate = saved_world_candidate;
            f3d->world_ineligible = saved_world_ineligible;
            f3d->world_id = saved_world_id;
            f3d->world_color = saved_world_color;
            f3d->world_textures = std::move(saved_world_textures);
            f3d->cursor = saved_cursor;
            g_drawn_surfaces.clear();
            f3d->drew_native_raster = false;
        }
    }
    std::unordered_map<Mtx*, MtxF> replacements;
    auto* wrapper = f3d->wrapper;
    if (stats->draws_before_color_image && inherited != f3d->surfaces.end()) {
        *wrapper++ = ((uintptr_t)(uint8_t)Fast::OTR_G_SETFB << 24) | 1u;
        *wrapper++ = (uintptr_t)inherited->second;
    }
    *wrapper++ = (uintptr_t)0xDE << 24; // G_DL (push)
    *wrapper++ = (uintptr_t)root;
    *wrapper++ = (uintptr_t)(uint8_t)Fast::OTR_G_RESETFB << 24;
    *wrapper++ = 0;
    *wrapper++ = (uintptr_t)0xDF << 24; // G_ENDDL
    *wrapper = 0;
    gfx.StartFrame();
    gl_check_hot(f3d, "interpreter StartFrame");
    bool pak_wide = false;
    int cover_fb = -1;
    N64c::CoverFade cover_fade{};
    {
    N64c::DrawContext draw; // what this task draws as, read by the interpreter for the length of its Run
    const RunScope run_scope;
    N64c::g_wide_hud_anchor = N64c::g_wide_border = N64c::WideNone;
    N64c::g_wide_full_rect = false;
    N64c::g_wide_panels = panels;
    N64c::g_wide_panel = {};
    N64c::g_wide_hud_panel = false;
    bool split = f3d->world_candidate && !f3d->world_ineligible && f3d->world_id >= 0 && !stats->bad;
    if (split) {
        const auto& info = gfx.mFrameBuffers.at(f3d->world_id);
        const uint32_t image_bytes = info.orig_width * info.orig_height * 2;
        auto texture = f3d->world_textures.lower_bound(f3d->world_color);
        split = texture == f3d->world_textures.end() || *texture >= f3d->world_color + image_bytes;
    }
    const bool occluded_world = rock && presentation.enhanced && (menu_config.needs & N64C_NEEDS_SOLID_BACKDROP) != 0;
    f3d->target_sync->ConfigureWorldPass((stats->bad || occluded_world) ? nullptr : &f3d->world_target, f3d->world_id,
                                         scale, split);
    world_target_sync = f3d->target_sync;
    N64c::g_world_boundary = draw_world_boundary;
    N64c::g_menu_boundary = nullptr;
    native_draw_f3d = f3d;
    N64c::g_native_fill = draw_native_fill;
    g_wide_renderer = f3d->renderer;
    if ((rock || extend_frame) && !stats->bad) {
        menu_cover_draw = {f3d, rock, extend_frame ? frame_edges : N64c::MenuFrameEdges{},
                           presentation.owner, presentation.enhanced != 0,
                           (menu_config.needs & N64C_NEEDS_SOLID_BACKDROP) != 0, title_backdrop, &draw, rock_dl_hash};
        N64c::g_menu_boundary = draw_menu_boundary;
    }
    gfx.mN64cTexUseRecord = 0;
    const uint8_t* lo = mem->base ? mem->base : (const uint8_t*)(uintptr_t)0x80000000u;
    gfx.mN64cTexMemLo = lo;
    gfx.mN64cTexMemHi = lo + (size_t)mem->mask + 1;
    gfx.mN64cTexTaskSerial = ++f3d->texture_task_serial;
    if (retain_frame)
        retain_frame->textures_checked = true;
    draw.menu_zoom_factor = menu_zoom;
    draw.wide_menu_page = N64c::MenuFrontendPage(presentation.context, bool(rock));
    draw.wide_menu_bottom = draw.wide_menu_page || (presentation.enhanced && frame_edges.Any());
    draw.pak_wide = N64c::PakWideActive(presentation.enhanced, f3d->widescreen, draw.wide_menu_page, bool(rock),
                                        presentation.owner);
    pak_wide = draw.pak_wide;
    draw.shadow = shadow;
    const auto run_start = std::chrono::steady_clock::now();
    gfx.Run((Gfx*)f3d->wrapper, replacements, draw);
    f3d->target_sync->EndTask();
    cost_add(StageRun, ms_since(run_start));
    gfx.mN64cTexTaskSerial = 0;
    cover_fb = draw.cover_fb;
    cover_fade = draw.cover_fade;
    }
    gl_check_hot(f3d, "interpreter Run");
    f3d->renderer->FinishRender();
    gl_check_hot(f3d, "renderer FinishRender");
    if (retain_frame)
        retain_frame->surface_rendered = true;
    for (const int drawn : g_drawn_surfaces) {
        auto& view = g_surface_views[drawn];
        view.presentation = presentation;
        view.has_presentation = true;
        view.menu_zoom = menu_zoom;
        view.rock_page = bool(rock);
        view.pak_wide = pak_wide;
        view.cover_fade = drawn == cover_fb ? cover_fade : N64c::CoverFade{};
        view.native_dither = f3d->drew_native_raster;
    }
    g_drawn_surfaces.clear();
    return (int)stats->commands;
}

// The destination-dependent work is already quantized in guest coordinates. Only
// project those writes here, using a detached texture and the currently bound target.
static bool present_native_raster(void* context, const N64c::Preset21Packet& packet,
                                  std::span<const uint16_t> pixels, const N64c::RasterViewport& view)
{
    auto& f3d = *static_cast<N64cF3d*>(context);
    if (f3d.target_sync->WorldBound() || view.width <= 0 || view.height <= 0 || view.left >= view.right ||
        view.top == view.bottom)
        return false;
    const int width = packet.pixels.right - packet.pixels.left;
    const int height = packet.pixels.bottom - packet.pixels.top;
    const bool reverse_y = view.top > view.bottom;
    const std::array<float, 4> bounds{
        view.x + (view.left + 1.f) * view.width * .5f,
        view.y + (std::min(view.top, view.bottom) + 1.f) * view.height * .5f,
        view.x + (view.right + 1.f) * view.width * .5f,
        view.y + (std::max(view.top, view.bottom) + 1.f) * view.height * .5f,
    };

    GLint texture, buffer, alignment, stride, skip_rows, skip_pixels;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &texture);
    glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &buffer);
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &alignment);
    glGetIntegerv(GL_UNPACK_ROW_LENGTH, &stride);
    glGetIntegerv(GL_UNPACK_SKIP_ROWS, &skip_rows);
    glGetIntegerv(GL_UNPACK_SKIP_PIXELS, &skip_pixels);
    if (!f3d.native_raster_texture) glGenTextures(1, &f3d.native_raster_texture);
    glBindTexture(GL_TEXTURE_2D, f3d.native_raster_texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 2);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
    glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB5_A1, width, height, 0, GL_RGBA, GL_UNSIGNED_SHORT_5_5_5_1, pixels.data());
    glPixelStorei(GL_UNPACK_SKIP_PIXELS, skip_pixels);
    glPixelStorei(GL_UNPACK_SKIP_ROWS, skip_rows);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, stride);
    glPixelStorei(GL_UNPACK_ALIGNMENT, alignment);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, buffer);
    glBindTexture(GL_TEXTURE_2D, texture);
    if (glGetError() != GL_NO_ERROR) return false;

    const bool scissor = glIsEnabled(GL_SCISSOR_TEST), dither = glIsEnabled(GL_DITHER);
    glDisable(GL_SCISSOR_TEST); // packet bounds already include the native scissor
    glDisable(GL_DITHER); // RGB5551 was dithered before upload
    const bool drawn = f3d.scanout_area.Draw(f3d.native_raster_texture, {0, 0, width, height},
                                             {view.x, view.y, view.width, view.height}, reverse_y, false, 1, 1, &bounds);
    if (drawn) f3d.drew_native_raster = true;
    if (scissor) glEnable(GL_SCISSOR_TEST);
    if (dither) glEnable(GL_DITHER);
    return drawn;
}

static int run_task(N64cF3d* f3d, const N64cGfxMem* mem, uint32_t dl, N64cDlStats* stats,
                    N64c::Preset21RasterPass* shadow);

int n64c_f3d_run_native(N64cF3d* f3d, const N64cGfxMem* mem, uint32_t dl, N64cDlStats* stats,
                        N64c::Preset21RasterSource& source, const N64c::ShadowRequest& request)
{
    N64c::Preset21RasterPass pass{request, source, f3d, present_native_raster, {}};
    return run_task(f3d, mem, dl, stats, &pass);
}

extern "C" int n64c_f3d_run(N64cF3d* f3d, const N64cGfxMem* mem, uint32_t dl, N64cDlStats* stats)
{
    return run_task(f3d, mem, dl, stats, nullptr);
}

static int run_task(N64cF3d* f3d, const N64cGfxMem* mem, uint32_t dl, N64cDlStats* stats,
                    N64c::Preset21RasterPass* shadow)
{
    FpMasked fp_masked;
    // A stalled graphics thread stops this count: a boot log that ends on an old count names the hang.
    static unsigned tasks = 0;
    const bool report_tasks = ++tasks % 300 == 0;
    // The timer queries are read with the context current, so the report waits for it.
    auto context = f3d->window->TryUseContext();
    if (!context)
        return 0;
    if (report_tasks) {
        static auto last = std::chrono::steady_clock::now();
        const auto now = std::chrono::steady_clock::now();
        const double wall = std::chrono::duration<double>(now - last).count();
        last = now;
        // Per task: the host's translate, interpreter and present time, and the draws, target changes and world seals
        // the interpreter made. The rest of per-task is the game's own time and waiting.
        const auto counts = f3d->target_sync->TakeCounts();
        std::fprintf(stderr,
                     "boot-f3d-tasks: %u wall=%.2fs per-task=%.2fms retrace=%u presents=%u translate=%.2fms run=%.2fms "
                     "present=%.2fms draws=%.1f binds=%.1f seals=%.1f gl-draw=%.2fms tris=%.1f font=%.1f small=%.1f "
                     "by-texture=%.1f by-shader=%.1f by-scissor=%.1f by-viewport=%.1f by-state=%.1f by-none=%.1f "
                     "uploads=%.1f upload-texels=%.0f distinct-textures=%u scissor-mpix=%.2f "
                     "copies=%.1f clears=%.1f depth-clears=%.1f readbacks=%.1f resolves=%.1f reallocs=%.1f "
                     "largest-target-mpix=%.2f seal-mpix=%.3f seal-hits=%.1f "
                     "ranges=%.1f changed: shader=%.1f texture=%.1f sampler=%.1f depth=%.1f viewport=%.1f scissor=%.1f "
                     "alpha=%.1f filter=%.1f prim-depth=%.1f noise=%.1f vertices=%.1f lights=%.1f\n",
                     tasks, wall, wall * 1000 / 300, n64c_vi_retrace_count(),
                     __atomic_load_n(&g_presents, __ATOMIC_RELAXED), g_task_cost.translate / 300,
                     g_task_cost.run / 300, g_task_cost.present / 300, counts.draws / 300.0, counts.binds / 300.0,
                     counts.seals / 300.0, (double)counts.gl_draw_ns / 1e6 / 300.0, counts.tris / 300.0,
                     counts.font / 300.0, counts.small / 300.0,
                     counts.by_texture / 300.0, counts.by_shader / 300.0, counts.by_scissor / 300.0,
                     counts.by_viewport / 300.0, counts.by_state / 300.0, counts.by_none / 300.0, counts.uploads / 300.0,
                     counts.upload_texels / 300.0, counts.distinct, counts.scissor_pixels / 300.0 / 1e6, counts.copies / 300.0,
                     counts.clears / 300.0, counts.depth_clears / 300.0, counts.readbacks / 300.0,
                     counts.resolves / 300.0, counts.reallocations / 300.0, counts.largest_target / 1e6,
                     counts.seal_pixels / 300.0 / 1e6, counts.seal_hits / 300.0, counts.ranges_seen / 300.0,
                     counts.ranges_part_changed[0] / 300.0, counts.ranges_part_changed[1] / 300.0,
                     counts.ranges_part_changed[2] / 300.0, counts.ranges_part_changed[3] / 300.0,
                     counts.ranges_part_changed[4] / 300.0, counts.ranges_part_changed[5] / 300.0,
                     counts.ranges_part_changed[6] / 300.0, counts.ranges_part_changed[7] / 300.0,
                     counts.ranges_part_changed[8] / 300.0, counts.ranges_part_changed[9] / 300.0,
                     counts.ranges_part_changed[10] / 300.0, counts.ranges_part_changed[11] / 300.0);
        // Per task: the passes the timer saw, their GPU time (gpu) or the time their calls took to issue (wall).
        const auto passes = g_pass_timer.Take();
        const auto pass_ms = [&](F3dPass kind, bool gpu) {
            const int k = (int)kind;
            return (gpu ? passes.gpu_ns[k] : passes.cpu_ns[k]) / 300.0 / 1e6;
        };
        std::fprintf(stderr,
                     "boot-f3d-passes: %u timer=%s task-gpu=%.2fms task-wall=%.2fms seal-n=%.1f seal-gpu=%.3fms "
                     "seal-wall=%.3fms depth-clear-n=%.1f depth-clear-gpu=%.3fms depth-clear-wall=%.3fms "
                     "area-n=%.1f area-gpu=%.3fms area-wall=%.3fms present-n=%.1f present-gpu=%.3fms "
                     "present-wall=%.3fms\n",
                     tasks, passes.gpu ? "gpu" : "wall", pass_ms(F3dPass::Task, true), pass_ms(F3dPass::Task, false),
                     passes.count[(int)F3dPass::Seal] / 300.0, pass_ms(F3dPass::Seal, true), pass_ms(F3dPass::Seal, false),
                     passes.count[(int)F3dPass::DepthClear] / 300.0, pass_ms(F3dPass::DepthClear, true),
                     pass_ms(F3dPass::DepthClear, false), passes.count[(int)F3dPass::Area] / 300.0,
                     pass_ms(F3dPass::Area, true), pass_ms(F3dPass::Area, false),
                     passes.count[(int)F3dPass::Present] / 300.0, pass_ms(F3dPass::Present, true),
                     pass_ms(F3dPass::Present, false));
        g_task_cost = {};
        std::fflush(stderr);
    }
    // Every 100 tasks so a short match shows its own groups apart from the boot and the menus before it.
    if (tasks % 100 == 0) {
        std::fprintf(stderr,
                     "boot-f3d-interp: tasks=%u groups=%u usable=%u multi_task=%u no_frame=%u bad_commands=%u "
                     "inherited_colour=%u no_track=%u no_surface=%u\n",
                     tasks, g_interp_why.groups, g_interp_why.usable, g_interp_why.multi_task, g_interp_why.no_frame,
                     g_interp_why.bad_commands, g_interp_why.inherited_colour, g_interp_why.no_track,
                     g_interp_why.no_surface);
        std::fprintf(stderr,
                     "boot-f3d-matrix: tasks=%u loads=%u no_capture=%u no_address=%u repeated=%u unknown_address=%u "
                     "snapped=%u tracked=%u\n",
                     tasks, g_matrix_why.loads, g_matrix_why.no_capture, g_matrix_why.no_address,
                     g_matrix_why.repeated, g_matrix_why.unknown_address, g_matrix_why.snapped, g_matrix_why.tracked);
        g_matrix_why = {};
        g_interp_why = {};
        std::fflush(stderr);
    }
    N64c::F3dPassScope task_timed(&g_pass_timer, N64c::F3dPass::Task);
    n64c_dl_arena_reset(&f3d->arena);
    f3d->in_sub = false;
    TaskRec task = { dl, f3d->arena.other_mode_h, f3d->arena.scissor_lry,
                     f3d->arena.zimg_phys, f3d->arena.zimg_known, false, 0, 0 };
    task.inherited_surface = f3d->surface;
    const bool first = f3d->pending.CapturesNext();
    // If a second task arrives in the same group after the first task deferred its live GPU render,
    // materialize the deferred first task now so the multi-task group has its complete surface.
    if (!first && f3d->pending_deferred && f3d->pending_frame.root) {
        f3d->pending_deferred = false;
        (void)materialize_replay(f3d, f3d->pending_frame);
    }
    HudSections hud = take_sections(hud_sections, mem, dl), world = take_sections(world_sections, mem, dl);
    HudSections menu = take_sections(menu_sections, mem, dl), full_wide = take_sections(full_wide_sections, mem, dl);
    HudSections menu_font = take_sections(menu_font_sections, mem, dl);
    bool deferred = false;
    const bool retain = f3d->unlock && first && mem->base && !mem->replay;
    N64cDlArena* active_arena = &f3d->arena;
    if (retain) {
        f3d->pending_frame.ResetForReuse();
        f3d->pending_frame.rdp = *f3d->interpreter->mRdp;
        f3d->pending_frame.rsp = *f3d->interpreter->mRsp;
        f3d->pending_frame.dl_arena.other_mode_h = f3d->arena.other_mode_h;
        f3d->pending_frame.dl_arena.scissor_lry = f3d->arena.scissor_lry;
        f3d->pending_frame.dl_arena.zimg_phys = f3d->arena.zimg_phys;
        f3d->pending_frame.dl_arena.zimg_known = f3d->arena.zimg_known;
        active_arena = &f3d->pending_frame.dl_arena;
    }
    const bool allow_defer = retain && !f3d->drew_native_raster;
    const int commands = render(f3d, mem, dl, active_arena, stats, hud, world, menu, full_wide, menu_font,
                                shadow, retain ? &f3d->pending_frame : nullptr, allow_defer, &deferred);
    if (retain) {
        f3d->arena.other_mode_h = f3d->pending_frame.dl_arena.other_mode_h;
        f3d->arena.scissor_lry = f3d->pending_frame.dl_arena.scissor_lry;
        f3d->arena.zimg_phys = f3d->pending_frame.dl_arena.zimg_phys;
        f3d->arena.zimg_known = f3d->pending_frame.dl_arena.zimg_known;
    }
    if (first) f3d->pending_deferred = deferred;
    f3d->last_live_deferred = deferred;
    if (f3d->trace_cursor) f3d->surface_cursors[f3d->surface] = f3d->cursor;
    if (f3d->unlock && commands > 0) {
        task.commands = stats->commands;
        task.lists = stats->lists;
        task.writes_inherited_color = stats->writes_inherited_color != 0;
        if (task.writes_inherited_color) f3d->replays.Invalidate(task.inherited_surface);
        f3d->pending.AddTask(task);
    }
    return commands;
}

extern "C" void n64c_f3d_unlock(N64cF3d* f3d, int on)
{
    FpMasked fp_masked;
    f3d->unlock = on != 0;
    f3d->pending = {};
    f3d->cur = {};
    f3d->prev = {};
    f3d->have_cur = f3d->interp = false;
    f3d->active_replay = nullptr;
    f3d->replays.Clear();
    f3d->pending_frame.ResetForReuse();
    f3d->pending_deferred = false;
    f3d->active_interp_transforms = 0;
    f3d->menu_cover.InvalidateCache();
    f3d->cover_last_rock_hash = 0;
    f3d->cover_last_key = 0;
}

extern "C" void n64c_f3d_group_begin(N64cF3d* f3d)
{
    FpMasked fp_masked;
    f3d->pending = {};
    f3d->pending_deferred = false;
}

extern "C" int n64c_f3d_group_end(N64cF3d* f3d)
{
    FpMasked fp_masked;
    if (f3d->pending.task_count == 0)
        return 0;
    f3d->prev = std::move(f3d->cur);
    f3d->cur = std::move(f3d->pending);
    f3d->cur.surface = f3d->surface;
    f3d->pending = {};
    f3d->have_cur = true;
    const auto& cur = f3d->cur;
    const bool usable = cur.Single() && f3d->pending_frame.root != nullptr &&
                        !f3d->pending_frame.stats.bad && !f3d->pending_frame.stats.unknown &&
                        !f3d->pending_frame.stats.writes_inherited_color &&
                        f3d->pending_frame.has_continuous_track && cur.surface != 0;
    f3d->interp = usable;
    // Why a group could not be shown interpolated: the first failed condition of the test above.
    ++g_interp_why.groups;
    __atomic_add_fetch(&g_groups_total, 1, __ATOMIC_RELAXED);
    if (usable) __atomic_add_fetch(&g_usable_total, 1, __ATOMIC_RELAXED);
    if (usable) ++g_interp_why.usable;
    else if (!cur.Single()) ++g_interp_why.multi_task;
    else if (!f3d->pending_frame.root) ++g_interp_why.no_frame;
    else if (f3d->pending_frame.stats.bad || f3d->pending_frame.stats.unknown) ++g_interp_why.bad_commands;
    else if (f3d->pending_frame.stats.writes_inherited_color) ++g_interp_why.inherited_colour;
    else if (!f3d->pending_frame.has_continuous_track) ++g_interp_why.no_track;
    else ++g_interp_why.no_surface;
    if (usable) {
        auto& slot = f3d->replays.Replace(cur.surface);
        slot.SwapWith(f3d->pending_frame);
        slot.serial = ++f3d->replay_serial;
        slot.surface = cur.surface;
        slot.surface_rendered = !f3d->pending_deferred;
        f3d->pending_deferred = false;
        f3d->pending_frame.ResetForReuse();
    } else if (f3d->pending_deferred && f3d->pending_frame.root) {
        f3d->pending_deferred = false;
        (void)materialize_replay(f3d, f3d->pending_frame);
        f3d->pending_frame.ResetForReuse();
    } else {
        f3d->pending_deferred = false;
        f3d->pending_frame.ResetForReuse();
    }
    return 1 | (f3d->interp ? 2 : 0);
}

extern "C" uint64_t n64c_f3d_interp_select([[maybe_unused]] N64cF3d* f3d, [[maybe_unused]] uint32_t physical,
                                           [[maybe_unused]] int sequence)
{
    f3d->active_replay = N64c::ReplayToShow(f3d->replays, physical, sequence != 0);
    return f3d->active_replay ? f3d->active_replay->serial : 0;
}

extern "C" void n64c_f3d_stage_stats(const N64cF3d* f3d, N64cF3dStageStats* out)
{
    *out = {};
    out->translate_ms = (double)__atomic_load_n(&g_stage_ns[StageTranslate], __ATOMIC_RELAXED) / 1e6;
    out->run_ms = (double)__atomic_load_n(&g_stage_ns[StageRun], __ATOMIC_RELAXED) / 1e6;
    out->present_ms = (double)__atomic_load_n(&g_stage_ns[StagePresent], __ATOMIC_RELAXED) / 1e6;
    out->present_copy_ms = (double)__atomic_load_n(&g_stage_ns[StageCopy], __ATOMIC_RELAXED) / 1e6;
    out->present_swap_ms = (double)__atomic_load_n(&g_stage_ns[StageSwap], __ATOMIC_RELAXED) / 1e6;
    out->runs = __atomic_load_n(&g_stage_calls[StageRun], __ATOMIC_RELAXED);
    out->presents = __atomic_load_n(&g_stage_calls[StagePresent], __ATOMIC_RELAXED);
    out->groups = __atomic_load_n(&g_groups_total, __ATOMIC_RELAXED);
    out->usable_groups = __atomic_load_n(&g_usable_total, __ATOMIC_RELAXED);
    out->replay_skips = __atomic_load_n(&g_replay_skips, __ATOMIC_RELAXED);
    static_assert(N64C_F3D_PASS_KINDS == N64c::kF3dPassKinds, "the pass kinds of the C header and the timer agree");
    static_assert(N64C_F3D_PASS_TASK == (int)N64c::F3dPass::Task && N64C_F3D_PASS_SEAL == (int)N64c::F3dPass::Seal &&
                      N64C_F3D_PASS_DEPTH_CLEAR == (int)N64c::F3dPass::DepthClear &&
                      N64C_F3D_PASS_AREA == (int)N64c::F3dPass::Area &&
                      N64C_F3D_PASS_PRESENT == (int)N64c::F3dPass::Present &&
                      N64C_F3D_PASS_COVER == (int)N64c::F3dPass::Cover &&
                      N64C_F3D_PASS_REPLAY == (int)N64c::F3dPass::Replay,
                  "the pass kind numbers of the C header and the timer agree");
    const auto passes = g_pass_timer.Lifetime();
    for (int kind = 0; kind < N64C_F3D_PASS_KINDS; ++kind) {
        out->pass_count[kind] = passes.count[kind];
        out->pass_gpu_ms[kind] = (double)passes.gpu_ns[kind] / 1e6;
        out->pass_wall_ms[kind] = (double)passes.cpu_ns[kind] / 1e6;
    }
    out->pass_gpu_timer = passes.gpu;
    if (f3d && f3d->target_sync) {
        const auto totals = f3d->target_sync->Totals();
        out->draws = totals.draws;
        out->gl_draw_ms = (double)totals.gl_draw_ns / 1e6;
        out->target_binds = totals.binds;
        out->world_seals = totals.seals;
    }
}

extern "C" void n64c_f3d_seal_tile_skip(N64cF3d* f3d, int on)
{
    if (f3d) f3d->world_target.SetSealTileSkip(on != 0);
}

extern "C" void n64c_f3d_time_passes(N64cF3d* f3d, int on)
{
    if (f3d) g_pass_timer.SetGpuTiming(on != 0);
}

extern "C" int n64c_f3d_draw_log(const char* path, unsigned skip, unsigned frames)
{
    FILE* file = std::fopen(path, "w");
    if (!file)
        return 0;
    N64c::g_draw_log.skip = skip;
    N64c::g_draw_log.frames = frames;
    N64c::g_draw_log.seen = 0;
    N64c::g_draw_log.file.store(file, std::memory_order_release);
    return 1;
}

extern "C" void n64c_f3d_seal_compute(N64cF3d* f3d, int on)
{
    if (f3d) f3d->world_target.SetSealCompute(on != 0);
}

extern "C" void n64c_f3d_seal_swap(N64cF3d* f3d, int on)
{
    if (f3d) f3d->world_target.SetSealSwap(on != 0);
}

extern "C" void n64c_f3d_replay_skip(N64cF3d*, int on)
{
    g_replay_skip_on.store(on != 0, std::memory_order_relaxed);
}

extern "C" void n64c_f3d_light_cull(N64cF3d*, int on)
{
    N64c::g_dyn_light_cull.store(on != 0, std::memory_order_relaxed);
}

extern "C" unsigned n64c_f3d_interp_active_transforms(const N64cF3d* f3d)
{
    return f3d ? (unsigned)f3d->active_interp_transforms : 0;
}

static bool materialize_replay(N64cF3d* f3d, RenderFrame& frame)
{
    if (frame.surface_rendered)
        return true;
    if (!frame.root)
        return false;
    auto context = f3d->window->TryUseContext();
    if (!context)
        return false;
    const bool prev_in_sub = f3d->in_sub;
    const bool prev_in_materialize = f3d->in_materialize;
    const uint32_t prev_surface = f3d->surface;
    f3d->in_sub = false;
    f3d->in_materialize = true;
    auto& rdp = *f3d->interpreter->mRdp;
    auto& rsp = *f3d->interpreter->mRsp;
    const auto prev_tex0 = f3d->interpreter->mRenderingState.mTextures[0];
    const auto prev_tex1 = f3d->interpreter->mRenderingState.mTextures[1];
    bool ok = false;
    {
        const N64c::ScopedSetting picture_rdp(rdp, frame.rdp);
        const N64c::ScopedSetting picture_rsp(rsp, frame.rsp);
        for (unsigned i = 0; i < 2; ++i) {
            const uint8_t* addr = rdp.loaded_texture[i].addr;
            const auto* bound = f3d->interpreter->mRenderingState.mTextures[i];
            if (addr && (!bound || bound->first.texture_addr != addr))
                rdp.textures_changed[i] = true;
        }
        ok = execute_render_frame(f3d, frame, false, 1.0f);
    }
    if (f3d->interpreter->mRenderingState.mTextures[0] != prev_tex0)
        rdp.textures_changed[0] = true;
    if (f3d->interpreter->mRenderingState.mTextures[1] != prev_tex1)
        rdp.textures_changed[1] = true;
    f3d->in_sub = prev_in_sub;
    f3d->in_materialize = prev_in_materialize;
    f3d->surface = prev_surface;
    if (ok) {
        frame.surface_rendered = true;
        return true;
    }
    return false;
}
static int interp_draw_render(N64cF3d* f3d, float alpha)
{
    auto* frame = f3d->active_replay;
    if (!frame || !frame->serial || !frame->root)
        return 0;
    f3d->interp_uses_game_surface = false;
    auto context = f3d->window->TryUseContext();
    if (!context)
        return 0;
    f3d->in_sub = true;
    f3d->sub_surface = 0;
    f3d->sub_surface_key = 0;
    auto& rdp = *f3d->interpreter->mRdp;
    auto& rsp = *f3d->interpreter->mRsp;
    const auto prev_tex0 = f3d->interpreter->mRenderingState.mTextures[0];
    const auto prev_tex1 = f3d->interpreter->mRenderingState.mTextures[1];
    bool ok = false;
    {
        const N64c::ScopedSetting picture_rdp(rdp, frame->rdp);
        const N64c::ScopedSetting picture_rsp(rsp, frame->rsp);
        for (unsigned i = 0; i < 2; ++i) {
            const uint8_t* addr = rdp.loaded_texture[i].addr;
            const auto* bound = f3d->interpreter->mRenderingState.mTextures[i];
            if (addr && (!bound || bound->first.texture_addr != addr))
                rdp.textures_changed[i] = true;
        }
        ok = execute_render_frame(f3d, *frame, true, alpha);
    }
    if (f3d->interpreter->mRenderingState.mTextures[0] != prev_tex0)
        rdp.textures_changed[0] = true;
    if (f3d->interpreter->mRenderingState.mTextures[1] != prev_tex1)
        rdp.textures_changed[1] = true;
    f3d->in_sub = false;
    const char* cause = !ok ? "the retained render frame could not execute"
                        : f3d->sub_surface != frame->surface
                              ? "the replay drew into another colour image than the game's"
                              : nullptr;
    if (cause) {
        frame->serial = 0;
        replay_refused(cause);
    }
    return cause == nullptr;
}

extern "C" int n64c_f3d_interp_draw(N64cF3d* f3d, float alpha)
{
    FpMasked fp_masked;
    auto* frame = f3d->active_replay;
    if (!frame || !frame->serial)
        return 0;
    // At alpha >= 1.0 or when no tracked transform moved on this tick, reuse the game's surface directly
    // (materializing it lazily if the live draw was deferred).
    if ((alpha >= 1.0f || !frame->has_motion) && f3d->surfaces.count(frame->surface) > 0) {
        if (!frame->surface_rendered && !materialize_replay(f3d, *frame))
            return 0;
        f3d->interp_uses_game_surface = true;
        f3d->sub_surface = frame->surface;
        ++g_draw_epoch; // the sub surface state changed: a replay skip must not repeat the picture before this
        size_t active = 0;
        for (const auto& slot : frame->interp_slots)
            if (slot.moved)
                ++active;
        f3d->active_interp_transforms = active;
        if (f3d->trace_cursor) {
            const auto found = f3d->surface_cursors.find(frame->surface);
            f3d->cursor = found == f3d->surface_cursors.end() ? std::array<int, 2>{{-1, -1}} : found->second;
        }
        return 1;
    }
    // The same retained frame at the same alpha with nothing drawn since is the picture the sub surface already holds:
    // the replay would draw every pixel again as it was. Nothing else the replay leaves behind changes either.
    if (g_replay_skip_on.load(std::memory_order_relaxed) && frame == f3d->last_replay &&
        frame->serial == f3d->last_replay_serial && alpha == f3d->last_replay_alpha &&
        g_draw_epoch == f3d->last_replay_epoch) {
        ++g_replay_skips;
        return 1;
    }
    const int drawn = interp_draw_render(f3d, alpha);
    if (drawn) {
        f3d->last_replay = frame;
        f3d->last_replay_serial = frame->serial;
        f3d->last_replay_alpha = alpha;
        f3d->last_replay_epoch = g_draw_epoch;
    }
    return drawn;
}
extern "C" uint32_t n64c_f3d_surface(const N64cF3d* f3d) { return f3d->surface; }
using N64c::ScaleExtent;

static uint32_t source_rows(uint32_t height, uint32_t native_height, uint32_t rows)
{
    return rows && rows < native_height ? std::max(1u, ScaleExtent(height, rows, native_height)) : height;
}

static int read_surface(N64cF3d* f3d, const std::map<uint32_t, int>& surfaces, uint32_t phys, uint32_t* rgba,
                        uint32_t w, uint32_t h, uint32_t rows, N64cF3dViHorizontal axis = {},
                        uint32_t source_top = 0)
{
    auto context = f3d->window->TryUseContext();
    if (!context)
        return 0;
    const auto it = surfaces.find(phys);
    if (it == surfaces.end() || !rgba || !w || !h)
        return 0;
    const auto info = f3d->interpreter->mFrameBuffers.find(it->second);
    if (info == f3d->interpreter->mFrameBuffers.end())
        return 0;
    const uint32_t sw = info->second.applied_width, full = info->second.applied_height;
    const uint32_t orig_width = info->second.orig_width;
    axis = n64c_f3d_vi_fit_horizontal(axis, orig_width);
    const uint32_t left = ScaleExtent(w, axis.left, N64C_VI_TICKS);
    const uint32_t right = axis.step ? ScaleExtent(w, axis.right, N64C_VI_TICKS) : w;
    std::vector<uint16_t> src((size_t)sw * full);
    f3d->renderer->ReadFramebufferToCPU(it->second, sw, full, src.data()); // RGBA 5551, top row first
    // The rows the VI shows, counted in the render target's rows (it may be drawn at a scaled size).
    const uint32_t start = source_top ?
        std::min(full - 1, ScaleExtent(full, source_top, info->second.orig_height)) : 0;
    const uint32_t sh = std::min(full - start, source_rows(full, info->second.orig_height, rows));
    auto channel = [&](uint32_t x, uint32_t y, int c) {
        const uint16_t p = src[(size_t)(start + y) * sw + x];
        const uint32_t v = c == 3 ? (p & 1) * 255u : (p >> (11 - 5 * c) & 31);
        return c == 3 ? (float)v : (float)(v << 3 | v >> 2);
    };
    for (uint32_t y = 0; y < h; y++) {
        const float fy = std::max(0.0f, ((float)y + 0.5f) * sh / h - 0.5f);
        const uint32_t y0 = std::min((uint32_t)fy, sh - 1), y1 = std::min(y0 + 1, sh - 1);
        const float ty = fy - (float)y0;
        auto* line = rgba + (size_t)y * w;
        std::fill_n(line, left, 0xff000000u);
        std::fill_n(line + right, w - right, 0xff000000u);
        for (uint32_t x = left; x < right; x++) {
            const float sx = axis.step
                ? ((axis.source + (((float)x + 0.5f) * (float)N64C_VI_TICKS / w - axis.left - 0.5f) * axis.step) /
                   (float)N64C_VI_X_ONE + 0.5f) * sw / orig_width
                : ((float)x + 0.5f) * sw / w;
            const float fx = std::max(0.0f, sx - 0.5f);
            const uint32_t x0 = std::min((uint32_t)fx, sw - 1), x1 = std::min(x0 + 1, sw - 1);
            const float tx = fx - (float)x0;
            uint32_t out = 0;
            for (int c = 0; c < 4; c++) {
                const float top = channel(x0, y0, c) * (1 - tx) + channel(x1, y0, c) * tx;
                const float bottom = channel(x0, y1, c) * (1 - tx) + channel(x1, y1, c) * tx;
                out |= (uint32_t)std::lround(top * (1 - ty) + bottom * ty) << (8 * c);
            }
            line[x] = out;
        }
    }
    return 1;
}
static void scanout_bounds(const N64cF3dScanout& scanout, uint32_t height, uint32_t& top, uint32_t& end)
{
    top = std::min(height - 1, ScaleExtent(height, scanout.top, scanout.total));
    end = std::max(top + 1, ScaleExtent(height, scanout.top + scanout.active, scanout.total));
}

static int read_scanout(N64cF3d* f3d, const std::map<uint32_t, int>& surfaces, uint32_t phys,
                        uint32_t* rgba, uint32_t w, uint32_t h, uint32_t rows)
{
    const auto& scanout = f3d->scanout;
    const auto axis = scanout.horizontal;
    if (!scanout.total || !w || !h || !rgba)
        return read_surface(f3d, surfaces, phys, rgba, w, h, rows, axis);
    if (scanout.source_width) {
        const auto surface = surfaces.find(phys);
        if (surface == surfaces.end())
            return 0;
        const auto info = f3d->interpreter->mFrameBuffers.find(surface->second);
        if (info == f3d->interpreter->mFrameBuffers.end())
            return 0;
        if (info->second.orig_width != scanout.source_width)
            return read_surface(f3d, surfaces, phys, rgba, w, h, rows, axis);
    }
    uint32_t top, end;
    scanout_bounds(scanout, h, top, end);
    if (!read_surface(f3d, surfaces, phys, rgba + (size_t)top * w, w, end - top,
                      scanout.rows, axis, scanout.source_top))
        return 0;
    std::fill_n(rgba, (size_t)top * w, 0xff000000u);
    std::fill_n(rgba + (size_t)end * w, (size_t)(h - end) * w, 0xff000000u);
    return 1;
}

extern "C" int n64c_f3d_read(N64cF3d* f3d, uint32_t phys, uint32_t* rgba, uint32_t w, uint32_t h, uint32_t rows)
{
    FpMasked fp_masked;
    if (auto* picture = f3d->replays.Find(phys); picture && !picture->surface_rendered)
        (void)materialize_replay(f3d, *picture);
    return read_scanout(f3d, f3d->surfaces, phys, rgba, w, h, rows);
}
// Debug check: the interpolated draw at alpha 1 must be the game's own picture of the same frame.
extern "C" int n64c_f3d_interp_check(N64cF3d* f3d, uint32_t w, uint32_t h, uint32_t* drawn_out, uint32_t* game_out)
{
    FpMasked fp_masked;
    // A frame no tracked matrix moved in is shown from the game's own picture at every alpha (n64c_f3d_interp_draw),
    // so there is no replay to compare.
    if (f3d->active_replay && !f3d->active_replay->has_motion)
        return -2;
    const uint32_t game_surface = f3d->active_replay ? f3d->active_replay->surface : 0;
    if (f3d->active_replay && !f3d->active_replay->surface_rendered && !materialize_replay(f3d, *f3d->active_replay))
        return -1;
    if (f3d->interp_uses_game_surface && f3d->active_replay && f3d->active_replay->root) {
        if (!interp_draw_render(f3d, 1.0f))
            return -1;
    }
    if (!f3d->sub_surface || !game_surface || !w || !h)
        return -1;
    const auto& drawn_map = f3d->interp_uses_game_surface ? f3d->surfaces : f3d->sub_surfaces;
    const uint32_t drawn_key = f3d->interp_uses_game_surface ? f3d->sub_surface : f3d->sub_surface_key;
    std::vector<uint32_t> drawn((size_t)w * h), game((size_t)w * h);
    if (!read_surface(f3d, drawn_map, drawn_key, drawn.data(), w, h, 0) ||
        !read_surface(f3d, f3d->surfaces, game_surface, game.data(), w, h, 0))
        return -1;
    if (drawn_out && game_out) {
        std::copy(drawn.begin(), drawn.end(), drawn_out);
        std::copy(game.begin(), game.end(), game_out);
    }
    int differing = 0;
    for (size_t i = 0; i < drawn.size(); i++)
        for (int c = 0; c < 3; c++)
            if (std::abs((int)(drawn[i] >> (8 * c) & 255) - (int)(game[i] >> (8 * c) & 255)) > 2) {
                differing++;
                break;
            }
    if (differing) {
        // What the retained frame holds, so a differing picture names its own cause: the matrices it substitutes
        // (moved ones), whether the task drew native raster pixels, and the commands and depth it ran.
        size_t slots = 0, moved = 0;
        const auto* replay = f3d->active_replay;
        if (replay) {
            slots = replay->interp_slots.size();
            for (const auto& slot : replay->interp_slots)
                moved += slot.moved ? 1 : 0;
        }
        std::fprintf(stderr,
                     "f3d-check: differing=%d game surface 0x%08x drawn surface 0x%08x tasks=%zu slots=%zu moved=%zu "
                     "native_raster=%d commands=%u world_candidate=%d\n",
                     differing, game_surface, f3d->sub_surface, (size_t)f3d->cur.task_count, slots, moved,
                     f3d->drew_native_raster ? 1 : 0, replay ? (unsigned)replay->stats.commands : 0u,
                     f3d->world_candidate ? 1 : 0);
    }
    return differing;
}
extern "C" uint32_t n64c_f3d_refresh_hz(N64cF3d* f3d)
{
    FpMasked fp_masked;
    uint32_t hz = 0;
    f3d->window->GetActiveWindowRefreshRate(&hz);
    return hz;
}
extern "C" int n64c_f3d_interp_read(N64cF3d* f3d, uint32_t* rgba, uint32_t w, uint32_t h)
{
    FpMasked fp_masked;
    const auto& map = f3d->interp_uses_game_surface ? f3d->surfaces : f3d->sub_surfaces;
    const uint32_t key = f3d->interp_uses_game_surface ? f3d->sub_surface : f3d->sub_surface_key;
    return f3d->sub_surface && read_scanout(f3d, map, key, rgba, w, h, 0);
}
// The port's own 5x7 status font: printable ASCII 0x20-0x5f, one byte per row, bit 4 the leftmost
// column. Lower case is drawn upper case. Hand-drawn for this file.
static const uint8_t status_font[64][7] = {
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}, {0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04}, // space !
    {0x0a, 0x0a, 0x00, 0x00, 0x00, 0x00, 0x00}, {0x0a, 0x0a, 0x1f, 0x0a, 0x1f, 0x0a, 0x0a}, // " #
    {0x04, 0x0f, 0x14, 0x0e, 0x05, 0x1e, 0x04}, {0x18, 0x19, 0x02, 0x04, 0x08, 0x13, 0x03}, // $ %
    {0x0c, 0x12, 0x14, 0x08, 0x15, 0x12, 0x0d}, {0x04, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00}, // & '
    {0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02}, {0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08}, // ( )
    {0x00, 0x04, 0x15, 0x0e, 0x15, 0x04, 0x00}, {0x00, 0x04, 0x04, 0x1f, 0x04, 0x04, 0x00}, // * +
    {0x00, 0x00, 0x00, 0x00, 0x0c, 0x04, 0x08}, {0x00, 0x00, 0x00, 0x1f, 0x00, 0x00, 0x00}, // , -
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x0c, 0x0c}, {0x00, 0x01, 0x02, 0x04, 0x08, 0x10, 0x00}, // . /
    {0x0e, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0e}, {0x04, 0x0c, 0x04, 0x04, 0x04, 0x04, 0x0e}, // 0 1
    {0x0e, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1f}, {0x1f, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0e}, // 2 3
    {0x02, 0x06, 0x0a, 0x12, 0x1f, 0x02, 0x02}, {0x1f, 0x10, 0x1e, 0x01, 0x01, 0x11, 0x0e}, // 4 5
    {0x06, 0x08, 0x10, 0x1e, 0x11, 0x11, 0x0e}, {0x1f, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}, // 6 7
    {0x0e, 0x11, 0x11, 0x0e, 0x11, 0x11, 0x0e}, {0x0e, 0x11, 0x11, 0x0f, 0x01, 0x02, 0x0c}, // 8 9
    {0x00, 0x0c, 0x0c, 0x00, 0x0c, 0x0c, 0x00}, {0x00, 0x0c, 0x0c, 0x00, 0x0c, 0x04, 0x08}, // : ;
    {0x02, 0x04, 0x08, 0x10, 0x08, 0x04, 0x02}, {0x00, 0x00, 0x1f, 0x00, 0x1f, 0x00, 0x00}, // < =
    {0x08, 0x04, 0x02, 0x01, 0x02, 0x04, 0x08}, {0x0e, 0x11, 0x01, 0x02, 0x04, 0x00, 0x04}, // > ?
    {0x0e, 0x11, 0x01, 0x0d, 0x15, 0x15, 0x0e}, {0x0e, 0x11, 0x11, 0x11, 0x1f, 0x11, 0x11}, // @ A
    {0x1e, 0x11, 0x11, 0x1e, 0x11, 0x11, 0x1e}, {0x0e, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0e}, // B C
    {0x1c, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1c}, {0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x1f}, // D E
    {0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x10}, {0x0e, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0f}, // F G
    {0x11, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x11}, {0x0e, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0e}, // H I
    {0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0c}, {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}, // J K
    {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1f}, {0x11, 0x1b, 0x15, 0x15, 0x11, 0x11, 0x11}, // L M
    {0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11}, {0x0e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e}, // N O
    {0x1e, 0x11, 0x11, 0x1e, 0x10, 0x10, 0x10}, {0x0e, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0d}, // P Q
    {0x1e, 0x11, 0x11, 0x1e, 0x14, 0x12, 0x11}, {0x0f, 0x10, 0x10, 0x0e, 0x01, 0x01, 0x1e}, // R S
    {0x1f, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}, {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e}, // T U
    {0x11, 0x11, 0x11, 0x11, 0x11, 0x0a, 0x04}, {0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0a}, // V W
    {0x11, 0x11, 0x0a, 0x04, 0x0a, 0x11, 0x11}, {0x11, 0x11, 0x11, 0x0a, 0x04, 0x04, 0x04}, // X Y
    {0x1f, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1f}, {0x0e, 0x08, 0x08, 0x08, 0x08, 0x08, 0x0e}, // Z [
    {0x00, 0x10, 0x08, 0x04, 0x02, 0x01, 0x00}, {0x0e, 0x02, 0x02, 0x02, 0x02, 0x02, 0x0e}, // backslash ]
    {0x04, 0x0a, 0x11, 0x00, 0x00, 0x00, 0x00}, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1f}, // ^ _
};
// One solid rectangle in window pixels (top-left origin) on the bound window framebuffer.
static void status_fill(uint32_t wh, int x, int y, int w, int h, float r, float g, float b)
{
    glScissor(x, (int)wh - y - h, w, h);
    glClearColor(r, g, b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
}
// text (lines split by newlines) on a dark panel at the top left, scaled to fit the window.
static void status_text(uint32_t ww, uint32_t wh, const char* text, int selected = -1, int max_scale = 4, bool center = false)
{
    int lines = 1, cols = 0, col = 0;
    for (const char* c = text; *c; c++) {
        if (*c == '\n') {
            lines++;
            col = 0;
            continue;
        }
        cols = std::max(cols, ++col);
    }
    if (!cols)
        return;
    // A cell is 6x9 font pixels (glyph plus spacing); the panel has one cell of margin all round.
    const int scale = std::max(1, std::min({ max_scale, (int)ww / ((cols + 2) * 6), (int)wh / ((lines + 2) * 9) }));
    const int cw = 6 * scale, ch = 9 * scale;
    const GLboolean scissor = glIsEnabled(GL_SCISSOR_TEST);
    GLint box[4];
    glGetIntegerv(GL_SCISSOR_BOX, box);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glEnable(GL_SCISSOR_TEST);
    const int ox = center ? std::max(0, ((int)ww - (cols + 2) * cw) / 2) : 0;
    const int oy = center ? std::max(0, ((int)wh - (lines + 2) * ch) / 2) : 0;
    if (center) {
        n64c_menu_pointer_view(N64C_POINTER_OPTIONS,
            {(float)ox, (float)(oy + ch), (float)((cols + 2) * cw), (float)(lines * ch)}, ww, wh, N64C_RASTER_PICTURE);
    }
    status_fill(wh, ox, oy, (cols + 2) * cw, (lines + 2) * ch, 0.08f, 0.08f, 0.12f);
    if (selected >= 0)
        status_fill(wh, ox, oy + (1 + selected) * ch, (cols + 2) * cw, ch, 0.22f, 0.22f, 0.42f);
    int x = ox + cw, y = oy + ch, line = 0;
    for (const char* c = text; *c; c++) {
        if (*c == '\n') {
            x = ox + cw;
            y += ch;
            line++;
            continue;
        }
        unsigned code = (unsigned char)*c;
        if (code >= 'a' && code <= 'z')
            code -= 'a' - 'A';
        if (code < 0x20 || code > 0x5f)
            code = '?';
        for (int row = 0; row < 7; row++)
            for (int bit = 0; bit < 5; bit++)
                if (status_font[code - 0x20][row] & (0x10 >> bit))
                    status_fill(wh, x + bit * scale, y + row * scale, scale, scale, 1.0f,
                                line == selected ? 1.0f : 0.75f, line == selected ? 1.0f : 0.2f);
        x += cw;
    }
    glScissor(box[0], box[1], box[2], box[3]);
    if (!scissor)
        glDisable(GL_SCISSOR_TEST);
}
static bool prepare_native_overlay(N64cF3d* f3d)
{
    if (f3d->native_overlay_program)
        return true;
#ifdef USE_OPENGLES
    const char* version = "#version 300 es\nprecision highp float;\n";
#else
    const char* version = "#version 330 core\n";
#endif
    const char* vertex = R"(
        layout(location = 0) in vec3 position;
        layout(location = 1) in vec4 color;
        layout(location = 2) in vec2 uv;
        out vec4 v_color;
        out vec2 v_uv;
        uniform float u_flip_y;
        void main() {
            gl_Position = vec4(position.x, position.y * u_flip_y, 0.0, 1.0);
            v_color = color;
            v_uv = uv;
        }
    )";
    const char* fragment = R"(
        in vec4 v_color;
        in vec2 v_uv;
        uniform int u_use_tex;
        uniform sampler2D u_tex;
        uniform float u_alpha_cutoff;
        out vec4 color_out;
        void main() {
            vec4 c = v_color;
            if (u_use_tex != 0) {
                c *= texture(u_tex, v_uv);
            }
            if (u_alpha_cutoff >= 0.0 && c.a < u_alpha_cutoff) {
                discard;
            }
            color_out = c;
        }
    )";
    const GLuint program = N64c::BuildGlProgram("native overlay", version, vertex, fragment);
    if (!program)
        return false;
    glGenVertexArrays(1, &f3d->native_overlay_vao);
    glGenBuffers(1, &f3d->native_overlay_vbo);
    glGenBuffers(1, &f3d->native_overlay_ebo);
    f3d->native_overlay_program = program;
    f3d->native_overlay_use_tex = glGetUniformLocation(program, "u_use_tex");
    f3d->native_overlay_tex_loc = glGetUniformLocation(program, "u_tex");
    f3d->native_overlay_alpha_cutoff = glGetUniformLocation(program, "u_alpha_cutoff");
    f3d->native_overlay_flip_y = glGetUniformLocation(program, "u_flip_y");
    return true;
}

static GLint native_overlay_wrap_gl(uint32_t wrap)
{
    if (wrap == R_WRAP_REPEAT)
        return GL_REPEAT;
    if (wrap == R_WRAP_MIRROR)
        return GL_MIRRORED_REPEAT;
    return GL_CLAMP_TO_EDGE;
}

static GLint native_overlay_filter_gl(uint32_t filter)
{
    return filter == R_FILTER_LINEAR ? GL_LINEAR : GL_NEAREST;
}

static GLuint bind_native_overlay_texture(N64cF3d* f3d, const R_Texture& tex, const R_Material& mat)
{
    if (!tex.rgba8 || !tex.width || !tex.height)
        return 0;
    auto& entry = f3d->native_overlay_textures[tex.rgba8];
    const bool needs_upload = !entry.id || entry.width != tex.width || entry.height != tex.height;
    if (!entry.id)
        glGenTextures(1, &entry.id);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, entry.id);
    if (needs_upload) {
        GLint prev_align = 4, prev_row = 0;
        glGetIntegerv(GL_UNPACK_ALIGNMENT, &prev_align);
        glGetIntegerv(GL_UNPACK_ROW_LENGTH, &prev_row);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, (GLsizei)tex.width, (GLsizei)tex.height, 0,
                     GL_RGBA, GL_UNSIGNED_BYTE, tex.rgba8);
        glPixelStorei(GL_UNPACK_ALIGNMENT, prev_align);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, prev_row);
        entry.width = tex.width;
        entry.height = tex.height;
    }
    const GLint wrap_u = native_overlay_wrap_gl(mat.wrap_u);
    const GLint wrap_v = native_overlay_wrap_gl(mat.wrap_v);
    const GLint filt = native_overlay_filter_gl(mat.filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap_u);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap_v);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filt);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filt);
    return entry.id;
}

// to_window draws over the window (the frame's last, after scanout). Otherwise the draw goes into the framebuffer the
// guest draws are drawing into, which stays bound, and the blend function and colour mask put back are the ones the
// interpreter had.
static void draw_native_command_list(N64cF3d* f3d, uint32_t ww, uint32_t wh, const R_CommandList& list,
                                     bool to_window = true)
{
    if (!prepare_native_overlay(f3d))
        return;
    if (to_window)
        f3d->renderer->StartDrawToFramebuffer(0, 1);
    GLint prev_blend_func[4] = {};
    GLboolean prev_mask[4] = {};
    glGetIntegerv(GL_BLEND_SRC_RGB, &prev_blend_func[0]);
    glGetIntegerv(GL_BLEND_DST_RGB, &prev_blend_func[1]);
    glGetIntegerv(GL_BLEND_SRC_ALPHA, &prev_blend_func[2]);
    glGetIntegerv(GL_BLEND_DST_ALPHA, &prev_blend_func[3]);
    glGetBooleanv(GL_COLOR_WRITEMASK, prev_mask);
    GLint prev_prog = 0, prev_vao = 0, prev_array_buf = 0, prev_vp[4] = {}, prev_sc[4] = {};
    GLint prev_active_tex = GL_TEXTURE0, prev_tex0 = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &prev_prog);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &prev_vao);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &prev_array_buf);
    glGetIntegerv(GL_VIEWPORT, prev_vp);
    glGetIntegerv(GL_SCISSOR_BOX, prev_sc);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &prev_active_tex);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &prev_tex0);
    const GLboolean prev_scissor = glIsEnabled(GL_SCISSOR_TEST);
    const GLboolean prev_blend = glIsEnabled(GL_BLEND);
    const GLboolean prev_depth = glIsEnabled(GL_DEPTH_TEST);
    const GLboolean prev_cull = glIsEnabled(GL_CULL_FACE);

    glUseProgram(f3d->native_overlay_program);
    if (f3d->native_overlay_tex_loc >= 0)
        glUniform1i(f3d->native_overlay_tex_loc, 0);
    glBindVertexArray(f3d->native_overlay_vao);
    if (f3d->native_overlay_flip_y >= 0)
        glUniform1f(f3d->native_overlay_flip_y, to_window ? 1.0f : -1.0f);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

    for (size_t p = 0; p < list.pass_count; ++p) {
        const R_Pass& pass = list.passes[p];
        if (!pass.has_mesh)
            continue;
        if (pass.viewport.enabled)
            glViewport((GLint)pass.viewport.x, (GLint)pass.viewport.y,
                       (GLsizei)pass.viewport.width, (GLsizei)pass.viewport.height);
        else
            glViewport(0, 0, (GLsizei)ww, (GLsizei)wh);
        if (pass.scissor.enabled) {
            glEnable(GL_SCISSOR_TEST);
            // The window counts rows from the bottom. A game surface is drawn upside down (flip_y above), so its
            // GL rows already run from the picture's top: the scissor, given from the top, is used as it is.
            glScissor(pass.scissor.x,
                      to_window ? (GLint)wh - pass.scissor.y - (GLint)pass.scissor.height : pass.scissor.y,
                      (GLsizei)pass.scissor.width, (GLsizei)pass.scissor.height);
        } else {
            glDisable(GL_SCISSOR_TEST);
        }
        glBindBuffer(GL_ARRAY_BUFFER, f3d->native_overlay_vbo);
        glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(pass.mesh.vertex_count * sizeof(R_Vertex)),
                     pass.mesh.vertices, GL_STREAM_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, f3d->native_overlay_ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(pass.mesh.index_count * sizeof(uint32_t)),
                     pass.mesh.indices, GL_STREAM_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(R_Vertex),
                              (const void*)offsetof(R_Vertex, position));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(R_Vertex),
                              (const void*)offsetof(R_Vertex, color));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(R_Vertex),
                              (const void*)offsetof(R_Vertex, uv));
        for (size_t b = 0; b < pass.mesh.batch_count; ++b) {
            const R_Batch& batch = pass.mesh.batches[b];
            bool textured = false;
            float alpha_cutoff = -1.0f;
            if (pass.mesh.materials && batch.material_index < pass.mesh.material_count) {
                const R_Material& mat = pass.mesh.materials[batch.material_index];
                if (mat.alpha_mode == R_ALPHA_MASK)
                    alpha_cutoff = mat.alpha_cutoff;
                if (mat.texture_index != R_TEXTURE_NONE && pass.mesh.textures &&
                    mat.texture_index < pass.mesh.texture_count) {
                    const R_Texture& tex = pass.mesh.textures[mat.texture_index];
                    if (bind_native_overlay_texture(f3d, tex, mat))
                        textured = true;
                }
            }
            if (f3d->native_overlay_use_tex >= 0)
                glUniform1i(f3d->native_overlay_use_tex, textured ? 1 : 0);
            if (f3d->native_overlay_alpha_cutoff >= 0)
                glUniform1f(f3d->native_overlay_alpha_cutoff, alpha_cutoff);
            glDrawElements(GL_TRIANGLES, (GLsizei)batch.index_count, GL_UNSIGNED_INT,
                           (const void*)((size_t)batch.first_index * sizeof(uint32_t)));
        }
    }

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, (GLuint)prev_tex0);
    glActiveTexture((GLenum)prev_active_tex);
    glViewport(prev_vp[0], prev_vp[1], prev_vp[2], prev_vp[3]);
    glScissor(prev_sc[0], prev_sc[1], prev_sc[2], prev_sc[3]);
    if (prev_scissor) glEnable(GL_SCISSOR_TEST); else glDisable(GL_SCISSOR_TEST);
    if (prev_blend) glEnable(GL_BLEND); else glDisable(GL_BLEND);
    if (prev_depth) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
    if (prev_cull) glEnable(GL_CULL_FACE); else glDisable(GL_CULL_FACE);
    glBindVertexArray((GLuint)prev_vao);
    glBindBuffer(GL_ARRAY_BUFFER, (GLuint)prev_array_buf);
    glUseProgram((GLuint)prev_prog);
    glBlendFuncSeparate((GLenum)prev_blend_func[0], (GLenum)prev_blend_func[1], (GLenum)prev_blend_func[2],
                        (GLenum)prev_blend_func[3]);
    glColorMask(prev_mask[0], prev_mask[1], prev_mask[2], prev_mask[3]);
}

static bool prepare_native_mesh(N64cF3d* f3d)
{
    auto& m = f3d->native_mesh;
    if (m.program)
        return true;
#ifdef USE_OPENGLES
    const char* version = "#version 300 es\nprecision highp float;\nprecision highp int;\n";
#else
    const char* version = "#version 330 core\n";
#endif
    const char* vertex = R"(
        layout(location = 0) in vec3 position;
        layout(location = 1) in vec4 color;
        layout(location = 2) in vec2 uv;
        layout(location = 3) in vec3 normal;
        uniform mat4 u_model;
        uniform mat4 u_view;
        uniform mat4 u_proj;
        uniform float u_flip_y;
        out vec4 v_color;
        out vec2 v_uv;
        out vec3 vDynPos;
        out vec3 vDynNrm;
        out float v_depth01;
        void main() {
            vec4 world = u_model * vec4(position, 1.0);
            vec4 clip = u_proj * (u_view * world);
            v_depth01 = clip.w != 0.0 ? (clip.z / clip.w) * 0.5 + 0.5 : 0.5;
            gl_Position = vec4(clip.x, clip.y * u_flip_y, clip.z, clip.w);
            v_color = color;
            v_uv = uv;
            vDynPos = world.xyz;
            vDynNrm = mat3(u_model) * normal;
        }
    )";
    const std::string fragment = std::string(R"(
        in vec4 v_color;
        in vec2 v_uv;
        in vec3 vDynPos;
        in vec3 vDynNrm;
        in float v_depth01;
        uniform int u_use_tex;
        uniform sampler2D u_tex;
        uniform int u_combiner;
        uniform int u_alpha_compare;
        uniform float u_alpha_cutoff;
        uniform int u_fog_mode;
        uniform vec3 u_fog_color;
        uniform vec2 u_fog_range;
    )") + N64c::DynamicLightGlsl() + R"(
        out vec4 color_out;
        void main() {
            vec4 vc = v_color;
            float vertex_fog = vc.a;
            if (u_fog_mode == 2)
                vc.a = 1.0;
            vec4 tex = u_use_tex != 0 ? texture(u_tex, v_uv) : vec4(1.0);
            vec4 shaded;
            if (u_combiner == 0)
                shaded = tex * vc;
            else if (u_combiner == 1)
                shaded = vc;
            else if (u_combiner == 2)
                shaded = vec4(tex.rgb, tex.a * vc.a);
            else
                shaded = vec4(mix(vc.rgb, tex.rgb, tex.a), vc.a);
            if (u_alpha_compare != 0 && shaded.a < u_alpha_cutoff)
                discard;
            shaded.rgb = n64cApplyDynamicLighting(shaded.rgb, vDynPos, vDynNrm);
            if (u_fog_mode != 0) {
                float factor = u_fog_mode == 2
                                   ? clamp(vertex_fog, 0.0, 1.0)
                                   : clamp((v_depth01 - u_fog_range.x) / max(u_fog_range.y - u_fog_range.x, 1e-6), 0.0, 1.0);
                shaded.rgb = mix(shaded.rgb, u_fog_color, factor);
            }
            color_out = shaded;
        }
    )";
    const GLuint program = N64c::BuildGlProgram("native mesh", version, vertex, fragment.c_str());
    if (!program)
        return false;
    glGenVertexArrays(1, &m.vao);
    glGenBuffers(1, &m.vbo);
    glGenBuffers(1, &m.nbo);
    glGenBuffers(1, &m.ebo);
    m.program = program;
    auto loc = [&](const char* name) { return glGetUniformLocation(program, name); };
    m.model = loc("u_model");
    m.view = loc("u_view");
    m.proj = loc("u_proj");
    m.flip_y = loc("u_flip_y");
    m.tex = loc("u_tex");
    m.use_tex = loc("u_use_tex");
    m.combiner = loc("u_combiner");
    m.alpha_compare = loc("u_alpha_compare");
    m.alpha_cutoff = loc("u_alpha_cutoff");
    m.fog_mode = loc("u_fog_mode");
    m.fog_color = loc("u_fog_color");
    m.fog_range = loc("u_fog_range");
    m.dyn_enabled = loc("uDynEnabled");
    m.dyn_count = loc("uDynLightCount");
    m.dyn_pos_rad = loc("uDynLightPosRad");
    m.dyn_col_int = loc("uDynLightColInt");
    m.dyn_params = loc("uDynLightParams");
    m.dyn_caster_count = loc("uDynCasterCount");
    m.dyn_casters = loc("uDynCasters");
    m.dyn_camera = loc("uDynCameraPos");
    m.dyn_weapon = loc("uDynWeaponPass");
    return true;
}

// Draws one stored native mesh or quad draw (r_native.h, held by the id a list marker names) into the active surface at
// the place the marker holds in the guest list. The surface keeps its colour and depth attachments: the draw depth tests
// and writes the depth the guest draws left, in the clip depth the guest's own draws write. Every GL state it changes is
// put back, and the interpreter re-applies its viewport and scissor at its next draw.
static void draw_native_mesh(N64cF3d* f3d, uint64_t id)
{
    if (!f3d->interpreter->mFbActive || !prepare_native_mesh(f3d))
        return;
    const R_NativeDraw* draw = n64c_native_render_draw_acquire(id);
    if (!draw)
        return;
    R_MaterialDef def;
    const auto& active = *f3d->interpreter->mActiveFrameBuffer;
    const uint32_t width = active.second.applied_width, height = active.second.applied_height;
    if (!width || !height || !R_MaterialFromHandle(draw->material, &def)) {
        n64c_native_render_draw_put(id);
        return;
    }
    const auto& m = f3d->native_mesh;
    const R_DrawState& state = def.state;
    const R_Texture* texture = def.texture == R_TEXTURE_NONE ? nullptr : R_TextureFromHandle(def.texture);

    GLint prev_blend_func[4] = {}, prev_depth_func = GL_LESS, prev_front = GL_CCW, prev_cull_mode = GL_BACK;
    GLint prev_prog = 0, prev_vao = 0, prev_array_buf = 0, prev_vp[4] = {}, prev_sc[4] = {};
    GLint prev_active_tex = GL_TEXTURE0, prev_tex0 = 0;
    GLboolean prev_mask[4] = {}, prev_depth_mask = GL_TRUE;
    glGetIntegerv(GL_BLEND_SRC_RGB, &prev_blend_func[0]);
    glGetIntegerv(GL_BLEND_DST_RGB, &prev_blend_func[1]);
    glGetIntegerv(GL_BLEND_SRC_ALPHA, &prev_blend_func[2]);
    glGetIntegerv(GL_BLEND_DST_ALPHA, &prev_blend_func[3]);
    glGetIntegerv(GL_DEPTH_FUNC, &prev_depth_func);
    glGetIntegerv(GL_FRONT_FACE, &prev_front);
    glGetIntegerv(GL_CULL_FACE_MODE, &prev_cull_mode);
    glGetBooleanv(GL_COLOR_WRITEMASK, prev_mask);
    glGetBooleanv(GL_DEPTH_WRITEMASK, &prev_depth_mask);
    glGetIntegerv(GL_CURRENT_PROGRAM, &prev_prog);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &prev_vao);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &prev_array_buf);
    glGetIntegerv(GL_VIEWPORT, prev_vp);
    glGetIntegerv(GL_SCISSOR_BOX, prev_sc);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &prev_active_tex);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &prev_tex0);
    const GLboolean prev_scissor = glIsEnabled(GL_SCISSOR_TEST);
    const GLboolean prev_blend = glIsEnabled(GL_BLEND);
    const GLboolean prev_depth = glIsEnabled(GL_DEPTH_TEST);
    const GLboolean prev_cull = glIsEnabled(GL_CULL_FACE);

    glUseProgram(m.program);
    glBindVertexArray(m.vao);
    // A game surface stores its rows from the bottom, so the picture is flipped and the winding with it.
    glUniform1f(m.flip_y, -1.0f);
    glFrontFace(GL_CW);
    if (draw->use_guest_matrices) {
        // The interpreter's matrices are row vector (the N64 convention), so their row major arrays are the column
        // major matrices the shader takes, as in the extractor.
        const auto& rsp = *f3d->interpreter->mRsp;
        float identity[16];
        R_MatrixIdentity(identity);
        const float* guest_model = rsp.modelview_matrix_stack_size > 0
                                       ? &rsp.modelview_matrix_stack[rsp.modelview_matrix_stack_size - 1][0][0]
                                       : identity;
        glUniformMatrix4fv(m.model, 1, GL_FALSE, guest_model);
        glUniformMatrix4fv(m.view, 1, GL_FALSE, identity);
        glUniformMatrix4fv(m.proj, 1, GL_FALSE, &rsp.P_matrix[0][0]);
    } else {
        glUniformMatrix4fv(m.model, 1, GL_FALSE, draw->model);
        glUniformMatrix4fv(m.view, 1, GL_FALSE, draw->view);
        glUniformMatrix4fv(m.proj, 1, GL_FALSE, draw->projection);
    }

    // Target rectangle. The design space scales to the surface. A game surface's row y is GL row y.
    const float sx = draw->ref_width > 0.0f ? (float)width / draw->ref_width : 1.0f;
    const float sy = draw->ref_height > 0.0f ? (float)height / draw->ref_height : 1.0f;
    if (draw->viewport.enabled)
        glViewport((GLint)std::lround(draw->viewport.x * sx), (GLint)std::lround(draw->viewport.y * sy),
                   (GLsizei)std::lround(draw->viewport.width * sx), (GLsizei)std::lround(draw->viewport.height * sy));
    else
        glViewport(0, 0, (GLsizei)width, (GLsizei)height);
    if (draw->scissor.enabled) {
        const GLint x0 = (GLint)std::floor((float)draw->scissor.x * sx);
        const GLint y0 = (GLint)std::floor((float)draw->scissor.y * sy);
        const GLint x1 = (GLint)std::ceil((float)(draw->scissor.x + (int32_t)draw->scissor.width) * sx);
        const GLint y1 = (GLint)std::ceil((float)(draw->scissor.y + (int32_t)draw->scissor.height) * sy);
        glEnable(GL_SCISSOR_TEST);
        glScissor(x0, y0, x1 - x0, y1 - y0);
    } else {
        glEnable(GL_SCISSOR_TEST);
        glScissor(0, 0, (GLsizei)width, (GLsizei)height);
    }

    // Pipeline state.
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    if (state.depth_test)
        glEnable(GL_DEPTH_TEST);
    else
        glDisable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(state.depth_write ? GL_TRUE : GL_FALSE);
    if (state.cull_mode == R_CULL_NONE) {
        glDisable(GL_CULL_FACE);
    } else {
        glEnable(GL_CULL_FACE);
        glCullFace(state.cull_mode == R_CULL_FRONT ? GL_FRONT : GL_BACK);
    }
    switch (state.blend_mode) {
    case R_BLEND_ALPHA:
        glEnable(GL_BLEND);
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        break;
    case R_BLEND_ADDITIVE:
        glEnable(GL_BLEND);
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE, GL_ONE, GL_ONE);
        break;
    case R_BLEND_PREMULTIPLIED:
        glEnable(GL_BLEND);
        glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        break;
    default:
        glDisable(GL_BLEND);
        break;
    }

    // Material.
    bool textured = false;
    if (texture) {
        const R_Material sampler = {R_TEXTURE_NONE, state.sampler.wrap_u, state.sampler.wrap_v, state.sampler.filter,
                                    R_ALPHA_OPAQUE, 0.0f};
        textured = bind_native_overlay_texture(f3d, *texture, sampler) != 0;
    }
    glUniform1i(m.tex, 0);
    glUniform1i(m.use_tex, textured ? 1 : 0);
    glUniform1i(m.combiner, (GLint)state.combiner_mode);
    glUniform1i(m.alpha_compare, state.alpha_compare == R_ALPHA_COMPARE_THRESHOLD ? 1 : 0);
    glUniform1f(m.alpha_cutoff, state.alpha_cutoff);
    glUniform1i(m.fog_mode, !draw->fog.enabled ? 0 : (draw->fog.mode == R_FOG_VERTEX_FACTOR ? 2 : 1));
    glUniform3f(m.fog_color, draw->fog.color[0], draw->fog.color[1], draw->fog.color[2]);
    glUniform2f(m.fog_range, draw->fog.near_plane, draw->fog.far_plane);

    // Lights: the frame's lights, the same snapshot and the same uniforms the interpreter's draws take.
    const bool lit = draw->lit && draw->normals && N64c::DynamicLightEffectiveEnabled();
    glUniform1i(m.dyn_enabled, lit ? 1 : 0);
    if (lit) {
        glUniform1i(m.dyn_count, N64c::DynamicLightCount(N64c::g_weapon_pass));
        if (N64c::g_dyn_light_count > 0) {
            glUniform4fv(m.dyn_pos_rad, N64c::g_dyn_light_count, N64c::g_dyn_pos_rad);
            glUniform4fv(m.dyn_col_int, N64c::g_dyn_light_count, N64c::g_dyn_col_int);
            if (m.dyn_params >= 0)
                glUniform4fv(m.dyn_params, N64c::g_dyn_light_count, N64c::g_dyn_params);
        }
        glUniform1i(m.dyn_caster_count, N64c::g_dyn_caster_count);
        if (N64c::g_dyn_caster_count > 0)
            glUniform4fv(m.dyn_casters, N64c::g_dyn_caster_count, N64c::g_dyn_casters);
        glUniform3fv(m.dyn_camera, 1, N64c::g_active_lights.camera_pos);
        glUniform1i(m.dyn_weapon, N64c::g_weapon_pass ? 1 : 0);
    }

    // Geometry.
    glBindBuffer(GL_ARRAY_BUFFER, m.vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(draw->vertex_count * sizeof(R_Vertex)), draw->vertices, GL_STREAM_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(R_Vertex), (const void*)offsetof(R_Vertex, position));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(R_Vertex), (const void*)offsetof(R_Vertex, color));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(R_Vertex), (const void*)offsetof(R_Vertex, uv));
    if (draw->normals) {
        glBindBuffer(GL_ARRAY_BUFFER, m.nbo);
        glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(draw->vertex_count * 3 * sizeof(float)), draw->normals,
                     GL_STREAM_DRAW);
        glEnableVertexAttribArray(3);
        glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
    } else {
        glDisableVertexAttribArray(3);
        glVertexAttrib3f(3, 0.0f, 0.0f, 0.0f);
    }
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m.ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(draw->index_count * sizeof(uint32_t)), draw->indices,
                 GL_STREAM_DRAW);
    glDrawElements(GL_TRIANGLES, (GLsizei)draw->index_count, GL_UNSIGNED_INT, nullptr);

    // Put the interpreter's state back.
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, (GLuint)prev_tex0);
    glActiveTexture((GLenum)prev_active_tex);
    glViewport(prev_vp[0], prev_vp[1], prev_vp[2], prev_vp[3]);
    glScissor(prev_sc[0], prev_sc[1], prev_sc[2], prev_sc[3]);
    if (prev_scissor) glEnable(GL_SCISSOR_TEST); else glDisable(GL_SCISSOR_TEST);
    if (prev_blend) glEnable(GL_BLEND); else glDisable(GL_BLEND);
    if (prev_depth) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
    if (prev_cull) glEnable(GL_CULL_FACE); else glDisable(GL_CULL_FACE);
    glCullFace((GLenum)prev_cull_mode);
    glFrontFace((GLenum)prev_front);
    glDepthFunc((GLenum)prev_depth_func);
    glDepthMask(prev_depth_mask);
    glBindVertexArray((GLuint)prev_vao);
    glBindBuffer(GL_ARRAY_BUFFER, (GLuint)prev_array_buf);
    glUseProgram((GLuint)prev_prog);
    glBlendFuncSeparate((GLenum)prev_blend_func[0], (GLenum)prev_blend_func[1], (GLenum)prev_blend_func[2],
                        (GLenum)prev_blend_func[3]);
    glColorMask(prev_mask[0], prev_mask[1], prev_mask[2], prev_mask[3]);
    n64c_native_render_draw_put(id);
}

// The marker handler of a native colour fill (n64c_dl_tags.h). The colour half comes first and waits, the rectangle
// half draws the fill into the active surface at the place the marker holds in the guest list. The fill is in the
// list itself, so a replay of the list draws it again. The interpreter has flushed its own draws and re-applies its
// viewport and scissor at its next draw.
struct NativeFillScratch {
    N64cNativeRenderScratch scratch{};
    ~NativeFillScratch() { n64c_native_render_scratch_release(&scratch); }
};

// The marker handler of a native textured rectangle (n64c_dl_tags.h). The four parts of a packet arrive in order. The
// last one draws the rectangle into the active surface at the place the marker holds in the guest list. The rectangle
// takes the picture as its reference space: widescreen placement of a texture draw is not covered yet, so the game
// writes this tag only where the picture is 4:3.
static void draw_native_texrect(uint64_t payload)
{
    static thread_local uint64_t parts[N64C_DL_TEXRECT_PARTS];
    static thread_local unsigned have = 0;
    const unsigned part = n64c_dl_texrect_marker_part(payload);
    if (part == 0)
        have = 0;
    parts[part] = n64c_dl_texrect_marker_payload(payload);
    have |= 1u << part;
    if (part != N64C_DL_TEXRECT_PARTS - 1 || have != (1u << N64C_DL_TEXRECT_PARTS) - 1)
        return;
    have = 0;
    N64cF3d* f3d = native_draw_f3d;
    if (!f3d || !f3d->interpreter->mFbActive)
        return;
    const N64cDlTexRect rect = n64c_dl_texrect_unpack(parts);
    N64cNativeSprite sprite{};
    sprite.texture = rect.texture;
    sprite.left = (float)rect.left / 4.0f;
    sprite.top = (float)rect.top / 4.0f;
    sprite.right = (float)rect.right / 4.0f;
    sprite.bottom = (float)rect.bottom / 4.0f;
    sprite.u0 = (float)rect.s / 32.0f;
    sprite.v0 = (float)rect.t / 32.0f;
    sprite.u1 = sprite.u0 + (float)rect.dsdx / 1024.0f * (sprite.right - sprite.left);
    sprite.v1 = sprite.v0 + (float)rect.dtdy / 1024.0f * (sprite.bottom - sprite.top);
    sprite.r = (uint8_t)(rect.rgba >> 24);
    sprite.g = (uint8_t)(rect.rgba >> 16);
    sprite.b = (uint8_t)(rect.rgba >> 8);
    sprite.a = (uint8_t)rect.rgba;
    sprite.linear = (rect.flags & N64C_DL_TEXRECT_FILTER_LINEAR) != 0;
    sprite.ref_width = N64C_NATIVE_REF_WIDTH;
    sprite.ref_height = N64C_NATIVE_REF_HEIGHT;
    const auto& active = *f3d->interpreter->mActiveFrameBuffer;
    const uint32_t width = active.second.applied_width, height = active.second.applied_height;
    if (!width || !height)
        return;
    static thread_local NativeFillScratch held;
    R_CommandList list{};
    R_RenderStats stats{};
    if (n64c_native_render_build_sprite_list(&sprite, width, height, &held.scratch, &list, &stats))
        draw_native_command_list(f3d, width, height, list, false);
    R_Free(&list);
    f3d->interpreter->mRdp->viewport_or_scissor_changed = true;
}

static void draw_native_fill(uint64_t payload)
{
    if (n64c_dl_marker_is_texrect(payload)) {
        draw_native_texrect(payload);
        return;
    }
    static thread_local struct {
        bool have = false;
        uint8_t r = 0, g = 0, b = 0, a = 0;
    } color;
    if ((payload & N64C_DL_DRAW_BITS) == N64C_DL_DRAW_BITS) {
        // A native mesh or quad draw held by id: draw it here.
        if (native_draw_f3d) {
            draw_native_mesh(native_draw_f3d, n64c_dl_draw_marker_id(payload));
            native_draw_f3d->interpreter->mRdp->viewport_or_scissor_changed = true;
        }
        return;
    }
    if (payload & N64C_DL_FILL_COLOR_BIT) {
        color = {true, (uint8_t)(payload >> 24), (uint8_t)(payload >> 16), (uint8_t)(payload >> 8), (uint8_t)payload};
        return;
    }
    N64cF3d* f3d = native_draw_f3d;
    if (!f3d || !color.have || !f3d->interpreter->mFbActive)
        return;
    color.have = false;
    // The fill's edges are in the coordinates of the colour image the guest is drawing (G_FILLRECT's own space): 320x240
    // on the usual screens and 480x360 on the high resolution boot screens. Laying them out against a fixed 320x240
    // drew a boot fade 1.5 times too large there, and took a fill of 320 by 240 for a whole picture fill.
    const int32_t left = (int32_t)(payload >> 30 & 0x3ff), top = (int32_t)(payload >> 20 & 0x3ff);
    const int32_t right = (int32_t)(payload >> 10 & 0x3ff), bottom = (int32_t)(payload & 0x3ff);
    const auto& active = *f3d->interpreter->mActiveFrameBuffer;
    const int32_t ref_w = N64c::NativeFillReference(active.second.orig_width, N64C_NATIVE_REF_WIDTH);
    const int32_t ref_h = N64c::NativeFillReference(active.second.orig_height, N64C_NATIVE_REF_HEIGHT);
    const uint32_t width = active.second.applied_width, height = active.second.applied_height;
    if (!width || !height)
        return;
    // The fill lands where the interpreter's own fill of that rectangle lands on this picture (native_place.h): the
    // widescreen frame, the HUD and panel shift, the zoom and the scissor. A draw that placement does not cover keeps
    // the active framebuffer's guest size as the reference space.
    float placed[4] = {};
    int32_t placed_scissor[4] = {};
    const bool is_placed =
        f3d->interpreter->N64cPlaceNative2D(left * 4, top * 4, right * 4, bottom * 4, placed, placed_scissor);
    N64cNativeOverlay fill{color.r,
                           color.g,
                           color.b,
                           color.a,
                           is_placed ? placed[0] : (float)left,
                           is_placed ? placed[1] : (float)top,
                           is_placed ? placed[2] : (float)right,
                           is_placed ? placed[3] : (float)bottom,
                           is_placed ? (int32_t)width : ref_w,
                           is_placed ? (int32_t)height : ref_h};
    // A fill that covers the whole picture also changes the menu cover's backdrop, as the guest's full screen fill does
    // (ApplyRdpFullFillFade): the same blend, in the same order.
    N64c::DrawContext* context = f3d->interpreter->mN64cDraw;
    if (context && active.first == context->cover_fb && left <= 0 && top <= 0 && right >= ref_w && bottom >= ref_h)
        context->cover_fade.ApplyBlend(fill.r / 255.0f, fill.g / 255.0f, fill.b / 255.0f, fill.a / 255.0f);
    static thread_local NativeFillScratch held;
    R_CommandList list{};
    R_RenderStats stats{};
    if (n64c_native_render_build_overlay_list(&fill, 1, width, height, &held.scratch, &list, &stats, nullptr)) {
        if (is_placed && list.pass_count > 0) {
            R_Scissor& clip = list.passes[0].scissor;
            clip.x = placed_scissor[0];
            clip.y = placed_scissor[1];
            clip.width = placed_scissor[2] > 0 ? (uint32_t)placed_scissor[2] : 0;
            clip.height = placed_scissor[3] > 0 ? (uint32_t)placed_scissor[3] : 0;
            clip.enabled = true;
        }
        draw_native_command_list(f3d, width, height, list, false);
    }
    R_Free(&list);
    f3d->interpreter->mRdp->viewport_or_scissor_changed = true;
}

static void compose_native_overlays(N64cF3d* f3d, uint32_t ww, uint32_t wh)
{
    if (!ww || !wh)
        return;
    // The queue serves one present. The hold gives the same overlays to every present of the game frame, so a retrace
    // that shows the frame again shows it under its fade too.
    std::vector<N64cNativeOverlay> taken;
    {
        N64cNativeOverlay* queued = nullptr;
        size_t count = 0;
        if (n64c_native_render_take_overlays(&queued, &count)) {
            taken.assign(queued, queued + count);
            std::free(queued);
        }
    }
    const auto& overlays = f3d->overlay_hold.Present(std::move(taken));
    if (overlays.empty())
        return;
    N64cNativeRenderScratch scratch{};
    R_CommandList list{};
    R_RenderStats stats{};
    size_t first = 0;
    while (first < overlays.size()) {
        size_t used = 0;
        if (n64c_native_render_build_overlay_list(overlays.data() + first, overlays.size() - first, ww, wh, &scratch,
                                                  &list, &stats, &used)) {
            n64c_native_render_record_stats(&stats);
            draw_native_command_list(f3d, ww, wh, list);
        }
        if (!used)
            break;
        first += used;
    }
    R_Free(&list);
    n64c_native_render_scratch_release(&scratch);
}

static std::vector<uint8_t> read_window_rgba(uint32_t w, uint32_t h, const char* label)
{
    std::vector<uint8_t> rgba((size_t)w * h * 4);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, (GLsizei)w, (GLsizei)h, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    gl_check(label);
    return rgba;
}

// The window's picture as a binary PPM (rows top to bottom), for the options screen's evidence.
static void write_window_shot(const char* path, uint32_t w, uint32_t h)
{
    const auto rgba = read_window_rgba(w, h, "window shot glReadPixels");
    FILE* f = fopen(path, "wb");
    if (!f)
        return;
    fprintf(f, "P6\n%u %u\n255\n", w, h);
    for (uint32_t y = h; y-- > 0;)
        for (uint32_t x = 0; x < w; x++)
            fwrite(&rgba[((size_t)y * w + x) * 4], 1, 3, f);
    fclose(f);
}
// N64C_FPS_TRACE: one hash per tile of the window picture just drawn (N64C_TRACE_TILES_X by N64C_TRACE_TILES_Y tiles),
// so the trace shows which parts of the screen changed between two presented pictures.
static void hash_window_tiles(N64cF3d* f3d, uint32_t w, uint32_t h)
{
    std::vector<uint8_t> rgba((size_t)w * h * 4);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, (GLsizei)w, (GLsizei)h, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    for (uint32_t ty = 0; ty < N64C_TRACE_TILES_Y; ty++)
        for (uint32_t tx = 0; tx < N64C_TRACE_TILES_X; tx++) {
            uint64_t hash = 1469598103934665603ull;
            for (uint32_t y = h * ty / N64C_TRACE_TILES_Y; y < h * (ty + 1) / N64C_TRACE_TILES_Y; y++)
                for (uint32_t x = w * tx / N64C_TRACE_TILES_X; x < w * (tx + 1) / N64C_TRACE_TILES_X; x++) {
                    const uint8_t* p = &rgba[((size_t)y * w + x) * 4];
                    hash = (hash ^ (p[0] | p[1] << 8 | p[2] << 16)) * 1099511628211ull;
                }
            f3d->tile_hashes[ty * N64C_TRACE_TILES_X + tx] = hash;
        }
}
extern "C" void n64c_f3d_tile_hashes(const N64cF3d* f3d, uint64_t* out)
{
    for (unsigned i = 0; i < N64C_TRACE_TILES_X * N64C_TRACE_TILES_Y; i++)
        out[i] = f3d->tile_hashes[i];
}
extern "C" void n64c_f3d_vi_scanout(N64cF3d* f3d, N64cF3dScanout scanout) { f3d->scanout = scanout; }
static_assert(N64C_OPCODE_SLOTS == N64c::kOpcodeSlots, "the slots of the C header and the interpreter agree");
static_assert(N64C_FLUSH_CAUSES == N64c::FlushCauses, "the flush causes of the C header and the interpreter agree");

extern "C" void n64c_f3d_flush_causes(uint64_t counts[N64C_FLUSH_CAUSES], uint64_t all[N64C_FLUSH_CAUSES])
{
    for (unsigned cause = 0; cause < N64c::FlushCauses; ++cause) {
        counts[cause] = N64c::g_flush_cause_count[cause];
        all[cause] = N64c::g_flush_cause_all[cause];
    }
}

extern "C" void n64c_f3d_texture_switches(uint64_t out[8])
{
    for (unsigned k = 0; k < 6; ++k)
        out[k] = N64c::g_texture_switch[k];
    out[6] = N64c::g_rock_skips;
    out[7] = N64c::g_rock_redos;
}

extern "C" void n64c_f3d_opcode_times(uint64_t ns[N64C_OPCODE_SLOTS], uint64_t calls[N64C_OPCODE_SLOTS],
                                      uint64_t flushes[N64C_OPCODE_SLOTS], uint64_t flush_tris[N64C_OPCODE_SLOTS])
{
    for (unsigned slot = 0; slot < N64c::kOpcodeSlots; ++slot) {
        ns[slot] = N64c::g_opcode_ns[slot];
        calls[slot] = N64c::g_opcode_calls[slot];
        flushes[slot] = N64c::g_opcode_flushes[slot];
        flush_tris[slot] = N64c::g_opcode_flush_tris[slot];
    }
}

extern "C" void n64c_f3d_aspect_ratio(N64cF3d* f3d, int mode)
{
    if (!f3d)
        return;
    if (mode < N64C_ASPECT_AUTO || mode > N64C_ASPECT_MAX)
        mode = N64C_ASPECT_AUTO;
    if (f3d->aspect_ratio != mode) {
        // The kept rock copy was taken under the old shape: it is not reused, and no held-back rock stands in for it.
        f3d->cover_last_key = 0;
        f3d->cover_last_rock_hash = 0;
        f3d->menu_cover.InvalidateCache();
        // Every image of the swapchain is cleared whole, so none shows a sliver of the old shape.
        f3d->aspect_swap_clears = N64c::kAspectSwapClearPresents;
    }
    f3d->aspect_ratio = mode;
    f3d->widescreen = mode != N64C_ASPECT_4_3;
    if (f3d->window)
        f3d->window->SetAspectRatio(mode);
    n64c_native_render_set_widescreen(f3d->widescreen);
    if (f3d->interpreter)
        update_drawable(f3d);
}

extern "C" void n64c_f3d_widescreen(N64cF3d* f3d, int on)
{
    n64c_f3d_aspect_ratio(f3d, on ? N64C_ASPECT_AUTO : N64C_ASPECT_4_3);
}

// A view span is the display list the game writes for one HUD element or one view border rectangle (n64c_hud.h). One
// span is open at a time: the game opens it, writes the element, closes it. Opening a second span or closing none is a
// named stop, never skipped.
static thread_local struct {
    uintptr_t root, begin, begin_marker, end_marker;
    bool open;
} view_span;

[[noreturn]] static void view_span_stop(const char* what)
{
    std::fprintf(stderr, "boot-hud: %s\n", what);
    std::abort();
}

static void view_span_begin(uintptr_t begin_marker, uintptr_t end_marker, const void* root, const void* cursor)
{
    if (view_span.open)
        view_span_stop("a view span opened inside another view span");
    view_span = {(uintptr_t)root, (uintptr_t)cursor, begin_marker, end_marker, true};
}

static void view_span_end(const void* cursor)
{
    if (!view_span.open)
        view_span_stop("a view span closed with none open");
    view_span.open = false;
    const uintptr_t root = view_span.root, begin = view_span.begin, end = (uintptr_t)cursor;
    // No root list: nothing drawn into a task's list. No commands: the element drew nothing.
    if (!root || end == begin)
        return;
    if (begin < root || end < begin || (begin - root) % 8 || (end - begin) % 8)
        view_span_stop("a view span does not lie on whole commands of its list");
    const auto* start = (const uint8_t*)begin;
    HudSection section = { begin - root, std::vector<uint8_t>(start, (const uint8_t*)end) };
    section.begin_marker = view_span.begin_marker;
    section.end_marker = view_span.end_marker;
    std::lock_guard<std::mutex> lock(hud_sections_mutex);
    auto& sections = hud_sections[root];
    if (!sections.empty() && section.begin < sections.back().begin + sections.back().source.size())
        sections.clear();
    sections.push_back(std::move(section));
}

// A HUD element of the one whole-screen view moves into the screen's pillars; an element of a split screen view (more
// than one view) moves to the edges of its own panel, by the panel's pillar (N64c::WidePanel). A view border is always
// recorded.
extern "C" void n64c_f3d_hud_begin(int anchor, const void* root, const void* cursor, int viewport_count)
{
    const bool split = viewport_count > 1;
    const uintptr_t marker = anchor == N64C_HUD_LEFT ? (split ? N64c::kHudPanelLeftBegin : N64c::kHudLeftBegin)
                             : anchor == N64C_HUD_RIGHT ? (split ? N64c::kHudPanelRightBegin : N64c::kHudRightBegin)
                             : 0;
    if (!marker)
        view_span_stop("a HUD span declared an anchor that is neither left nor right");
    view_span_begin(marker, N64c::kHudEnd, root, cursor);
}

// A split screen panel's begin and end are points in the list (no commands of their own), recorded in order with the
// view spans they hold. One view (viewport_count one or less) has no panel. A panel opened inside another, or closed
// with none open, is a named stop.
static thread_local bool panel_open;
static thread_local bool panel_skipped; // the open panel was not declared: a pause page's window view (n64c_f3d_panel_begin_player)

static void panel_point(const void* root, const void* cursor, HudSection::Panel kind, N64c::WidePanel span, int player)
{
    const uintptr_t base = (uintptr_t)root, at = (uintptr_t)cursor;
    if (!base)
        return;
    if (at < base || (at - base) % 8)
        view_span_stop("a split screen panel does not lie on a whole command of its list");
    HudSection section = { at - base, {} };
    section.panel = kind;
    section.panel_span = span;
    section.panel_player = player;
    section.begin_marker = section.end_marker =
        kind == HudSection::Panel::End ? N64c::kPanelEnd : N64c::kPanelBeginBase;
    std::lock_guard<std::mutex> lock(hud_sections_mutex);
    auto& sections = hud_sections[base];
    if (!sections.empty() && section.begin < sections.back().begin + sections.back().source.size())
        sections.clear();
    sections.push_back(std::move(section));
}

extern "C" void n64c_f3d_panel_begin_player(const void* root, const void* cursor, int viewport_count, int player,
                                            float left, float right)
{
    if (viewport_count <= 1)
        return;
    // A pause page draws one world picture, into its door window. A panel is a split screen view's own share of the
    // target: the window's span, taken as one, moves its picture about 390 px left of the window, into the pillar.
    const auto menu = n64c_menu_presentation();
    const N64cScreen* page = n64c_screen_find(menu.owner);
    if (menu.context == N64C_MENU_PAUSE && page && page->pause == N64C_PAUSE_PAGE) {
        panel_skipped = true;
        return;
    }
    if (panel_open)
        view_span_stop("a split screen panel opened inside another panel");
    panel_open = true;
    panel_point(root, cursor, HudSection::Panel::Begin, {left, right, true}, player);
}

extern "C" void n64c_f3d_panel_begin(const void* root, const void* cursor, int viewport_count, float left, float right)
{
    n64c_f3d_panel_begin_player(root, cursor, viewport_count, -1, left, right);
}

extern "C" void n64c_f3d_panel_end(const void* root, const void* cursor, int viewport_count)
{
    if (viewport_count <= 1 && !panel_open)
        return;
    if (panel_skipped) {
        panel_skipped = false;
        return;
    }
    if (!panel_open)
        view_span_stop("a split screen panel closed with none open");
    panel_open = false;
    panel_point(root, cursor, HudSection::Panel::End, {}, -1);
}

extern "C" void n64c_f3d_hud_end(const void* cursor) { view_span_end(cursor); }

extern "C" void n64c_f3d_border_begin(int side, const void* root, const void* cursor)
{
    const uintptr_t marker = side == N64C_HUD_LEFT ? N64c::kBorderLeftBegin
                             : side == N64C_HUD_RIGHT ? N64c::kBorderRightBegin
                             : side == N64C_HUD_TOP ? N64c::kBorderTopBegin
                             : side == N64C_HUD_BOTTOM ? N64c::kBorderBottomBegin : 0;
    if (!marker)
        view_span_stop("a view border span declared an unknown side");
    view_span_begin(marker, N64c::kBorderEnd, root, cursor);
}

extern "C" void n64c_f3d_border_end(const void* cursor) { view_span_end(cursor); }

// A menu section is the span of display list the game's menu code writes between begin and end (n64c_hud.h). The walker
// colours only the draws inside such spans. A frame holds one menu span at a time, so a new begin on a root drops the
// spans it had.
static thread_local struct {
    uintptr_t root, begin, next, page;
    bool open;
    std::vector<MenuSpan> items;
    N64c::MenuFrameEdges frame_edges;
    std::vector<PakSpan> pak_spans;
    int cursor_x, cursor_y;
    std::vector<N64c::MenuArtTag> art;
} menu_build;

static void menu_span(uintptr_t end, uintptr_t widget, unsigned part)
{
    if (menu_build.page && end > menu_build.next && (end - menu_build.begin) % 8 == 0) {
        menu_build.items.push_back({menu_build.next - menu_build.begin, end - menu_build.begin,
                                    {menu_build.page, widget, part, 0}});
    }
    menu_build.next = end;
}

extern "C" void n64c_f3d_menu_page(const void* page, const void* cursor)
{
    if (!menu_build.open) return;
    menu_span((uintptr_t)cursor, menu_build.page, UINT32_MAX);
    menu_build.page = (uintptr_t)page;
}

extern "C" void n64c_f3d_menu_item(const void* first, const void* last, const void* widget, unsigned part,
                                   unsigned pak_part)
{
    if (!menu_build.open || (uintptr_t)first < menu_build.next || (uintptr_t)last <= (uintptr_t)first) return;
    menu_span((uintptr_t)first, menu_build.page, UINT32_MAX);
    const unsigned base_part = pak_part & ~N64C_PAK_PART_BIASED_FLAG;
    if (base_part != N64C_PAK_NONE && base_part < N64C_PAK_COUNT && ((uintptr_t)last - menu_build.begin) % 8 == 0)
        menu_build.pak_spans.push_back({(size_t)((uintptr_t)first - menu_build.begin),
                                        (size_t)((uintptr_t)last - menu_build.begin), (uint8_t)pak_part});
    menu_span((uintptr_t)last, (uintptr_t)widget, part);
}

extern "C" void n64c_f3d_menu_art(const void* first, const void* last, int image, int top, int bottom, int left,
                                  int right, int alpha)
{
    const N64c::MenuArt kind = image == N64C_MENU_ART_ROCK_IMAGE ? N64c::MenuArt::Rock : N64c::MenuArt::Inset;
    if (!menu_build.open || (image != N64C_MENU_ART_ROCK_IMAGE && image != N64C_MENU_ART_INSET_IMAGE) ||
        (uintptr_t)first < menu_build.begin || (uintptr_t)last <= (uintptr_t)first ||
        ((uintptr_t)first - menu_build.begin) % 8 || ((uintptr_t)last - menu_build.begin) % 8 || top < 0 || bottom <= top ||
        left < 0 || right <= left)
        return;
    const float clamped = std::clamp((float)alpha / 255.0f, 0.0f, 1.0f);
    menu_build.art.push_back({(size_t)((uintptr_t)first - menu_build.begin),
                              (size_t)((uintptr_t)last - menu_build.begin), kind, (unsigned)top, (unsigned)bottom,
                              (unsigned)left, (unsigned)right, clamped});
}

extern "C" void n64c_f3d_menu_cursor(int x, int y)
{
    if (!menu_build.open || menu_build.cursor_x >= 0)
        return;
    menu_build.cursor_x = x;
    menu_build.cursor_y = y;
}

extern "C" void n64c_f3d_menu_frame_edge(int right_side, int native_x, int alpha)
{
    if (!menu_build.open)
        return;
    const float clamped = std::clamp((float)alpha / 255.0f, 0.0f, 1.0f);
    menu_build.frame_edges.Note(right_side != 0, native_x, menu_build.next - menu_build.root, clamped);
}

extern "C" void n64c_f3d_menu_section(const void* root, const void* cursor, int begin)
{
    const uintptr_t list = (uintptr_t)root, at = (uintptr_t)cursor;
    if (begin) {
        // Every frame records its section, Enhanced Menus on or off: the rock tags (n64c_f3d_menu_art) cover a Rock
        // page in every mode. Only an Enhanced frame reads the section's other parts.
        menu_build = {list, at, at, 0, list && at >= list, {}, {}, {}, -1, -1, {}};
        return;
    }
    if (!menu_build.open || menu_build.root != list)
        return;
    menu_build.open = false;
    const uintptr_t first = menu_build.begin;
    if (at <= first || at < menu_build.next || (first - list) % 8 || (at - first) % 8)
        return;
    menu_span(at, menu_build.page, UINT32_MAX);
    HudSection section = {first - list, std::vector<uint8_t>((const uint8_t*)first, (const uint8_t*)at),
                          std::move(menu_build.items), menu_build.frame_edges,
                          std::move(menu_build.pak_spans), menu_build.cursor_x, menu_build.cursor_y};
    section.art = std::move(menu_build.art);
    std::lock_guard<std::mutex> lock(hud_sections_mutex);
    auto& sections = menu_sections[list];
    if (!sections.empty() && section.begin < sections.back().begin + sections.back().source.size())
        sections.clear();
    sections.push_back(std::move(section));
}

// Zoom the rock the cartridge has just drawn over the whole surface (f3d_menu_cover.h).
static void draw_menu_cover(const MenuCoverDraw& draw)
{
    auto* f3d = draw.renderer;
    const auto& [id, surface] = *f3d->interpreter->mActiveFrameBuffer;
    const uint32_t width = surface.applied_width, height = surface.applied_height;
    if (!width || !height)
        return; // a rock held back stays redo: nothing covered it
    N64c::F3dPassScope cover_timed(&g_pass_timer, N64c::F3dPass::Cover);
    const auto view = g_surface_views.find(id);
    const float k = view != g_surface_views.end() ? view->second.aspect_scale : 1.0f;
    // The surface is presented to the window with its own stretch (1920x1110 to 1920x1080, 1440x1110 to 1440x1080),
    // so the zoom covers the presented destination aspect, as the Title's CoverSource does, not the surface's.
    uint32_t window_width = 0, window_height = 0;
    f3d->window->GetOutputDimensions(&window_width, &window_height);
    const auto fit = N64c::FitAspectRect(window_width, window_height, f3d->aspect_ratio);
    const auto target = N64c::MenuCoverTarget(f3d->widescreen, fit.width, fit.height, width, height, draw.enhanced);
    N64c::MenuCoverBehind behind{{}, false, draw.solid};
    if (draw.context) {
        behind.noted = draw.context->panel_3d;
        behind.whole_view = draw.context->whole_view_3d;
    }
    const auto pass = N64c::PlanMenuCover(draw.rock, width, height, k, target, behind);
    if (!pass)
        return;
    if (draw.context) {
        draw.context->cover_fb = id;
        draw.context->cover_fade.Reset();
        if (draw.title_backdrop)
            draw.context->cover_fade.mul = draw.rock.alpha;
    }
    uint64_t cache_key = 0;
    const bool cacheable = draw.rock_dl_hash != 0 && (draw.rock.alpha >= 1.0f || draw.title_backdrop);
    if (cacheable) {
        uint64_t h = draw.rock_dl_hash;
        // The content of every texture this task drew before the cover: the rock's own pictures. Textures drawn after
        // it (a preview model the game reloads into recycled memory every tick on Random) never reach the rock.
        h = fnv1a_value(f3d->interpreter->mN64cTexUseRecord, h);
        const int filter = (int)f3d->renderer->GetTextureFilter();
        h = fnv1a_value(filter, h);
        const unsigned adv = f3d->advanced_video.load(std::memory_order_relaxed);
        h = fnv1a_value(adv, h);
        h = fnv1a_value(width, h);
        h = fnv1a_value(height, h);
        h = fnv1a_value(k, h);
        // The shape the rock was covered for: a copy kept across an aspect swap never stands in for the new shape.
        const int cover_shape = f3d->window->AspectRatio();
        h = fnv1a_value(cover_shape, h);
        h = fnv1a_value(pass.area.x, h);
        h = fnv1a_value(pass.area.y, h);
        h = fnv1a_value(pass.area.width, h);
        h = fnv1a_value(pass.area.height, h);
        h = fnv1a_value(draw.rock.top, h);
        h = fnv1a_value(draw.rock.bottom, h);
        h = fnv1a_value(draw.rock.inset, h);
        h = fnv1a_value(draw.rock.plugged, h);
        h = fnv1a_value(draw.rock.console_pane, h);
        h = fnv1a_value(draw.solid, h);
        h = fnv1a_value(draw.enhanced, h);
        h = fnv1a_value(draw.title_backdrop, h);
        const auto& rdp = *f3d->interpreter->mRdp;
        h = fnv1a_value(rdp.prim_color, h);
        h = fnv1a_value(rdp.env_color, h);
        h = fnv1a_value(rdp.fill_color, h);
        cache_key = h ? h : 1;
    }
    const auto gl = f3d->renderer->GetTrackedGlState();
    N64c::F3dMenuCoverState state;
    state.draw_fbo = gl.draw_fbo;
    state.read_fbo = gl.draw_fbo;
    state.program = gl.program;
    state.vao = gl.vao;
    state.tex0 = gl.tex0;
    state.sampler0 = 0;
    state.active_unit = gl.active_unit;
    for (int i = 0; i < 4; ++i) {
        state.viewport[i] = gl.viewport[i];
        state.scissor[i] = gl.scissor[i];
    }
    state.blend = gl.blend;
    state.depth = gl.depth;
    state.cull = false;
    state.scissor_enabled = gl.scissor_enabled;
    state.samples = gl.samples;
    if (N64c::g_rock_suppress || N64c::g_rock_redo) {
        // The rock was held back. The kept copy stands in for it only when it matches this key exactly.
        if (!cacheable || draw.title_backdrop || !f3d->menu_cover.WouldHit(pass, cache_key))
            return; // g_rock_redo stays set: the rock plays again
        N64c::g_rock_redo = false;
    }
    f3d->menu_cover.Draw(pass, draw.title_backdrop, cache_key, &state);
    if (cacheable && !draw.title_backdrop) {
        f3d->cover_last_rock_hash = draw.rock_dl_hash;
        f3d->cover_last_key = f3d->menu_cover.CachedKey();
    }
}

// The side assets (shim/assets/menu_frame), decoded once and kept as textures. A bar is drawn as a plain
// rock backdrop outside the 4:3 frame, then the frame, then its asset: the rock's darkening and the console's shadow,
// the cut corners, the grip, the dark line and the glint, all in one straight alpha picture.
static GLuint menu_side_texture(N64cF3d* f3d, N64c::MenuFrameAsset asset)
{
    struct Bytes {
        const unsigned char* data;
        size_t size;
    };
    static const Bytes bytes[] = {{menu_side_left, sizeof menu_side_left},
                                  {menu_side_right_wide, sizeof menu_side_right_wide},
                                  {menu_side_right_narrow, sizeof menu_side_right_narrow}};
    const size_t index = (size_t)asset;
    if (f3d->menu_side_texture[index])
        return f3d->menu_side_texture[index];
    int w = 0, h = 0, channels = 0;
    unsigned char* pixels = stbi_load_from_memory(bytes[index].data, (int)bytes[index].size, &w, &h, &channels, 4);
    if (!pixels || w != (int)N64c::kFrameAssetWidth || h != (int)N64c::kFrameAssetHeight) {
        std::fprintf(stderr, "boot-gl: menu side asset %zu is not %ux%u\n", index, N64c::kFrameAssetWidth,
                     N64c::kFrameAssetHeight);
        stbi_image_free(pixels);
        return 0;
    }
    const GLuint prior_tex = f3d->renderer->GetTrackedGlState().tex0;
    glGenTextures(1, &f3d->menu_side_texture[index]);
    glBindTexture(GL_TEXTURE_2D, f3d->menu_side_texture[index]);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, prior_tex);
    stbi_image_free(pixels);
    return f3d->menu_side_texture[index];
}

static bool prepare_menu_sides(N64cF3d* f3d)
{
    if (f3d->menu_side_program)
        return true;
#ifdef USE_OPENGLES
    const char* version = "#version 300 es\nprecision highp float;\nprecision highp int;\n";
#else
    const char* version = "#version 330 core\n";
#endif
    const char* vertex = R"(
        void main() {
            gl_Position = vec4(gl_VertexID == 1 ? 3.0 : -1.0,
                               gl_VertexID == 2 ? 3.0 : -1.0, 0.0, 1.0);
        }
    )";
    // rect = (x, y, w, h) of the asset on the target, y from the bottom. fill = (x, w) of the columns beyond it that
    // take the plain darkening. Both in pixels.
    const char* fragment = R"(
        uniform sampler2D side;
        uniform vec4 rect;
        uniform vec2 fill;
        uniform float fill_alpha;
        uniform float side_alpha;
        out vec4 color_out;
        void main() {
            if (gl_FragCoord.x >= fill.x && gl_FragCoord.x < fill.x + fill.y) {
                color_out = vec4(0.0, 0.0, 0.0, fill_alpha * side_alpha);
                return;
            }
            vec2 uv = (gl_FragCoord.xy - rect.xy) / rect.zw;
            if (uv.x < 0.0 || uv.x >= 1.0 || uv.y < 0.0 || uv.y >= 1.0)
                discard;
            vec4 tex = texture(side, vec2(uv.x, 1.0 - uv.y));
            color_out = vec4(tex.rgb, tex.a * side_alpha);
        }
    )";
    const GLuint program = N64c::BuildGlProgram("menu side", version, vertex, fragment);
    if (!program)
        return false;
    f3d->menu_side_program = program;
    glGenVertexArrays(1, &f3d->menu_side_vao);
    f3d->menu_side_rect = glGetUniformLocation(program, "rect");
    f3d->menu_side_fill = glGetUniformLocation(program, "fill");
    f3d->menu_side_fill_alpha = glGetUniformLocation(program, "fill_alpha");
    f3d->menu_side_alpha = glGetUniformLocation(program, "side_alpha");
    return true;
}

// Composite the side assets over each reported metallic bar of a widescreen menu, after the menu is drawn.
static void draw_menu_frame_sides(const MenuCoverDraw& draw)
{
    auto* f3d = draw.renderer;
    const auto& [id, surface] = *f3d->interpreter->mActiveFrameBuffer;
    const uint32_t width = surface.applied_width, height = surface.applied_height;
    if (!width || !height)
        return;
    const auto view = g_surface_views.find(id);
    const float k = view != g_surface_views.end() ? view->second.aspect_scale : 1.0f;
    const auto sides = N64c::MenuFrameSidesFor(draw.frame_edges, width, height, k, draw.owner);
    if (!sides || !prepare_menu_sides(f3d))
        return;

    const auto gl = f3d->renderer->GetTrackedGlState();
    glActiveTexture(GL_TEXTURE0);
    if (gl.depth) glDisable(GL_DEPTH_TEST);
    if (!gl.scissor_enabled) glEnable(GL_SCISSOR_TEST);
    if (!gl.blend) glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glBindSampler(0, 0);
    glViewport(0, 0, width, height);
    glUseProgram(f3d->menu_side_program);
    glUniform1f(f3d->menu_side_fill_alpha, N64c::kFrameFillAlpha);
    glBindVertexArray(f3d->menu_side_vao);
    for (const auto* side : {&sides.left, &sides.right}) {
        if (!*side)
            continue;
        const GLuint asset = menu_side_texture(f3d, side->asset);
        if (!asset)
            continue;
        glBindTexture(GL_TEXTURE_2D, asset);
        glUniform4f(f3d->menu_side_rect, (float)side->x, 0.0f, (float)side->w, (float)height);
        glUniform2f(f3d->menu_side_fill, (float)side->fill_x, (float)side->fill_w);
        glUniform1f(f3d->menu_side_alpha, side->alpha);
        const int x0 = std::min((int)side->fill_x, std::max(side->x, 0));
        const int x1 = std::min((int)width, std::max(side->x + side->w, (int)(side->fill_x + side->fill_w)));
        glScissor(x0, 0, std::max(x1 - x0, 0), height);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }

    glBindVertexArray(gl.vao);
    glUseProgram(gl.program);
    glViewport(gl.viewport[0], gl.viewport[1], gl.viewport[2], gl.viewport[3]);
    glScissor(gl.scissor[0], gl.scissor[1], gl.scissor[2], gl.scissor[3]);
    glBindTexture(GL_TEXTURE_2D, gl.tex0);
    glActiveTexture(gl.active_unit);
    if (!gl.scissor_enabled) glDisable(GL_SCISSOR_TEST);
    if (!gl.blend) glDisable(GL_BLEND);
    if (gl.depth) glEnable(GL_DEPTH_TEST);
}

// Quake 3 style refresh: clear the whole drawable colour buffer with scissor test and colour mask undone, so
// no stale scissor or viewport from the game's last draw leaves part of the window unpainted. State is restored
// from Fast3D's tracked GL state without synchronous glGet* readbacks.
static void clear_whole_window(N64cF3d* f3d, uint32_t ww, uint32_t wh)
{
    const auto box = N64c::FullWindowClear(ww, wh);
    const auto gl = f3d->renderer->GetTrackedGlState();
    glViewport((GLint)box.x, (GLint)box.y, (GLsizei)box.width, (GLsizei)box.height);
    if (gl.scissor_enabled)
        glDisable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glScissor(gl.scissor[0], gl.scissor[1], gl.scissor[2], gl.scissor[3]);
    if (gl.scissor_enabled)
        glEnable(GL_SCISSOR_TEST);
    glViewport(gl.viewport[0], gl.viewport[1], gl.viewport[2], gl.viewport[3]);
}

static int present_picture(N64cF3d* f3d, const std::map<uint32_t, int>& surfaces, uint32_t phys, const char* text,
                           bool events);

static int present(N64cF3d* f3d, const std::map<uint32_t, int>& surfaces, uint32_t phys, const char* text, bool events)
{
    const auto start = std::chrono::steady_clock::now();
    const int shown = present_picture(f3d, surfaces, phys, text, events);
    cost_add(StagePresent, ms_since(start));
    return shown;
}

static int present_picture(N64cF3d* f3d, const std::map<uint32_t, int>& surfaces, uint32_t phys, const char* text,
                           bool events)
{
    if (events) {
        f3d->window->HandleEvents();
        if (!f3d->window->IsPaused())
            update_drawable(f3d);
    }
    if (f3d->window->IsPaused())
        return f3d->window->IsRunning() ? 1 : 0;
    auto context = f3d->window->TryUseContext();
    if (!context)
        return f3d->window->IsRunning() ? 1 : 0;
    N64c::F3dPassSpan present_pass(&g_pass_timer, N64c::F3dPass::Present);
    uint32_t ww = 0, wh = 0;
    f3d->window->GetOutputDimensions(&ww, &wh);
    if (!ww || !wh)
        return f3d->window->IsRunning() ? 1 : 0;
    f3d->renderer->UpdateFramebufferParameters(0, ww, wh, 1, false, true, true, true);
    f3d->renderer->StartDrawToFramebuffer(0, 1);
    bool window_cleared = false;
    auto ensure_clear = [&]() {
        if (window_cleared) return;
        window_cleared = true;
        clear_whole_window(f3d, ww, wh);
    };
    // Every present clears the window whole on every platform (N64c::kPresentClearsWindow): the back image of a double
    // or triple buffered swapchain comes back holding an older picture, not the last one, so no pixel the picture does
    // not write may be left to it. A swap of the aspect mode runs its count of presents down the same way.
    if (f3d->aspect_swap_clears > 0)
        --f3d->aspect_swap_clears;
    if (N64c::kPresentClearsWindow)
        ensure_clear();
    n64c_menu_pointer_view(N64C_POINTER_GAME, {}, ww, wh, N64C_RASTER_PICTURE);
    n64c_menu_pointer_view(N64C_POINTER_OPTIONS, {}, ww, wh, N64C_RASTER_PICTURE);
    const auto it = phys ? surfaces.find(phys) : surfaces.end();
    uint32_t render_width = 0, render_height = 0;
    bool presented_surface = false;
    if (it != surfaces.end()) {
        const auto info = f3d->interpreter->mFrameBuffers.find(it->second);
        g_presented_surfaces.insert(it->second);
        if (info != f3d->interpreter->mFrameBuffers.end() && ww && wh) {
            const auto& fb = info->second;
            uint32_t sx = 0, sy = 0, sw = fb.applied_width, sh = fb.applied_height;
            const auto latched = g_surface_views.find(it->second);
            // The surface is shown under the aspect mode it was drawn under (PresentAspectMode), the live mode only
            // for a surface no draw has latched: a live swap never pairs an old picture with the new shape.
            const int shape_mode = N64c::PresentAspectMode(
                latched != g_surface_views.end() ? latched->second.aspect_mode : -1, f3d->aspect_ratio);
            const bool fill = shape_mode != N64C_ASPECT_4_3;
            const auto presentation = latched != g_surface_views.end() && latched->second.has_presentation
                ? latched->second.presentation : n64c_menu_presentation();
            const bool rock_page = latched != g_surface_views.end() && latched->second.rock_page;
            const bool frontend = N64c::MenuFrontendPage(presentation.context, rock_page);
            const auto fit = N64c::FitAspectRect(ww, wh, shape_mode);
            auto dest = fit;
            {
                // One line per change of the picture's shape: the backend, the drawable, the game surface, the render
                // scale and the aspect ratio (on Android this reaches logcat, android_game.c).
                static uint64_t reported_shape = 0;
                const uint64_t shape = ((uint64_t)ww << 48) ^ ((uint64_t)wh << 32) ^ ((uint64_t)fb.applied_width << 16) ^
                                       (uint64_t)fb.applied_height ^ ((uint64_t)f3d->window->RenderScale() << 40) ^
                                       ((uint64_t)(unsigned)shape_mode << 59);
                if (shape != reported_shape) {
                    reported_shape = shape;
                    const char* backend = n64c_f3d_last_renderer();
                    std::fprintf(stderr,
                                 "boot-present: renderer=%s drawable=%ux%u surface=%ux%u render_scale=%d aspect=%d "
                                 "fill=%d k=%.4f dest=%u,%u %ux%u\n",
                                 backend && backend[0] ? backend : "unknown", ww, wh, fb.applied_width, fb.applied_height,
                                 f3d->window->RenderScale(), shape_mode, fill ? 1 : 0,
                                 N64c::WideScaleX(fit.width, fit.height), dest.x, dest.y, dest.width, dest.height);
                }
            }
            if (!fill && latched != g_surface_views.end() && latched->second.aspect_scale > 1.01f) {
                const auto centered = N64c::WideFrameSpan(0.0f, (float)fb.applied_width, (float)fb.applied_width,
                                                          latched->second.aspect_scale);
                const auto cx = (uint32_t)std::clamp(std::lround(centered.x), 0L, (long)fb.applied_width);
                const auto cend = (uint32_t)std::clamp(std::lround(centered.x + centered.w), (long)cx,
                                                       (long)fb.applied_width);
                sx = cx;
                sw = std::max(1u, cend - cx);
            }
            const auto& scanout = f3d->scanout;
            uint32_t left = 0, right = N64C_VI_TICKS, top = 0, bottom = dest.height;
            if (sw && dest.width) {
                const auto axis = n64c_f3d_vi_fit_horizontal(scanout.horizontal, fb.orig_width);
                if (axis.step) {
                    left = axis.left;
                    right = axis.right;
                    const uint32_t denominator = fb.orig_width * N64C_VI_X_ONE;
                    const uint32_t first = ScaleExtent(sw, axis.source, denominator);
                    const uint32_t samples = (axis.right - axis.left) * axis.step;
                    const uint32_t end = ScaleExtent(sw, axis.source + samples, denominator);
                    const uint32_t crop = std::min(first, sw - 1);
                    sx += crop;
                    sw = std::max(1u, std::min(end, sw) - crop);
                }
            }
            const bool matched_source = !scanout.source_width || scanout.source_width == fb.orig_width;
            if (scanout.total && sh && dest.height && matched_source) {
                // The source starts at its top. The destination starts at the GL bottom.
                if (scanout.source_top)
                    sy = std::min(sh - 1, ScaleExtent(sh, scanout.source_top, fb.orig_height));
                sh = std::min(sh - sy, source_rows(sh, fb.orig_height, scanout.rows));
                scanout_bounds(scanout, dest.height, top, bottom);
            }
            if (fill && !frontend && scanout.source_width && matched_source)
                N64c::ExcludeViewportOutline(fb.applied_height, fb.orig_height, sy, sh);
            // Widescreen play expands only the active source. Readback keeps the VI intact.
            if (!fill)
                N64c::FitViPresentation(dest, left, right, N64C_VI_TICKS, top, bottom);
            bool compose_title = false;
            N64c::MenuArea title_art{};
            if (frontend) {
                const auto view = g_surface_views.find(it->second);
                const float k = view == g_surface_views.end() ? 1.0f : view->second.aspect_scale;
                const float width = (float)fb.applied_width;
                const auto menu = N64c::WideFrameSpan(0.0f, width, width, k);
                const auto& config = N64c::MenuConfig(presentation.context, presentation.owner);
                const auto frame = N64c::FrameMenuInRect(fit, fb.applied_width, fb.applied_height, menu,
                                                         presentation.enhanced &&
                                                             (fill || config.registered));
                sx = frame.source.x;
                sy = frame.source.y;
                sw = frame.source.width;
                sh = frame.source.height;
                dest = frame.destination;
                if (N64c::CropOriginalPage(config)) {
                    const bool cover = N64c::FillOriginalPage(config, presentation.enhanced,
                                                              presentation.remastered_look, fill);
                    N64c::MenuBackdrop wallpaper;
                    wallpaper.top = N64c::kMenuWallpaperTop;
                    wallpaper.bottom = N64c::kMenuWallpaperBottom;
                    const auto art = N64c::MenuRockArea(wallpaper, fb.applied_width, fb.applied_height, k);
                    if (cover) {
                        // The Title composes the clean rock the cover copied from these art rows with the logo and
                        // the prompt lifted out of its splash (F3dTitleCompose). The menu pointer maps through the
                        // rock's cover zoom on every covered page.
                        compose_title = rock_page && f3d->menu_cover.Texture();
                        title_art = art;
                        dest = fit;
                        const auto covered = N64c::CoverSource({art.x, art.y, art.width, art.height}, dest.width,
                                                               dest.height, N64c::kMenuWallpaperBias);
                        sx = covered.x;
                        sy = covered.y;
                        sw = covered.width;
                        sh = covered.height;
                    } else {
                        sx = art.x;
                        sy = art.y;
                        sw = art.width;
                        sh = art.height;
                    }
                }
            }
            const auto [dx, dy, dw, dh] = dest;
            // Menus occupy the renderer's 2D frame even when the world extends into the pillars.
            const auto view = g_surface_views.find(it->second);
            const float k = view == g_surface_views.end() ? 1.0f : view->second.aspect_scale;
            render_width = view == g_surface_views.end() ? fb.applied_width : view->second.world_width;
            render_height = view == g_surface_views.end() ? fb.applied_height : view->second.world_height;
            const auto menu = N64c::WideFrameSpan(0.0f, (float)fb.applied_width, (float)fb.applied_width, k);
            const float ky = k > 0.0f && k < 1.0f ? 1.0f / k : 1.0f;
            const auto vmenu = N64c::WideFrameSpan(0.0f, (float)fb.applied_height, (float)fb.applied_height, ky);
            N64cMenuRect pointer{};
            if (sw && sh) {
                const auto span = N64c::PresentSpan(menu, sx, sw, dest);
                const bool vertical_map = fill || frontend || ky > 1.0f;
                const float scale = vertical_map ? (float)dh / sh : 1.0f;
                const float menu_y = (float)(wh - dy - dh) + (vertical_map ? (vmenu.x - sy) * scale : 0.0f);
                const float menu_height = vertical_map ? vmenu.w * scale : (float)dh;
                pointer = {span.x, menu_y, span.w, menu_height};
                // A zoomed menu section shows the game's widgets larger than the game placed them.
                n64c_menu_pointer_zoom(view == g_surface_views.end() ? 1.0f : view->second.menu_zoom);
                const float pak_extend =
                    (view != g_surface_views.end() && view->second.pak_wide) ? N64c::PakExtend(k) : 0.0f;
                n64c_menu_pointer_pak_extend(pak_extend);
                n64c_menu_pointer_view(N64C_POINTER_GAME, pointer, ww, wh,
                                       frontend ? N64C_RASTER_FRONTEND : N64C_RASTER_PICTURE);
            }
            const bool vi = scanout.source_width && matched_source;
            // RGB5551 VI dither restoration applies only to surfaces that received 5-bit dithered
            // native raster pixels; native 24-bit RGB8 Fast3D surfaces are already full precision.
            const bool native_dither = latched != g_surface_views.end() && latched->second.native_dither;
            const bool restore = vi && (scanout.control & 0x10003u) == 0x10002u && native_dither;
            // The window was cleared before this picture (above): a swapchain image holds nothing defined.
            const auto copy_start = std::chrono::steady_clock::now();
            const float brightness_gamma = N64c::BrightnessGamma(f3d->brightness.load(std::memory_order_relaxed));
            bool copied = false;
            bool opaque_scanout = false;
            if (compose_title && dw && dh) {
                const N64c::TitleComposeSource source{
                    (GLuint)(uintptr_t)f3d->target_sync->GetFramebufferTextureId(it->second), fb.applied_width,
                    fb.applied_height, title_art, f3d->menu_cover.Texture()};
                const auto cover_fade =
                    view != g_surface_views.end() ? view->second.cover_fade : N64c::CoverFade{};
                copied = f3d->title_compose.Draw(source, dw, dh, brightness_gamma, cover_fade, (int32_t)dx, (int32_t)dy);
                opaque_scanout = copied;
            }
            if (!copied && vi && dw && dh && (restore || N64c::NeedsAreaAverage(sw, sh, dw, dh))) {
                const auto texture = (GLuint)(uintptr_t)f3d->target_sync->GetFramebufferTextureId(it->second);
                const auto gl = f3d->renderer->GetTrackedGlState();
                const bool scissor = gl.scissor_enabled;
                N64c::F3dBlitGlState blit_state{gl.program, gl.vao, gl.active_unit, gl.tex0, 0,
                                                {gl.viewport[0], gl.viewport[1], gl.viewport[2], gl.viewport[3]},
                                                gl.blend, gl.depth, false};
                const N64c::F3dBlitGlState* tracked_blit = &blit_state;
                if (scissor)
                    glDisable(GL_SCISSOR_TEST);
                copied = f3d->scanout_area.Draw(texture, {(GLint)sx, (GLint)sy, (GLint)sw, (GLint)sh},
                                                {(GLint)dx, (GLint)dy, (GLint)dw, (GLint)dh}, true,
                                                restore,
                                                std::max(1u, ScaleExtent(fb.applied_width, 1, fb.orig_width)),
                                                std::max(1u, ScaleExtent(fb.applied_height, 1, fb.orig_height)),
                                                nullptr, brightness_gamma, tracked_blit);
                opaque_scanout = copied;
                if (scissor)
                    glEnable(GL_SCISSOR_TEST);
            }
            if (!copied && dw && dh && (brightness_gamma != 1.0f || f3d->window->SealsWindowAlpha())) {
                const auto texture = (GLuint)(uintptr_t)f3d->target_sync->GetFramebufferTextureId(it->second);
                const auto gl = f3d->renderer->GetTrackedGlState();
                const bool scissor = gl.scissor_enabled;
                N64c::F3dBlitGlState blit_state{gl.program, gl.vao, gl.active_unit, gl.tex0, 0,
                                                {gl.viewport[0], gl.viewport[1], gl.viewport[2], gl.viewport[3]},
                                                gl.blend, gl.depth, false};
                if (scissor)
                    glDisable(GL_SCISSOR_TEST);
                copied = f3d->brightness_blit.Draw(texture, fb.applied_width, fb.applied_height,
                                                   {(GLint)sx, (GLint)sy, (GLint)sw, (GLint)sh},
                                                   {(GLint)dx, (GLint)dy, (GLint)dw, (GLint)dh}, true,
                                                   vi && N64c::InterpolatesVi(sw, sh, dw, dh), brightness_gamma,
                                                   &blit_state);
                opaque_scanout = copied;
                if (scissor)
                    glEnable(GL_SCISSOR_TEST);
            }
            if (!copied && dw && dh) {
                f3d->renderer->CopyFramebuffer(0, it->second, (int)sx, (int)sy, (int)(sx + sw), (int)(sy + sh),
                                              (int)dx, (int)dy, (int)(dx + dw), (int)(dy + dh)
                                              , vi && N64c::InterpolatesVi(sw, sh, dw, dh)
                                              );
                copied = true;
            }
            presented_surface = copied;
            cost_add(StageCopy, ms_since(copy_start));
            if (presented_surface)
                f3d->window->SetPresentedAlphaOpaque(opaque_scanout && !text && f3d->overlay.empty());
        }
    }
    if (!presented_surface) {
        ensure_clear();
        f3d->window->SetPresentedAlphaOpaque(!text && f3d->overlay.empty());
    }
    n64c_menu_render_size(render_width, render_height);
    compose_native_overlays(f3d, ww, wh);
    if (text) {
        f3d->renderer->StartDrawToFramebuffer(0, 1); // CopyFramebuffer may leave its source bound
        status_text(ww, wh, text);
    } else if (!f3d->overlay.empty()) {
        f3d->renderer->StartDrawToFramebuffer(0, 1);
        status_text(ww, wh, f3d->overlay.c_str(), f3d->overlay_selected, f3d->overlay_scale, f3d->overlay_selected >= 0);
    }
    if (f3d->trace_cursor)
        hash_window_tiles(f3d, ww, wh);
    if (f3d->window_capture_armed) {
        f3d->window_capture_armed = false;
        f3d->window_capture_valid = false;
        f3d->window_capture_rgba.clear();
        f3d->window_capture_phys = phys;
        f3d->window_capture_w = ww;
        f3d->window_capture_h = wh;
        if (presented_surface) {
            const auto raw = read_window_rgba(ww, wh, "window capture glReadPixels");
            f3d->window_capture_rgba.resize((size_t)ww * wh);
            for (uint32_t y = 0; y < wh; y++) {
                const uint8_t* row = &raw[(size_t)(wh - 1 - y) * ww * 4];
                uint32_t* dst = &f3d->window_capture_rgba[(size_t)y * ww];
                for (uint32_t x = 0; x < ww; x++) {
                    const uint8_t* p = row + (size_t)x * 4;
                    dst[x] = (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
                }
            }
            f3d->window_capture_valid = true;
        }
    }
    if (!f3d->window_shot.empty()) {
        std::fprintf(stderr, "boot-render-scale: capture %s world=%ux%u output=%ux%u\n",
                     f3d->window_shot.c_str(), render_width, render_height, ww, wh);
        write_window_shot(f3d->window_shot.c_str(), ww, wh), f3d->window_shot.clear();
    }
    present_pass.End();
    const auto swap_start = std::chrono::steady_clock::now();
    f3d->window->SwapBuffersBegin();
    cost_add(StageSwap, ms_since(swap_start));
    gl_check_hot(f3d, "present SwapBuffers");
    if (f3d->gl_check_frames < 4) ++f3d->gl_check_frames;
    return f3d->window->IsRunning() ? 1 : 0;
}
extern "C" int n64c_f3d_present(N64cF3d* f3d, uint32_t phys)
{
    FpMasked fp_masked;
    __atomic_add_fetch(&g_presents, 1, __ATOMIC_RELAXED);
    if (auto* picture = f3d->replays.Find(phys); picture && !picture->surface_rendered)
        (void)materialize_replay(f3d, *picture);
    if (f3d->trace_cursor) {
        const auto found = f3d->surface_cursors.find(phys);
        f3d->shown_cursor = found == f3d->surface_cursors.end() ? std::array<int, 2>{{-1, -1}} : found->second;
    }
    const int shown = present(f3d, f3d->surfaces, phys, nullptr, false);
    f3d->menu_cover.EndFrame();
    return shown;
}
// Interpolated pictures share the VI loop's pre-step event pump.
extern "C" int n64c_f3d_interp_present(N64cF3d* f3d)
{
    FpMasked fp_masked;
    __atomic_add_fetch(&g_presents, 1, __ATOMIC_RELAXED);
    f3d->shown_cursor = f3d->cursor;
    const auto& map = f3d->interp_uses_game_surface ? f3d->surfaces : f3d->sub_surfaces;
    const uint32_t key = f3d->interp_uses_game_surface ? f3d->sub_surface : f3d->sub_surface_key;
    const int shown = present(f3d, map, key, nullptr, false);
    f3d->menu_cover.EndFrame();
    return shown;
}
extern "C" void n64c_f3d_context_bind(N64cF3d* f3d, int bind)
{
    if (f3d && f3d->window)
        f3d->window->BindContext(bind != 0);
}
extern "C" void n64c_f3d_shown_cursor(const N64cF3d* f3d, int* x, int* y)
{
    *x = f3d->shown_cursor[0];
    *y = f3d->shown_cursor[1];
}
extern "C" int n64c_f3d_events(N64cF3d* f3d)
{
    FpMasked fp_masked;
    f3d->window->HandleEvents();
    if (!f3d->window->IsPaused())
        update_drawable(f3d);
    return f3d->window->IsRunning() ? 1 : 0;
}
extern "C" int n64c_f3d_present_text(N64cF3d* f3d, uint32_t phys, const char* text)
{
    FpMasked fp_masked;
    if (auto* picture = f3d->replays.Find(phys); picture && !picture->surface_rendered)
        (void)materialize_replay(f3d, *picture);
    return present(f3d, f3d->surfaces, phys, text ? text : "", true);
}
extern "C" void n64c_f3d_overlay(N64cF3d* f3d, const char* text, int selected_line, int max_scale)
{
    f3d->overlay = text ? text : "";
    f3d->overlay_selected = selected_line;
    f3d->overlay_scale = max_scale < 1 ? 1 : max_scale > 4 ? 4 : max_scale;
}
extern "C" void n64c_f3d_window_shot(N64cF3d* f3d, const char* path) { f3d->window_shot = path ? path : ""; }
extern "C" int n64c_f3d_window_shot_pending(const N64cF3d* f3d) { return !f3d->window_shot.empty(); }
extern "C" void n64c_f3d_window_capture_arm(N64cF3d* f3d)
{
    f3d->window_capture_armed = true;
    f3d->window_capture_valid = false;
    f3d->window_capture_rgba.clear();
    f3d->window_capture_phys = 0;
    f3d->window_capture_w = f3d->window_capture_h = 0;
}
extern "C" int n64c_f3d_window_capture_read(N64cF3d* f3d, uint32_t phys, uint32_t* rgba, uint32_t w, uint32_t h)
{
    const bool ok = f3d && rgba && f3d->window_capture_valid && f3d->window_capture_phys == phys &&
                    f3d->window_capture_w == w && f3d->window_capture_h == h &&
                    f3d->window_capture_rgba.size() == (size_t)w * h;
    if (ok)
        std::memcpy(rgba, f3d->window_capture_rgba.data(), (size_t)w * h * sizeof(uint32_t));
    if (f3d) {
        f3d->window_capture_armed = false;
        f3d->window_capture_valid = false;
        f3d->window_capture_rgba.clear();
        f3d->window_capture_phys = 0;
        f3d->window_capture_w = f3d->window_capture_h = 0;
    }
    return ok ? 1 : 0;
}
static int report(bool ok, const std::string& reason, char* error, size_t capacity)
{
    if (!ok && error && capacity)
        std::snprintf(error, capacity, "%s", reason.c_str());
    return ok;
}
extern "C" int n64c_f3d_window_mode(N64cF3d* f3d, int mode, uint32_t width, uint32_t height, char* error, size_t capacity)
{
    FpMasked fp_masked;
    auto context = f3d->window->TryUseContext();
    if (!context)
        return report(false, "the display surface is paused", error, capacity);
    std::string reason;
    const bool ok = f3d->window->SetMode(mode, width, height, reason);
    update_drawable(f3d);
    return report(ok, reason, error, capacity);
}
static_assert(static_cast<int>(N64C_RENDERER_OPENGL) == static_cast<int>(F3D_RENDERER_OPENGL) &&
                  static_cast<int>(N64C_RENDERER_VULKAN) == static_cast<int>(F3D_RENDERER_VULKAN) &&
                  static_cast<int>(N64C_RENDERER_SOFTWARE) == static_cast<int>(F3D_RENDERER_SOFTWARE),
              "the options screen lists the renderers in the registry's order");
extern "C" int n64c_f3d_monitor(N64cF3d* f3d, int index, char* error, size_t capacity)
{
    FpMasked fp_masked;
    auto context = f3d->window->TryUseContext();
    if (!context)
        return report(false, "the display surface is paused", error, capacity);
    std::string reason;
    const bool ok = f3d->window->SetMonitor(index, reason);
    update_drawable(f3d);
    return report(ok, reason, error, capacity);
}
extern "C" void n64c_f3d_topology(const N64cF3d* f3d, N64cOutputTopology* topology)
{
    *topology = N64cOutputTopology{};
    const F3dDisplayList& displays = f3d->window->Displays();
    topology->monitors = std::min(displays.count, (int)N64C_TOPOLOGY_MAX);
    topology->primary_monitor = std::max(0, f3d_display_primary(&displays));
    for (int i = 0; i < topology->monitors; ++i)
        // The row numbers the monitors itself: the name alone is kept here.
        std::snprintf(topology->monitor[i], sizeof topology->monitor[i], "%s", displays.display[i].name);
#ifdef __ANDROID__
    topology->monitor_select = 0;
#else
    topology->monitor_select = 1;
#endif
    const F3dRegistry& registry = f3d->window->Registry();
    for (int backend = F3D_RENDERER_OPENGL; backend < F3D_RENDERER_COUNT; ++backend)
        if (registry.backend[backend].available)
            topology->renderers |= 1u << backend; // N64C_RENDERER_* is F3dRenderer's order
    for (int i = 0; i < registry.adapters && topology->adapters < N64C_TOPOLOGY_MAX; ++i)
        std::snprintf(topology->adapter[topology->adapters++], N64C_TOPOLOGY_NAME, "%s", registry.adapter[i].name);
}
extern "C" int n64c_f3d_render_scale(N64cF3d* f3d, int percent, char* error, size_t capacity)
{
    std::string reason;
    return report(f3d->window->SetRenderScale(percent, reason), reason, error, capacity);
}
extern "C" int n64c_f3d_display(N64cF3d* f3d, int mode, uint32_t width, uint32_t height, int percent, int* effective_scale,
                                char* error, size_t capacity)
{
    FpMasked fp_masked;
    auto context = f3d->window->TryUseContext();
    if (!context)
        return report(false, "the display surface is paused", error, capacity);
    std::string reason;
    const bool ok = f3d->window->SetDisplay(mode, width, height, percent, reason);
    update_drawable(f3d);
    if (ok && effective_scale)
        *effective_scale = f3d->window->EffectiveRenderScale();
    return report(ok, reason, error, capacity);
}
extern "C" void n64c_f3d_sizes(const N64cF3d* f3d, uint32_t* window_w, uint32_t* window_h, uint32_t* render_w,
                               uint32_t* render_h)
{
    int32_t x, y;
    f3d->window->GetOutputDimensions(window_w, window_h);
    f3d->window->GetDimensions(render_w, render_h, &x, &y);
    n64c_world_scale_size(f3d->window->RenderScale(), *render_w, *render_h, render_w, render_h);
}
extern "C" void n64c_f3d_max_dimensions(const N64cF3d* f3d, uint32_t* max_w, uint32_t* max_h)
{
    if (max_w) *max_w = f3d ? f3d->max_surface_w : 0u;
    if (max_h) *max_h = f3d ? f3d->max_surface_h : 0u;
}
extern "C" int n64c_f3d_vsync(N64cF3d* f3d, int mode)
{
    auto context = f3d->window->TryUseContext();
    if (!context)
        return 0;
    return f3d->window->SetVsync(mode != 0, mode == 2);
}
// Adaptive swap offered by the driver, as Init read it back once.
extern "C" int n64c_f3d_vrr_available(const N64cF3d* f3d) { return f3d->window->AdaptiveAvailable() ? 1 : 0; }
extern "C" int n64c_f3d_vsync_available(const N64cF3d* f3d) { return f3d->window->VsyncAvailable() ? 1 : 0; }
extern "C" void n64c_f3d_quit(N64cF3d* f3d) { f3d->window->Close(); }
extern "C" void n64c_f3d_set_lifecycle_hook(N64cF3d* f3d, N64cF3dLifecycleHook hook, void* user)
{
    if (f3d && f3d->window)
        f3d->window->SetLifecycleHook(hook, user);
}
extern "C" int n64c_f3d_paused(const N64cF3d* f3d)
{
    return (f3d && f3d->window && f3d->window->IsPaused()) ? 1 : 0;
}
extern "C" uint64_t n64c_f3d_lifecycle_epoch(const N64cF3d* f3d)
{
    return (f3d && f3d->window) ? f3d->window->LifecycleEpoch() : 0;
}
char n64c_f3d_recorded_renderer[256];
extern "C" const char* n64c_f3d_renderer(const N64cF3d* f3d) { return f3d->gl_renderer.c_str(); }
extern "C" const char* n64c_f3d_last_renderer(void) { return n64c_f3d_recorded_renderer; }
extern "C" int n64c_f3d_is_software(const N64cF3d* f3d)
{
    if (!f3d) return 0;
    if (f3d->config.software) return 1;
    if (f3d->window && f3d->window->Selection().renderer == F3D_RENDERER_SOFTWARE) return 1;
    return f3d_renderer_is_software(f3d->gl_renderer.c_str()) ? 1 : 0;
}
extern "C" int n64c_f3d_last_deferred(const N64cF3d* f3d)
{
    return f3d && f3d->last_live_deferred ? 1 : 0;
}

extern "C" void n64c_f3d_close(N64cF3d* f3d)
{
    FpMasked fp_masked;
    if (!f3d)
        return;
    auto context = f3d->window->TryUseContext();
    n64c_dl_arena_free(&f3d->arena);
    if (context) {
        f3d->world_target.Destroy();
        f3d->menu_cover.Destroy();
        f3d->cover_last_rock_hash = 0;
        f3d->cover_last_key = 0;
        if (f3d->menu_side_vao)
            glDeleteVertexArrays(1, &f3d->menu_side_vao);
        f3d->scanout_area.Destroy();
        f3d->brightness_blit.Destroy();
        f3d->title_compose.Destroy();
        if (f3d->native_mesh.program) {
            glDeleteBuffers(1, &f3d->native_mesh.ebo);
            glDeleteBuffers(1, &f3d->native_mesh.nbo);
            glDeleteBuffers(1, &f3d->native_mesh.vbo);
            glDeleteVertexArrays(1, &f3d->native_mesh.vao);
            glDeleteProgram(f3d->native_mesh.program);
        }
        if (!f3d->native_overlay_program && !f3d->native_overlay_textures.empty()) {
            for (const auto& [ptr, tex] : f3d->native_overlay_textures)
                if (tex.id)
                    glDeleteTextures(1, &tex.id);
            f3d->native_overlay_textures.clear();
        }
        if (f3d->native_overlay_program) {
            for (const auto& [ptr, tex] : f3d->native_overlay_textures) {
                if (tex.id)
                    glDeleteTextures(1, &tex.id);
            }
            f3d->native_overlay_textures.clear();
            glDeleteBuffers(1, &f3d->native_overlay_ebo);
            glDeleteBuffers(1, &f3d->native_overlay_vbo);
            glDeleteVertexArrays(1, &f3d->native_overlay_vao);
            glDeleteProgram(f3d->native_overlay_program);
        }
        if (f3d->native_raster_texture) glDeleteTextures(1, &f3d->native_raster_texture);
        f3d->interpreter->Destroy();
    }
    f3d->interpreter.reset();
    delete f3d->target_sync;
    delete f3d->renderer;
    context.Retire();
    delete f3d->window;
    delete f3d;
}
