/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_BOOT_FRAME_H
#define N64C_BOOT_FRAME_H
#include "n64c_os.h"
#include "ui/n64c_menu.h"
#include <stdbool.h>
#include <stdint.h>
/* window_width/height 0: offscreen software rendering at width x height; otherwise a window of window_width x
 * window_height (offscreen software when n64c_boot_frame_host set offscreen, else visible). */
/* Program and user files for the renderer (shader archive, settings file; NULL: beside the executable) and an
 * offscreen live run (no visible window). Applies to the next n64c_boot_frame_start. */
void n64c_boot_frame_host(const char *shaders,const char *settings,int offscreen);
/* Frame-rate unlock (--fps-unlock, N64C_FPS_UNLOCK=1): between two game frames the live loop draws the scene again with
 * its matrices moved part of the way (n64c_f3d_interp_draw) and presents that, as fast as the cap allows, instead of
 * showing the VI's picture once per retrace. Enhanced can replay at 60 Hz when the game draws less often.
 * Lower fixed caps use the VI picture. Both editions pace the pictures with the same slots (frame.c).
 * Presentation only: the guest's clock, the VI, audio, input polls and
 * the TAS recorder run exactly as without it, so a movie replays to the same per-poll state. A run with N64C_SPEED=0
 * (no wall-clock wait) has no time to draw in and is unchanged. The policy (unlock, cap, vsync) lives here; the host
 * wires it through n64c_presentation_apply and saves it. */
/* The rate the unlock presents at when the cap is AUTO (text NULL, empty or "1"): the display's refresh rate or 120,
 * whichever is more (a window on a faster screen gets its rate; an offscreen run, which has no display, 120); "max" no
 * limit; else a rate 2..100000. n64c_unlock_rate returns 0 for text that is none of these. */
int n64c_unlock_rate(const char *text,u32 refresh_hz,u32 *hz);
/* The cap text of N64C_FPS_UNLOCK / a config: "", "1" or "auto" -> AUTO, "max" -> MAX, 2..100000 -> FIXED (*hz). False
 * for anything else (*policy untouched). */
bool n64c_cap_parse(const char *text,int *policy,u32 *hz);
/* What this window can present: unlock always, vsync only where the context's swap can wait for the display, vrr only
 * where that swap can be adaptive (interval -1). The vrr setting paces pictures on real frame times a few Hz under the
 * display's maximum (pacing.h n64c_vrr_pace_hz) and falls back to plain vsync where adaptive is not offered. */
void n64c_presentation_caps(N64cPresentationCaps *caps);
/* The presentation settings: validates, applies and reports in *effective what the window honours (vsync as the context
 * really has it, the cap resolved to its rate in cap_hz). On false (reason in error) nothing
 * changed. Vsync is the window's own and takes at once; unlock and the cap take at the next frame boundary of the live
 * loop (no picture group open), or at once before the loop runs. It never touches the guest's clock, and it never calls
 * back into the settings seam. */
bool n64c_presentation_apply(const N64cPresentationSettings *requested,N64cPresentationSettings *effective,char *error,size_t capacity);
/* The starting presentation after n64c_boot_frame_start: an unavailable saved vsync is logged and startup retries with vsync off. */
void n64c_boot_frame_presentation(const N64cPresentationSettings *start);
/* The options screen's starting state (n64c_menu.h) after n64c_boot_frame_start of a live run: applies the starting window
 * mode, render scale and widescreen, learns the display's sizes, reads back what the window really is and hands that, with the
 * presentation in force, to the settings host (n64c_settings_observe), then configures the screen with it. */
void n64c_boot_frame_options(const N64cOptions *now);
/* Validate before staging the config. Publish to the camera and renderer after a successful save. */
bool n64c_advanced_video_validate(const N64cAdvancedVideoSettings *requested,char *error,size_t capacity);
void n64c_advanced_video_commit(const N64cAdvancedVideoSettings *settings);
void n64c_boot_frame_advanced_video(N64cAdvancedVideoSettings *settings);
void n64c_brightness_commit(int brightness);
/* r_renderer and r_adapter as the host read them from the config. Applies to the next n64c_boot_frame_start. */
/* The in game console's overlay text (code/ui/n64c_console.h n64c_console_text): called once per frame, answers the text
 * of an open console (and fills the highlighted line and the text scale) or NULL while it is closed. The options screen
 * wins when both are open. The text is drawn by the same overlay, in the game's own font. NULL removes the hook. */
typedef const char *(*N64cFrameConsoleText)(int *selected_line,int *scale);
void n64c_boot_frame_set_console_text(N64cFrameConsoleText source);
void n64c_boot_frame_output(const char *renderer,const char *adapter);
/* s_device, s_channels and s_spatial as the host read them from the config. Applies before the audio stream opens. */
void n64c_boot_frame_audio(const char *device,const char *channels,const char *spatial);
/* Captures the native mixer to a 16-bit stereo WAV at path in place of a playback device (the harness's
 * --harness-audio-wav). Before the audio starts. False when the build has no native mixer or the path is unusable. */
bool n64c_boot_frame_audio_wav(const char *path);
/* Monitor and audio output choices. Monitor moves Fullscreen and Borderless Window now, and audio changes reopen the
 * SDL3 playback stream live. Renderer and adapter take at the next start. On false (reason in error) output stays as it was. */
bool n64c_output_apply(const N64cOutputSettings *requested,N64cOutputSettings *effective,char *error,size_t capacity);
/* Commit per-player gameplay FOV angles (ORIGINAL = 0 or 60..110 step 5) to the live camera seam. */
void n64c_player_fov_commit(const int fov[N64C_PLAYER_SLOTS]);
/* The real window and render target: mode, size, render scale and widescreen together. On success *effective holds what the window
 * realized (read back: its drawable size and the render scale the target really has, which borderless and fullscreen make
 * differ from the request); on failure false with the reason in error and the window back as it was. */
bool n64c_display_apply(const N64cDisplaySettings *requested,N64cDisplaySettings *effective,char *error,size_t capacity);
int n64c_boot_frame_start(u32 width,u32 height,u32 ram_bytes,u32 window_width,u32 window_height);
/* Run the original threads at the VI rate, showing every presentation, until the window closes (1) or
 * no original thread is left (0). Original stops exit the process. */
/* The debug flavour's rig watches and steers the loop at the points named in frame_rig.h: N64C_VIEW, N64C_VIEW_FPS,
 * N64C_SPEED. A run that live input takes over (n64c_tas.h) drops to
 * speed 1 from that retrace on; the guest's clock is per retrace, so its timing is unchanged. */
int n64c_boot_frame_live(void);
/* Wall-clock pacing only: N64C_SPEED=k (default 1) makes retrace n due n*1001/(60000*k) s after start, 0 never
 * waits. The guest's clock advances per retrace either way, so the game's own timing is the same at any speed.
 * n64c_retrace_due returns 0 when there is no wait; n64c_parse_speed returns 0 for anything but 0..1000. */
struct timespec;
int n64c_retrace_due(const struct timespec *start,u32 n,u32 speed,struct timespec *due);
int n64c_parse_speed(const char *text,u32 *speed);
/* The Expansion Pak switch (--pak on|off): RDRAM is 8 MB with the pak and 4 MB without; no text keeps the profile's
 * size. Returns 0 for any other text. */
int n64c_parse_pak(const char *text,u32 profile_bytes,u32 *ram);
int n64c_boot_frame_capture(const char *path,u32 retrace,u32 width,u32 height);
/* The guest display lists the run has interpreted so far: the graphics tasks and the GBI commands in them. A draw that
 * leaves the guest display lists for native submission lowers the commands of each task. */
void n64c_boot_frame_gbi(unsigned long long *tasks,unsigned long long *commands);
/* Before the live loop: run it on a virtual clock that moves one 1/picture_hz step per picture drawn and jumps to the
 * deadline of each sleep, so the pictures shown per game tick do not depend on the host's speed. 0 keeps the wall clock. */
void n64c_frame_virtual_clock(unsigned picture_hz);
/* The commands the display list walker made for the tasks (G_MODIFYVTX and lines become lists of their own). The
 * renderer runs them besides the commands the game wrote. */
unsigned long long n64c_boot_frame_gbi_generated(void);
/* The draws by cause (n64c_f3d.h n64c_f3d_flush_causes), seventeen of them: counts for texture rectangles, all for
 * every draw. */
void n64c_boot_frame_flush_causes(unsigned long long counts[17], unsigned long long all[17]);
/* The texture switches that cut a batch (n64c_f3d.h n64c_f3d_texture_switches). */
void n64c_boot_frame_texture_switches(unsigned long long out[8]);
/* The renderer's commands by slot (n64c_f3d.h n64c_f3d_opcode_times): the nanoseconds spent, the commands run, the
 * draws submitted and their triangles. All zero unless the environment sets N64C_OPCODE_TIMING before the renderer
 * opens. */
void n64c_boot_frame_gbi_times(unsigned long long ns[512],unsigned long long calls[512],unsigned long long flushes[512],
                               unsigned long long flush_tris[512]);
/* The same commands by opcode, as the game wrote them: what a slice that converts a draw lowers. */
void n64c_boot_frame_gbi_ops(unsigned long long ops[256]);
void n64c_boot_frame_close(void);
/* Optional crash telemetry hooks for activity, auto-generated repro steps, peripheral refreshes and the hang watchdog's
 * heartbeat (frame_done: one frame of the loop completed, held or played). */
typedef struct {
    void (*set_activity)(const char *activity);
    void (*record_step)(const char *step);
    void (*refresh_peripherals)(void);
    void (*frame_done)(void);
} N64cCrashTelemetryHooks;
void n64c_boot_frame_set_telemetry(const N64cCrashTelemetryHooks *hooks);
/* The native present run beside the interpreter (render/native_shadow.h), for a harness run. task is called with each
 * graphics task the interpreter drew: the N64cGfxMem it read and the list's address. capture is called with the path of
 * each picture the harness writes, to write the native picture beside it. Either may be NULL. The hooks are plain calls
 * so this module needs nothing of the renderer, and a run with none installed is exactly as before. */
typedef struct {
    void (*task)(const void *gfx_mem,u32 dl);
    int (*capture)(const char *shot_path);
} N64cFrameNativeHooks;
void n64c_boot_frame_set_native(const N64cFrameNativeHooks *hooks);
/* Format active display and GPU state (renderer, window/render sizes, mode, refresh rate, scale). */
size_t n64c_boot_frame_format_display(const char *gpu_name,char *out,size_t cap);
#endif
