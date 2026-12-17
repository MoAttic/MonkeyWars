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
#if RAGE_NATIVE_SETTINGS
#include "ui/n64c_menu.h"
#include <atomic>
#endif
#include "f3d_window.h"
#include "f3d_target_sync.h"
#include "f3d_surface.h"
#include "f3d_scanout_blit.h"
#include "f3d_scoped_setting.h"
#include "f3d_group.h"
#include "f3d_tmem.h"
#if RAGE_NATIVE_SETTINGS
#include "f3d_native_raster.h"
#endif
#include "f3d_widescreen.h"
#include "f3d_menu_font.h"
#include "f3d_dynamic_lights.h"
#if RAGE_NATIVE_SETTINGS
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
#endif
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
#if RAGE_NATIVE_SETTINGS
#include "f3d_brightness.h"
#include "f3d_brightness_blit.h"
#include "f3d_title_compose.h"
#include "f3d_menu_cover.h"
#endif
#include "render/native_render.h"
#include <array>
#include <chrono>
#include <cstdio>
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
#if RAGE_NATIVE_SETTINGS
#include "f3d_world_target.h"
static thread_local N64c::F3dTargetSync* world_target_sync = nullptr;
#endif

namespace Fast {
void GfxSetInstance(std::shared_ptr<Interpreter> gfx);
}

// Frame-rate unlock (see n64c_f3d.h): what a graphics task asked for, kept so the same lists can be drawn again at a
// moment between two game frames. A group is the tasks of one retrace.
struct MtxRec {
    const int32_t* addr; // the matrix in game memory: Fast3D finds a replacement by this pointer
    MtxF value;
    uint8_t params;
    bool weapon = false; // loaded between the held weapon's begin and end markers
    uint32_t object = 0; // the list the matrix draws, which names the object it places (N64c::NoteObjectList)
};
struct TaskRec {
    uint32_t dl, other_mode_h, scissor_lry; // the list and the RDP state its translation started from
    uint32_t zimg_phys;
    int zimg_known;
    bool writes_inherited_color;
    uint32_t commands, lists;
    size_t mtx_begin, mtx_end;
#if RAGE_NATIVE_SETTINGS
    uint32_t inherited_surface = 0;
#endif
};
#if RAGE_NATIVE_SETTINGS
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
    uintptr_t camera = 0;
    uintptr_t projection = 0;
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
    std::vector<N64c::MenuArtTag> art{}; // the tagged rock and inset draws, first and end in bytes from the section's start
    bool cut = false; // the game cut this camera since its last world range
};
using HudSections = std::vector<HudSection>;
#endif
struct Group : N64c::F3dGroup<MtxRec, TaskRec> {
#if RAGE_NATIVE_SETTINGS
    N64cMenuPresentation menu_presentation{};
    uintptr_t camera = 0;
    bool cut = false;
    MtxF projection{};
#endif
};
#if RAGE_NATIVE_SETTINGS
struct ReplayPicture {
    uint64_t serial = 0;
    uint64_t texture_epoch = 0;
    uint32_t surface = 0;
    uintptr_t guest_base = 0;
    bool has_snapshot = false;
    TaskRec task{};
    std::vector<uint8_t> snapshot;
    HudSections hud, world, menu, full_wide, menu_font;
    N64cMenuPresentation menu_presentation{};
    Fast::RDP rdp;
    Fast::RSP rsp;
    MtxF previous_projection{}, projection{};
    bool blend_projection = false;
    // A menu picture whose 3D parts (the head, the character and level previews) move between two game frames: every
    // matrix of the task, before and after, in the order the list loads them.
    std::vector<MtxRec> previous_mtx, current_mtx;
    bool blend_matrices = false;
    // The held weapon's matrices of the two game frames, blended with the projection (see N64c::WeaponMatrices).
    std::vector<MtxRec> previous_weapon, current_weapon;
    bool blend_weapon = false;
    // False while a moving unlocked tick deferred its full-res live render into f3d->surfaces until needed.
    bool surface_rendered = true;
};
#endif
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
#if RAGE_NATIVE_SETTINGS
    std::atomic<unsigned> advanced_video{0}; // texture mode in the low byte, MSAA samples above it
    std::atomic<int> brightness{N64c::kBrightnessDefault};
    unsigned tested_msaa = 0, supported_msaa = 0;
#endif
    bool unlock = false, in_sub = false, have_cur = false, interp = false;
    bool interp_uses_game_surface = false;
    unsigned gl_check_frames = 0;
#if RAGE_NATIVE_SETTINGS
    bool drew_native_raster = false;
    bool snapshot_possible = false;
    bool has_snapshot_textures = false;
    bool pending_deferred = false;
    bool last_live_deferred = false;
    bool needs_live_warm = false;
    bool in_materialize = false;
    uint64_t texture_epoch = 0;
    std::vector<uint64_t> snap_pages;
    size_t snap_page_count = 0;
    struct SubCache {
        uint64_t serial = 0;
        const uint8_t* snapshot_ptr = nullptr;
        uint32_t drawable_w = 0, drawable_h = 0;
        int render_scale = 0;
        unsigned advanced_video = 0;
        bool widescreen = false, hud_corners = false;
        const uintptr_t* root = nullptr;
        N64cDlStats stats = {};
        uint32_t sub_surface = 0;
        N64c::WidePanelTable panels{};
        N64c::MenuBackdrop rock{};
        N64c::MenuFrameEdges frame_edges{};
        uint64_t rock_dl_hash = 0;
        float menu_zoom = 1.0f;
        bool extend_frame = false;
        bool title_backdrop = false;
        bool world_candidate = false;
        bool world_ineligible = false;
        int world_id = -1;
        uint32_t world_color = 0;
        std::set<uint32_t> world_textures;
        std::array<int, 2> cursor{{-1, -1}};
        const int32_t* replay_projection = nullptr;
        std::vector<const int32_t*> seen;
        std::vector<uint8_t> weapon;
    } sub_cache;
#endif
#if !RAGE_NATIVE_SETTINGS
    uint64_t group_serial = 0; // counts the groups the 1:1 edition can draw again (n64c_f3d_interp_select)
#endif
    std::vector<uint8_t> snapshot;              // game memory as the latest task saw it: the interpolated draws read this
    N64cGfxMem snapshot_mem = {};               // (the game goes on and rewrites its lists and data within the same retrace)
#if RAGE_NATIVE_SETTINGS
    HudSections snapshot_hud, snapshot_world, snapshot_menu, snapshot_full_wide, snapshot_menu_font;
    uintptr_t snapshot_guest_base = 0;
    // The guest display ring has three color images (COMMON/DISPLAY.H).
    N64c::F3dReplayRing<ReplayPicture, 3> replays;
    ReplayPicture* active_replay = nullptr;
    uint64_t replay_serial = 0;
    bool trace_cursor = false;
    std::array<uint64_t, N64C_TRACE_TILES_X * N64C_TRACE_TILES_Y> tile_hashes{};
    std::array<int, 2> cursor{}, shown_cursor{{-1, -1}};
    std::map<uint32_t, std::array<int, 2>> surface_cursors;
    const int32_t* replay_projection = nullptr;
    const int32_t* capture_projection = nullptr;
    uintptr_t capture_camera = 0;
    bool capture_cut = false; // the game cut the camera of this task's world range (n64c_f3d_camera_cut)
    bool frame_menu = false, last_menu = false; // the group being built / the last group drew a menu section
    // The rock cover fill (draw_menu_cover): the rock copied out of the surface, then zoomed back over all of it.
    N64c::F3dMenuCover menu_cover;
    // The console's side assets (draw_menu_frame_sides): the program and one texture per asset.
    GLuint menu_side_program = 0, menu_side_vao = 0, menu_side_texture[3] = {};
    GLint menu_side_rect = -1, menu_side_fill = -1, menu_side_fill_alpha = -1, menu_side_alpha = -1;
    N64cMenuPresentation traced_menu{};
    N64c::F3dWorldTarget world_target;
    std::set<uint32_t> world_textures;
    uint32_t world_color = 0;
    int world_id = -1;
    bool world_candidate = false, world_ineligible = false;
#endif
    // Fast3D's RDP and RSP state keeps colours, tiles and modes from one list to the next, and a game's list may rely
    struct NativeOverlayTex {
        GLuint id = 0;
        uint32_t width = 0, height = 0;
    };
    GLuint native_overlay_program = 0, native_overlay_vao = 0, native_overlay_vbo = 0, native_overlay_ebo = 0;
    GLint native_overlay_use_tex = -1, native_overlay_tex_loc = -1, native_overlay_alpha_cutoff = -1;
    std::unordered_map<const uint8_t*, NativeOverlayTex> native_overlay_textures;
    // on what the frame before left. An interpolated draw starts from the state its real task started from and puts
    // back the state that task ended in, so the next real task starts exactly as it would without any extra draw.
#if RAGE_NATIVE_SETTINGS
    Fast::RDP rdp_start;
    Fast::RSP rsp_start;
#else
    Fast::RDP rdp_start, rdp_end;
    Fast::RSP rsp_start, rsp_end;
#endif
    std::vector<const int32_t*> sub_seen;
    std::vector<uint8_t> sub_weapon;            // per sub_seen matrix: loaded inside the held weapon's markers
    int walk_weapon = 0;                        // the list walker's weapon marker state
    size_t weapon_blended = 0;                  // matrices the last interpolated draw blended for the held weapon
    Group pending, cur, prev;
    std::vector<MtxRec>* capture = nullptr;
    N64cDlArena sub_arena = {};                 // the interpolated draws translate with their own arena and
    std::map<uint32_t, int> sub_surfaces;       // their own framebuffers: the game's colour images stay exactly as it drew them
    uint32_t sub_surface = 0;
    bool widescreen = true;
    N64cF3dScanout scanout = {};
    N64c::F3dAreaBlit scanout_area;
#if RAGE_NATIVE_SETTINGS
    N64c::F3dBrightnessBlit brightness_blit;
    N64c::F3dTitleCompose title_compose;
    GLuint native_raster_texture = 0;
#endif
    std::string overlay;                        // the options screen's text, drawn over every presented picture
    int overlay_selected = -1, overlay_scale = 3;
    std::string window_shot;                    // a file the next presented window picture (overlay included) is written to
    bool window_capture_armed = false;          // retain the next presented window picture for readback
    bool window_capture_valid = false;          // true when the retained picture presented a rendered surface
    uint32_t window_capture_phys = 0;
    uint32_t window_capture_w = 0, window_capture_h = 0;
    std::vector<uint32_t> window_capture_rgba;  // top row first, RGBA8 (red in the low byte)
    uint64_t texture_task_serial = 0;           // monotonic live-task counter for once-per-task texture hash checks
};
// The game surfaces presented since the cartridge last drew into them: the next draw into one starts a new frame there,
// and its pillars (outside the centred 4:3 frame) are cleared to black so they hold only that frame's hor+ extension.
// A surface new or resized since it was last bound holds undefined pixels there, so it is cleared too.
static std::set<int> g_presented_surfaces;
struct SurfaceView {
    uint32_t width = 0, height = 0;
    float aspect_scale = 1.0f;
    uint32_t world_width = 0, world_height = 0;
    // The menu presentation the last draw into this surface ran under: present shows the surface under that, not under
    // whatever the game's screen owner is by the time the picture reaches the window.
#if RAGE_NATIVE_SETTINGS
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
#endif
};
static std::map<int, SurfaceView> g_surface_views;
// The surfaces the running task has bound, latched with its presentation when the task finishes drawing.
#if RAGE_NATIVE_SETTINGS
static std::set<int> g_drawn_surfaces;
static thread_local Fast::GfxRenderingAPIOGL* g_wide_renderer = nullptr;
#endif
static void wide_surface_begun(int fb, uint32_t width, uint32_t height, float k)
{
    const bool presented = g_presented_surfaces.erase(fb) > 0;
    auto& view = g_surface_views[fb];
    const bool resized = view.width != width || view.height != height;
    view.aspect_scale = k;
    if (!presented && !resized)
        return;
#if RAGE_NATIVE_SETTINGS
    const auto presentation = view.presentation;
    const bool has_presentation = view.has_presentation;
    const float zoom = view.menu_zoom;
    const bool rock_page = view.rock_page;
    const auto cover_fade = view.cover_fade;
#endif
    view = {width, height, k, width, height};
#if RAGE_NATIVE_SETTINGS
    view.presentation = presentation;
    view.has_presentation = has_presentation;
    view.menu_zoom = zoom;
    view.rock_page = rock_page;
    view.cover_fade = cover_fade;
#endif
#if RAGE_NATIVE_SETTINGS
    // The scratch target was cleared as it was bound. This callback otherwise
    // uses drawable coordinates directly against the GL framebuffer.
    if (world_target_sync && world_target_sync->WorldBound()) return;
#endif
    const GLsizei pillar = (GLsizei)std::floor(N64c::WidePillar((float)width, k));
    const GLsizei margin = (GLsizei)std::floor(N64c::WideVerticalMargin((float)height, k));
    if (pillar <= 0 && margin <= 0)
        return;
    GLint box[4] = {0, 0, 0, 0};
    GLboolean scissoring = GL_FALSE;
#if RAGE_NATIVE_SETTINGS
    if (g_wide_renderer) {
        const auto gl = g_wide_renderer->GetTrackedGlState();
        for (int i = 0; i < 4; ++i) box[i] = gl.scissor[i];
        scissoring = gl.scissor_enabled ? GL_TRUE : GL_FALSE;
    } else
#endif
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
extern "C" unsigned osViGetRetraceCount(void);
static unsigned g_presents = 0; // graphics-thread view of the host present count
static int color_image(void* user, uint32_t phys, uint32_t width, uint32_t height, uintptr_t extra[2])
{
    auto* f3d = static_cast<N64cF3d*>(user);
#if RAGE_NATIVE_SETTINGS
    if (!f3d->in_sub && !f3d->in_materialize && f3d->unlock)
        f3d->replays.Invalidate(phys);
#endif
    const int fb = N64c::ColorImageSurface(*f3d->interpreter, *f3d->target_sync,
                                          f3d->in_sub ? f3d->sub_surfaces : f3d->surfaces,
                                          phys, width, height ? height : f3d->config.fb_h,
                                          width != 0 && width == f3d->scanout.source_width);
#if RAGE_NATIVE_SETTINGS
    const auto& info = f3d->interpreter->mFrameBuffers.at(fb);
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
#endif
    (f3d->in_sub ? f3d->sub_surface : f3d->surface) = phys;
    extra[0] = (uintptr_t)(uint8_t)Fast::OTR_G_SETFB << 24;
    extra[1] = (uintptr_t)fb;
    return 1;
}

// The 16.16 fixed-point Mtx as Fast3D reads it (interpreter.cpp GfxSpMatrix).
static MtxF decode_matrix(const int32_t* addr)
{
    MtxF m;
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j += 2) {
            const int32_t int_part = addr[i * 2 + j / 2];
            const uint32_t frac_part = (uint32_t)addr[8 + i * 2 + j / 2];
            m.mf[i][j] = (int32_t)(((uint32_t)int_part & 0xffff0000u) | (frac_part >> 16)) / 65536.0f;
            m.mf[i][j + 1] = (int32_t)((uint32_t)int_part << 16 | (frac_part & 0xffffu)) / 65536.0f;
        }
    }
    return m;
}
static void matrix_seen(void* user, const uintptr_t cmd[2])
{
    auto* f3d = static_cast<N64cF3d*>(user);
#if RAGE_NATIVE_SETTINGS
    const auto* address = reinterpret_cast<const int32_t*>(cmd[1]);
    if (f3d->in_sub) {
        f3d->sub_seen.push_back(address);
        f3d->sub_weapon.push_back(f3d->walk_weapon != 0);
        if (address == f3d->capture_projection)
            f3d->replay_projection = address;
    } else if (f3d->capture) {
        f3d->capture->push_back({address, decode_matrix(address), (uint8_t)cmd[0], f3d->walk_weapon != 0});
        if (address == f3d->capture_projection) {
            f3d->pending.camera = f3d->capture_camera;
            f3d->pending.cut = f3d->capture_cut;
            f3d->pending.projection = decode_matrix(address);
        }
    }
#else
    if (f3d->in_sub)
        f3d->sub_seen.push_back((const int32_t*)cmd[1]);
    else if (f3d->capture)
        f3d->capture->push_back({ (const int32_t*)cmd[1], decode_matrix((const int32_t*)cmd[1]), (uint8_t)cmd[0] });
#endif
}
// The walk entered a list: the latest captured matrix that has drawn no list yet draws this one, which names the
// object it places (N64c::NoteObjectList).
static void list_called(void* user, uint32_t phys)
{
    auto* f3d = static_cast<N64cF3d*>(user);
    if (!f3d->in_sub && f3d->capture && !f3d->capture->empty())
        N64c::NoteObjectList(f3d->capture->back().object, phys);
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
#if RAGE_NATIVE_SETTINGS
static bool prepare_menu_sides(N64cF3d* f3d);
#endif
extern "C" N64cF3d* n64c_f3d_open(const N64cF3dConfig* config)
{
    FpMasked fp_masked;
    if (!config || !config->window_w || !config->window_h || !config->fb_w || !config->fb_h)
        return nullptr;
    N64c::F3dContextScope context; // Restore prior context on early error; keep bound on the host thread on success.
    auto f3d = std::make_unique<N64cF3d>();
    f3d->config = *config;
#if RAGE_NATIVE_SETTINGS
    f3d->trace_cursor = config->trace_cursor != 0;
#endif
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
#if RAGE_NATIVE_SETTINGS
    f3d->window->SetBackendChoice(config->renderer ? config->renderer : "auto", config->adapter ? config->adapter : "auto");
#endif
    f3d->renderer = new Fast::GfxRenderingAPIOGL(f3d->cvars, f3d->resources);
#if RAGE_NATIVE_SETTINGS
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
#else
    f3d->target_sync = new N64c::F3dTargetSync(*f3d->renderer);
#endif
    f3d->interpreter->Init(f3d->window, f3d->target_sync, "MonkeyWars", false, config->window_w, config->window_h, 0, 0,
                           f3d->cvars, f3d->resources);
    // The VI scales the game's colour image onto the screen: map that size onto the window.
    f3d->interpreter->mNativeDimensions.width = config->fb_w;
    f3d->interpreter->mNativeDimensions.height = config->fb_h;
    const char* name = (const char*)glGetString(GL_RENDERER);
    f3d->gl_renderer = name ? name : "";
    extern char n64c_f3d_recorded_renderer[256];
    std::snprintf(n64c_f3d_recorded_renderer, sizeof n64c_f3d_recorded_renderer, "%s", f3d->gl_renderer.c_str());
    if (!config->offscreen) {
        // Pre-warm fixed helper shaders while the window opens so first menu/overlay/blit transitions do not stall.
        (void)prepare_native_overlay(f3d.get());
        (void)f3d->scanout_area.Warmup();
#if RAGE_NATIVE_SETTINGS
        (void)f3d->menu_cover.Warmup();
        (void)prepare_menu_sides(f3d.get());
        (void)f3d->brightness_blit.Warmup();
        (void)f3d->title_compose.Warmup();
        (void)f3d->world_target.Warmup();
#endif
    }
    context.Keep();
    return f3d.release();
}

// One translation and Fast3D pass of the list at dl into the arena's colour images (the game's, or with in_sub the
// interpolated draw's own). The caller has reset and primed the arena.
struct SubPlan {
#if RAGE_NATIVE_SETTINGS
    ReplayPicture& picture;
#else
    const Group *prev, *cur;
#endif
    float alpha;
#if RAGE_NATIVE_SETTINGS
    bool to_game_surface = false;
#endif
};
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
static N64c::ReportOnce replay_causes;
static std::atomic<unsigned long> replay_refusal_total{0};
static int replay_refused(const char* cause, int code = -2)
{
    ++replay_refusal_total;
    if (replay_causes.First(cause))
        std::fprintf(stderr, "boot-gl: frame-rate unlock refused a picture: %s\n", cause);
    return code;
}
extern "C" unsigned long n64c_f3d_replay_refusals(void) { return replay_refusal_total; }
#if RAGE_NATIVE_SETTINGS
static bool matrices_equal(const MtxF& a, const MtxF& b)
{
    return std::memcmp(&a, &b, sizeof(MtxF)) == 0;
}
static bool mtx_list_equal(const std::vector<MtxRec>& a, const std::vector<MtxRec>& b)
{
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (a[i].params != b[i].params || !matrices_equal(a[i].value, b[i].value))
            return false;
    return true;
}
static bool replay_is_static(const ReplayPicture& p)
{
    if (p.blend_projection && !matrices_equal(p.previous_projection, p.projection))
        return false;
    if (p.blend_matrices && !mtx_list_equal(p.previous_mtx, p.current_mtx))
        return false;
    if (p.blend_weapon && !mtx_list_equal(p.previous_weapon, p.current_weapon))
        return false;
    return true;
}
#endif

#if RAGE_NATIVE_SETTINGS
// The scheduler consumes ranges when it submits their root list.
static std::mutex hud_sections_mutex;
static std::map<uintptr_t, HudSections> hud_sections, world_sections, menu_sections, full_wide_sections, menu_font_sections;
static std::set<uintptr_t> cut_cameras; // cameras the game cut since their last world range, under hud_sections_mutex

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
    const uintptr_t root = (uintptr_t)list, begin = (uintptr_t)first, end = (uintptr_t)last;
    if (!root || begin < root || end <= begin || (begin - root) % 8 || (end - begin) % 8) return;
    const auto* start = (const uint8_t*)begin;
    HudSection section = {begin - root, std::vector<uint8_t>(start, (const uint8_t*)end)};
    section.camera = reinterpret_cast<uintptr_t>(camera);
    section.projection = reinterpret_cast<uintptr_t>(projection);
    std::lock_guard<std::mutex> lock(hud_sections_mutex);
    section.cut = cut_cameras.erase(section.camera) != 0;
    auto& sections = world_sections[root];
    if (!sections.empty() && section.begin < sections.back().begin + sections.back().source.size())
        sections.clear();
    sections.push_back(std::move(section));
}

// The game names the cameras it cut. The next world range of such a camera carries the cut with it and clears the mark.
extern "C" void n64c_f3d_camera_cut(const void* camera)
{
    if (!camera) return;
    std::lock_guard<std::mutex> lock(hud_sections_mutex);
    cut_cameras.insert(reinterpret_cast<uintptr_t>(camera));
}

static void world_dependency(void* user, uint32_t phys, int conditional_branch)
{
    auto* f3d = static_cast<N64cF3d*>(user);
    if (conditional_branch) f3d->world_ineligible = true;
    else f3d->world_textures.insert(phys);
}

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

static uint32_t resolve_guest_offset(uintptr_t ptr, uintptr_t guest_base, uint32_t mask)
{
    if (!ptr)
        return 0;
    if (guest_base && ptr >= guest_base && ptr - guest_base <= mask)
        return static_cast<uint32_t>(ptr - guest_base);
    if ((ptr & ~uintptr_t(0xffffffffu)) == 0)
        return static_cast<uint32_t>(ptr & 0x00ffffffu);
    return 0;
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
        ++f3d->texture_epoch;
        auto reload = [](Fast::RDP& rdp) { rdp.textures_changed[0] = rdp.textures_changed[1] = true; };
        reload(*f3d->interpreter->mRdp);
    }
    f3d->target_sync->SetColorSamples((options >> 8) & 0xff);
    f3d->world_target.SetSmooth((options >> 16) != 0);
}
#endif
static void update_drawable(N64cF3d* f3d)
{
    auto& size = f3d->interpreter->mCurDimensions;
    int32_t x, y;
    f3d->window->GetDimensions(&size.width, &size.height, &x, &y);
    // The game's picture is the whole drawable: the port presents its colour images itself (present) and has no GUI
    // around them. With the viewport matching the render size Fast3D draws no window sized game framebuffer of its
    // own, which would cost every task a full clear of colour and depth that nothing ever shows.
    f3d->interpreter->mGameWindowViewport = {0, 0, size.width, size.height};
#if RAGE_NATIVE_SETTINGS
    // The game thread culls its camera for the full drawable aspect (Hor+ wide, Vert+ portrait).
    const float wide_k = f3d->widescreen ? N64c::WideScaleX(size.width, size.height) : 1.0f;
    n64c_gu_set_cull_widening(wide_k);
    n64c_gu_set_cull_heightening(f3d->widescreen ? N64c::WideScaleY(size.width, size.height) : 1.0f);
    n64c_menu_wide_pak_extend(N64c::PakExtend(wide_k));
#endif
}

#if RAGE_NATIVE_SETTINGS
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
        draw_world_boundary(false);
        N64c::g_world_boundary = nullptr;
        N64c::g_menu_boundary = nullptr;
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
static bool materialize_replay(N64cF3d* f3d, ReplayPicture& picture);
#endif

#if RAGE_NATIVE_SETTINGS
static unsigned ctz64(uint64_t v)
{
#if defined(__GNUC__) || defined(__clang__)
    return (unsigned)__builtin_ctzll(v);
#else
    unsigned n = 0;
    while ((v & 1u) == 0) {
        v >>= 1;
        ++n;
    }
    return n;
#endif
}
#endif

// Where the host time of the graphics work goes between two boot-f3d-tasks lines, in milliseconds: translating the
// lists, running the interpreter (Fast3D's CPU work and the GL calls it makes) and presenting.
static struct {
    double translate = 0, run = 0, present = 0;
} g_task_cost;

static double ms_since(std::chrono::steady_clock::time_point start)
{
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
}

static int render(N64cF3d* f3d, const N64cGfxMem* mem, uint32_t dl, N64cDlArena* arena, N64cDlStats* stats,
                  const SubPlan* plan
#if RAGE_NATIVE_SETTINGS
                  , const HudSections& hud, const HudSections& world, const HudSections& menu,
                  const HudSections& full_wide, const HudSections& menu_font, N64c::Preset21RasterPass* shadow,
                  bool* deferred_out = nullptr
#endif
                  )
{
    // Fast3D otherwise retains the dimensions passed to Init. Use the current
    // drawable for both surface allocation during translation and projection.
    auto& gfx = *f3d->interpreter;
    update_drawable(f3d);
#if RAGE_NATIVE_SETTINGS
    apply_video_for_draw(f3d);
    g_drawn_surfaces.clear();
    const int scale = f3d->window->RenderScale();
    const auto presentation = plan ? plan->picture.menu_presentation : n64c_menu_presentation();
    if (!plan)
        f3d->pending.menu_presentation = presentation;
    const auto& menu_config = N64c::MenuConfig(presentation.context, presentation.owner);
    if (!plan)
        trace_menu_config(f3d, presentation, menu_config);

    N64c::WidePanelTable panels;
    N64c::MenuBackdrop rock;
    N64c::MenuFrameEdges frame_edges;
    uint64_t rock_dl_hash = 0;
    bool extend_frame = false;
    bool title_backdrop = false;
    float menu_zoom = 1.0f;
    const uintptr_t* root = nullptr;
    const bool use_sub_cache = plan && !plan->to_game_surface && plan->picture.serial != 0;
    const bool hud_corners_now = n64c_hud_corners() != 0;
    const unsigned advanced_video_now = f3d->advanced_video.load(std::memory_order_relaxed);
    const bool sub_cache_hit =
        use_sub_cache && f3d->sub_cache.serial == plan->picture.serial && f3d->sub_cache.root != nullptr &&
        f3d->sub_cache.snapshot_ptr == plan->picture.snapshot.data() &&
        f3d->sub_cache.drawable_w == gfx.mCurDimensions.width &&
        f3d->sub_cache.drawable_h == gfx.mCurDimensions.height && f3d->sub_cache.render_scale == scale &&
        f3d->sub_cache.advanced_video == advanced_video_now &&
        f3d->sub_cache.widescreen == f3d->widescreen && f3d->sub_cache.hud_corners == hud_corners_now;

    f3d->drew_native_raster = false;
    const auto inherited = f3d->surfaces.find(f3d->surface);

    if (sub_cache_hit) {
        const auto& c = f3d->sub_cache;
        root = c.root;
        *stats = c.stats;
        f3d->sub_surface = c.sub_surface;
        panels = c.panels;
        rock = c.rock;
        frame_edges = c.frame_edges;
        rock_dl_hash = c.rock_dl_hash;
        menu_zoom = c.menu_zoom;
        extend_frame = c.extend_frame;
        title_backdrop = c.title_backdrop;
        f3d->world_candidate = c.world_candidate;
        f3d->world_ineligible = c.world_ineligible;
        f3d->world_id = c.world_id;
        f3d->world_color = c.world_color;
        f3d->world_textures = c.world_textures;
        f3d->cursor = c.cursor;
        f3d->replay_projection = c.replay_projection;
        f3d->sub_seen = c.seen;
        f3d->sub_weapon = c.weapon;
        N64c::BeginDynamicLightFrame();
    } else {
        if (use_sub_cache) {
            f3d->sub_cache.serial = 0;
            f3d->sub_cache.root = nullptr;
            n64c_dl_arena_reset(arena);
            const auto& task = plan->picture.task;
            arena->other_mode_h = task.other_mode_h;
            arena->scissor_lry = task.scissor_lry;
            arena->zimg_phys = task.zimg_phys;
            arena->zimg_known = task.zimg_known;
        }
        // The view spans the game declared: a HUD element moves to its pillar (or its panel's edge) only on a
        // widescreen target with the corner layout, a view border's edge mask moves whatever the layout, and a split
        // screen's panels spread over the target on a widescreen target. Each panel begin takes the next slot of the
        // run's panel table.
        HudSections spans;
        bool has_split_panel = false;
        for (const HudSection& span : hud) {
            if (span.panel != HudSection::Panel::None) {
                has_split_panel = true;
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
            if (N64c::IsBorderBegin(span.begin_marker) || (f3d->widescreen && hud_corners_now))
                spans.push_back(span);
        }
        auto markers = draw_markers(mem, dl, spans, 0, 0);
        f3d->world_candidate = false;
        f3d->world_ineligible = false;
        f3d->world_id = -1;
        f3d->world_textures.clear();
        // Every 3D view is bracketed at every scale: its seams are sealed where it was drawn (F3dTargetSync::EndWorld).
        // Only a single view at another scale uses the dedicated world target; split views seal in place per view clip.
        const auto views = draw_markers(mem, dl, world, N64c::kWorldBegin, N64c::kWorldEnd);
        const bool single_world_view = views.size() == 2 && !has_split_panel;
        f3d->world_candidate = scale != 100 && single_world_view;
        if (!views.empty()) {
            markers.insert(markers.end(), views.begin(), views.end());
            std::stable_sort(markers.begin(), markers.end(), [](const auto& a, const auto& b) {
                return a.phys < b.phys;
            });
        }
        f3d->cursor = {{-1, -1}};
        bool tagged_menu = false;
        // A Rock page always paints its own frame, Enhanced Menus on or off (FillMenuFrame): the rock is zoomed over
        // the whole surface so the VI overscan rows and the unpainted last column are never a black border.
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
        std::vector<N64cDlMarker> pak_marks; // the Controller Pak page's parts, each named by the game (n64c_pak_part.h)
        if (presentation.enhanced) {
            for (const auto& section : menu)
                frame_edges.Merge(section.frame_edges);
            sections = draw_markers(mem, dl, menu, N64C_DL_MENU_BEGIN, N64C_DL_MENU_END, &pak_marks);
            // The menu code publishes the selected choice's position (n64c_f3d_menu_cursor).
            if (f3d->trace_cursor)
                for (const auto& section : menu)
                    if (section.cursor_x >= 0) {
                        f3d->cursor = {{section.cursor_x, section.cursor_y}};
                        break;
                    }
            if (!sections.empty()) {
                tagged_menu = true;
                if (!f3d->in_sub && !plan) f3d->frame_menu = true;
                markers.insert(markers.end(), pak_marks.begin(), pak_marks.end());
                // The pause root is drawn larger, inside the menu section only (f3d_menu_theme.h).
                menu_zoom = N64c::PauseRootZoom(menu_config, true);
                if (menu_zoom != 1.0f) {
                    const auto zoom_marks = draw_markers(mem, dl, menu, N64c::kMenuZoomBegin, N64c::kMenuZoomEnd);
                    markers.insert(markers.end(), zoom_marks.begin(), zoom_marks.end());
                }
            }
        }
        if (!f3d->world_candidate && cover && mem->base && (dl & 0x00ffffffu) <= mem->mask) {
            const uint32_t phys = dl & 0x00ffffffu;
            // The menu code tagged the rock and its inset (n64c_f3d_menu_art).
            const auto art = menu_art_tags(mem, dl, menu);
            rock = N64c::MenuBackdropFromArt(art);
            if (rock && f3d->menu_cover.Warmup()) {
                // Zoom the rock behind the widgets. Fast3D flushes the rock before the callback.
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
                markers.push_back({phys + (uint32_t)rock.layer_end * 8,
                                   N64c::kHudMarker, N64c::kMenuCoverBegin});
            } else {
                rock = {};
            }
        }
        if (tagged_menu && !f3d->world_candidate && f3d->widescreen && frame_edges.Any() && full_wide.empty() &&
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
        f3d->walk_weapon = 0;
        if (markers.size() > 1) {
            std::stable_sort(markers.begin(), markers.end(), [](const auto& a, const auto& b) {
                return a.phys < b.phys;
            });
        }
        uint64_t* touched_pages = nullptr;
        size_t touched_page_count = 0;
        if (!plan && f3d->unlock && mem->base && !mem->replay) {
            const size_t snap_bytes = (size_t)mem->mask + 1;
            touched_page_count = (snap_bytes + 4095u) >> 12;
            f3d->snap_page_count = touched_page_count;
            f3d->snap_pages.assign((touched_page_count + 63u) >> 6, 0);
            touched_pages = f3d->snap_pages.data();
        }
        const N64cDlHooks hooks = {color_image, f3d, matrix_seen, list_called, markers.data(), markers.size(),
                                   f3d->world_candidate ? world_dependency : nullptr, nullptr, 0, nullptr,
                                   &f3d->walk_weapon, touched_pages, touched_page_count};
        f3d->capture_projection = f3d->replay_projection = nullptr;
        if ((f3d->capture || (plan && !plan->to_game_surface && plan->picture.blend_projection)) && mem->base &&
            !mem->replay && world.size() == 1 && !has_split_panel) {
            const auto& section = world.front();
            const uintptr_t guest_base = plan ? plan->picture.guest_base : reinterpret_cast<uintptr_t>(mem->base);
            const uint32_t proj_phys = resolve_guest_offset(section.projection, guest_base, mem->mask);
            const size_t begin = (dl & 0x00ffffffu) + section.begin;
            if (proj_phys && proj_phys <= mem->mask && mem->mask - proj_phys >= 63 &&
                begin <= mem->mask &&
                section.source.size() <= (size_t)mem->mask - begin + 1 &&
                std::memcmp(mem->base + begin, section.source.data(), section.source.size()) == 0) {
                f3d->capture_projection = reinterpret_cast<const int32_t*>(mem->base + proj_phys);
                f3d->capture_camera = section.camera;
                f3d->capture_cut = section.cut;
            }
        }
        f3d->sub_seen.clear();
        f3d->sub_weapon.clear();
        const auto translate_start = std::chrono::steady_clock::now();
        root = n64c_dl_translate(mem, dl, arena, stats, &hooks);
        g_task_cost.translate += ms_since(translate_start);
        if (!root)
            return -1;
        if (use_sub_cache && !stats->bad && !stats->unknown && stats->commands > 0) {
            auto& c = f3d->sub_cache;
            c.serial = plan->picture.serial;
            c.snapshot_ptr = plan->picture.snapshot.data();
            c.drawable_w = gfx.mCurDimensions.width;
            c.drawable_h = gfx.mCurDimensions.height;
            c.render_scale = scale;
            c.advanced_video = advanced_video_now;
            c.widescreen = f3d->widescreen;
            c.hud_corners = hud_corners_now;
            c.root = root;
            c.stats = *stats;
            c.sub_surface = f3d->sub_surface;
            c.panels = panels;
            c.rock = rock;
            c.frame_edges = frame_edges;
            c.rock_dl_hash = rock_dl_hash;
            c.menu_zoom = menu_zoom;
            c.extend_frame = extend_frame;
            c.title_backdrop = title_backdrop;
            c.world_candidate = f3d->world_candidate;
            c.world_ineligible = f3d->world_ineligible;
            c.world_id = f3d->world_id;
            c.world_color = f3d->world_color;
            c.world_textures = f3d->world_textures;
            c.cursor = f3d->cursor;
            c.replay_projection = f3d->replay_projection;
            c.seen = f3d->sub_seen;
            c.weapon = f3d->sub_weapon;
        }
    }
    // Moving unlocked 3D menu or world tick: defer the throwaway full-res live GPU render into f3d->surfaces.
    // The interpolated sub-frames render directly into sub_surfaces, and alpha 1.0 / present / read / check
    // materialize f3d->surfaces lazily on demand. Depth clears before the first G_SETCIMG set
    // draws_before_color_image without setting writes_inherited_color and never read or modify inherited color.
    if (deferred_out && !plan && !stats->bad && !stats->unknown && stats->commands > 0 &&
        !stats->writes_inherited_color && !title_backdrop && f3d->surface) {
        bool can_defer = false;
        if (f3d->frame_menu) {
            const auto& pm = f3d->cur.menu_presentation;
            const auto& cm = f3d->pending.menu_presentation;
            const bool same_menu = f3d->last_menu && pm.context == cm.context && pm.owner == cm.owner;
            can_defer = same_menu && f3d->cur.tasks.front().commands == stats->commands &&
                        f3d->cur.tasks.front().lists == stats->lists &&
                        N64c::SameMatrixKinds(f3d->cur.mtx, f3d->pending.mtx) &&
                        !mtx_list_equal(f3d->cur.mtx, f3d->pending.mtx);
        } else if (f3d->pending.camera && !f3d->cur.tasks.front().writes_inherited_color &&
                   N64c::CanBlendProjection(f3d->cur.camera, f3d->pending.camera, f3d->pending.cut)) {
            can_defer = !matrices_equal(f3d->cur.projection, f3d->pending.projection);
            if (!can_defer) {
                const auto wb = N64c::WeaponMatrices(f3d->cur.mtx);
                const auto wa = N64c::WeaponMatrices(f3d->pending.mtx);
                can_defer = N64c::CanBlendWeapon(wb, wa) && !mtx_list_equal(wb, wa);
            }
        }
        if (can_defer) {
            *deferred_out = true;
            return (int)stats->commands;
        }
    }
    // If a live task draws onto an inherited color image whose previous unlocked tick was deferred,
    // materialize that surface first so the inherited pixels are present on the GPU.
    if (!plan && stats->writes_inherited_color && inherited != f3d->surfaces.end()) {
        if (auto* prev_pic = f3d->replays.Find(inherited->first); prev_pic && !prev_pic->surface_rendered) {
            const auto saved_world_candidate = f3d->world_candidate;
            const auto saved_world_ineligible = f3d->world_ineligible;
            const auto saved_world_id = f3d->world_id;
            const auto saved_world_color = f3d->world_color;
            auto saved_world_textures = std::move(f3d->world_textures);
            const auto saved_cursor = f3d->cursor;
            const auto saved_capture_projection = f3d->capture_projection;
            const auto saved_capture_camera = f3d->capture_camera;
            const auto saved_capture_cut = f3d->capture_cut;
            auto saved_sub_seen = std::move(f3d->sub_seen);
            auto saved_sub_weapon = std::move(f3d->sub_weapon);
            const auto saved_walk_weapon = f3d->walk_weapon;
            (void)materialize_replay(f3d, *prev_pic);
            f3d->world_candidate = saved_world_candidate;
            f3d->world_ineligible = saved_world_ineligible;
            f3d->world_id = saved_world_id;
            f3d->world_color = saved_world_color;
            f3d->world_textures = std::move(saved_world_textures);
            f3d->cursor = saved_cursor;
            f3d->capture_projection = saved_capture_projection;
            f3d->capture_camera = saved_capture_camera;
            f3d->capture_cut = saved_capture_cut;
            f3d->sub_seen = std::move(saved_sub_seen);
            f3d->sub_weapon = std::move(saved_sub_weapon);
            f3d->walk_weapon = saved_walk_weapon;
            g_drawn_surfaces.clear();
            f3d->drew_native_raster = false;
        }
    }
#else
    const N64cDlHooks hooks = { color_image, f3d, matrix_seen, list_called };
    f3d->sub_seen.clear();
    f3d->sub_weapon.clear();
    const auto inherited = f3d->surfaces.find(f3d->surface);
    const auto translate_start = std::chrono::steady_clock::now();
    const uintptr_t* root = n64c_dl_translate(mem, dl, arena, stats, &hooks);
    g_task_cost.translate += ms_since(translate_start);
    if (!root)
        return -1;
#endif
    std::unordered_map<Mtx*, MtxF> replacements;
#if RAGE_NATIVE_SETTINGS
    if (plan && !plan->to_game_surface && plan->picture.blend_projection) {
        if (!f3d->replay_projection)
            return replay_refused("the camera's projection matrix was not loaded by the list");
        replacements.emplace((Mtx*)f3d->replay_projection,
                             N64c::LerpProjection(plan->picture.previous_projection, plan->picture.projection, plan->alpha));
    }
    if (plan && !plan->to_game_surface) f3d->weapon_blended = 0;
    if (plan && !plan->to_game_surface && plan->picture.blend_weapon) {
        // The held weapon's own matrices move with the projection, never behind it.
        const auto& before = plan->picture.previous_weapon;
        const auto& after = plan->picture.current_weapon;
        size_t next = 0;
        for (size_t i = 0; i < f3d->sub_seen.size() && i < f3d->sub_weapon.size(); i++) {
            if (!f3d->sub_weapon[i]) continue;
            if (next >= after.size() || before.size() != after.size())
                return replay_refused("the held weapon loads more matrices than the two game frames captured");
            replacements.emplace((Mtx*)f3d->sub_seen[i], N64c::LerpObjectMatrix(before[next], after[next], plan->alpha));
            next++;
        }
        if (next != after.size())
            return replay_refused("the held weapon loads fewer matrices than the two game frames captured");
        f3d->weapon_blended = next;
    }
    if (plan && !plan->to_game_surface && plan->picture.blend_matrices) {
        const auto& before = plan->picture.previous_mtx;
        const auto& after = plan->picture.current_mtx;
        if (f3d->sub_seen.size() != after.size() || before.size() != after.size())
            return replay_refused("the list loads a different number of matrices than the two game frames captured");
        for (size_t i = 0; i < f3d->sub_seen.size(); i++)
            replacements.emplace((Mtx*)f3d->sub_seen[i], N64c::LerpObjectMatrix(before[i], after[i], plan->alpha));
    }
#else
    if (plan) {
        if (f3d->sub_seen.size() != plan->cur->mtx.size())
            return replay_refused("the list loads a different number of matrices than the game frame captured");
        replacements.reserve(f3d->sub_seen.size());
        for (size_t i = 0; i < f3d->sub_seen.size(); i++)
            replacements.emplace((Mtx*)f3d->sub_seen[i],
                                 N64c::LerpObjectMatrix(plan->prev->mtx[i], plan->cur->mtx[i], plan->alpha));
    }
#endif
    // An interpolated draw whose list starts drawing before it names a colour image (most of the game's lists do) draws
    // onto the image the frame before left on the RDP. That image is the sub-draw's own copy of the previous group's
    // last surface, made at the size of the game's, so the game's colour images stay exactly as it drew them.
    int sub_inherited = -1;
    if (plan
#if RAGE_NATIVE_SETTINGS
        && !plan->to_game_surface
#endif
        && stats->draws_before_color_image) {
#if RAGE_NATIVE_SETTINGS
        const uint32_t inherited_surface = plan->picture.task.inherited_surface;
#else
        const uint32_t inherited_surface = plan->prev->surface;
#endif
        const auto real = f3d->surfaces.find(inherited_surface);
        if (real == f3d->surfaces.end())
            return replay_refused("the colour image the frame before left on the RDP is unknown", -3);
        const auto& info = gfx.mFrameBuffers.at(real->second);
        const uint32_t width = info.orig_width, height = info.orig_height;
        sub_inherited = N64c::ColorImageSurface(gfx, *f3d->target_sync, f3d->sub_surfaces, inherited_surface, width, height,
                                                width != 0 && width == f3d->scanout.source_width);
#if RAGE_NATIVE_SETTINGS
        const auto& sub = gfx.mFrameBuffers.at(sub_inherited);
        f3d->target_sync->TrackColorSurface(sub_inherited, sub.applied_width, sub.applied_height, sub.orig_width,
                                            sub.orig_height);
#endif
        if (!f3d->sub_surface)
            f3d->sub_surface = inherited_surface; // a list that never names an image shows the inherited one
    }
    auto* wrapper = f3d->wrapper;
    if (sub_inherited >= 0) {
        *wrapper++ = ((uintptr_t)(uint8_t)Fast::OTR_G_SETFB << 24) | 1u;
        *wrapper++ = (uintptr_t)sub_inherited;
    } else if (!f3d->in_sub && stats->draws_before_color_image && inherited != f3d->surfaces.end()) {
        // This is the existing RDP target. Binding it must preserve its color and depth.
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
#if RAGE_NATIVE_SETTINGS
    bool pak_wide = false;
    int cover_fb = -1;
    N64c::CoverFade cover_fade{};
#endif
    {
#if RAGE_NATIVE_SETTINGS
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
    // A view the world target cannot draw at the scale, or any view at 100, is sealed on the surface it was drawn into.
    // Skip sealing the 3D world when an opaque solid-backdrop menu cover (e.g. Pause Tabbed Options) completely
    // overwrites the surface behind the menu.
    const bool occluded_world = rock && presentation.enhanced && (menu_config.needs & N64C_NEEDS_SOLID_BACKDROP) != 0;
    f3d->target_sync->ConfigureWorldPass((stats->bad || occluded_world) ? nullptr : &f3d->world_target, f3d->world_id,
                                         scale, split);
    world_target_sync = f3d->target_sync;
    N64c::g_world_boundary = draw_world_boundary;
    N64c::g_menu_boundary = nullptr;
    g_wide_renderer = f3d->renderer;
    if ((rock || extend_frame) && !stats->bad) {
        menu_cover_draw = {f3d, rock, extend_frame ? frame_edges : N64c::MenuFrameEdges{},
                           presentation.owner, presentation.enhanced != 0,
                           (menu_config.needs & N64C_NEEDS_SOLID_BACKDROP) != 0, title_backdrop, &draw, rock_dl_hash};
        N64c::g_menu_boundary = draw_menu_boundary;
    }
#endif
    const uint64_t tex_epoch_before = gfx.mN64cTexEpoch;
    gfx.mN64cTexUseRecord = 0;
    if (!plan) {
        const uint8_t* lo = mem->base ? mem->base : (const uint8_t*)(uintptr_t)0x80000000u;
        gfx.mN64cTexMemLo = lo;
        gfx.mN64cTexMemHi = lo + (size_t)mem->mask + 1;
        gfx.mN64cTexTaskSerial = ++f3d->texture_task_serial;
#if RAGE_NATIVE_SETTINGS
        f3d->needs_live_warm = false;
#endif
    } else {
        gfx.mN64cTexTaskSerial = 0;
    }
#if RAGE_NATIVE_SETTINGS
    draw.menu_zoom_factor = menu_zoom;
    draw.wide_menu_page = N64c::MenuFrontendPage(presentation.context, bool(rock));
    draw.wide_menu_bottom = draw.wide_menu_page || (presentation.enhanced && frame_edges.Any());
    draw.pak_wide = N64c::PakWideActive(presentation.enhanced, f3d->widescreen, draw.wide_menu_page, bool(rock),
                                        presentation.owner);
    pak_wide = draw.pak_wide;
    draw.shadow = shadow;
    const bool reuse_live_textures = plan && plan->picture.texture_epoch == f3d->texture_epoch &&
                                     plan->picture.guest_base != 0 && plan->picture.has_snapshot &&
                                     !plan->picture.snapshot.empty();
    if (reuse_live_textures) {
        draw.snapshot_lo = plan->picture.snapshot.data();
        draw.snapshot_hi = draw.snapshot_lo + plan->picture.snapshot.size();
        draw.guest_lo = reinterpret_cast<const uint8_t*>(plan->picture.guest_base);
    }
    const auto run_start = std::chrono::steady_clock::now();
    gfx.Run((Gfx*)f3d->wrapper, replacements, draw);
    g_task_cost.run += ms_since(run_start);
    gfx.mN64cTexTaskSerial = 0;
    if (gfx.mN64cTexEpoch != tex_epoch_before)
        ++f3d->texture_epoch;
    cover_fb = draw.cover_fb;
    cover_fade = draw.cover_fade;
    if (plan && (!reuse_live_textures || draw.inserted_snapshot_texture)) {
        f3d->has_snapshot_textures = true;
        if (draw.inserted_snapshot_texture)
            f3d->needs_live_warm = true;
    }
#else
    const auto run_start = std::chrono::steady_clock::now();
    gfx.Run((Gfx*)f3d->wrapper, replacements);
    g_task_cost.run += ms_since(run_start);
    gfx.mN64cTexTaskSerial = 0;
    (void)tex_epoch_before;
#endif
    }
    gl_check_hot(f3d, "interpreter Run");
    // No glFlush or flip here: present() consumes the surface or the context release flushes if switching threads.
    f3d->renderer->FinishRender();
    gl_check_hot(f3d, "renderer FinishRender");
#if RAGE_NATIVE_SETTINGS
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
#endif
    return (int)stats->commands;
}

#if RAGE_NATIVE_SETTINGS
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
#else
extern "C" int n64c_f3d_run(N64cF3d* f3d, const N64cGfxMem* mem, uint32_t dl, N64cDlStats* stats)
#endif
{
    FpMasked fp_masked;
    // A stalled graphics thread stops this count: a boot log that ends on an old count names the hang.
    static unsigned tasks = 0;
    if (++tasks % 300 == 0) {
        static auto last = std::chrono::steady_clock::now();
        const auto now = std::chrono::steady_clock::now();
        const double wall = std::chrono::duration<double>(now - last).count();
        last = now;
        // Per task: the host's translate, interpreter and present time, and the draws, target changes and world seals
        // the interpreter made. The rest of per-task is the game's own time and waiting.
        const auto counts = f3d->target_sync->TakeCounts();
        std::fprintf(stderr,
                     "boot-f3d-tasks: %u wall=%.2fs per-task=%.2fms retrace=%u presents=%u translate=%.2fms run=%.2fms "
                     "present=%.2fms draws=%.1f binds=%.1f seals=%.1f\n",
                     tasks, wall, wall * 1000 / 300, osViGetRetraceCount(),
                     __atomic_load_n(&g_presents, __ATOMIC_RELAXED), g_task_cost.translate / 300,
                     g_task_cost.run / 300, g_task_cost.present / 300, counts.draws / 300.0, counts.binds / 300.0,
                     counts.seals / 300.0);
        g_task_cost = {};
        std::fflush(stderr);
    }
    auto context = f3d->window->TryUseContext();
    if (!context)
        return 0;
    n64c_dl_arena_reset(&f3d->arena);
    f3d->in_sub = false;
    TaskRec task = { dl, f3d->arena.other_mode_h, f3d->arena.scissor_lry,
                     f3d->arena.zimg_phys, f3d->arena.zimg_known, false, 0, 0,
                     f3d->pending.mtx.size(), 0 };
#if RAGE_NATIVE_SETTINGS
    task.inherited_surface = f3d->surface;
#endif
    // Only the first task of a group is ever drawn again (f3d_group.h): the later ones capture and copy nothing.
    const bool first = f3d->pending.CapturesNext();
    f3d->capture = f3d->unlock ? f3d->pending.CaptureTarget() : nullptr;
    if (f3d->unlock
#if RAGE_NATIVE_SETTINGS
        && first
#endif
    ) {
        f3d->rdp_start = *f3d->interpreter->mRdp;
        f3d->rsp_start = *f3d->interpreter->mRsp;
    }
#if RAGE_NATIVE_SETTINGS
    // If a second task arrives in the same group after the first task deferred its live GPU render,
    // materialize the deferred first task now so the multi-task group has its complete surface.
    if (!first && f3d->pending_deferred && !f3d->pending.tasks.empty() && f3d->snapshot_mem.base) {
        f3d->pending_deferred = false;
        ReplayPicture tmp{};
        tmp.surface = f3d->surface;
        tmp.texture_epoch = f3d->texture_epoch;
        tmp.guest_base = f3d->snapshot_guest_base;
        tmp.task = f3d->pending.tasks.front();
        tmp.has_snapshot = true;
        tmp.snapshot.swap(f3d->snapshot);
        tmp.hud = f3d->snapshot_hud;
        tmp.world = f3d->snapshot_world;
        tmp.menu = f3d->snapshot_menu;
        tmp.full_wide = f3d->snapshot_full_wide;
        tmp.menu_font = f3d->snapshot_menu_font;
        tmp.menu_presentation = f3d->pending.menu_presentation;
        tmp.rdp = f3d->rdp_start;
        tmp.rsp = f3d->rsp_start;
        tmp.surface_rendered = false;
        (void)materialize_replay(f3d, tmp);
        tmp.snapshot.swap(f3d->snapshot);
        f3d->snapshot_mem = {f3d->snapshot.data(), mem->mask, 0};
    }
    HudSections hud = take_sections(hud_sections, mem, dl), world = take_sections(world_sections, mem, dl);
    HudSections menu = take_sections(menu_sections, mem, dl), full_wide = take_sections(full_wide_sections, mem, dl);
    HudSections menu_font = take_sections(menu_font_sections, mem, dl);
    bool deferred = false;
    // TaskShadow is passed on every live task via n64c_f3d_run_task, but only triggers lazily on Preset21
    // transition wipes (f3d->drew_native_raster). Steady-state moving 3D menus and world ticks never trigger
    // native raster and can safely defer their throwaway live GPU render.
    const bool allow_defer = f3d->unlock && first && !f3d->drew_native_raster && mem->base && !mem->replay &&
                             !f3d->needs_live_warm && f3d->have_cur && f3d->cur.Single();
    const int commands = render(f3d, mem, dl, &f3d->arena, stats, nullptr, hud, world, menu, full_wide, menu_font,
                                shadow, allow_defer ? &deferred : nullptr);
    if (first) f3d->pending_deferred = deferred;
    f3d->last_live_deferred = deferred;
#else
    const int commands = render(f3d, mem, dl, &f3d->arena, stats, nullptr);
#endif
#if RAGE_NATIVE_SETTINGS
    if (f3d->trace_cursor) f3d->surface_cursors[f3d->surface] = f3d->cursor;
#endif
    f3d->capture = nullptr;
#if !RAGE_NATIVE_SETTINGS
    if (f3d->unlock) {
        f3d->rdp_end = *f3d->interpreter->mRdp;
        f3d->rsp_end = *f3d->interpreter->mRsp;
    }
#endif
    if (f3d->unlock && commands > 0) {
        // The game runs on after this task returns and may rewrite what the list pointed at before the retrace ends:
        // keep the memory as this task saw it (only a game with a base address for memory can be copied).
        if (first) {
            f3d->snapshot_mem = {};
#if RAGE_NATIVE_SETTINGS
            f3d->snapshot_hud = std::move(hud);
            f3d->snapshot_world = std::move(world);
            f3d->snapshot_menu = std::move(menu);
            f3d->snapshot_full_wide = std::move(full_wide);
            f3d->snapshot_menu_font = std::move(menu_font);
            f3d->snapshot_guest_base = reinterpret_cast<uintptr_t>(mem->base);
            f3d->snapshot_possible = mem->base != nullptr && !mem->replay;
            bool need_snapshot = false;
            if (f3d->snapshot_possible && f3d->have_cur && f3d->cur.Single()) {
                if (f3d->frame_menu) {
                    const auto& pm = f3d->cur.menu_presentation;
                    const auto& cm = f3d->pending.menu_presentation;
                    const bool same_menu = f3d->last_menu && pm.context == cm.context && pm.owner == cm.owner;
                    need_snapshot = same_menu && N64c::SameMatrixKinds(f3d->cur.mtx, f3d->pending.mtx) &&
                                    !mtx_list_equal(f3d->cur.mtx, f3d->pending.mtx);
                } else if (f3d->pending.camera &&
                           N64c::CanBlendProjection(f3d->cur.camera, f3d->pending.camera, f3d->pending.cut)) {
                    need_snapshot = !matrices_equal(f3d->cur.projection, f3d->pending.projection);
                    if (!need_snapshot) {
                        const auto wb = N64c::WeaponMatrices(f3d->cur.mtx);
                        const auto wa = N64c::WeaponMatrices(f3d->pending.mtx);
                        need_snapshot = N64c::CanBlendWeapon(wb, wa) && !mtx_list_equal(wb, wa);
                    }
                }
            }
#endif
            if (mem->base && !mem->replay
#if RAGE_NATIVE_SETTINGS
                && need_snapshot
#endif
            ) {
                const size_t snap_bytes = (size_t)mem->mask + 1;
                if (f3d->snapshot.size() != snap_bytes)
                    f3d->snapshot.resize(snap_bytes);
#if RAGE_NATIVE_SETTINGS
                if (!f3d->snap_pages.empty() && f3d->snap_page_count == ((snap_bytes + 4095u) >> 12)) {
                    auto mark_span = [&](size_t phys, size_t len) {
                        if (!len || phys >= snap_bytes) return;
                        const size_t last_byte = std::min(phys + len - 1, snap_bytes - 1);
                        const size_t p0 = phys >> 12, p1 = last_byte >> 12;
                        for (size_t p = p0; p <= p1; ++p)
                            f3d->snap_pages[p >> 6] |= uint64_t(1) << (p & 63);
                    };
                    const size_t dl_phys = dl & 0x00ffffffu;
                    auto mark_sections = [&](const HudSections& secs) {
                        for (const auto& s : secs) mark_span(dl_phys + s.begin, s.source.size());
                    };
                    mark_sections(f3d->snapshot_hud);
                    mark_sections(f3d->snapshot_world);
                    mark_sections(f3d->snapshot_menu);
                    mark_sections(f3d->snapshot_full_wide);
                    mark_sections(f3d->snapshot_menu_font);
                    if (f3d->capture_projection) {
                        const auto p = reinterpret_cast<const uint8_t*>(f3d->capture_projection);
                        if (p >= mem->base && p < mem->base + snap_bytes)
                            mark_span((size_t)(p - mem->base), 64);
                    }
                    uint8_t* dst = f3d->snapshot.data();
                    const size_t page_count = f3d->snap_page_count;
                    size_t p = 0;
                    while (p < page_count) {
                        const size_t wi = p >> 6;
                        const uint64_t w = f3d->snap_pages[wi] >> (p & 63);
                        if (!w) {
                            p = (wi + 1) << 6;
                            continue;
                        }
                        if (!(w & 1)) {
                            p += (size_t)ctz64(w);
                            continue;
                        }
                        const size_t run_start = p;
                        while (p < page_count && ((f3d->snap_pages[p >> 6] >> (p & 63)) & 1u))
                            ++p;
                        const size_t off = run_start << 12;
                        const size_t end = std::min(p << 12, snap_bytes);
                        std::memcpy(dst + off, mem->base + off, end - off);
                    }
                } else {
                    std::memcpy(f3d->snapshot.data(), mem->base, snap_bytes);
                }
#else
                std::memcpy(f3d->snapshot.data(), mem->base, snap_bytes);
#endif
                f3d->snapshot_mem = { f3d->snapshot.data(), mem->mask, 0 };
            }
        }
        task.commands = stats->commands;
        task.lists = stats->lists;
#if RAGE_NATIVE_SETTINGS
        task.writes_inherited_color = stats->writes_inherited_color != 0;
        if (task.writes_inherited_color) f3d->replays.Invalidate(task.inherited_surface);
#else
        task.writes_inherited_color = stats->draws_before_color_image != 0;
#endif
        task.mtx_end = f3d->pending.mtx.size();
        f3d->pending.AddTask(task);
    }
    return commands;
}
#if RAGE_NATIVE_SETTINGS
static void purge_snapshot_textures(N64cF3d* f3d);
#endif
extern "C" void n64c_f3d_unlock(N64cF3d* f3d, int on)
{
    FpMasked fp_masked;
    f3d->unlock = on != 0;
    f3d->pending = {};
    f3d->cur = {};
    f3d->prev = {};
    f3d->have_cur = f3d->interp = false;
#if RAGE_NATIVE_SETTINGS
    purge_snapshot_textures(f3d);
    ++f3d->texture_epoch;
    f3d->active_replay = nullptr;
    f3d->replays.Clear();
    f3d->sub_cache = {};
    f3d->pending_deferred = false;
    f3d->needs_live_warm = false;
    f3d->frame_menu = f3d->last_menu = false;
    f3d->menu_cover.InvalidateCache();
#endif
}
// Remove one texture cache entry and unbind it, so its next use decodes its source again.
static Fast::TextureCacheMap::iterator drop_texture(N64cF3d* f3d, Fast::TextureCacheMap::iterator it)
{
    auto& cache = f3d->interpreter->mTextureCache;
    for (auto& bound : f3d->interpreter->mRenderingState.mTextures)
        if (bound == &*it)
            bound = nullptr;
    cache.lru.erase(it->second.lru_location);
    cache.free_texture_ids.push_back(it->second.texture_id);
    return cache.map.erase(it);
}
// Fast3D caches textures by address, and the copy of game memory has the same addresses for every frame: before the
// game's next tasks run, drop the cache entries the interpolated draws made, so the cache is what it would be without
// them (a texture the game rewrote in place is reloaded for the next frame's draws, and the game's own pictures are
// the same with the unlock on or off).
static void purge_snapshot_textures(N64cF3d* f3d)
{
#if RAGE_NATIVE_SETTINGS
    if (!f3d->has_snapshot_textures) return;
    f3d->has_snapshot_textures = false;
    if (!f3d->active_replay) return;
    const auto& snapshot = f3d->active_replay->snapshot;
    if (snapshot.empty())
        return;
    const uint8_t *lo = snapshot.data(), *hi = lo + snapshot.size();
#else
    if (f3d->snapshot.empty())
        return;
    const uint8_t *lo = f3d->snapshot.data(), *hi = lo + f3d->snapshot.size();
#endif
    auto& cache = f3d->interpreter->mTextureCache;
    for (auto it = cache.map.begin(); it != cache.map.end();)
        it = it->first.texture_addr >= lo && it->first.texture_addr < hi ? drop_texture(f3d, it) : std::next(it);
}
extern "C" void n64c_f3d_group_begin(N64cF3d* f3d)
{
    FpMasked fp_masked;
    f3d->pending = {};
#if RAGE_NATIVE_SETTINGS
    f3d->pending_deferred = false;
#endif
    if (f3d->unlock) {
        auto context = f3d->window->TryUseContext();
        if (context)
            purge_snapshot_textures(f3d);
    }
}
#if !RAGE_NATIVE_SETTINGS
// The two groups draw the same scene when every task has the same list and command counts and the matrices are the
// same sequence of kinds; then the matrix at one position in one is the same object's in the other.
static bool same_shape(const Group& a, const Group& b)
{
    if (!a.Single() || !b.Single() || a.mtx.size() != b.mtx.size() || a.mtx.empty())
        return false;
    for (size_t i = 0; i < a.tasks.size(); i++)
        if (a.tasks[i].writes_inherited_color != b.tasks[i].writes_inherited_color ||
            a.tasks[i].commands != b.tasks[i].commands || a.tasks[i].lists != b.tasks[i].lists ||
            a.tasks[i].mtx_begin != b.tasks[i].mtx_begin)
            return false;
    for (size_t i = 0; i < a.mtx.size(); i++)
        if (a.mtx[i].params != b.mtx[i].params)
            return false;
    return true;
}
#endif
#if RAGE_NATIVE_SETTINGS
static bool same_task_topology(const Group& a, const Group& b)
{
    return a.Single() && b.Single() && a.tasks.front().commands == b.tasks.front().commands &&
           a.tasks.front().lists == b.tasks.front().lists;
}
#endif
extern "C" int n64c_f3d_group_end(N64cF3d* f3d)
{
    FpMasked fp_masked;
    if (f3d->pending.task_count == 0)
        return 0;
    const bool had = f3d->have_cur;
    f3d->prev = std::move(f3d->cur);
    f3d->cur = std::move(f3d->pending);
    f3d->cur.surface = f3d->surface;
    f3d->pending = {};
    f3d->have_cur = true;
#if RAGE_NATIVE_SETTINGS
    const auto& prev = f3d->prev;
    const auto& cur = f3d->cur;
    const auto previous_menu = prev.menu_presentation;
    const auto current_menu = cur.menu_presentation;
    const bool same_menu = f3d->last_menu && f3d->frame_menu && previous_menu.context == current_menu.context &&
                           previous_menu.owner == current_menu.owner;
    f3d->interp = false;
    bool blend_projection = false, blend_matrices = false, blend_weapon = false;
    std::vector<MtxRec> weapon_before, weapon_after;
    if (had && f3d->snapshot_possible && prev.Single() && cur.Single()) {
        if (same_menu) {
            // The 3D parts of a menu move on the display's clock. The widgets change on the game's own frames.
            if (same_task_topology(prev, cur) && N64c::SameMatrixKinds(prev.mtx, cur.mtx)) {
                blend_matrices = true;
                f3d->interp = true;
            }
        } else if (!prev.tasks.front().writes_inherited_color && !cur.tasks.front().writes_inherited_color) {
            blend_projection = N64c::CanBlendProjection(prev.camera, cur.camera, cur.cut);
            f3d->interp = blend_projection;
            if (blend_projection) {
                weapon_before = N64c::WeaponMatrices(prev.mtx);
                weapon_after = N64c::WeaponMatrices(cur.mtx);
                blend_weapon = N64c::CanBlendWeapon(weapon_before, weapon_after);
            }
        }
    }
    if (f3d->interp && cur.surface) {
        auto& picture = f3d->replays.Replace(cur.surface);
        picture.serial = ++f3d->replay_serial;
        picture.texture_epoch = f3d->texture_epoch;
        picture.surface = cur.surface;
        picture.guest_base = f3d->snapshot_guest_base;
        picture.task = cur.tasks.front();
        if (f3d->snapshot_mem.base) {
            picture.snapshot.swap(f3d->snapshot);
            picture.has_snapshot = true;
        } else {
            picture.has_snapshot = false;
        }
        picture.hud = std::move(f3d->snapshot_hud);
        picture.world = std::move(f3d->snapshot_world);
        picture.menu = std::move(f3d->snapshot_menu);
        picture.full_wide = std::move(f3d->snapshot_full_wide);
        picture.menu_font = std::move(f3d->snapshot_menu_font);
        picture.menu_presentation = current_menu;
        picture.rdp = f3d->rdp_start;
        picture.rsp = f3d->rsp_start;
        picture.previous_projection = prev.projection;
        picture.projection = cur.projection;
        picture.blend_projection = blend_projection;
        picture.blend_matrices = blend_matrices;
        picture.blend_weapon = blend_weapon;
        picture.surface_rendered = !f3d->pending_deferred;
        f3d->pending_deferred = false;
        picture.previous_weapon = std::move(weapon_before);
        picture.current_weapon = std::move(weapon_after);
        if (blend_matrices) {
            picture.previous_mtx = prev.mtx;
            picture.current_mtx = cur.mtx;
        } else {
            picture.previous_mtx.clear();
            picture.current_mtx.clear();
        }
    } else if (f3d->pending_deferred && cur.surface && f3d->snapshot_mem.base) {
        f3d->pending_deferred = false;
        ReplayPicture tmp{};
        tmp.surface = cur.surface;
        tmp.texture_epoch = f3d->texture_epoch;
        tmp.guest_base = f3d->snapshot_guest_base;
        tmp.task = cur.tasks.front();
        tmp.has_snapshot = true;
        tmp.snapshot.swap(f3d->snapshot);
        tmp.hud = std::move(f3d->snapshot_hud);
        tmp.world = std::move(f3d->snapshot_world);
        tmp.menu = std::move(f3d->snapshot_menu);
        tmp.full_wide = std::move(f3d->snapshot_full_wide);
        tmp.menu_font = std::move(f3d->snapshot_menu_font);
        tmp.menu_presentation = current_menu;
        tmp.rdp = f3d->rdp_start;
        tmp.rsp = f3d->rsp_start;
        tmp.surface_rendered = false;
        (void)materialize_replay(f3d, tmp);
        tmp.snapshot.swap(f3d->snapshot);
    } else {
        f3d->pending_deferred = false;
    }
    f3d->last_menu = f3d->frame_menu;
    f3d->frame_menu = false;
#else
    f3d->interp = had && f3d->snapshot_mem.base && same_shape(f3d->prev, f3d->cur);
    if (f3d->interp)
        ++f3d->group_serial;
#endif
    return 1 | (f3d->interp ? 2 : 0);
}
extern "C" uint64_t n64c_f3d_interp_select(N64cF3d* f3d, [[maybe_unused]] uint32_t physical,
                                           [[maybe_unused]] int sequence)
{
#if RAGE_NATIVE_SETTINGS
    f3d->active_replay = N64c::ReplayToShow(f3d->replays, physical, sequence != 0);
    return f3d->active_replay ? f3d->active_replay->serial : 0;
#else
    // The 1:1 edition draws the latest group again when it shows the same scene as the one before: its serial is the
    // group's, and zero when there is nothing to draw.
    return f3d->interp ? f3d->group_serial : 0;
#endif
}
#if RAGE_NATIVE_SETTINGS
extern "C" unsigned n64c_f3d_interp_weapon_blended(const N64cF3d* f3d)
{
    return (unsigned)f3d->weapon_blended;
}
#endif
#if RAGE_NATIVE_SETTINGS
static bool materialize_replay(N64cF3d* f3d, ReplayPicture& picture)
{
    if (picture.surface_rendered)
        return true;
    if (!picture.has_snapshot || picture.snapshot.empty())
        return false;
    auto context = f3d->window->TryUseContext();
    if (!context)
        return false;
    const auto& task = picture.task;
    const bool prev_in_sub = f3d->in_sub;
    const bool prev_in_materialize = f3d->in_materialize;
    const uint32_t prev_surface = f3d->surface;
    const N64c::ScopedSetting no_capture(f3d->capture, static_cast<decltype(f3d->capture)>(nullptr));
    f3d->in_sub = false;
    f3d->in_materialize = true;
    f3d->sub_cache.serial = 0;
    f3d->sub_cache.root = nullptr;
    n64c_dl_arena_reset(&f3d->sub_arena);
    f3d->sub_arena.other_mode_h = task.other_mode_h;
    f3d->sub_arena.scissor_lry = task.scissor_lry;
    f3d->sub_arena.zimg_phys = task.zimg_phys;
    f3d->sub_arena.zimg_known = task.zimg_known;
    N64cDlStats stats = {};
    const SubPlan plan = {picture, 1.0f, true};
    auto& rdp = *f3d->interpreter->mRdp;
    auto& rsp = *f3d->interpreter->mRsp;
    const N64cGfxMem memory = {picture.snapshot.data(), (uint32_t)(picture.snapshot.size() - 1), 0};
    const auto snapshot_address = [&](const uint8_t* address) {
        const auto offset = reinterpret_cast<uintptr_t>(address) - picture.guest_base;
        return offset < picture.snapshot.size() ? memory.base + offset : address;
    };
    const auto prev_tex0 = f3d->interpreter->mRenderingState.mTextures[0];
    const auto prev_tex1 = f3d->interpreter->mRenderingState.mTextures[1];
    const bool reuse_live = picture.texture_epoch == f3d->texture_epoch && picture.guest_base != 0;
    int drawn = 0;
    {
        const N64c::ScopedSetting picture_rdp(rdp, picture.rdp);
        const N64c::ScopedSetting picture_rsp(rsp, picture.rsp);
        rdp.texture_to_load.addr = snapshot_address(rdp.texture_to_load.addr);
        for (unsigned i = 0; i < 2; ++i) {
            const uint8_t* orig_addr = rdp.loaded_texture[i].addr;
            rdp.loaded_texture[i].addr = snapshot_address(orig_addr);
            rdp.palette_dram_addr[i] = snapshot_address(rdp.palette_dram_addr[i]);
            const auto* bound = f3d->interpreter->mRenderingState.mTextures[i];
            if (orig_addr && (!reuse_live || !bound || bound->first.texture_addr != orig_addr))
                rdp.textures_changed[i] = true;
        }
        drawn = render(f3d, &memory, task.dl, &f3d->sub_arena, &stats, &plan, picture.hud, picture.world, picture.menu,
                       picture.full_wide, picture.menu_font, nullptr);
    }
    if (f3d->interpreter->mRenderingState.mTextures[0] != prev_tex0)
        rdp.textures_changed[0] = true;
    if (f3d->interpreter->mRenderingState.mTextures[1] != prev_tex1)
        rdp.textures_changed[1] = true;
    f3d->in_sub = prev_in_sub;
    f3d->in_materialize = prev_in_materialize;
    f3d->surface = prev_surface;
    if (drawn > 0 && !stats.bad && !stats.unknown) {
        picture.surface_rendered = true;
        return true;
    }
    return false;
}
#endif

static int interp_draw_render(N64cF3d* f3d, float alpha)
{
#if RAGE_NATIVE_SETTINGS
    auto* picture = f3d->active_replay;
    if (!picture || !picture->serial || !picture->has_snapshot || picture->snapshot.empty()) return 0;
#else
    if (!f3d->unlock || !f3d->have_cur || !f3d->interp)
        return 0;
#endif
    f3d->interp_uses_game_surface = false;
    auto context = f3d->window->TryUseContext();
    if (!context)
        return 0;
#if RAGE_NATIVE_SETTINGS
    const auto& task = picture->task;
#else
    const TaskRec& task = f3d->cur.tasks.front();
#endif
    f3d->in_sub = true;
    f3d->sub_surface = 0;
#if !RAGE_NATIVE_SETTINGS
    n64c_dl_arena_reset(&f3d->sub_arena);
    f3d->sub_arena.other_mode_h = task.other_mode_h;
    f3d->sub_arena.scissor_lry = task.scissor_lry;
    f3d->sub_arena.zimg_phys = task.zimg_phys;
    f3d->sub_arena.zimg_known = task.zimg_known;
#endif
    N64cDlStats stats = {};
#if RAGE_NATIVE_SETTINGS
    const SubPlan plan = { *picture, alpha, false };
    auto& rdp = *f3d->interpreter->mRdp;
    auto& rsp = *f3d->interpreter->mRsp;
    const N64cGfxMem memory = {picture->snapshot.data(), (uint32_t)(picture->snapshot.size() - 1), 0};
    const auto snapshot_address = [&](const uint8_t* address) {
        const auto offset = reinterpret_cast<uintptr_t>(address) - picture->guest_base;
        return offset < picture->snapshot.size() ? memory.base + offset : address;
    };
    const auto prev_tex0 = f3d->interpreter->mRenderingState.mTextures[0];
    const auto prev_tex1 = f3d->interpreter->mRenderingState.mTextures[1];
    const bool reuse_live = picture->texture_epoch == f3d->texture_epoch && picture->guest_base != 0;
    int drawn;
    {
        // The interpreter draws the picture from the RDP and RSP state it had then. The live state is back when the
        // draw ends, whichever way it ends.
        const N64c::ScopedSetting picture_rdp(rdp, picture->rdp);
        const N64c::ScopedSetting picture_rsp(rsp, picture->rsp);
        rdp.texture_to_load.addr = snapshot_address(rdp.texture_to_load.addr);
        for (unsigned i = 0; i < 2; ++i) {
            const uint8_t* orig_addr = rdp.loaded_texture[i].addr;
            rdp.loaded_texture[i].addr = snapshot_address(orig_addr);
            rdp.palette_dram_addr[i] = snapshot_address(rdp.palette_dram_addr[i]);
            const auto* bound = f3d->interpreter->mRenderingState.mTextures[i];
            if (orig_addr && (!reuse_live || !bound || bound->first.texture_addr != orig_addr))
                rdp.textures_changed[i] = true;
        }
        drawn = render(f3d, &memory, task.dl, &f3d->sub_arena, &stats, &plan,
                       picture->hud, picture->world, picture->menu, picture->full_wide, picture->menu_font, nullptr);
    }
    if (f3d->interpreter->mRenderingState.mTextures[0] != prev_tex0)
        rdp.textures_changed[0] = true;
    if (f3d->interpreter->mRenderingState.mTextures[1] != prev_tex1)
        rdp.textures_changed[1] = true;
    f3d->in_sub = false;
    const char* cause = drawn <= 0 ? "the replay drew nothing"
                        : stats.bad ? "the display list has a command the translation marked bad"
                        : stats.unknown ? "the display list has a command the translation does not know"
                        : f3d->sub_surface != picture->surface ? "the replay drew into another colour image than the game's"
                        : nullptr;
    if (cause) {
        if (f3d->sub_cache.serial == picture->serial) {
            f3d->sub_cache.serial = 0;
            f3d->sub_cache.root = nullptr;
        }
        picture->serial = 0;
        replay_refused(cause);
    }
    return cause == nullptr;
#else
    const SubPlan plan = { &f3d->prev, &f3d->cur, alpha };
    *f3d->interpreter->mRdp = f3d->rdp_start;
    *f3d->interpreter->mRsp = f3d->rsp_start;
    const int drawn = render(f3d, &f3d->snapshot_mem, task.dl, &f3d->sub_arena, &stats, &plan);
    *f3d->interpreter->mRdp = f3d->rdp_end;
    *f3d->interpreter->mRsp = f3d->rsp_end;
    f3d->in_sub = false;
    return drawn > 0 && !stats.unknown && f3d->sub_surface;
#endif
}
extern "C" int n64c_f3d_interp_draw(N64cF3d* f3d, float alpha)
{
    FpMasked fp_masked;
#if RAGE_NATIVE_SETTINGS
    auto* picture = f3d->active_replay;
    if (!picture || !picture->serial) return 0;
    // At alpha >= 1.0 (or when every blended matrix matches the prior frame), the interpolated
    // picture is identical to the game's unblended surface: materialize it lazily if deferred, then reuse it.
    if ((alpha >= 1.0f || replay_is_static(*picture)) && f3d->surfaces.count(picture->surface) > 0) {
        if (!picture->surface_rendered && !materialize_replay(f3d, *picture))
            return 0;
        f3d->interp_uses_game_surface = true;
        f3d->sub_surface = picture->surface;
        f3d->weapon_blended = picture->blend_weapon ? picture->current_weapon.size() : 0;
        if (f3d->trace_cursor) {
            const auto found = f3d->surface_cursors.find(picture->surface);
            f3d->cursor = found == f3d->surface_cursors.end() ? std::array<int, 2>{{-1, -1}} : found->second;
        }
        return 1;
    }
#else
    if (!f3d->unlock || !f3d->have_cur || !f3d->interp)
        return 0;
#endif
    return interp_draw_render(f3d, alpha);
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
#if RAGE_NATIVE_SETTINGS
    if (auto* picture = f3d->replays.Find(phys); picture && !picture->surface_rendered)
        (void)materialize_replay(f3d, *picture);
#endif
    return read_scanout(f3d, f3d->surfaces, phys, rgba, w, h, rows);
}
// Debug check: the interpolated draw at alpha 1 must be the game's own picture of the same frame.
extern "C" int n64c_f3d_interp_check(N64cF3d* f3d, uint32_t w, uint32_t h, uint32_t* drawn_out, uint32_t* game_out)
{
    FpMasked fp_masked;
#if RAGE_NATIVE_SETTINGS
    const uint32_t game_surface = f3d->active_replay ? f3d->active_replay->surface : 0;
    if (f3d->active_replay && !f3d->active_replay->surface_rendered && !materialize_replay(f3d, *f3d->active_replay))
        return -1;
    if (f3d->interp_uses_game_surface && f3d->active_replay && f3d->active_replay->has_snapshot &&
        !f3d->active_replay->snapshot.empty()) {
        if (!interp_draw_render(f3d, 1.0f))
            return -1;
    }
#else
    const uint32_t game_surface = f3d->cur.surface;
#endif
    if (!f3d->sub_surface || !game_surface || !w || !h)
        return -1;
    const auto& drawn_map = f3d->interp_uses_game_surface ? f3d->surfaces : f3d->sub_surfaces;
    std::vector<uint32_t> drawn((size_t)w * h), game((size_t)w * h);
    if (!read_surface(f3d, drawn_map, f3d->sub_surface, drawn.data(), w, h, 0) ||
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
    if (differing)
        std::fprintf(stderr, "f3d-check: differing=%d game surface 0x%08x drawn surface 0x%08x tasks=%zu matrices=%zu\n",
                     differing, game_surface, f3d->sub_surface, (size_t)f3d->cur.task_count, f3d->cur.mtx.size());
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
    return f3d->sub_surface && read_scanout(f3d, map, f3d->sub_surface, rgba, w, h, 0);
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
        void main() {
            gl_Position = vec4(position.xy, 0.0, 1.0);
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

static void draw_native_command_list(N64cF3d* f3d, uint32_t ww, uint32_t wh, const R_CommandList& list)
{
    if (!prepare_native_overlay(f3d))
        return;
    f3d->renderer->StartDrawToFramebuffer(0, 1);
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
            glScissor(pass.scissor.x, (GLint)wh - pass.scissor.y - (GLint)pass.scissor.height,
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
}

static void compose_native_overlays(N64cF3d* f3d, uint32_t ww, uint32_t wh)
{
    if (!ww || !wh)
        return;
    if (n64c_native_render_has_pending()) {
        N64cNativeRenderScratch scratch{};
        R_CommandList list{};
        R_RenderStats stats{};
        if (n64c_native_render_consume_command_list(ww, wh, &scratch, &list, &stats))
            draw_native_command_list(f3d, ww, wh, list);
    }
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
#if RAGE_NATIVE_SETTINGS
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
#endif
extern "C" void n64c_f3d_vi_scanout(N64cF3d* f3d, N64cF3dScanout scanout) { f3d->scanout = scanout; }
extern "C" void n64c_f3d_widescreen(N64cF3d* f3d, int on)
{
    f3d->widescreen = on != 0;
#if RAGE_NATIVE_SETTINGS
    if (f3d->interpreter) {
        const auto& size = f3d->interpreter->mCurDimensions;
        const float wide_k = f3d->widescreen ? N64c::WideScaleX(size.width, size.height) : 1.0f;
        n64c_menu_wide_pak_extend(N64c::PakExtend(wide_k));
    }
#endif
}

#if RAGE_NATIVE_SETTINGS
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

static void panel_point(const void* root, const void* cursor, HudSection::Panel kind, N64c::WidePanel span)
{
    const uintptr_t base = (uintptr_t)root, at = (uintptr_t)cursor;
    if (!base)
        return;
    if (at < base || (at - base) % 8)
        view_span_stop("a split screen panel does not lie on a whole command of its list");
    HudSection section = { at - base, {} };
    section.panel = kind;
    section.panel_span = span;
    section.begin_marker = section.end_marker =
        kind == HudSection::Panel::End ? N64c::kPanelEnd : N64c::kPanelBeginBase;
    std::lock_guard<std::mutex> lock(hud_sections_mutex);
    auto& sections = hud_sections[base];
    if (!sections.empty() && section.begin < sections.back().begin + sections.back().source.size())
        sections.clear();
    sections.push_back(std::move(section));
}

extern "C" void n64c_f3d_panel_begin(const void* root, const void* cursor, int viewport_count, float left, float right)
{
    if (viewport_count <= 1)
        return;
    if (panel_open)
        view_span_stop("a split screen panel opened inside another panel");
    panel_open = true;
    panel_point(root, cursor, HudSection::Panel::Begin, {left, right, true});
}

extern "C" void n64c_f3d_panel_end(const void* root, const void* cursor, int viewport_count)
{
    if (viewport_count <= 1 && !panel_open)
        return;
    if (!panel_open)
        view_span_stop("a split screen panel closed with none open");
    panel_open = false;
    panel_point(root, cursor, HudSection::Panel::End, {});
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
                          std::move(menu_build.items), 0, 0, menu_build.frame_edges,
                          std::move(menu_build.pak_spans), menu_build.cursor_x, menu_build.cursor_y};
    section.art = std::move(menu_build.art);
    std::lock_guard<std::mutex> lock(hud_sections_mutex);
    auto& sections = menu_sections[list];
    if (!sections.empty() && section.begin < sections.back().begin + sections.back().source.size())
        sections.clear();
    sections.push_back(std::move(section));
}
#endif

#if RAGE_NATIVE_SETTINGS
// Zoom the rock the cartridge has just drawn over the whole surface (f3d_menu_cover.h).
static void draw_menu_cover(const MenuCoverDraw& draw)
{
    auto* f3d = draw.renderer;
    const auto& [id, surface] = *f3d->interpreter->mActiveFrameBuffer;
    const uint32_t width = surface.applied_width, height = surface.applied_height;
    if (!width || !height)
        return;
    const auto view = g_surface_views.find(id);
    const float k = view != g_surface_views.end() ? view->second.aspect_scale : 1.0f;
    // The surface is presented to the window with its own stretch (1920x1110 to 1920x1080, 1440x1110 to 1440x1080),
    // so the zoom covers the presented destination aspect, as the Title's CoverSource does, not the surface's.
    uint32_t window_width = 0, window_height = 0;
    f3d->window->GetOutputDimensions(&window_width, &window_height);
    const auto target = N64c::MenuCoverTarget(f3d->widescreen, window_width, window_height, width, height, draw.enhanced);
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
    f3d->menu_cover.Draw(pass, draw.title_backdrop, cache_key, &state);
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
#endif

#if RAGE_NATIVE_SETTINGS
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
#endif

static int present_picture(N64cF3d* f3d, const std::map<uint32_t, int>& surfaces, uint32_t phys, const char* text,
                           bool events);

static int present(N64cF3d* f3d, const std::map<uint32_t, int>& surfaces, uint32_t phys, const char* text, bool events)
{
    const auto start = std::chrono::steady_clock::now();
    const int shown = present_picture(f3d, surfaces, phys, text, events);
    g_task_cost.present += ms_since(start);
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
#if RAGE_NATIVE_SETTINGS
        clear_whole_window(f3d, ww, wh);
#else
        f3d->renderer->ClearFramebuffer(true, false);
#endif
    };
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
#if RAGE_NATIVE_SETTINGS
            const bool fill = f3d->widescreen;
            const auto latched = g_surface_views.find(it->second);
            const auto presentation = latched != g_surface_views.end() && latched->second.has_presentation
                ? latched->second.presentation : n64c_menu_presentation();
            const bool rock_page = latched != g_surface_views.end() && latched->second.rock_page;
            const bool frontend = N64c::MenuFrontendPage(presentation.context, rock_page);
#else
            const bool fill = false;
            const bool frontend = false;
#endif
#if defined(__ANDROID__) || RAGE_NATIVE_SETTINGS
            const bool mobile = true;
#else
            const bool mobile = false;
#endif
            auto dest = N64c::FitPresentation(ww, wh, f3d->widescreen, fill, mobile);
            {
                // One line per change of the picture's shape: the backend, the drawable, the game surface, the render
                // scale and the widescreen fill (on Android this reaches logcat, android_game.c).
                static uint64_t reported_shape = 0;
                const uint64_t shape = ((uint64_t)ww << 48) ^ ((uint64_t)wh << 32) ^ ((uint64_t)fb.applied_width << 16) ^
                                       (uint64_t)fb.applied_height ^ ((uint64_t)f3d->window->RenderScale() << 40) ^
                                       (fill ? 1ull << 63 : 0);
                if (shape != reported_shape) {
                    reported_shape = shape;
                    const char* backend = n64c_f3d_last_renderer();
                    std::fprintf(stderr,
                                 "boot-present: renderer=%s drawable=%ux%u surface=%ux%u render_scale=%d widescreen=%d "
                                 "fill=%d k=%.4f dest=%u,%u %ux%u\n",
                                 backend && backend[0] ? backend : "unknown", ww, wh, fb.applied_width, fb.applied_height,
                                 f3d->window->RenderScale(), f3d->widescreen ? 1 : 0, fill ? 1 : 0,
                                 N64c::WideScaleX(ww, wh), dest.x, dest.y, dest.width, dest.height);
                }
            }
            if (dest.width != ww && !f3d->widescreen) {
                sw = std::max(1u, ScaleExtent(fb.applied_width, dest.width, ww));
                sx = (fb.applied_width - sw) / 2;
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
#if RAGE_NATIVE_SETTINGS
            if (fill && !frontend && scanout.source_width && matched_source)
                N64c::ExcludeViewportOutline(fb.applied_height, fb.orig_height, sy, sh);
#endif
            // Widescreen play expands only the active source. Readback keeps the VI intact.
            if (!fill)
                N64c::FitViPresentation(dest, left, right, N64C_VI_TICKS, top, bottom);
#if RAGE_NATIVE_SETTINGS
            bool compose_title = false;
            N64c::MenuArea title_art{};
            if (frontend) {
                const auto view = g_surface_views.find(it->second);
                const float k = view == g_surface_views.end() ? 1.0f : view->second.aspect_scale;
                const float width = (float)fb.applied_width;
                const auto menu = N64c::WideFrameSpan(0.0f, width, width, k);
                const auto& config = N64c::MenuConfig(presentation.context, presentation.owner);
                const auto frame = N64c::FrameMenu(ww, wh, fb.applied_width, fb.applied_height, menu,
                                                  presentation.enhanced &&
                                                      (f3d->widescreen || config.registered));
                sx = frame.source.x;
                sy = frame.source.y;
                sw = frame.source.width;
                sh = frame.source.height;
                dest = frame.destination;
                if (N64c::CropOriginalPage(config)) {
                    const bool cover = N64c::FillOriginalPage(config, presentation.enhanced,
                                                              presentation.remastered_look, f3d->widescreen);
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
                        dest = {0, 0, ww, wh};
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
#endif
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
                const bool vertical_map = fill || ky > 1.0f;
                const float scale = vertical_map ? (float)dh / sh : 1.0f;
                const float menu_y = (float)(wh - dy - dh) + (vertical_map ? (vmenu.x - sy) * scale : 0.0f);
                const float menu_height = vertical_map ? vmenu.w * scale : (float)dh;
                pointer = {span.x, menu_y, span.w, menu_height};
#if RAGE_NATIVE_SETTINGS
                // A zoomed menu section shows the game's widgets larger than the game placed them.
                n64c_menu_pointer_zoom(view == g_surface_views.end() ? 1.0f : view->second.menu_zoom);
                const float pak_extend =
                    (view != g_surface_views.end() && view->second.pak_wide) ? N64c::PakExtend(k) : 0.0f;
                n64c_menu_pointer_pak_extend(pak_extend);
#endif
                n64c_menu_pointer_view(N64C_POINTER_GAME, pointer, ww, wh,
                                       frontend ? N64C_RASTER_FRONTEND : N64C_RASTER_PICTURE);
            }
            const bool vi = scanout.source_width && matched_source;
            // RGB5551 VI dither restoration applies only to surfaces that received 5-bit dithered
            // native raster pixels; native 24-bit RGB8 Fast3D surfaces are already full precision.
#if RAGE_NATIVE_SETTINGS
            const bool native_dither = latched != g_surface_views.end() && latched->second.native_dither;
            const bool restore = vi && (scanout.control & 0x10003u) == 0x10002u && native_dither;
#else
            const bool restore = vi && (scanout.control & 0x10003u) == 0x10002u;
#endif
            // Only clear the window when scanout leaves uncovered margins (letterbox/pillarbox).
            if (dx != 0 || dy != 0 || dw != ww || dh != wh)
                ensure_clear();
#if RAGE_NATIVE_SETTINGS
            const float brightness_gamma = N64c::BrightnessGamma(f3d->brightness.load(std::memory_order_relaxed));
#else
            const float brightness_gamma = 1.0f;
#endif
            bool copied = false;
#if RAGE_NATIVE_SETTINGS
            if (compose_title && dw && dh) {
                const N64c::TitleComposeSource source{
                    (GLuint)(uintptr_t)f3d->target_sync->GetFramebufferTextureId(it->second), fb.applied_width,
                    fb.applied_height, title_art, f3d->menu_cover.Texture()};
                const auto cover_fade =
                    view != g_surface_views.end() ? view->second.cover_fade : N64c::CoverFade{};
                copied = f3d->title_compose.Draw(source, ww, wh, brightness_gamma, cover_fade);
            }
#endif
            if (!copied && vi && dw && dh && (restore || N64c::NeedsAreaAverage(sw, sh, dw, dh))) {
                const auto texture = (GLuint)(uintptr_t)f3d->target_sync->GetFramebufferTextureId(it->second);
#if RAGE_NATIVE_SETTINGS
                const auto gl = f3d->renderer->GetTrackedGlState();
                const bool scissor = gl.scissor_enabled;
                N64c::F3dBlitGlState blit_state{gl.program, gl.vao, gl.active_unit, gl.tex0, 0,
                                                {gl.viewport[0], gl.viewport[1], gl.viewport[2], gl.viewport[3]},
                                                gl.blend, gl.depth, false};
                const N64c::F3dBlitGlState* tracked_blit = &blit_state;
#else
                const bool scissor = glIsEnabled(GL_SCISSOR_TEST);
                const N64c::F3dBlitGlState* tracked_blit = nullptr;
#endif
                if (scissor)
                    glDisable(GL_SCISSOR_TEST);
                copied = f3d->scanout_area.Draw(texture, {(GLint)sx, (GLint)sy, (GLint)sw, (GLint)sh},
                                                {(GLint)dx, (GLint)dy, (GLint)dw, (GLint)dh}, true,
                                                restore,
                                                std::max(1u, ScaleExtent(fb.applied_width, 1, fb.orig_width)),
                                                std::max(1u, ScaleExtent(fb.applied_height, 1, fb.orig_height)),
                                                nullptr, brightness_gamma, tracked_blit);
                if (scissor)
                    glEnable(GL_SCISSOR_TEST);
            }
#if RAGE_NATIVE_SETTINGS
            if (!copied && dw && dh && brightness_gamma != 1.0f) {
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
                if (scissor)
                    glEnable(GL_SCISSOR_TEST);
            }
#endif
            if (!copied && dw && dh) {
                f3d->renderer->CopyFramebuffer(0, it->second, (int)sx, (int)sy, (int)(sx + sw), (int)(sy + sh),
                                              (int)dx, (int)dy, (int)(dx + dw), (int)(dy + dh)
#if RAGE_NATIVE_SETTINGS
                                              , vi && N64c::InterpolatesVi(sw, sh, dw, dh)
#endif
                                              );
                copied = true;
            }
            presented_surface = copied;
        }
    }
    if (!presented_surface)
        ensure_clear();
#if RAGE_NATIVE_SETTINGS
    n64c_menu_render_size(render_width, render_height);
#endif
    compose_native_overlays(f3d, ww, wh);
    if (text) {
        f3d->renderer->StartDrawToFramebuffer(0, 1); // CopyFramebuffer may leave its source bound
        status_text(ww, wh, text);
    } else if (!f3d->overlay.empty()) {
        f3d->renderer->StartDrawToFramebuffer(0, 1);
        status_text(ww, wh, f3d->overlay.c_str(), f3d->overlay_selected, f3d->overlay_scale, f3d->overlay_selected >= 0);
    }
#if RAGE_NATIVE_SETTINGS
    if (f3d->trace_cursor)
        hash_window_tiles(f3d, ww, wh);
#endif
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
    f3d->window->SwapBuffersBegin();
    gl_check_hot(f3d, "present SwapBuffers");
    if (f3d->gl_check_frames < 4) ++f3d->gl_check_frames;
    return f3d->window->IsRunning() ? 1 : 0;
}
extern "C" int n64c_f3d_present(N64cF3d* f3d, uint32_t phys)
{
    FpMasked fp_masked;
    __atomic_add_fetch(&g_presents, 1, __ATOMIC_RELAXED);
#if RAGE_NATIVE_SETTINGS
    if (auto* picture = f3d->replays.Find(phys); picture && !picture->surface_rendered)
        (void)materialize_replay(f3d, *picture);
    if (f3d->trace_cursor) {
        const auto found = f3d->surface_cursors.find(phys);
        f3d->shown_cursor = found == f3d->surface_cursors.end() ? std::array<int, 2>{{-1, -1}} : found->second;
    }
#endif
    return present(f3d, f3d->surfaces, phys, nullptr, false);
}
// Interpolated pictures share the VI loop's pre-step event pump.
extern "C" int n64c_f3d_interp_present(N64cF3d* f3d)
{
    FpMasked fp_masked;
    __atomic_add_fetch(&g_presents, 1, __ATOMIC_RELAXED);
#if RAGE_NATIVE_SETTINGS
    f3d->shown_cursor = f3d->cursor;
#endif
    const auto& map = f3d->interp_uses_game_surface ? f3d->surfaces : f3d->sub_surfaces;
    return present(f3d, map, f3d->sub_surface, nullptr, false);
}
extern "C" void n64c_f3d_context_bind(N64cF3d* f3d, int bind)
{
    if (f3d && f3d->window)
        f3d->window->BindContext(bind != 0);
}
#if RAGE_NATIVE_SETTINGS
extern "C" void n64c_f3d_shown_cursor(const N64cF3d* f3d, int* x, int* y)
{
    *x = f3d->shown_cursor[0];
    *y = f3d->shown_cursor[1];
}
#endif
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
#if RAGE_NATIVE_SETTINGS
    if (auto* picture = f3d->replays.Find(phys); picture && !picture->surface_rendered)
        (void)materialize_replay(f3d, *picture);
#endif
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
#if RAGE_NATIVE_SETTINGS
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
#endif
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
#if RAGE_NATIVE_SETTINGS
    n64c_world_scale_size(f3d->window->RenderScale(), *render_w, *render_h, render_w, render_h);
#endif
}
extern "C" int n64c_f3d_vsync(N64cF3d* f3d, int on)
{
    auto context = f3d->window->TryUseContext();
    if (!context)
        return 0;
    return f3d->window->SetVsync(on != 0);
}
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
#if RAGE_NATIVE_SETTINGS
    if (f3d->window && f3d->window->Selection().renderer == F3D_RENDERER_SOFTWARE) return 1;
    return f3d_renderer_is_software(f3d->gl_renderer.c_str()) ? 1 : 0;
#else
    return 0;
#endif
}
extern "C" int n64c_f3d_last_deferred(const N64cF3d* f3d)
{
#if RAGE_NATIVE_SETTINGS
    return f3d && f3d->last_live_deferred ? 1 : 0;
#else
    (void)f3d;
    return 0;
#endif
}

extern "C" void n64c_f3d_close(N64cF3d* f3d)
{
    FpMasked fp_masked;
    if (!f3d)
        return;
    auto context = f3d->window->TryUseContext();
#if RAGE_NATIVE_SETTINGS
    f3d->sub_cache = {};
#endif
    n64c_dl_arena_free(&f3d->arena);
    n64c_dl_arena_free(&f3d->sub_arena);
    if (context) {
#if RAGE_NATIVE_SETTINGS
        f3d->world_target.Destroy();
        f3d->menu_cover.Destroy();
        if (f3d->menu_side_vao)
            glDeleteVertexArrays(1, &f3d->menu_side_vao);
#endif
        f3d->scanout_area.Destroy();
#if RAGE_NATIVE_SETTINGS
        f3d->brightness_blit.Destroy();
        f3d->title_compose.Destroy();
#endif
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
#if RAGE_NATIVE_SETTINGS
        if (f3d->native_raster_texture) glDeleteTextures(1, &f3d->native_raster_texture);
#endif
        f3d->interpreter->Destroy();
    }
    f3d->interpreter.reset();
    delete f3d->target_sync;
    delete f3d->renderer;
    context.Retire();
    delete f3d->window;
    delete f3d;
}
