/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "harness.h"
#include "../test_text.h"
#include "qcommon/com_note.h"
#include "sys/sys_progress_bar.h"
#include "sys/sys_thread.h"
#include <malloc.h>
#include <stdatomic.h>

HarnessFail harness_fail;
HarnessSeen harness_seen;

static _Atomic uint64_t clock_ns = 1;
static _Atomic long alloc_left = -1;
static atomic_bool alloc_refused;
static int poison = -1;
static uint64_t rss_pages, rss_returnable;
enum { LOG_BYTES = 32768, POISONED_STACK_BYTES = 65536 };
static char log_text[LOG_BYTES];
static size_t log_used;
static void *device_target;
static void *device_textures;

/* The wrapped symbols and the real ones behind them, named through asm labels so no C name is a
 * reserved one. */
#define REAL(name) __asm__("__real_" #name)
#define WRAP(name) __asm__("__wrap_" #name)
void *real_malloc(size_t size) REAL(malloc);
void *real_calloc(size_t count, size_t size) REAL(calloc);
void *real_realloc(void *memory, size_t size) REAL(realloc);
void *wrap_malloc(size_t size) WRAP(malloc);
void *wrap_calloc(size_t count, size_t size) WRAP(calloc);
void *wrap_realloc(void *memory, size_t size) WRAP(realloc);
int wrap_malloc_trim(size_t pad) WRAP(malloc_trim);
void *real_sdl_calloc(size_t count, size_t size) REAL(SDL_calloc);
void *wrap_sdl_calloc(size_t count, size_t size) WRAP(SDL_calloc);
FILE *real_fopen(const char *path, const char *mode) REAL(fopen);
FILE *wrap_fopen(const char *path, const char *mode) WRAP(fopen);
/* What fopen is called on a 32 bit build, which has 64 bit file offsets. */
FILE *wrap_fopen64(const char *path, const char *mode) WRAP(fopen64);
SDL_Window *wrap_create_window(const char *title, int w, int h, SDL_WindowFlags flags)
    WRAP(SDL_CreateWindow);
void wrap_destroy_window(SDL_Window *window) WRAP(SDL_DestroyWindow);
bool wrap_sync_window(SDL_Window *window) WRAP(SDL_SyncWindow);
bool wrap_set_fullscreen(SDL_Window *window, bool on) WRAP(SDL_SetWindowFullscreen);
bool wrap_set_fullscreen_mode(SDL_Window *window, const SDL_DisplayMode *mode) WRAP(SDL_SetWindowFullscreenMode);
const SDL_DisplayMode *wrap_fullscreen_mode(SDL_Window *window) WRAP(SDL_GetWindowFullscreenMode);
SDL_WindowFlags wrap_window_flags(SDL_Window *window) WRAP(SDL_GetWindowFlags);
bool wrap_set_window_size(SDL_Window *window, int w, int h) WRAP(SDL_SetWindowSize);
bool wrap_window_size(SDL_Window *window, int *w, int *h) WRAP(SDL_GetWindowSize);
bool wrap_window_pixels(SDL_Window *window, int *w, int *h) WRAP(SDL_GetWindowSizeInPixels);
bool wrap_window_move(SDL_Window *window, int x, int y) WRAP(SDL_SetWindowPosition);
bool wrap_closest_mode(SDL_DisplayID display, int w, int h, float hz, bool dense,
                       SDL_DisplayMode *out) WRAP(SDL_GetClosestFullscreenDisplayMode);
SDL_DisplayID *wrap_displays(int *count) WRAP(SDL_GetDisplays);
SDL_DisplayID wrap_primary_display(void) WRAP(SDL_GetPrimaryDisplay);
SDL_DisplayID wrap_window_display(SDL_Window *window) WRAP(SDL_GetDisplayForWindow);
const char *wrap_display_name(SDL_DisplayID display) WRAP(SDL_GetDisplayName);
const SDL_DisplayMode *wrap_current_mode(SDL_DisplayID display) WRAP(SDL_GetCurrentDisplayMode);
const SDL_DisplayMode *wrap_desktop_mode(SDL_DisplayID display) WRAP(SDL_GetDesktopDisplayMode);
bool wrap_usable_bounds(SDL_DisplayID display, SDL_Rect *out) WRAP(SDL_GetDisplayUsableBounds);
const char *wrap_video_driver(void) WRAP(SDL_GetCurrentVideoDriver);
void wrap_delay(Uint32 ms) WRAP(SDL_Delay);
uint64_t wrap_nanoseconds(void) WRAP(Sys_Nanoseconds);
const Sys_GpuDevice *wrap_gpu_backend(void) WRAP(Sys_GpuBackend);
uint64_t wrap_gpu_window_flags(void) WRAP(Sys_GpuWindowFlags);
Sys_Thread *real_thread_start(const char *name, Sys_ThreadFn run, void *context)
    REAL(Sys_ThreadStart);
Sys_Thread *wrap_thread_start(const char *name, Sys_ThreadFn run, void *context)
    WRAP(Sys_ThreadStart);
bool real_fence_init(Sys_Fence *fence, uint64_t value) REAL(Sys_FenceInit);
bool wrap_fence_init(Sys_Fence *fence, uint64_t value) WRAP(Sys_FenceInit);

static bool alloc_refuse(void) {
    long left = atomic_load(&alloc_left);
    if (left < 0)
        return false;
    if (left == 0) {
        atomic_store(&alloc_refused, true);
        return true;
    }
    atomic_store(&alloc_left, left - 1);
    return false;
}
void *wrap_malloc(size_t size) {
    if (alloc_refuse())
        return NULL;
    void *memory = real_malloc(size);
    if (memory && poison >= 0)
        memset(memory, poison, size);
    return memory;
}
void *wrap_calloc(size_t count, size_t size) {
    return alloc_refuse() ? NULL : real_calloc(count, size);
}
void *wrap_realloc(void *memory, size_t size) {
    if (alloc_refuse())
        return NULL;
    const size_t had = memory && poison >= 0 ? malloc_usable_size(memory) : 0;
    unsigned char *grown = real_realloc(memory, size);
    if (grown && poison >= 0 && size > had)
        memset(grown + had, poison, size - had);
    return grown;
}
void *wrap_sdl_calloc(size_t count, size_t size) {
    if (harness_fail.state_calloc && count == SYS_PIPELINE_STATES && size == sizeof(R_DrawState))
        return NULL;
    return real_sdl_calloc(count, size);
}

/* The memory report the prewarm reads, so its bound does not depend on the machine. */
FILE *wrap_fopen(const char *path, const char *mode) {
    static char text[160];
    if (!strcmp(path, "/proc/meminfo"))
        Test_Text(text, sizeof text, "MemTotal: 33554432 kB\nMemAvailable: %llu kB\n",
                  (unsigned long long)(harness_fail.available_kib ? harness_fail.available_kib
                                                                  : 16777216u));
    else if (!strcmp(path, "/proc/self/status"))
        Test_Text(text, sizeof text, "Name:\ttest\nVmRSS:\t%llu kB\n",
                  (unsigned long long)rss_pages * 4u);
    else if (!strcmp(path, "/proc/self/cgroup"))
        Test_Text(text, sizeof text, "0::/\n");
    else if (!strncmp(path, "/sys/fs/cgroup", 14))
        return NULL;
    else
        return real_fopen(path, mode);
    return fmemopen(text, strlen(text), "r");
}
FILE *wrap_fopen64(const char *path, const char *mode) {
    return wrap_fopen(path, mode);
}

/* One display and at most one window. A size set while fullscreen takes once the window leaves it. */
enum { DISPLAY_ID = 1, DISPLAY_WIDTH = 1024, DISPLAY_HEIGHT = 768 };
static const SDL_DisplayMode desktop_mode = {
    .displayID = DISPLAY_ID, .w = DISPLAY_WIDTH, .h = DISPLAY_HEIGHT, .refresh_rate = 60.0f};
static struct {
    bool made;
    bool exclusive;
    int w, h;
    SDL_WindowFlags flags;
    SDL_DisplayMode mode;
} fake_window;

static bool is_window(const SDL_Window *window) {
    return fake_window.made && (const void *)window == (const void *)&fake_window;
}

void harness_rotate(void) {
    const int width = fake_window.w;
    fake_window.w = fake_window.h;
    fake_window.h = width;
    SDL_Event event = {.window = {.type = SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED, .data1 = fake_window.w,
                                  .data2 = fake_window.h}};
    CHECK(SDL_PushEvent(&event));
}

SDL_Window *wrap_create_window(const char *title, int w, int h, SDL_WindowFlags flags) {
    (void)title;
    if (harness_fail.window_create) {
        (void)SDL_SetError("no window");
        return NULL;
    }
    CHECK(!fake_window.made);
    fake_window.made = true;
    fake_window.exclusive = false;
    fake_window.w = w > 0 ? w : 1;
    fake_window.h = h > 0 ? h : 1;
    fake_window.flags = flags;
    return (SDL_Window *)(void *)&fake_window;
}
void wrap_destroy_window(SDL_Window *window) {
    CHECK(is_window(window));
    fake_window.made = false;
}
bool wrap_sync_window(SDL_Window *window) {
    return is_window(window);
}
bool wrap_set_fullscreen(SDL_Window *window, bool on) {
    if (harness_fail.fullscreen && on) {
        (void)SDL_SetError("no fullscreen");
        return false;
    }
    if (!is_window(window))
        return false;
    if (on)
        fake_window.flags |= SDL_WINDOW_FULLSCREEN;
    else
        fake_window.flags &= ~SDL_WINDOW_FULLSCREEN;
    return true;
}
bool wrap_set_fullscreen_mode(SDL_Window *window, const SDL_DisplayMode *mode) {
    if (!is_window(window))
        return false;
    fake_window.exclusive = mode != NULL;
    if (mode)
        fake_window.mode = *mode;
    return true;
}
const SDL_DisplayMode *wrap_fullscreen_mode(SDL_Window *window) {
    return is_window(window) && fake_window.exclusive ? &fake_window.mode : NULL;
}
SDL_WindowFlags wrap_window_flags(SDL_Window *window) {
    return is_window(window) ? fake_window.flags : 0u;
}
bool wrap_set_window_size(SDL_Window *window, int w, int h) {
    if (!is_window(window) || w < 1 || h < 1)
        return false;
    fake_window.w = w;
    fake_window.h = h;
    return true;
}
bool wrap_window_size(SDL_Window *window, int *w, int *h) {
    if (!is_window(window))
        return false;
    const bool full = (fake_window.flags & SDL_WINDOW_FULLSCREEN) != 0;
    *w = full ? DISPLAY_WIDTH : fake_window.w;
    *h = full ? DISPLAY_HEIGHT : fake_window.h;
    return true;
}
bool wrap_window_pixels(SDL_Window *window, int *w, int *h) {
    return !harness_fail.window_size && wrap_window_size(window, w, h);
}
bool wrap_window_move(SDL_Window *window, int x, int y) {
    (void)x;
    (void)y;
    return is_window(window) && !harness_fail.window_move;
}
bool wrap_closest_mode(SDL_DisplayID display, int w, int h, float hz, bool dense,
                       SDL_DisplayMode *out) {
    (void)w;
    (void)h;
    (void)hz;
    (void)dense;
    if (harness_fail.closest_mode || display != DISPLAY_ID)
        return false;
    *out = desktop_mode;
    return true;
}
SDL_DisplayID *wrap_displays(int *count) {
    if (harness_fail.displays) {
        *count = 0;
        (void)SDL_SetError("no displays");
        return NULL;
    }
    SDL_DisplayID *list = SDL_malloc(2 * sizeof *list);
    if (list) {
        list[0] = DISPLAY_ID;
        list[1] = 0;
        *count = 1;
    }
    return list;
}
SDL_DisplayID wrap_primary_display(void) {
    return DISPLAY_ID;
}
SDL_DisplayID wrap_window_display(SDL_Window *window) {
    return is_window(window) ? DISPLAY_ID : 0u;
}
const char *wrap_display_name(SDL_DisplayID display) {
    return display == DISPLAY_ID ? "fake display" : NULL;
}
const SDL_DisplayMode *wrap_current_mode(SDL_DisplayID display) {
    return display == DISPLAY_ID ? &desktop_mode : NULL;
}
const SDL_DisplayMode *wrap_desktop_mode(SDL_DisplayID display) {
    return wrap_current_mode(display);
}
bool wrap_usable_bounds(SDL_DisplayID display, SDL_Rect *out) {
    if (display != DISPLAY_ID)
        return false;
    *out = (SDL_Rect){.w = DISPLAY_WIDTH, .h = DISPLAY_HEIGHT};
    return true;
}
const char *wrap_video_driver(void) {
    return harness_fail.dummy_driver ? "dummy" : "fake";
}
void wrap_delay(Uint32 ms) {
    atomic_fetch_add(&clock_ns, (uint64_t)ms * 1000000u);
}
uint64_t wrap_nanoseconds(void) {
    return atomic_fetch_add(&clock_ns, 1000u);
}
Sys_Thread *wrap_thread_start(const char *name, Sys_ThreadFn run, void *context) {
    return harness_fail.thread_start ? NULL : real_thread_start(name, run, context);
}
bool wrap_fence_init(Sys_Fence *fence, uint64_t value) {
    return !harness_fail.fence_init && real_fence_init(fence, value);
}

uint64_t harness_hash(uint64_t hash, const void *bytes, size_t size) {
    const unsigned char *at = bytes;
    for (size_t i = 0; i < size; ++i)
        hash = (hash ^ at[i]) * UINT64_C(1099511628211);
    return hash;
}
#define HASH(value)                                                                                \
    (harness_seen.digest = harness_hash(harness_seen.digest, &(value), sizeof(value)))

static void device_release(void) {
    if (device_target) {
        free(device_target);
        device_target = NULL;
        --harness_seen.live;
    }
    if (device_textures) {
        free(device_textures);
        device_textures = NULL;
        --harness_seen.live;
    }
    harness_seen.textures = 0;
}

static bool device_open(SDL_Window *window, bool headless, char *error, size_t size) {
    ++harness_seen.opens;
    (void)headless;
    if (!window || harness_fail.open ||
        (harness_fail.open_after && harness_seen.opens >= (unsigned)harness_fail.open_after)) {
        if (harness_fail.open_silent)
            return Sys_VideoFail("fake open");
        Test_Text(error, size, "fake device refused");
        return false;
    }
    return true;
}
static void device_close(void) {
    ++harness_seen.closes;
    device_release();
}
static bool device_bind(void) {
    ++harness_seen.binds;
    return !harness_fail.bind;
}
static void device_unbind(void) {
    ++harness_seen.unbinds;
}
static bool device_target_make(uint32_t width, uint32_t height, uint32_t msaa) {
    ++harness_seen.targets;
    if (harness_fail.target || width > 16384u || height > 16384u)
        return Sys_VideoFail("fake target");
    if (!device_target) {
        device_target = malloc(16);
        ++harness_seen.live;
    }
    harness_seen.target_width = width;
    harness_seen.target_height = height;
    harness_seen.target_msaa = msaa;
    return true;
}
static bool device_upload(const R_Mesh *mesh, size_t keep) {
    ++harness_seen.uploads;
    if (harness_fail.upload || keep > harness_seen.textures)
        return Sys_VideoFail("fake upload");
    for (size_t i = keep; i < mesh->texture_count; ++i) {
        const R_Texture *texture = &mesh->textures[i];
        harness_seen.digest = harness_hash(harness_seen.digest, texture->rgba8,
                                           (size_t)texture->width * texture->height * 4u);
    }
    if (mesh->texture_count && !device_textures) {
        device_textures = malloc(16);
        ++harness_seen.live;
    }
    harness_seen.textures = mesh->texture_count;
    return true;
}

static bool is_fill(const float color[4]) {
    for (int i = 0; i < 3; ++i)
        if (color[i] != (float)sys_progress_orange[i] / 255.0f)
            return false;
    return true;
}

static void see_batch(const R_Pass *pass, const R_Batch *batch) {
    CHECK(batch->material_index < pass->mesh.material_count);
    CHECK((size_t)batch->first_index + batch->index_count <= pass->mesh.index_count);
    R_DrawState state = R_DrawStateFromMaterial(&pass->mesh.materials[batch->material_index]);
    if (pass->draw_state_count) {
        CHECK(batch->draw_state_index < pass->draw_state_count);
        state = pass->draw_states[batch->draw_state_index];
    }
    const bool fields[2] = {state.depth_test, state.depth_write};
    HASH(fields);
    HASH(state.cull_mode);
    HASH(state.blend_mode);
    HASH(state.combiner_mode);
    HASH(batch->first_index);
    HASH(batch->index_count);
    if (pass->scissor.enabled && pass->scissor.width == 1 && pass->scissor.height == 1 &&
        harness_seen.state_count < HARNESS_STATE_LOG) {
        if (pass->lit) {
            CHECK(pass->lights && pass->lights->shadow_quality < R_SHADOW_LEVELS);
            ++harness_seen.tiers[pass->lights->shadow_quality];
            harness_seen.soft_tiers += pass->lights->soft;
        }
        harness_seen.states[harness_seen.state_count++] = (SysPipelineState){
            .depth_test = state.depth_test,
            .depth_write = state.depth_write,
            .cull = state.cull_mode,
            .blend = state.blend_mode,
            .lit = pass->lit,
            .filtered = state.sampler.filter == R_FILTER_LINEAR,
        };
    }
}

int wrap_malloc_trim(size_t pad) {
    const uint64_t back = rss_returnable;
    CHECK(pad == 0 && back <= rss_pages);
    rss_pages -= back;
    rss_returnable = 0;
    return back != 0;
}

static bool device_draw(const R_CommandList *commands) {
    ++harness_seen.draws;
    atomic_fetch_add(&clock_ns, harness_fail.frame_ns);
    rss_pages += harness_fail.rss_growth_pages;
    rss_returnable += harness_fail.rss_free_pages;
    if (harness_fail.rotate_at && --harness_fail.rotate_at == 0)
        harness_rotate();
    if (harness_fail.draw)
        return Sys_VideoFail("fake draw");
    if (harness_fail.skip_frames && Sys_VideoPrewarming()) {
        --harness_fail.skip_frames;
        Sys_VideoFrameSkipped();
        return true;
    }
    harness_seen.passes = commands->pass_count;
    for (size_t p = 0; p < commands->pass_count; ++p) {
        const R_Pass *pass = &commands->passes[p];
        HASH(pass->clear_flags);
        harness_seen.clears += pass->clear_flags == R_CLEAR_ALL;
        if (!pass->has_mesh)
            continue;
        const R_Mesh *mesh = &pass->mesh;
        harness_seen.digest = harness_hash(harness_seen.digest, mesh->vertices,
                                           mesh->vertex_count * sizeof(R_Vertex));
        harness_seen.digest =
            harness_hash(harness_seen.digest, mesh->indices, mesh->index_count * sizeof(uint32_t));
        for (size_t v = 0; v < mesh->vertex_count; ++v)
            if (mesh->vertices[v].position[0] > harness_seen.fill_right &&
                is_fill(mesh->vertices[v].color))
                harness_seen.fill_right = mesh->vertices[v].position[0];
        for (size_t b = 0; b < mesh->batch_count; ++b)
            see_batch(pass, &mesh->batches[b]);
    }
    return true;
}
static bool device_present(Sys_PresentMode mode) {
    ++harness_seen.presents;
    harness_seen.mode = mode;
    return !harness_fail.present;
}
static bool device_read(unsigned char **rgb, uint32_t *width, uint32_t *height) {
    if (harness_fail.read_pixels)
        return false;
    *rgb = SDL_malloc(12);
    if (!*rgb)
        return false;
    for (int i = 0; i < 12; ++i)
        (*rgb)[i] = (unsigned char)(i * 7);
    *width = 2;
    *height = 2;
    return true;
}
static bool device_stats(R_RenderStats *out) {
    *out = (R_RenderStats){.pass_count = (uint32_t)harness_seen.passes};
    return true;
}
static const char *device_name(void) {
    return "fake";
}
static bool device_present_supported(Sys_PresentMode mode) {
    return mode != SYS_PRESENT_MAILBOX;
}
static bool device_msaa_supported(uint32_t samples) {
    return samples == 2 || samples == 4;
}
static bool device_draws_lights(void) {
    return true;
}
static bool device_shows_filters(void) {
    return true;
}
static bool device_frames(uint32_t frames) {
    return frames >= 1 && frames <= 3;
}
static bool device_info(Sys_GpuInfo *out) {
    *out = (Sys_GpuInfo){.max_texture = 16384, .software = harness_fail.info_software};
    Test_Text(out->renderer, sizeof out->renderer, "Fake 1.0");
    Test_Text(out->adapter, sizeof out->adapter, "Fake Adapter");
    return true;
}
static bool device_arm(void) {
    return true;
}
static bool device_pending(void) {
    return false;
}
static void device_wait(void) {
    ++harness_seen.waits;
}
static bool device_select(const char *renderer, const char *adapter, char *error, size_t size) {
    if (harness_fail.select_new &&
        (strcmp(renderer, "auto") != 0 || strcmp(adapter, "auto") != 0)) {
        Test_Text(error, size, "fake device cannot choose %s", renderer);
        return false;
    }
    return true;
}

static const char *device_needs(void) {
    return HARNESS_NEED;
}

const Sys_GpuDevice *wrap_gpu_backend(void) {
    static const Sys_GpuDevice device = {
        .open = device_open,
        .close = device_close,
        .bind_thread = device_bind,
        .unbind_thread = device_unbind,
        .target = device_target_make,
        .upload = device_upload,
        .draw = device_draw,
        .present = device_present,
        .read_pixels = device_read,
        .stats = device_stats,
        .name = device_name,
        .needs = device_needs,
        .present_supported = device_present_supported,
        .msaa_supported = device_msaa_supported,
        .draws_lights = device_draws_lights,
        .shows_filters = device_shows_filters,
        .frames_in_flight = device_frames,
        .info = device_info,
        .arm_capture = device_arm,
        .capture_pending = device_pending,
        .read_armed = device_read,
        .wait_idle = device_wait,
        .select = device_select,
    };
    return &device;
}
uint64_t wrap_gpu_window_flags(void) {
    return 0;
}

static void note_keep(const char *message) {
    const size_t length = strlen(message);
    if (log_used + length + 2 < sizeof log_text) {
        memcpy(log_text + log_used, message, length);
        log_used += length;
        log_text[log_used++] = '\n';
        log_text[log_used] = '\0';
    }
}
static void SDLCALL log_keep(void *userdata, int category, SDL_LogPriority priority,
                             const char *message) {
    (void)userdata;
    (void)category;
    (void)priority;
    note_keep(message);
}
bool harness_logged(const char *text) {
    return strstr(log_text, text) != NULL;
}
void harness_log_clear(void) {
    log_used = 0;
    log_text[0] = '\0';
}
void harness_dump_log(void) {
    (void)fputs(log_text, stderr);
}

void harness_reset(void) {
    harness_fail = (HarnessFail){.frame_ns = 1000000u};
    harness_seen.state_count = 0;
    harness_seen.fill_right = -2.0f;
    rss_pages = 1000;
    rss_returnable = 0;
    harness_log_clear();
}
static int idle(void *context) {
    (void)context;
    return 0;
}
void harness_begin(void) {
    harness_seen = (HarnessSeen){.digest = UINT64_C(14695981039346656037)};
    harness_reset();
    SDL_SetLogOutputFunction(log_keep, NULL);
    Com_NoteTo(note_keep);
    CHECK(SDL_InitSubSystem(SDL_INIT_EVENTS));
    /* SDL makes its registry of threads at the first one and never frees a thread it could not enter. One thread now
     * keeps that allocation out of the runs that refuse allocations. */
    Sys_Thread *first = Sys_ThreadStart("first", idle, NULL);
    CHECK(first && Sys_ThreadJoin(first) == 0);
}
void harness_end(void) {
    Sys_VideoShutdown();
    CHECK(harness_seen.live == 0);
    SDL_Quit();
}
void harness_alloc_fail_at(long nth) {
    atomic_store(&alloc_refused, false);
    atomic_store(&alloc_left, nth);
}
bool harness_alloc_ok(void) {
    atomic_store(&alloc_left, -1);
    return atomic_load(&alloc_refused);
}
static void poison_stack(unsigned char byte) {
    volatile unsigned char stack[POISONED_STACK_BYTES];
    for (size_t i = 0; i < sizeof stack; ++i)
        stack[i] = byte;
}
void harness_poison(unsigned char byte) {
    poison = byte;
    poison_stack(byte);
}

void harness_font(SysBootFont *font, unsigned char width) {
    static uint8_t atlas[96 * 36 * 4]; /* cells of 4 pixels with one on each side */
    uint8_t widths[SYS_BOOT_FONT_COUNT];
    memset(atlas, 255, sizeof atlas);
    memset(widths, width, sizeof widths);
    CHECK(sys_boot_font_init(font, atlas, 96, 36, 1, widths, 1));
}

R_Mesh harness_quad(HarnessQuad *quad, size_t texture_count) {
    *quad = (HarnessQuad){
        .vertices = {{.position = {-0.5f, -0.5f, 0.5f}, .color = {1, 1, 1, 1}, .uv = {0, 0}},
                     {.position = {0.5f, -0.5f, 0.5f}, .color = {1, 1, 1, 1}, .uv = {1, 0}},
                     {.position = {0.5f, 0.5f, 0.5f}, .color = {1, 1, 1, 1}, .uv = {1, 1}},
                     {.position = {-0.5f, 0.5f, 0.5f}, .color = {1, 1, 1, 1}, .uv = {0, 1}}},
        .indices = {0, 1, 2, 0, 2, 3},
        .material = {.texture_index = texture_count ? 0 : R_TEXTURE_NONE},
        .batch = {.index_count = 6},
    };
    for (size_t i = 0; i < sizeof quad->texels; ++i)
        quad->texels[i] = (uint8_t)(i * 11);
    quad->textures[0] = (R_Texture){.width = 2, .height = 2, .rgba8 = quad->texels};
    quad->textures[1] = (R_Texture){.width = 1, .height = 1, .rgba8 = quad->texels};
    return (R_Mesh){.vertices = quad->vertices,
                    .vertex_count = 4,
                    .indices = quad->indices,
                    .index_count = 6,
                    .textures = texture_count ? quad->textures : NULL,
                    .texture_count = texture_count,
                    .materials = &quad->material,
                    .material_count = 1,
                    .batches = &quad->batch,
                    .batch_count = 1};
}

bool harness_scene(R_CommandList *commands, const R_Mesh *mesh) {
    static const float black[4] = {0, 0, 0, 1};
    static R_DrawState flat;
    flat = R_DrawStateFromMaterial(&mesh->materials[0]);
    flat.depth_test = false;
    flat.depth_write = false;
    R_Begin(commands, black);
    bool ok = true;
    for (int i = 0; ok && i < 3; ++i) {
        R_Pass pass;
        R_PassInit(&pass);
        pass.clear_flags = i == 0 ? R_CLEAR_ALL : i == 1 ? R_CLEAR_DEPTH : R_CLEAR_NONE;
        pass.mesh = *mesh;
        pass.has_mesh = true;
        if (i == 2) {
            pass.draw_states = &flat;
            pass.draw_state_count = 1;
        }
        ok = R_SubmitPass(commands, &pass);
    }
    return ok;
}
