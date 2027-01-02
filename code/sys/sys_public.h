/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SYS_PUBLIC_H
#define SYS_PUBLIC_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "motech/frame_limit.h"
#include "qcommon/com_seat.h"

/** Initializer of the MoTechTickRate an engine is created with, before any cvar is read: the default of sim_hz. The game sets
 * the rate of sim_hz when it starts, builds a frame every tick and counts an authored frame every GAME_AUTHORED_SECONDS
 * of tick time. */
#define SYS_ENGINE_TICK_RATE {.ticks = 60, .period_ns = MOTECH_NS_PER_SECOND}

enum { SYS_PLAYERS = COM_SEAT_LOCAL_MAX, SYS_PAD_BUTTONS = 32, SYS_PAD_AXES = 6, SYS_PATH_SIZE = 4096 };
typedef enum {
    SYS_KEY_ESCAPE,
    SYS_KEY_W,
    SYS_KEY_A,
    SYS_KEY_S,
    SYS_KEY_D,
    SYS_KEY_SPACE,
    SYS_KEY_CONTROL,
    SYS_KEY_COUNT
} Sys_Key;
typedef enum {
    SYS_PAD_FORWARD,
    SYS_PAD_BACK,
    SYS_PAD_LEFT,
    SYS_PAD_RIGHT,
    SYS_PAD_JUMP,
    SYS_PAD_FIRE
} Sys_PadButton;
typedef struct {
    bool connected;
    bool buttons[SYS_PAD_BUTTONS];
    float axes[SYS_PAD_AXES];
} Sys_Gamepad;
typedef struct {
    bool quit;
    bool keys[SYS_KEY_COUNT];
    bool mouse[8];
    float mouse_x, mouse_y, wheel;
    Sys_Gamepad pads[SYS_PLAYERS];
} Sys_Input;
/* Native logical input slots: keyboard/mouse share slot zero with its pad.
 * Headless mode has no devices. Persistent saves use Sys_UserPath/File APIs;
 * no physical controller-pak device is exposed by this adapter. */
typedef struct {
    bool connected[SYS_PLAYERS];
    /* Physical accessory presence is independent of controller connectivity.
     * This adapter exposes no physical paks, so these values remain false. */
    bool accessory_present[SYS_PLAYERS];
} Sys_ControllerDevices;
bool Sys_DiscoverControllers(Sys_ControllerDevices *devices);
typedef enum { SYS_PATH_CONFIG, SYS_PATH_DATA } Sys_PathKind;
struct R_CommandList;
struct R_Mesh;
struct R_RenderStats;

/* The three window modes, in the order of the options screen. Borderless is the desktop fullscreen that keeps the display's
 * mode. Fullscreen holds the display's desktop mode, whatever size the window has. */
typedef enum { SYS_WINDOW_WINDOWED = 0, SYS_WINDOW_BORDERLESS = 1, SYS_WINDOW_FULLSCREEN = 2 } Sys_WindowMode;

/* application_id is a single ASCII path component; title is nonempty. width and height are both positive, or both 0 for
 * the automatic window size of the primary display. The window opens in `mode`, before its first frame. */
typedef struct {
    const char *application_id;
    const char *window_title;
    int width, height;
    Sys_WindowMode mode;
    bool headless;
    bool offscreen;
} Sys_Config;
/* Strings are borrowed for this call; Sys_Init does not retain them. */
bool Sys_Init(const Sys_Config *config);
void Sys_Shutdown(void);
/* One line of a refusal or a failure on stderr. What a healthy run does is a note of the session log (qcommon/com_note.h). */
void Sys_Warn(const char *message);
[[noreturn, gnu::format(printf, 1, 2)]] void Sys_Error(const char *format, ...);
[[noreturn]] void Sys_AssertFailed(const char *expression, const char *file, int line);
void Sys_Assert(bool condition, const char *expression, const char *file, int line);
uint64_t Sys_Nanoseconds(void);
/* The wall clock in milliseconds since 1970, UTC. False, with *milliseconds unchanged, when the system gives no time. The user
 * may set this clock, so it stamps a log line and never times anything. */
bool Sys_WallMilliseconds(int64_t *milliseconds);
void Sys_Sleep(uint32_t milliseconds);
/* Whether the process may take so many bytes more for what it could also do without: they are at most a sixteenth of the memory
 * it can still get. True on a system that does not say how much that is. */
bool Sys_MemoryHolds(uint64_t bytes);
void *Sys_Alloc(size_t size);
void Sys_Free(void *memory);
bool Sys_PollInput(Sys_Input *input);
/* Sees every event Sys_PollInput pumps, keyboard, mouse, gamepad, text and window ones, before Sys_PollInput acts on it, in
 * the order SDL raised them and on the thread that polls. The event is only read and only valid during the call, so the
 * hook copies what it keeps and returns. NULL removes the hook. A headless run pumps no events and calls none. */
union SDL_Event;
typedef void (*Sys_EventHook)(void *context, const union SDL_Event *event);
void Sys_SetEventHook(Sys_EventHook hook, void *context);
/* One periodic host signal source per initialized platform lifetime.
 * Wait blocks on a signal, then samples input. Same clock in headless/windowed
 * operation; it does not report rendering completion or presentation. */
bool Sys_StartTicks(uint32_t frequency);
bool Sys_WaitTick(Sys_Input *input);
bool Sys_ConsolePoll(char *line, size_t capacity);
bool Sys_SetFullscreen(bool fullscreen);
bool Sys_SetMouseCapture(bool captured);
float Sys_VideoAspect(void);
bool Sys_CaptureFrame(const char *path);
/* The frame the last Sys_Render drew, as tightly packed 8 bit RGB rows from the top, in memory the caller frees with
 * Sys_FreeCapture. It is the size of the render target, so it follows a resize. False when no frame was drawn. */
bool Sys_CaptureFrameToMemory(unsigned char **rgb, uint32_t *width, uint32_t *height);
void Sys_FreeCapture(unsigned char *rgb);
/* How frames reach the screen. Vsync waits for the display's refresh and never tears. Mailbox keeps the newest finished
 * frame for the next refresh: no tearing and the lowest latency without a cap. Immediate shows a frame as soon as it is
 * ready. It tears on a fixed rate display and is what a variable refresh display follows, so a game that runs from a
 * very low rate to a very high one asks for it there. Vsync is the default. A mode the window cannot present is not
 * supported, and setting it fails and leaves the mode as it was. */
typedef enum { SYS_PRESENT_VSYNC = 0, SYS_PRESENT_MAILBOX = 1, SYS_PRESENT_IMMEDIATE = 2 } Sys_PresentMode;
bool Sys_PresentModeSupported(Sys_PresentMode mode);
bool Sys_SetPresentMode(Sys_PresentMode mode);
Sys_PresentMode Sys_GetPresentMode(void);
/* The window's size in pixels, which is the size of the next frame's render target. A caller reads it each frame to
 * build its passes, so nothing is fixed to a resolution. False with no window. */
bool Sys_VideoSize(uint32_t *width, uint32_t *height);
/* The platform window the game's input attaches to (cursor grab, text input), or NULL with no window or a headless run. */
struct SDL_Window;
struct SDL_Window *Sys_Window(void);
/* Asks the window for a size in pixels and waits for it to take effect. False when the window refuses. */
bool Sys_SetWindowSize(uint32_t width, uint32_t height);
/* The size of the render target in pixels: what Sys_Render draws into and Sys_CaptureFrame reads back. It is the window
 * size cut to the shape of Sys_SetRenderAspect, or the fixed size when one is set. A caller builds its passes against it, so nothing is
 * fixed to a resolution. False with no window. */
bool Sys_RenderTargetSize(uint32_t *width, uint32_t *height);
/* A fixed render size in pixels, whatever the window is. Width and height are nonzero and the product of the two with
 * four bytes a pixel has to fit 64 bits, which holds far past 100000 by 100000. Zero for both goes back to
 * the size of the window. A target the device cannot make makes the frame fail and leaves the last good frame in place, so a
 * caller reads the size back. */
bool Sys_SetRenderSize(uint32_t width, uint32_t height);
/* The choices of r_aspectRatio in menu order: the shape of the window, 4:3, 16:9, 16:10 and 21:9. */
enum { SYS_ASPECT_CHOICES = 5 };
/* The shape of the render target: 0 for the shape of the window, else the largest target of that choice that fits the window,
 * shown with bars beside it. The world, the HUD and the menus are all built for the target, so none of them is stretched. A
 * fixed render size goes before it. False, with nothing changed, for an unknown choice. */
bool Sys_SetRenderAspect(int choice);
/* Multisampling of the render target: 1 for off, or 2, 4 or 8. Support is the device's. A count it cannot do is
 * refused and the count stays as it was. The result is resolved into the target, so capture reads a resolved frame. */
bool Sys_MsaaSupported(uint32_t samples);
/* Whether the device draws the dynamic lights of the levels, the weapons and the props. One that does not draws the levels in
 * their baked light. True with no device open. */
bool Sys_DynamicLightsSupported(void);
bool Sys_SetMsaa(uint32_t samples);
uint32_t Sys_GetMsaa(void);
/* Makes the render target now with the current window size, render scale and sample count. A target the device refuses
 * fails here with the exact cause in error, instead of in the next frame. True with no GPU to make one on. */
bool Sys_VideoTargetNow(char *error, size_t size);
/* Swaps the GPU backend on the existing window: the GPU drains, the device closes and a device for renderer (auto, opengl,
 * vulkan or software) and adapter (auto or a name the device reports) opens on the same window. A refusal puts the old
 * device back and fills error with the exact cause. The new device holds no targets and no textures: the caller uploads
 * the textures again and applies the display, swap mode, sample count and filter again. */
#define SYS_BACKEND_NAME 128
bool Sys_VideoSwapBackend(const char *renderer, const char *adapter, char *error, size_t size);
/* How many frames the GPU may hold in flight, 1 to 3. More hides a slow frame and costs latency. The default is 2. */
bool Sys_SetFramesInFlight(uint32_t frames);
/* Names the lights that the lit states of the prewarm stand under, before the window opens: the R_SHADOW_* tier of the player and
 * whether level lighting is dynamic. With it off the tier counts as R_SHADOW_OFF, as in a match. With it on, a shadow edge is soft.
 * They pick the lit body, so a match builds no other one. High until it is called. */
void Sys_VideoSetPrewarmLights(uint32_t shadow_quality, bool dynamic);
/* Builds the pipelines the common draw states need now, so no frame stops to compile one during play. Call it after
 * a load and after Sys_SetMsaa. Pipelines for other states are made when first used. */
bool Sys_PrewarmPipelines(void);
/* Callback invoked once inside Sys_VideoInit after the GPU opens and right before pipeline prewarm, allowing
 * launch-time ROM inbox unpacking and first-run ROM selection to share the unified startup loading bar. */
typedef enum {
    SYS_STARTUP_READY,  /* the start goes on */
    SYS_STARTUP_ENDED,  /* the player left, or the task has already said why: no other dialog follows */
    SYS_STARTUP_FAILED, /* the window could not serve the task: the start reports it as a window that cannot open */
} Sys_StartupResult;
typedef Sys_StartupResult (*Sys_StartupTaskFn)(void *ctx);
void Sys_VideoSetStartupTask(Sys_StartupTaskFn fn, void *ctx);
/* True when the task set last answered SYS_STARTUP_ENDED, so the failed start it caused needs no error dialog. */
bool Sys_VideoStartupEnded(void);
/* Sets the steps of this start, so the shader prewarm fills the last step of the one bar under the lines of the steps
 * before it. With none set the prewarm is the whole bar. */
struct SysBootPlan;
void Sys_VideoSetBootSteps(const struct SysBootPlan *plan);
/* Binds the opening extraction screen of a start with files in its inbox (motech/extract_screen.h) and the boot font of the frame
 * it shows now. While one is bound the shader prewarm draws it in place of the bar. Both stay borrowed. Nullptr unbinds. */
struct MoTechExtractScreen;
struct SysBootFont;
void Sys_VideoSetBootExtract(struct MoTechExtractScreen *screen, const struct SysBootFont *font);
/* Draws one picture of the bound extraction screen and pumps SDL events. False when it cannot be drawn. Safe no-op
 * returning true with no screen bound and in headless or dummy video mode. */
bool Sys_VideoDrawExtract(void);
/* The next window opens windowed, whatever mode it asks for. The install screen holds it so that the file picker never
 * takes the player out of fullscreen. The saved display is applied once the window is open. */
void Sys_VideoHoldWindowed(void);
/* Binds the font the loading screen sets its log in (sys_boot_font.h). The font stays borrowed and
 * must outlive the start. Nullptr unbinds it, and the bar then draws without text. */
struct SysBootFont;
void Sys_VideoSetBootFont(const struct SysBootFont *font);
/* Draws one frame of the loading screen on black, the one bar and the log above it (sys_boot_bar.h), and pumps SDL
 * events. False when the font cannot set a line. Safe no-op returning true in headless or dummy video mode. */
struct SysBootLog;
bool Sys_VideoDrawLoadingBar(const struct SysBootLog *log);
/* Presents one fullscreen RGBA8888 image onto the window (used by the first-run missing-pack screen before packs mount). */
bool Sys_VideoPresentRgba(const uint8_t *rgba, uint32_t width, uint32_t height);
/* The texture filter the player chose. A pass that names one of its own keeps it. Same values as R_TextureFilterMode. */
typedef enum { SYS_TEXTURE_FILTER_HARDWARE = 0, SYS_TEXTURE_FILTER_THREE_POINT = 1, SYS_TEXTURE_FILTER_POINT = 2 } Sys_TextureFilter;
/* Display and window queries that replace the Fast3D window layer (display, monitor, sizes, max_dimensions, topology,
 * refresh_hz, vsync_available, vrr_available, is_software, msaa_supported, brightness, aspect_ratio, paused). */
typedef struct {
    uint32_t monitor_count;
    uint32_t monitor;        /* the monitor the window is on */
    uint32_t desktop_width, desktop_height;
    float refresh_hz;        /* the monitor's rate, 0 when unknown */
    uint32_t max_texture;    /* the largest render target edge the device makes, 0 when unknown */
    bool software;           /* a software rasterizer, reported only where the device names itself, else false */
    bool vrr_available;      /* the present path can follow a variable refresh display (immediate or mailbox) */
    bool vsync_available;
    bool fullscreen;         /* borderless or fullscreen */
    Sys_WindowMode mode;     /* the window mode in force */
    bool paused;             /* the window is minimized or lost focus */
} Sys_DisplayInfo;
bool Sys_GetDisplayInfo(Sys_DisplayInfo *info);
/* The fullscreen modes of the display that holds the window, sizes in the units of the window size. False, with nothing
 * written, with no window, a refused list or more modes than capacity. */
bool Sys_GetDisplayModes(MoTechDisplayMode *modes, size_t capacity, size_t *count);
/* The paused field of Sys_DisplayInfo alone. It reads a flag and asks the system nothing, so a loop can read it each frame. */
bool Sys_VideoPaused(void);
/* What the machine must offer, in a sentence for the player, when the last Sys_Init failed because the GPU device of this
 * build did not open. NULL for every other failure, which no graphics driver mends. */
const char *Sys_GpuNeed(void);
/* The text of the last failure of Sys_Init or of a Sys video call, which a caller shows when a call returns false. Empty
 * when none failed since the last read. Copied and cut to size, always terminated. */
void Sys_GetLastError(char *buffer, size_t size);
/* Output topology. monitors is a caller array of capacity entries. count gets the number of monitors there are, which may
 * exceed capacity, and only the first capacity are written. renderer and adapter are strings the caller sizes. SDL_GPU
 * names no adapter, so on Vulkan adapter is empty and renderer is the driver name. Either string may be NULL. */
typedef struct {
    char name[128];
    uint32_t width, height;
    float refresh_hz;
    bool primary;
} Sys_MonitorInfo;
bool Sys_GetTopology(Sys_MonitorInfo *monitors, size_t capacity, size_t *count, char *renderer, size_t renderer_size,
                     char *adapter, size_t adapter_size);
/* One step display change. The window mode and a window size (zero keeps the current one) are applied together and a fixed
 * render size is given up. On any failure the window, its size, its fullscreen state and the render size go back to what they
 * were, the error text says why, and the call returns false. The new render target is made before the change is kept, so a size
 * the device cannot make fails here and not in the next frame. */
typedef struct {
    Sys_WindowMode mode;
    uint32_t width, height;
} Sys_DisplayRequest;
bool Sys_ApplyDisplay(const Sys_DisplayRequest *request, char *error, size_t error_size);
/* The automatic window size on the window's display, in window coordinates: 4:3 within three quarters of the usable
 * desktop. False with no window or when the display gives no usable bounds. */
bool Sys_WindowAutoSize(uint32_t *width, uint32_t *height);
/* Picture brightness as a multiplier of the colour every draw writes and of the clear colour: 1.0 is the picture as drawn,
 * 0 black, at most 4. It takes with the next frame drawn and shows when that frame is presented. False, with the setting
 * unchanged, for a value outside the range or not finite. Headless keeps the value too. */
bool Sys_SetBrightness(float brightness);
float Sys_GetBrightness(void);
/* The texture filter of every pass that leaves its own on the hardware filter (default hardware, the filter the material
 * asks for). Takes with the next frame drawn. False for a value that is no filter. */
bool Sys_SetTextureFilter(Sys_TextureFilter filter);
Sys_TextureFilter Sys_GetTextureFilter(void);
/* Whether the render target is scaled to the window with the linear filter (true, the default) or keeps hard pixels
 * (false). The two sizes being equal copies it as it is either way. Takes with the next present, a repeated one too. */
void Sys_SetWorldSmooth(bool smooth);
bool Sys_GetWorldSmooth(void);
/* The OLED Care filter of MoTech over the shown picture: it moves the picture by a few pixels over time and dims it a little.
 * Captures hold the picture without it. Off by default. Takes with the next present. False for a value that is no mode. */
typedef enum { SYS_OLED_CARE_OFF, SYS_OLED_CARE_GENTLE, SYS_OLED_CARE_STRONG } Sys_OledCare;
bool Sys_SetOledCare(Sys_OledCare mode);
/* The CRT filter of MoTech over the shown picture: the dark and bright lines of an old television. Captures hold the picture
 * without it. Off by default. Takes with the next present. */
void Sys_SetCrt(bool on);
/* Whether the device shows its picture through the filters of MoTech. The OpenGL ES 2.0 device does not. */
bool Sys_ShowFiltersSupported(void);
/* Playback device changes: a device added, removed, or its format (including the default's) changed. The hook runs on the
 * thread SDL raises the event on, so it only records and returns. */
typedef enum { SYS_AUDIO_DEVICE_ADDED, SYS_AUDIO_DEVICE_REMOVED, SYS_AUDIO_DEVICE_CHANGED } Sys_AudioDeviceEvent;
typedef void (*Sys_AudioDeviceHook)(void *context, Sys_AudioDeviceEvent event, uint32_t device);
void Sys_SetAudioDeviceHook(Sys_AudioDeviceHook hook, void *context);
/* Shows the last drawn frame in the window as one new swapchain frame, without drawing it. A frame shown twice is
 * presented twice, so the display's refresh is spent once on each. False when no frame was drawn. */
bool Sys_Present(void);
bool Sys_SetMonitor(uint32_t monitor);
/* The window's lifecycle: the hook runs on suspend, resume, surface loss and surface recreate with the epoch, which grows
 * on each, so a caller rebuilds what it holds on the GPU. */
typedef enum { SYS_LIFECYCLE_SUSPEND, SYS_LIFECYCLE_RESUME, SYS_LIFECYCLE_SURFACE_LOST, SYS_LIFECYCLE_SURFACE_READY } Sys_LifecycleEvent;
typedef void (*Sys_LifecycleHook)(void *context, Sys_LifecycleEvent event, uint64_t epoch);
void Sys_SetLifecycleHook(Sys_LifecycleHook hook, void *context);
uint64_t Sys_LifecycleEpoch(void);
/* A window capture the caller arms before a frame and reads after it, without stalling the frame that draws: the copy is
 * made on the GPU as part of the frame and read when its fence has signalled. Pending is true from arm until read. */
bool Sys_ArmCapture(void);
bool Sys_CapturePending(void);
bool Sys_ReadArmedCapture(unsigned char **rgb, uint32_t *width, uint32_t *height);
/* Draws the frame into the render target and takes no swapchain image, so it never waits for the display. Sys_Present
 * shows it. A caller that shows each frame once (a loop with its own pacing) draws with this and presents itself. */
bool Sys_Draw(const struct R_CommandList *commands);
/* Draws the frame and shows it: Sys_Draw, then Sys_Present. For a caller that has nothing else to present. */
bool Sys_Render(const struct R_CommandList *commands);
/* What the GPU path is inside right now ("idle" between calls), readable from any thread. The hang report names it. */
const char *Sys_VideoStage(void);
bool Sys_GetRenderStats(struct R_RenderStats *stats);
/* The most memory this process can come to use, in bytes: what it holds and what the system or the container it runs in can
 * still give, or the memory of the machine where neither says. */
uint64_t Sys_MemoryLimit(void);
bool Sys_SetRenderResources(const struct R_Mesh *mesh);
/* Like Sys_SetRenderResources, where a texture whose serial the current set holds at the same place stays too (R_Texture).
 * The first keep textures are the ones the current set already holds, in order and
 * unchanged, so only the new textures are uploaded. keep 0 says that none stays by its place alone. */
bool Sys_UpdateRenderResources(const struct R_Mesh *mesh, size_t keep);
const char *Sys_UserPath(Sys_PathKind kind);
/* Bounded owned file bytes; free successful results with Sys_Free. */
void *Sys_LoadFile(const char *path, size_t maximum, size_t *size);
bool Sys_ReadFile(const char *path, void *buffer, size_t capacity, size_t *size);
bool Sys_WriteFile(const char *path, const void *buffer, size_t size);
/* Makes the folder and every missing parent. True when it exists after the call. */
bool Sys_CreateDirectory(const char *path);
#endif
