/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Proves frame.c + n64c_sched.c execute graphics tasks on the host thread: the native host is only ever called from it. */
#include "../boot/frame.h"
#include "../boot/frame_rig.h"
#include "../boot/start_options.h"
#include "../core/n64c_internal.h"
#include "../core/n64c_memory.h"
#include "../../code/debug/native_diag.h"
#include "../../code/debug/native_tas.h"
#include "../render/native_host.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
static int checks;
#define CHECK(c)                                                                                                       \
    do {                                                                                                               \
        checks++;                                                                                                      \
        if (!(c)) {                                                                                                    \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);                                               \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)

void native_diag_rendered_frame(void) {}

static pthread_t host_thread;
static int renderer;
static unsigned gfx_runs;
static unsigned gfx_on_host;
static unsigned gfx_on_guest;
static unsigned host_calls_off_thread;
static unsigned events_polled;
#define HOST ((N64cNativeHost *)&renderer)

/* Every host call is counted when it is not made on the host thread. */
static void on_host(void)
{
    if (!pthread_equal(pthread_self(), host_thread)) host_calls_off_thread++;
}

const N64cHostSys *n64c_native_host_sys(void)
{
    static const N64cHostSys none;
    return &none;
}
N64cNativeHost *n64c_native_host_open(const N64cHostSys *sys, const N64cNativeHostConfig *c)
{
    (void)sys; (void)c;
    renderer = 1;
    return HOST;
}
void n64c_native_host_close(N64cNativeHost *f) { (void)f; renderer = 0; }

int n64c_native_host_run_task(N64cNativeHost *f, const N64cGfxMem *m, uint32_t dl, N64cDlStats *st)
{
    (void)f; (void)m; (void)dl;
    gfx_runs++;
    if (pthread_equal(pthread_self(), host_thread)) gfx_on_host++;
    else gfx_on_guest++;
    *st = (N64cDlStats){.commands = 4};
    return 4;
}
bool n64c_native_host_read(N64cNativeHost *f, uint32_t *out, uint32_t w, uint32_t h)
{
    (void)f; (void)out; (void)w; (void)h;
    return true;
}
void n64c_native_host_group_begin(N64cNativeHost *f) { (void)f; on_host(); }
int n64c_native_host_group_end(N64cNativeHost *f) { (void)f; on_host(); return 3; }
uint64_t n64c_native_host_interp_select(N64cNativeHost *f, uint32_t physical, int sequence)
{
    (void)f; (void)sequence;
    return physical ? (uint64_t)gfx_runs + 1 : 0;
}
bool n64c_native_host_interp_draw(N64cNativeHost *f, float alpha) { (void)f; (void)alpha; on_host(); return true; }
void n64c_native_host_interp_late_look(N64cNativeHost *f, float yaw, float pitch) { (void)f; (void)yaw; (void)pitch; }
bool n64c_native_host_interp_present(N64cNativeHost *f) { (void)f; on_host(); return true; }
bool n64c_native_host_info(N64cNativeHost *f, Sys_DisplayInfo *info)
{
    (void)f;
    memset(info, 0, sizeof *info);
    info->refresh_hz = 120.0f;
    info->vsync_available = true;
    info->vrr_available = true;
    return true;
}
bool n64c_native_host_events(N64cNativeHost *f, Sys_Input *input)
{
    (void)f; (void)input;
    on_host();
    return ++events_polled <= 6;
}
bool n64c_native_host_msaa_supported(N64cNativeHost *f, uint32_t samples) { (void)f; (void)samples; return false; }
bool n64c_native_host_texture_filter(N64cNativeHost *f, int mode) { (void)f; (void)mode; return true; }
bool n64c_native_host_msaa(N64cNativeHost *f, uint32_t samples) { (void)f; (void)samples; return true; }
bool n64c_native_host_world_smooth(N64cNativeHost *f, int on) { (void)f; (void)on; return true; }
bool n64c_native_host_brightness(N64cNativeHost *f, int percent) { (void)f; (void)percent; return true; }
bool n64c_native_host_monitor(N64cNativeHost *f, uint32_t index) { (void)f; (void)index; return true; }
bool n64c_native_host_topology(N64cNativeHost *f, Sys_MonitorInfo *monitors, size_t capacity, size_t *count, char *renderer_text,
                               size_t renderer_size)
{
    (void)f; (void)monitors; (void)capacity; (void)renderer_text; (void)renderer_size;
    *count = 0;
    return true;
}
bool n64c_native_host_display(N64cNativeHost *f, const Sys_DisplayRequest *request, float *applied, char *error, size_t capacity)
{
    (void)f; (void)error; (void)capacity;
    *applied = request->scale;
    return true;
}
bool n64c_native_host_sizes(N64cNativeHost *f, uint32_t *ww, uint32_t *wh, uint32_t *rw, uint32_t *rh)
{
    (void)f;
    *ww = 640; *wh = 480; *rw = 640; *rh = 480;
    return true;
}
void n64c_native_host_target(N64cNativeHost *f, uint32_t *w, uint32_t *h)
{
    (void)f;
    if (w) *w = 640;
    if (h) *h = 480;
}
bool n64c_native_host_max_dimensions(N64cNativeHost *f, uint32_t *mw, uint32_t *mh)
{
    (void)f;
    if (mw) *mw = 16384;
    if (mh) *mh = 16384;
    return true;
}
bool n64c_native_host_present_mode(N64cNativeHost *f, Sys_PresentMode mode) { (void)f; (void)mode; return true; }
bool n64c_native_host_capture_file(N64cNativeHost *f, const char *path) { (void)f; (void)path; return true; }
bool n64c_native_host_capture_pending(N64cNativeHost *f) { (void)f; return false; }
bool n64c_native_host_capture_arm(N64cNativeHost *f) { (void)f; return true; }
bool n64c_native_host_capture_rgba(N64cNativeHost *f, uint32_t *out, uint32_t w, uint32_t h)
{
    (void)f; (void)out; (void)w; (void)h;
    return false;
}
void n64c_native_host_lifecycle_hook(N64cNativeHost *f, N64cNativeHostLifecycleHook hook, void *user)
{
    (void)f; (void)hook; (void)user;
}
bool n64c_native_host_paused(const N64cNativeHost *f) { (void)f; return false; }
uint64_t n64c_native_host_lifecycle_epoch(const N64cNativeHost *f) { (void)f; return 0; }
void n64c_native_host_quit(N64cNativeHost *f) { (void)f; }
void n64c_native_host_audio_hook(N64cNativeHost *f, Sys_AudioDeviceHook hook, void *context)
{
    (void)f; (void)hook; (void)context;
}
struct SDL_Window *n64c_native_host_window(N64cNativeHost *f)
{
    (void)f;
    return NULL;
}
bool n64c_native_host_event_hook(N64cNativeHost *f, N64cHostEventHook hook, void *context)
{
    (void)f; (void)hook; (void)context;
    return true;
}
bool n64c_native_host_present(N64cNativeHost *f, uint32_t phys) { (void)f; (void)phys; on_host(); return true; }
bool n64c_native_host_closed(const N64cNativeHost *f) { (void)f; return false; }
void n64c_native_host_stop_text(N64cNativeHost *f, const char *text) { (void)f; (void)text; }

static OSThread guest_thread;
static OSMesgQueue vi_q;
static OSMesg vi_msgs[4];
static OSTask gfx_task;

static void guest_worker(void *arg)
{
    uint8_t *ram = arg;
    OSMesg msg;
    n64c_vi_set_event(&vi_q, (OSMesg){.data32 = 1}, 1);
    for (;;) {
        osRecvMesg(&vi_q, &msg, OS_MESG_BLOCK);
        gfx_task.type = M_GFXTASK;
        gfx_task.data_ptr = (u64 *)(ram + 0x100);
        gfx_task.data_size = 32;
        osSpTaskStartGo(&gfx_task);
        n64c_vi_swap_buffer(ram + 0x400);
    }
}

int main(void)
{
    host_thread = pthread_self();
    const char *rom_path = "frame-pingpong-rom.bin";
    FILE *rom = fopen(rom_path, "wb");
    CHECK(rom != NULL);
    if (rom) {
        unsigned char zeros[4096] = {0};
        CHECK(fwrite(zeros, 1, sizeof zeros, rom) == sizeof zeros);
        fclose(rom);
    }
    N64cConfig cfg = {.rom_path = rom_path};
    n64c_init(&cfg);
    CHECK(n64c_memory_open(&(N64cMemoryConfig){.rdram_bytes = 0x400000u, .rom_bytes = 4096u, .video_clock_hz = 48681812u}));
    const u32 ram_bytes = n64c_memory_ram_size();
    uint8_t *ram = n64c_memory_ram(0, ram_bytes);
    CHECK(ram != NULL && ram_bytes >= 0x1000);
    CHECK(n64c_boot_frame_start(320, 240, ram_bytes, 640, 480));
    n64c_host_record(&gfx_task);

    char error[128] = {0};
    PresentationSettings req = {.unlock = 1, .vsync = 1, .cap_policy = CAP_AUTO};
    PresentationSettings eff = {0};
    CHECK(n64c_presentation_apply(&req, &eff, error, sizeof error));

    osCreateMesgQueue(&vi_q, vi_msgs, 4);
    osCreateThread(&guest_thread, 1, guest_worker, ram, NULL, 10);
    osStartThread(&guest_thread);
    n64c_run_idle();

    CHECK(n64c_boot_frame_live() == 1);
    n64c_boot_frame_close();
    n64c_host_record_release(&gfx_task);
    n64c_shutdown();
    n64c_memory_close();
    remove(rom_path);

    printf("frame_pingpong: gfx_runs=%u on_host=%u on_guest=%u off_thread_calls=%u\n", gfx_runs, gfx_on_host, gfx_on_guest,
           host_calls_off_thread);
    CHECK(gfx_runs >= 4);
    CHECK(gfx_on_guest == 0 && gfx_on_host == gfx_runs);
    CHECK(host_calls_off_thread == 0);

    printf("frame_pingpong: %s (%d checks, %d failures)\n", failures ? "FAIL" : "ok", checks, failures);
    return failures ? 1 : 0;
}
