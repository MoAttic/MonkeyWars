/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Proves frame.c + n64c_sched.c execute graphics tasks on the host thread with zero per-tick GL context ping-pong. */
#include "../boot/frame.h"
#include "../boot/frame_rig.h"
#include "../boot/start_options.h"
#include "../core/n64c_internal.h"
#include "../core/n64c_memory.h"
#include "../debug/n64c_diag.h"
#include "../debug/n64c_tas.h"
#include "../fast3d/n64c_f3d.h"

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

void n64c_diag_rendered_frame(void) {}

static pthread_t host_thread;
static int renderer;
static unsigned gfx_runs;
static unsigned gfx_on_host;
static unsigned gfx_on_guest;
static unsigned context_bind_calls;
static unsigned context_unbind_calls;
static unsigned events_polled;

N64cF3d *n64c_f3d_open(const N64cF3dConfig *c)
{
    (void)c;
    renderer = 1;
    return (N64cF3d *)&renderer;
}
void n64c_f3d_close(N64cF3d *f) { (void)f; renderer = 0; }

static int run_gfx(N64cF3d *f, const N64cGfxMem *m, uint32_t dl, N64cDlStats *st)
{
    (void)f; (void)m; (void)dl;
    gfx_runs++;
    if (pthread_equal(pthread_self(), host_thread)) gfx_on_host++;
    else gfx_on_guest++;
    *st = (N64cDlStats){.commands = 4};
    return 4;
}
int n64c_f3d_run(N64cF3d *f, const N64cGfxMem *m, uint32_t dl, N64cDlStats *st) { return run_gfx(f, m, dl, st); }
int n64c_f3d_run_task(N64cF3d *f, const N64cGfxMem *m, uint32_t dl, uint32_t task, N64cDlStats *st)
{
    (void)task;
    return run_gfx(f, m, dl, st);
}
int n64c_f3d_read(N64cF3d *f, uint32_t phys, uint32_t *out, uint32_t w, uint32_t h, uint32_t rows)
{
    (void)f; (void)phys; (void)out; (void)w; (void)h; (void)rows;
    return 1;
}
void n64c_f3d_unlock(N64cF3d *f, int on) { (void)f; (void)on; }
void n64c_f3d_group_begin(N64cF3d *f) { (void)f; }
int n64c_f3d_group_end(N64cF3d *f) { (void)f; return 3; }
uint64_t n64c_f3d_interp_select(N64cF3d *f, uint32_t physical, int sequence)
{
    (void)f; (void)sequence;
    return physical ? (uint64_t)gfx_runs + 1 : 0;
}
int n64c_f3d_interp_draw(N64cF3d *f, float alpha) { (void)f; (void)alpha; return 1; }
int n64c_f3d_interp_present(N64cF3d *f) { (void)f; return 1; }
void n64c_f3d_context_bind(N64cF3d *f, int bind)
{
    (void)f;
    if (bind) context_bind_calls++;
    else context_unbind_calls++;
}
int n64c_f3d_interp_read(N64cF3d *f, uint32_t *out, uint32_t w, uint32_t h)
{
    (void)f; (void)out; (void)w; (void)h;
    return 1;
}
int n64c_f3d_interp_check(N64cF3d *f, uint32_t w, uint32_t h, uint32_t *d, uint32_t *g)
{
    (void)f; (void)w; (void)h; (void)d; (void)g;
    return 0;
}
uint32_t n64c_f3d_refresh_hz(N64cF3d *f) { (void)f; return 120; }
int n64c_f3d_events(N64cF3d *f)
{
    (void)f;
    return ++events_polled <= 6;
}
void n64c_f3d_overlay(N64cF3d *f, const char *text, int selected_line, int max_scale)
{
    (void)f; (void)text; (void)selected_line; (void)max_scale;
}
int n64c_f3d_is_software(const N64cF3d *f) { (void)f; return 0; }
int n64c_f3d_last_deferred(const N64cF3d *f) { (void)f; return 0; }
void n64c_f3d_aspect_ratio(N64cF3d *f, int mode) { (void)f; (void)mode; }
void n64c_f3d_widescreen(N64cF3d *f, int on) { (void)f; (void)on; }
void n64c_f3d_flush_causes(uint64_t counts[N64C_FLUSH_CAUSES], uint64_t all[N64C_FLUSH_CAUSES])
{
    for (int cause = 0; cause < N64C_FLUSH_CAUSES; cause++)
        counts[cause] = all[cause] = 0;
}
void n64c_f3d_texture_switches(uint64_t out[8])
{
    for (int k = 0; k < 8; k++)
        out[k] = 0;
}
void n64c_f3d_opcode_times(uint64_t ns[N64C_OPCODE_SLOTS], uint64_t calls[N64C_OPCODE_SLOTS],
                           uint64_t flushes[N64C_OPCODE_SLOTS], uint64_t flush_tris[N64C_OPCODE_SLOTS])
{
    for (int slot = 0; slot < N64C_OPCODE_SLOTS; slot++)
        ns[slot] = calls[slot] = flushes[slot] = flush_tris[slot] = 0;
}
int n64c_f3d_msaa_supported(N64cF3d *f, int samples) { (void)f; (void)samples; return 0; }
void n64c_f3d_advanced_video(N64cF3d *f, int filter, int samples, int upscale_smooth)
{
    (void)f; (void)filter; (void)samples; (void)upscale_smooth;
}
void n64c_f3d_brightness(N64cF3d *f, int percent) { (void)f; (void)percent; }
int n64c_f3d_monitor(N64cF3d *f, int index, char *error, size_t capacity)
{
    (void)f; (void)index; (void)error; (void)capacity;
    return 1;
}
void n64c_f3d_topology(const N64cF3d *f, N64cOutputTopology *topology)
{
    (void)f;
    memset(topology, 0, sizeof *topology);
}
void n64c_f3d_shown_cursor(const N64cF3d *f, int *x, int *y) { (void)f; *x = *y = -1; }
void n64c_f3d_tile_hashes(const N64cF3d *f, uint64_t *out)
{
    (void)f;
    for (unsigned i = 0; i < N64C_TRACE_TILES_X * N64C_TRACE_TILES_Y; i++) out[i] = 0;
}
void n64c_f3d_vi_scanout(N64cF3d *f, N64cF3dScanout scanout) { (void)f; (void)scanout; }
int n64c_f3d_display(N64cF3d *f, int mode, uint32_t width, uint32_t height, int percent, int *effective, char *error,
                     size_t capacity)
{
    (void)f; (void)mode; (void)width; (void)height; (void)error; (void)capacity;
    *effective = percent;
    return 1;
}
void n64c_f3d_sizes(const N64cF3d *f, uint32_t *ww, uint32_t *wh, uint32_t *rw, uint32_t *rh)
{
    (void)f;
    *ww = 640; *wh = 480; *rw = 640; *rh = 480;
}
void n64c_f3d_max_dimensions(const N64cF3d *f, uint32_t *mw, uint32_t *mh)
{
    (void)f;
    if (mw) *mw = 16384;
    if (mh) *mh = 16384;
}
int n64c_f3d_vsync(N64cF3d *f, int mode) { (void)f; return mode; }
int n64c_f3d_vrr_available(const N64cF3d *f) { (void)f; return 1; }
int n64c_f3d_vsync_available(const N64cF3d *f) { (void)f; return 1; }
void n64c_f3d_window_shot(N64cF3d *f, const char *path) { (void)f; (void)path; }
int n64c_f3d_window_shot_pending(const N64cF3d *f) { (void)f; return 0; }
void n64c_f3d_window_capture_arm(N64cF3d *f) { (void)f; }
int n64c_f3d_window_capture_read(N64cF3d *f, uint32_t phys, uint32_t *out, uint32_t w, uint32_t h)
{
    (void)f; (void)phys; (void)out; (void)w; (void)h;
    return 0;
}
void n64c_f3d_set_lifecycle_hook(N64cF3d *f, N64cF3dLifecycleHook hook, void *user) { (void)f; (void)hook; (void)user; }
int n64c_f3d_paused(const N64cF3d *f) { (void)f; return 0; }
uint64_t n64c_f3d_lifecycle_epoch(const N64cF3d *f) { (void)f; return 0; }
void n64c_f3d_quit(N64cF3d *f) { (void)f; }
void n64c_f3d_set_audio_device_hook(N64cF3dAudioDeviceHook hook) { (void)hook; }
int n64c_f3d_present(N64cF3d *f, uint32_t phys) { (void)f; (void)phys; return 1; }
int n64c_f3d_present_text(N64cF3d *f, uint32_t phys, const char *text) { (void)f; (void)phys; (void)text; return 1; }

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
    N64cPresentationSettings req = {.unlock = 1, .vsync = 1, .cap_policy = N64C_CAP_AUTO};
    N64cPresentationSettings eff = {0};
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

    printf("frame_pingpong: gfx_runs=%u on_host=%u on_guest=%u ctx_bind=%u ctx_unbind=%u\n", gfx_runs, gfx_on_host,
           gfx_on_guest, context_bind_calls, context_unbind_calls);
    CHECK(gfx_runs >= 4);
    CHECK(gfx_on_guest == 0 && gfx_on_host == gfx_runs);
    CHECK(context_bind_calls == 0 && context_unbind_calls == 0);

    printf("frame_pingpong: %s (%d checks, %d failures)\n", failures ? "FAIL" : "ok", checks, failures);
    return failures ? 1 : 0;
}
