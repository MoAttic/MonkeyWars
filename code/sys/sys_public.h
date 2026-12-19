/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SYS_PUBLIC_H
#define SYS_PUBLIC_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { SYS_PLAYERS = 4, SYS_PAD_BUTTONS = 32, SYS_PAD_AXES = 6, SYS_PATH_SIZE = 4096 };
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
typedef void (*Sys_Mixer)(void *context, float *stereo, size_t frames);
struct R_CommandList;
struct R_Mesh;
struct R_RenderStats;

/* application_id is a single ASCII path component; title is nonempty. */
typedef struct {
    const char *application_id;
    const char *window_title;
    int width, height;
    bool headless;
} Sys_Config;
/* Strings are borrowed for this call; Sys_Init does not retain them. */
bool Sys_Init(const Sys_Config *config);
void Sys_Shutdown(void);
void Sys_Log(const char *message);
[[noreturn]] void Sys_Error(const char *format, ...);
[[noreturn]] void Sys_AssertFailed(const char *expression, const char *file, int line);
void Sys_Assert(bool condition, const char *expression, const char *file, int line);
uint64_t Sys_Nanoseconds(void);
void Sys_Sleep(uint32_t milliseconds);
void *Sys_Alloc(size_t size);
void Sys_Free(void *memory);
bool Sys_PollInput(Sys_Input *input);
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
bool Sys_Render(const struct R_CommandList *commands);
bool Sys_GetRenderStats(struct R_RenderStats *stats);
bool Sys_SetRenderResources(const struct R_Mesh *mesh);
/* Like Sys_SetRenderResources, but the first keep textures are the ones the current set already holds, in order and
 * unchanged, so only the textures after them are uploaded. keep 0 is a full replacement. */
bool Sys_UpdateRenderResources(const struct R_Mesh *mesh, size_t keep);
bool Sys_AudioOpen(Sys_Mixer mixer, void *context);
void Sys_AudioClose(void);
void Sys_AudioLock(void);
void Sys_AudioUnlock(void);
const char *Sys_UserPath(Sys_PathKind kind);
/* Bounded owned file bytes; free successful results with Sys_Free. */
void *Sys_LoadFile(const char *path, size_t maximum, size_t *size);
bool Sys_ReadFile(const char *path, void *buffer, size_t capacity, size_t *size);
bool Sys_WriteFile(const char *path, const void *buffer, size_t size);
#endif
