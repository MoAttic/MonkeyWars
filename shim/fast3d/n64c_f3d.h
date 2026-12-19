/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_F3D_H
#define N64C_F3D_H
/* n64c_f3d: the port's Fast3D renderer, callable from C (the original-C boot and the replay tool).
 * Display lists go through n64c_dl first, so Fast3D only sees host pointers. Every colour image the
 * game binds (G_SETCIMG, by physical address, other than its depth image) is its own Fast3D
 * framebuffer that keeps its pixels from one task to the next, so a double-buffered game draws into
 * one while the VI shows the other, and the surface it presents can be read back. */
#include <stddef.h>
#include <stdint.h>
#include "f3d_vi_horizontal.h"
#include "../gfx/n64c_dl.h"
#include "ui/n64c_menu.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct N64cF3d N64cF3d;
typedef struct N64cF3dConfig {
    const char *shaders;     /* fast3d-shaders.o2r (Fast3D's own shader sources); NULL: beside the executable */
    const char *settings;    /* renderer settings file (created when missing); NULL: beside the executable */
    uint32_t window_w, window_h;
    uint32_t fb_w, fb_h;     /* the screen size the window maps (VI output) and the colour image height until the game sets a scissor */
    int software;            /* nonzero: render on Mesa's software EGL device when present */
    int offscreen;           /* nonzero: no visible window (SDL's offscreen video driver) */
    int trace_cursor;        /* nonzero: record the cursor tiles of each picture for the frame time trace (the debug flavour asks) */
#ifdef __cplusplus
    const char *renderer = nullptr;    /* r_renderer: auto, opengl, vulkan or software; NULL is auto */
    const char *adapter = nullptr;     /* r_adapter: auto or an adapter's name; NULL is auto */
#else
    const char *renderer;    /* r_renderer: auto, opengl, vulkan or software; NULL is auto */
    const char *adapter;     /* r_adapter: auto or an adapter's name; NULL is auto */
#endif
} N64cF3dConfig;
/* NULL when the window, GL context or shader archive cannot be opened (reason on stderr). */
N64cF3d *n64c_f3d_open(const N64cF3dConfig *config);
/* Render the list at dl from mem (one graphics task). Returns the commands translated, or -1. */
int n64c_f3d_run(N64cF3d *f3d, const N64cGfxMem *mem, uint32_t dl, N64cDlStats *stats);
int n64c_f3d_run_task(N64cF3d *f3d, const N64cGfxMem *mem, uint32_t dl, uint32_t task, N64cDlStats *stats);
/* Physical address of the colour image the latest run drew to last, 0 when it bound none. */
uint32_t n64c_f3d_surface(const N64cF3d *f3d);
/* The colour image at physical address phys as RGBA8 (red in the low byte, top row first): its top `rows` rows (the
 * ones the VI shows; 0: all) resampled bilinearly to w x h (the VI's scaling). 0 when no run has drawn to it. */
int n64c_f3d_read(N64cF3d *f3d, uint32_t phys, uint32_t *rgba, uint32_t w, uint32_t h, uint32_t rows);
/* Host presentation only. The VI's letterbox area is described relative to the HIREZ timing window:
 * top and active are line counts in that window, rows is the source extent, and source_top is
 * the first source row. A nonzero source_width identifies a VI raster with native row spacing. */
typedef struct {
    uint32_t rows, top, active, total;
    uint32_t source_top, source_width;
    uint32_t control;
    N64cF3dViHorizontal horizontal;
} N64cF3dScanout;
void n64c_f3d_vi_scanout(N64cF3d *f3d, N64cF3dScanout scanout);
/* Target aspect ratio mode (N64C_ASPECT_*: AUTO, 4:3, 16:9, 16:10, 21:9). */
void n64c_f3d_aspect_ratio(N64cF3d *f3d, int mode);
/* Legacy boolean wrapper: on != 0 selects AUTO, 0 selects 4:3. */
void n64c_f3d_widescreen(N64cF3d *f3d, int on);
/* The interpreter's commands by slot (512 of them: an opcode, or 256 plus the kind of a host marker), since the
 * process began: the nanoseconds spent, the commands run, and the draws submitted while they ran with their triangles.
 * All zero unless the environment sets N64C_OPCODE_TIMING when the renderer opens. */
/* The draws texture rectangles submitted, by cause: anything else, a texture import, a sampler change, a shader
 * change, a blend change. Zero unless N64C_OPCODE_TIMING is set. */
#define N64C_FLUSH_CAUSES 17
/* counts: the draws of texture rectangles by cause. all: every draw by cause. */
void n64c_f3d_flush_causes(uint64_t counts[N64C_FLUSH_CAUSES], uint64_t all[N64C_FLUSH_CAUSES]);
/* The texture switches that cut a batch: switches, to equal bytes under another name, to a name drawn before in the
 * task, and names drawn by tasks summed, then the tasks that drew a menu cover and the draws they made before its
 * marker, then the rocks held back for a kept cover copy and the ones played again. The first six are zero unless
 * N64C_OPCODE_TIMING is set. */
void n64c_f3d_texture_switches(uint64_t out[8]);
#define N64C_OPCODE_SLOTS 512
void n64c_f3d_opcode_times(uint64_t ns[N64C_OPCODE_SLOTS], uint64_t calls[N64C_OPCODE_SLOTS],
                           uint64_t flushes[N64C_OPCODE_SLOTS], uint64_t flush_tris[N64C_OPCODE_SLOTS]);
int n64c_f3d_msaa_supported(N64cF3d *f3d, int samples);
void n64c_f3d_advanced_video(N64cF3d *f3d, int filter, int msaa, int upscale_smooth);
void n64c_f3d_brightness(N64cF3d *f3d, int percent);
/* Show the colour image at physical address phys on the window using the current presentation area, and
 * flip. phys 0, or an address no run has drawn, shows black. Returns 0 once the window has been closed. */
int n64c_f3d_present(N64cF3d *f3d, uint32_t phys);
/* n64c_f3d_present with the port's own status text (ASCII, lines split by newlines) drawn over the image on
 * a dark panel at the top left: what the port shows when the original run cannot draw (a boot stop). */
int n64c_f3d_present_text(N64cF3d *f3d, uint32_t phys, const char *text);
/* Frame-rate unlock: engine-level transform interpolation decoupled from fixed-rate simulation.
 * Fixed simulation ticks publish previous/current 4x4 transforms for cameras, actors, held weapons,
 * projectiles, pickups, particles, ribbons and markers via r_interp. With unlock on, the renderer
 * retains the translated command stream once per tick (no RDRAM snapshot, no display-list matrix
 * guessing) and evaluates interpolated transforms at any alpha in [0, 1] across 1P to 32P+ viewports.
 * Sub-frame draws render into dedicated framebuffers, leaving game surfaces and simulation untouched.
 *   group_begin before the tick's tasks run; group_end after: returns 0 when no task ran, else 1, plus 2
 *   when the retained frame has continuous engine transforms ready for interp_draw. interp_draw(alpha)
 *   renders at alpha in [0, 1]; interp_present shows it and flips; interp_read reads it back. */
void n64c_f3d_unlock(N64cF3d *f3d, int on);
void n64c_f3d_group_begin(N64cF3d *f3d);
int n64c_f3d_group_end(N64cF3d *f3d);
/* Select the retained render frame for the latched color image. Return its submission serial or zero.
 * While a title prompt or cartridge sequence is up (sequence non-zero), only a frame with an active
 * interpolated 3D camera is selected. */
uint64_t n64c_f3d_interp_select(N64cF3d *f3d, uint32_t physical, int sequence);
/* Count of moving engine-published transforms interpolated in the last sub-frame draw. */
unsigned n64c_f3d_interp_active_transforms(const N64cF3d *f3d);
int n64c_f3d_interp_draw(N64cF3d *f3d, float alpha);
int n64c_f3d_interp_present(N64cF3d *f3d);
/* Hold the renderer's GL context on the calling thread across a contiguous burst of draw/present calls (bind != 0),
 * then release it (bind == 0) before yielding to guest threads. Avoids per-call MakeCurrent and implicit glFlush. */
void n64c_f3d_context_bind(N64cF3d *f3d, int bind);
int n64c_f3d_interp_read(N64cF3d *f3d, uint32_t *rgba, uint32_t w, uint32_t h);
int n64c_f3d_events(N64cF3d *f3d);
/* The options screen (n64c_menu.h): its text, drawn over every picture presented until replaced ("" or NULL: none), with
 * the highlighted line (-1 none) and the largest letter scale; the window mode (N64C_WIN_*) and size; the render scale in
 * percent; the display's sizes, largest first; a request to end the run as if the window were closed. */
void n64c_f3d_overlay(N64cF3d *f3d, const char *text, int selected_line, int max_scale);
/* Each setter returns 1 on success; 0 with the reason in error (capacity bytes) and the window as it was. */
int n64c_f3d_window_mode(N64cF3d *f3d, int mode, uint32_t width, uint32_t height, char *error, size_t capacity);
/* r_display: the monitor Fullscreen and Borderless Window cover (0 is the primary; one that is not connected falls back to
 * the primary). Windowed mode ignores it. In either of those modes the window moves onto the monitor now. 1 on success,
 * else 0 with the reason in error. */
int n64c_f3d_monitor(N64cF3d *f3d, int index, char *error, size_t capacity);
/* The monitors, the renderers the machine offers and the adapters they list, for the options screen. */
void n64c_f3d_topology(const N64cF3d *f3d, N64cOutputTopology *topology);
/* Writes the next presented window picture, overlay included, to path as a PPM (evidence). */
void n64c_f3d_window_shot(N64cF3d *f3d, const char *path);
int n64c_f3d_window_shot_pending(const N64cF3d *f3d);
/* Retain the next presented window picture (composed at the window's output size, overlays included) for readback. */
void n64c_f3d_window_capture_arm(N64cF3d *f3d);
/* Copy the retained composed window picture for physical address phys into rgba (RGBA8, red in the low byte,
 * top row first) at w x h, then clear the retained buffer. Returns 0 when no picture was retained, phys was never
 * rendered, or the window output dimensions do not match w x h. */
int n64c_f3d_window_capture_read(N64cF3d *f3d, uint32_t phys, uint32_t *rgba, uint32_t w, uint32_t h);
/* Final screen command of the displayed selection in quarter pixels. Negative when absent. */
void n64c_f3d_shown_cursor(const N64cF3d *f3d, int *x, int *y);
/* N64C_FPS_TRACE: the window picture is cut into N64C_TRACE_TILES_X by N64C_TRACE_TILES_Y tiles and each tile's hash is
 * written to the trace line. out holds that many words. */
#define N64C_TRACE_TILES_X 16
#define N64C_TRACE_TILES_Y 9
void n64c_f3d_tile_hashes(const N64cF3d *f3d, uint64_t *out);
#define N64C_F3D_PASS_KINDS 7
enum {
    N64C_F3D_PASS_TASK,
    N64C_F3D_PASS_SEAL,
    N64C_F3D_PASS_DEPTH_CLEAR,
    N64C_F3D_PASS_AREA,
    N64C_F3D_PASS_PRESENT,
    N64C_F3D_PASS_COVER,
    N64C_F3D_PASS_REPLAY
};
/* Where the graphics work went since the run began, for the harness report: host time translating the lists, running
 * the interpreter (every run, replays of interpolated pictures included) and presenting, with how many of each ran, the
 * draw calls, target changes and world seals the interpreter made, and the frame groups that ended with how many of
 * them could be shown interpolated. */
typedef struct {
    double translate_ms, run_ms, present_ms;
    double present_copy_ms, present_swap_ms; /* the parts of present_ms spent drawing the picture and swapping buffers */
    double gl_draw_ms; /* inside run_ms: the time in the GL draw calls, which return before a software rasteriser is done */
    uint64_t runs, presents, draws, target_binds, world_seals, groups, usable_groups;
    /* Interpolated pictures not replayed because the sub surface already held the same retained frame at the same alpha. */
    uint64_t replay_skips;
    /* The passes the graphics thread timed, by kind: task, world seal, depth clear, area filter, present (the picture
     * composed into the window, before the buffer swap). Their count, their GPU time (zero when the context has no
     * timer queries) and the CPU time their calls took. pass_gpu_timer is nonzero when the GPU timer answered. */
    uint64_t pass_count[N64C_F3D_PASS_KINDS];
    double pass_gpu_ms[N64C_F3D_PASS_KINDS], pass_wall_ms[N64C_F3D_PASS_KINDS];
    int pass_gpu_timer;
} N64cF3dStageStats;
void n64c_f3d_stage_stats(const N64cF3d *f3d, N64cF3dStageStats *out);
/* Two optimisations that change no pixel, switched for a test run so one build can be timed both ways (both on by
 * default): the seal skips the pixels whose neighbourhood is empty sky, and a triangle no light reaches stays on the
 * unlit shader variant. */
void n64c_f3d_seal_tile_skip(N64cF3d *f3d, int on);
void n64c_f3d_light_cull(N64cF3d *f3d, int on);
/* Whether the pass timer takes GPU stamps (off by default: a played game issues no timer query; the harness turns them
 * on so its report carries the GPU time of each pass). */
void n64c_f3d_time_passes(N64cF3d *f3d, int on);
/* The replay skip: an interpolated picture that repeats the last one (same retained frame, same alpha, no draw since)
 * is not drawn again. On by default, switched for a test run so one build can be hashed both ways. */
void n64c_f3d_replay_skip(N64cF3d *f3d, int on);
/* The compute seal (OpenGL 4.3 and later), off by default and switched for a test run so one build can be hashed both ways. */
void n64c_f3d_seal_compute(N64cF3d *f3d, int on);
/* The image swap of a seal over most of the surface, on by default. Off, such a seal takes the dirty tile path and copies
 * back, which the A/B run on a GPU weighs against the swap. */
void n64c_f3d_seal_swap(N64cF3d *f3d, int on);
/* The harness's draw log: one line per draw into path for `frames` frames after the first `skip`, for measuring a
 * frame's overdraw offline. Answers 0 when the file cannot be written. */
int n64c_f3d_draw_log(const char *path, unsigned skip, unsigned frames);
int n64c_f3d_render_scale(N64cF3d *f3d, int percent, char *error, size_t capacity);
/* Mode, size and scale together: all take, or the window is back at the mode, size and scale it had. On success
 * *effective_scale is the scale the render target really has against the window's pixels. */
int n64c_f3d_display(N64cF3d *f3d, int mode, uint32_t width, uint32_t height, int percent, int *effective_scale, char *error,
                     size_t capacity);
/* The window's own pixels and the size the game renders at (the window's pixels scaled). */
void n64c_f3d_sizes(const N64cF3d *f3d, uint32_t *window_w, uint32_t *window_h, uint32_t *render_w, uint32_t *render_h);
/* Maximum surface and viewport dimensions supported by the active graphics device (0 when unavailable). */
void n64c_f3d_max_dimensions(const N64cF3d *f3d, uint32_t *max_w, uint32_t *max_h);
/* The buffer swap mode with the window's context current: 0 does not wait for the display, 1 waits, 2 waits adaptively
 * (swap interval -1, for a variable refresh display, falling back to 1 where the driver refuses). Returns the mode the
 * context really has afterwards (0 when the window cannot wait, whatever was asked; 1 when adaptive was refused). */
int n64c_f3d_vsync(N64cF3d *f3d, int mode);
/* The driver offers adaptive vsync. Asks only: the swap interval is never touched. */
int n64c_f3d_vrr_available(const N64cF3d *f3d);
/* The window's driver can make the swap wait for the display. Asks only: the swap interval is never touched. */
int n64c_f3d_vsync_available(const N64cF3d *f3d);
void n64c_f3d_quit(N64cF3d *f3d);
/* Pixels (of w x h) where the interpolated draw differs from the game's own picture of the same frame: meaningful at
 * alpha 1 only; -1 when either picture is missing, -2 when no tracked matrix moved in the frame (it is shown from the
 * game's own picture at every alpha, so nothing is replayed to compare). */
int n64c_f3d_interp_check(N64cF3d *f3d, uint32_t w, uint32_t h, uint32_t *drawn, uint32_t *game);
/* The refresh rate of the display the window is on (60 when unknown). */
uint32_t n64c_f3d_refresh_hz(N64cF3d *f3d);
const char *n64c_f3d_renderer(const N64cF3d *f3d);
const char *n64c_f3d_last_renderer(void);
/* Non-zero when the open renderer is a CPU software rasterizer (llvmpipe, SwiftShader, lavapipe, WARP, etc.). */
int n64c_f3d_is_software(const N64cF3d *f3d);
/* Non-zero when the most recent live graphics task deferred its GPU render for unlocked interpolation. */
int n64c_f3d_last_deferred(const N64cF3d *f3d);
/* Called by the window as soon as the GL renderer and version strings are read, before any Fast3D call (either may be
 * empty). The crash report's graphics line is recorded from it so a crash in the renderer's own init still names the GPU. */
typedef void (*N64cF3dGlKnownHook)(const char *renderer, const char *version);
void n64c_f3d_set_gl_known_hook(N64cF3dGlKnownHook hook);
/* Called after every draw call the renderer finishes. A software renderer compiles a shader inside the first draw that
 * uses it, which on a slow CPU takes longer than a frame should: the hook lets the hang watchdog tell a slow frame from
 * a frame that is stuck. */
typedef void (*N64cF3dProgressHook)(void);
void n64c_f3d_set_progress_hook(N64cF3dProgressHook hook);
/* Mobile lifecycle pause notifications and queries: paused is nonzero while the app is backgrounded
 * or its GL surface is unavailable, and epoch increments on every pause or resume transition. */
typedef void (*N64cF3dLifecycleHook)(void *user, int paused);
void n64c_f3d_set_lifecycle_hook(N64cF3d *f3d, N64cF3dLifecycleHook hook, void *user);
int n64c_f3d_paused(const N64cF3d *f3d);
uint64_t n64c_f3d_lifecycle_epoch(const N64cF3d *f3d);
/* Called on the window event thread whenever SDL reports a playback audio device added (added != 0) or removed
 * (added == 0), so the host can update live audio output and refresh the Sound Options device list. */
typedef void (*N64cF3dAudioDeviceHook)(int added, uint32_t device_id);
void n64c_f3d_set_audio_device_hook(N64cF3dAudioDeviceHook hook);
void n64c_f3d_close(N64cF3d *f3d);
#ifdef __cplusplus
}
namespace N64c { class Preset21RasterSource; struct ShadowRequest; }
// Render a graphics task using its authoritative native shadow where a draw in the requested state has a complete
// packet. The source and the request are borrowed only for this call.
int n64c_f3d_run_native(N64cF3d *f3d, const N64cGfxMem *mem, uint32_t dl, N64cDlStats *stats,
                        N64c::Preset21RasterSource& source, const N64c::ShadowRequest& request);
#endif
#endif
