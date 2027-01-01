/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys_local.h"
#include "sys_video_policy.h"
#include "qcommon/com_format.h"
#ifdef __linux__
#include <malloc.h>
#endif
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

/* The embedded interface test shares this flag with the platform adapters. */
#ifndef RW_IFACE_EMBEDDED
bool sys_headless;
#endif
float sys_brightness = 1.0f;
Sys_TextureFilter sys_texture_filter = SYS_TEXTURE_FILTER_HARDWARE;
bool sys_world_smooth = true;
Sys_OledCare sys_oled_care = SYS_OLED_CARE_OFF;
bool sys_crt;

bool Sys_SetBrightness(float brightness) {
    if (!Sys_BrightnessValid(brightness))
        return false;
    sys_brightness = brightness;
    return true;
}
float Sys_GetBrightness(void) { return sys_brightness; }
bool Sys_SetTextureFilter(Sys_TextureFilter filter) {
    if ((int)filter < (int)SYS_TEXTURE_FILTER_HARDWARE || (int)filter > (int)SYS_TEXTURE_FILTER_POINT)
        return false;
    sys_texture_filter = filter;
    return true;
}
Sys_TextureFilter Sys_GetTextureFilter(void) { return sys_texture_filter; }
void Sys_SetWorldSmooth(bool smooth) { sys_world_smooth = smooth; }
bool Sys_GetWorldSmooth(void) { return sys_world_smooth; }
void Sys_SetCrt(bool on) { sys_crt = on; }
bool Sys_SetOledCare(Sys_OledCare mode) {
    if ((int)mode < (int)SYS_OLED_CARE_OFF || (int)mode > (int)SYS_OLED_CARE_STRONG)
        return false;
    sys_oled_care = mode;
    return true;
}
#ifdef RW_IFACE_FAULTS
bool Sys_IfaceFault(const char *name) {
    const char *active = SDL_getenv("RW_IFACE_FAULT");
    return active && SDL_strcmp(active, name) == 0;
}
#endif
static bool initialized;
static SDL_Semaphore *tick_ready;
static SDL_TimerID tick_timer;
static SDL_AtomicInt tick_stopping, tick_in_flight;
/* A callback never touches the semaphore once shutdown has set tick_stopping, so the semaphore is destroyed while
 * SDL is still initialised (Windows SDL drops its semaphore implementation in SDL_Quit). The flag stays set until the
 * next start, because a callback SDL picked before the removal can still run after shutdown has destroyed it. */
static Uint64 SDLCALL signal_tick(void *user, SDL_TimerID id, Uint64 interval) {
    (void)id;
    SDL_AddAtomicInt(&tick_in_flight, 1);
    if (!SDL_GetAtomicInt(&tick_stopping))
        SDL_SignalSemaphore(user);
    SDL_AddAtomicInt(&tick_in_flight, -1);
    return interval;
}
bool Sys_StartTicks(uint32_t frequency) {
    const bool in_range = frequency != 0 && frequency <= 1000;
    if (!initialized || tick_ready || !in_range)
        return false;
    tick_ready = SDL_CreateSemaphore(0);
    if (!tick_ready)
        return false;
    const uint64_t interval = UINT64_C(1000000000) / frequency * (Sys_IfaceFault("core") ? 2 : 1);
    SDL_SetAtomicInt(&tick_stopping, 0);
    tick_timer = SDL_AddTimerNS(interval, signal_tick, tick_ready);
    if (!tick_timer) {
        SDL_DestroySemaphore(tick_ready);
        tick_ready = NULL;
        return false;
    }
    return true;
}
bool Sys_WaitTick(Sys_Input *input) {
    if (!initialized || !tick_timer || !input)
        return false;
    SDL_WaitSemaphore(tick_ready);
    return Sys_PollInput(input);
}
static SDL_AssertState assertion_handler(const SDL_AssertData *data, void *context) {
    (void)context;
    SDL_LogCritical(SDL_LOG_CATEGORY_APPLICATION, "Assertion %s at %s:%d", data->condition,
                    data->filename, data->linenum);
    return SDL_ASSERTION_ABORT;
}
/* A character that a folder name may hold on every platform. */
static bool id_char(unsigned char ch) {
    const bool lower = 'a' <= ch && ch <= 'z';
    const bool upper = 'A' <= ch && ch <= 'Z';
    const bool letter = lower || upper;
    const bool digit = '0' <= ch && ch <= '9';
    return letter || digit || strchr("-_.", ch) != nullptr;
}

/* "." and "..", which name a folder that is already there. */
static bool dot_folder(const char *id) {
    if (id[0] != '.')
        return false;
    const bool two = id[1] == '.' && !id[2];
    return !id[1] || two;
}

static bool valid_application_id(const char *id) {
    if (!id || !*id || dot_folder(id))
        return false;
    size_t length = 0;
    for (const unsigned char *ch = (const unsigned char *)id; *ch; ++ch) {
        if (++length > 127 || !id_char(*ch))
            return false;
    }
    return true;
}
static bool valid_config(const Sys_Config *config) {
    if (!config || !valid_application_id(config->application_id))
        return false;
    if (!config->window_title || !config->window_title[0])
        return false;
    if (config->width < 0 || config->height < 0)
        return false;
    if ((config->width == 0) != (config->height == 0) || (unsigned)config->mode > SYS_WINDOW_FULLSCREEN)
        return false;
    size_t length = 0;
    for (const char *ch = config->window_title; *ch; ++ch)
        if (++length > 255)
            return false;
    return true;
}
/**
 * Gives every large block of memory a mapping of its own, which goes back to the system when it is freed. The C library of
 * Linux raises that bound to the largest block freed so far, and the pictures a worker decodes then stay with its heap: 20 MiB
 * after the light of one arena, on a board that has 256.
 */
static void return_large_blocks(void) {
#ifdef __GLIBC__
    enum { LARGE_BLOCK_BYTES = 512 * 1024 };
    if (!mallopt(M_MMAP_THRESHOLD, LARGE_BLOCK_BYTES))
        Sys_Log("Sys_Init: the C library keeps its own bound for large blocks");
#endif
}

bool Sys_Init(const Sys_Config *config) {
    if (initialized || !valid_config(config))
        return false;
    return_large_blocks();
    char message[512];
    if (!SDL_SetAppMetadata(config->window_title, NULL, config->application_id)) {
        Com_Text(message, sizeof(message), "Sys_Init: SDL_SetAppMetadata failed: %s",
                 SDL_GetError());
        Sys_Log(message);
        return false;
    }
    sys_headless = config->headless;
    SDL_SetAssertionHandler(assertion_handler, NULL);
    if (config->offscreen && !config->headless) {
        if (!SDL_GetHint(SDL_HINT_VIDEO_DRIVER))
            (void)SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
        /* The mixer and the music run as in a window, on a device that makes no sound and that every host has. */
        if (!SDL_GetHint(SDL_HINT_AUDIO_DRIVER))
            (void)SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
    }
    SDL_InitFlags flags = config->headless ? 0 : SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD;
    Com_Text(message, sizeof(message), "Sys_Init: SDL_Init begin headless=%s flags=0x%x",
             config->headless ? "true" : "false", (unsigned)flags);
    Sys_Log(message);
    if (!SDL_Init(flags)) {
        Com_Text(message, sizeof(message), "Sys_Init: SDL_Init failed: %s", SDL_GetError());
        Sys_Log(message);
        return false;
    }
    initialized = true;
    Sys_Log("Sys_Init: SDL_Init succeeded");
    Com_Text(message, sizeof(message), "Sys_Init: Sys_PathsInit begin application_id=%s",
             config->application_id);
    Sys_Log(message);
    if (!Sys_PathsInit(config->application_id)) {
        Com_Text(message, sizeof(message), "Sys_Init: Sys_PathsInit failed: %s",
                 SDL_GetError());
        Sys_Log(message);
        Sys_Shutdown();
        return false;
    }
    Com_Text(message, sizeof(message), "Sys_Init: Sys_PathsInit succeeded config=%s data=%s",
             Sys_UserPath(SYS_PATH_CONFIG), Sys_UserPath(SYS_PATH_DATA));
    Sys_Log(message);
    if (config->headless) {
        Sys_Log("Sys_Init: Sys_VideoInit skipped (headless)");
    } else {
        Com_Text(message, sizeof(message),
                 "Sys_Init: Sys_VideoInit begin title=%s size=%dx%d", config->window_title,
                 config->width, config->height);
        Sys_Log(message);
        if (!Sys_VideoInit(config->window_title, config->width, config->height, config->mode)) {
            Com_Text(message, sizeof(message), "Sys_Init: Sys_VideoInit failed: %s",
                     SDL_GetError());
            Sys_Log(message);
            Sys_Shutdown();
            return false;
        }
        const char *driver = SDL_GetCurrentVideoDriver();
        Com_Text(message, sizeof(message),
                 "Sys_Init: Sys_VideoInit succeeded title=%s size=%dx%d backend=%s",
                 config->window_title, config->width, config->height,
                 driver ? driver : "unknown");
        Sys_Log(message);
    }
    return true;
}
void Sys_Shutdown(void) {
    if (!initialized)
        return;
    /* Removal cancels future callbacks; wait out one already running before the semaphore goes. */
    SDL_SetAtomicInt(&tick_stopping, 1);
    if (tick_timer)
        SDL_RemoveTimer(tick_timer);
    tick_timer = 0;
    while (SDL_GetAtomicInt(&tick_in_flight))
        SDL_Delay(1);
    if (tick_ready) /* SDL_DestroySemaphore(NULL) calls through a null pointer on Windows */
        SDL_DestroySemaphore(tick_ready);
    tick_ready = NULL;
    Sys_InputShutdown();
    Sys_VideoShutdown();
    SDL_Quit();
    Sys_PathsShutdown();
    initialized = false;
}
void Sys_Log(const char *message) {
    SDL_Log("%s", message);
}
[[noreturn]] void Sys_Error(const char *format, ...) {
    char text[2048];
    va_list args;
    va_start(args, format);
    /* A cut line still shows, only a formatting error leaves none. */
    if (vsnprintf(text, sizeof(text), format, args) < 0)
        text[0] = '\0';
    va_end(args);
    SDL_LogCritical(SDL_LOG_CATEGORY_APPLICATION, "%s", text);
    Sys_Shutdown();
    exit(EXIT_FAILURE);
}
[[noreturn]] void Sys_AssertFailed(const char *expression, const char *file, int line) {
    Sys_Error("Assertion %s at %s:%d", expression, file, line);
}
void Sys_Assert(bool condition, const char *expression, const char *file, int line) {
    if (!condition)
        Sys_AssertFailed(expression, file, line);
}
uint64_t Sys_Nanoseconds(void) {
    return SDL_GetTicksNS();
}
bool Sys_WallMilliseconds(int64_t *milliseconds) {
    SDL_Time now = 0;
    if (!milliseconds || !SDL_GetCurrentTime(&now))
        return false;
    *milliseconds = SDL_NS_TO_MS(now);
    return true;
}
void Sys_Sleep(uint32_t milliseconds) {
    SDL_Delay(milliseconds);
}
void *Sys_Alloc(size_t size) {
    return SDL_calloc(1, size);
}
void Sys_Free(void *memory) {
    SDL_free(memory);
}
