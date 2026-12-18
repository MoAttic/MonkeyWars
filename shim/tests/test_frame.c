/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../boot/frame.h"
#include "../boot/frame_rig.h"
#include "../boot/pacing.h"
#include "../boot/start_options.h"
#include "../boot/stop.h"
#include "../fast3d/n64c_f3d.h"
#include "../core/n64c_memory.h"
#include "../debug/n64c_tas.h"
#include "../debug/n64c_diag.h"
#include "../core/n64c_gu.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/wait.h>
#include <unistd.h>
static unsigned checks,render_progress;
void n64c_diag_rendered_frame(void) { render_progress++; }
#define CHECK(x) do { checks++;if (!(x)) { fprintf(stderr,"FAIL:%d:%s\n",__LINE__,#x);exit(1); } } while (0)
static N64cTaskFn tasks[3];
static N64cPresentFn presenter;
static unsigned char ram[4096];
static u32 retraces;
static int scenario,dump_test;
void n64c_set_task_handler(u32 kind,N64cTaskFn fn,void *user) { (void)user;tasks[kind]=fn; }
void n64c_set_present(N64cPresentFn fn,void *user) { (void)user;presenter=fn; }
void *n64c_memory_ram(u32 address,u32 size) { return ((!address && size==sizeof ram) || (address && address<=sizeof ram && size<=sizeof ram-address)) ? ram+address : NULL; }
u32 n64c_memory_ram_size(void) { return sizeof ram; }
u32 n64c_memory_physical(const void *p) { return (u32)(uintptr_t)p & 0x1fffffffu; }
/* TAS seam stand-in: no movie, no live input, no shot or draw trace due. The real n64c_tas.c reads the scheduler clock,
 * which would link the real scheduler, VI, memory and audio over the stand-ins above. */
FILE *n64c_tas_draw_trace(void) { return NULL; }
static const char *shot_dir;
static long shot_due=-1;
static unsigned shot_retrace;
long n64c_tas_take_shot(void) { const long shot=shot_due;shot_due=-1;return shot; }
const char *n64c_tas_shot_dir(void) { return shot_dir; }
int n64c_tas_shot_window(long poll) { return shot_dir && poll==7; }
unsigned long n64c_tas_live_seq(void) { return 0; }
unsigned n64c_tas_gate_epoch(void) { return 0; }
int n64c_tas_gate_seeking(void) { return 0; }
long n64c_tas_poll_count(void) { return 0; }
static int tas_playing;
int n64c_tas_playing(void) { return tas_playing; }
int n64c_tas_live_taken(void) { return 0; }
int n64c_tas_live_released(void) { return 0; }
/* Renderer stand-in: one handle, tasks counted, the presented colour image (physical 0x300) was
 * rendered unless scenario 4. */
static int renderer,window_mode,context_bound;
static uint32_t expected_win_w,expected_win_h,expected_fb_w,expected_fb_h,opened_w,opened_h;
static uint32_t mock_max_w=4096,mock_max_h=4096;
static unsigned presents,f3d_reads,window_capture_arms,window_capture_reads;
static int window_capture_armed,window_capture_valid;
static uint32_t window_capture_phys,window_capture_w,window_capture_h;
static uint32_t shown;
N64cF3d *n64c_f3d_open(const N64cF3dConfig *c)
{
    const uint32_t want_fb_w=expected_fb_w ? expected_fb_w : 2;
    const uint32_t want_fb_h=expected_fb_h ? expected_fb_h : 2;
    CHECK(c->fb_w==want_fb_w && c->fb_h==want_fb_h && !renderer);
    if (expected_win_w) CHECK(c->window_w==expected_win_w && c->window_h==expected_win_h && c->offscreen && c->software);
    else if (window_mode) CHECK(c->window_w==4 && c->window_h==3 && !c->offscreen && !c->software);
    else CHECK(c->window_w==want_fb_w && c->window_h==want_fb_h && c->offscreen && c->software);
    opened_w=c->window_w;
    opened_h=c->window_h;
    window_capture_armed=window_capture_valid=0;
    window_capture_phys=window_capture_w=window_capture_h=0;
    renderer=1;
    context_bound=0;
    return (N64cF3d *)&renderer;
}
void n64c_f3d_close(N64cF3d *f) { CHECK(!f || (f==(N64cF3d *)&renderer && renderer && !context_bound));renderer=0; }
static int render_task(N64cF3d *f,const N64cGfxMem *m,uint32_t address,N64cDlStats *st)
{
    CHECK(f==(N64cF3d *)&renderer && !context_bound && m->base==ram && !m->replay && m->mask==sizeof ram-1 && address==0x100);
    if (dump_test) memset(ram+0x100,0xA5,32); /* completion may recycle the list */
    *st=(N64cDlStats){.commands=4};
    if (scenario==6) { st->unknown=1;st->unknown_op=0x42; }
    return scenario==5 ? -1 : 4;
}
int n64c_f3d_run(N64cF3d *f,const N64cGfxMem *m,uint32_t address,N64cDlStats *st)
{
    CHECK(window_mode && !shot_dir);
    return render_task(f,m,address,st);
}
int n64c_f3d_run_task(N64cF3d *f,const N64cGfxMem *m,uint32_t address,uint32_t task,N64cDlStats *st)
{
    CHECK(!window_mode || shot_dir);
    CHECK((task & 3) == 0);
    return render_task(f,m,address,st);
}
int n64c_f3d_read(N64cF3d *f,uint32_t phys,uint32_t *out,uint32_t w,uint32_t h,uint32_t rows)
{
    CHECK(rows==221);
    CHECK(f==(N64cF3d *)&renderer && phys==0x300);
    f3d_reads++;
    if (scenario==4) return 0;
    for (uint32_t i=0;i<w*h;i++) out[i]=0xff0000ff;
    return 1;
}
#ifdef N64C_FRAME_TEST_CLOCK
/* Drive only the positive interpolation case from a virtual wall clock. A host
 * pause between two retraces must not consume either interpolation budget. */
static int test_clock_active;
static struct timespec test_clock = { .tv_sec = 1 };
static long present_cost_ns = 100000; /* what one interpolated presentation takes on the virtual clock */
static int capture_pacing,fifo;
static long long first_ns,interval_min,interval_max,previous_ns;
static unsigned intervals;
/* The display a fifo swap waits for: one refresh every blank_num/blank_den ns (59.94 Hz unless a check sets another),
 * what the window reads its rate as, and the refreshes that showed the picture before them again. */
static long long blank_num=50050000ll,blank_den=3,previous_blank;
static uint32_t refresh_now=60;
static unsigned repeated,longest_blanks;
static long long virtual_ns(void) { return (long long)test_clock.tv_sec*1000000000ll+test_clock.tv_nsec; }
static void set_virtual_ns(long long ns)
{
    test_clock.tv_sec=(time_t)(ns/1000000000ll);
    test_clock.tv_nsec=(long)(ns%1000000000ll);
}
static void record_present(void)
{
    if (!capture_pacing) return;
    long long now=virtual_ns();
    if (fifo) {
        long long blank=(now-first_ns)*blank_den/blank_num+1;
        now=first_ns+(blank*blank_num+blank_den-1)/blank_den;
        set_virtual_ns(now);
        if (previous_ns) {
            const unsigned blanks=(unsigned)(blank-previous_blank);
            if (blanks>longest_blanks) longest_blanks=blanks;
            repeated+=blanks-1;
        }
        previous_blank=blank;
    }
    if (previous_ns) {
        long long delta=now-previous_ns;
        if (!intervals || delta<interval_min) interval_min=delta;
        if (!intervals || delta>interval_max) interval_max=delta;
        intervals++;
    }
    previous_ns=now;
}
extern int __real_clock_gettime(clockid_t id, struct timespec *now);
extern void __real_n64c_host_sleep_until(const struct timespec *due);
int __wrap_clock_gettime(clockid_t id, struct timespec *now)
{
    if (!test_clock_active || id != CLOCK_MONOTONIC) return __real_clock_gettime(id,now);
    *now=test_clock;
    return 0;
}
void __wrap_n64c_host_sleep_until(const struct timespec *due)
{
    if (!test_clock_active) { __real_n64c_host_sleep_until(due);return; }
    if (due->tv_sec>test_clock.tv_sec || (due->tv_sec==test_clock.tv_sec && due->tv_nsec>test_clock.tv_nsec))
        test_clock=*due;
}
#endif
/* Every retrace draws the same scene as the previous group when group_result is 3. */
static unsigned unlocked,group_begins,group_ends,interp_draws,interp_presents,interp_reads,polls;
enum { host_retrace_us=16683, host_press_us=host_retrace_us+1, host_release_us=70000 };
static unsigned input_edges,input_latency;
static bool host_button,si_button,previous_button;
static int group_result=3,game_30hz;
static unsigned final_alpha_hits;
static float last_alpha;
static unsigned rate_retraces; /* scenario 17: the loop runs this many retraces, then the window closes */
static uint32_t ownership_swaps[32];
static unsigned ownership_count;
static const uint32_t ownership_vi[]={0x300,0x600,0,0x900,0xb00,0xb00};
void n64c_f3d_unlock(N64cF3d *f,int on) { CHECK(f==(N64cF3d *)&renderer);unlocked=(unsigned)on; }
static void (*in_first_group)(void); /* runs once, inside the first picture group (the settings screen applies there) */
void n64c_f3d_group_begin(N64cF3d *f)
{
    CHECK(f==(N64cF3d *)&renderer);
    group_begins++;
    if (in_first_group) { void (*run)(void)=in_first_group;in_first_group=NULL;run(); }
}
int n64c_f3d_group_end(N64cF3d *f)
{
    CHECK(f==(N64cF3d *)&renderer);
    group_ends++;
    if (game_30hz && (retraces%2)==1) return 0;
    return group_result;
}
uint64_t n64c_f3d_interp_select(N64cF3d *f,uint32_t physical,int sequence)
{
    CHECK(f==(N64cF3d *)&renderer);
    if (scenario==18) { /* the replays here blend no camera, so a sequence shows none of them */
        CHECK(physical==ownership_vi[retraces-1] && sequence==(retraces>=5));
        const uint32_t captured[]={0x600,0x600,0x600,0x900,0xb00,0xb00};
        return physical && !sequence && physical==captured[retraces-1] ? retraces : 0;
    }
    if (game_30hz) return !sequence && physical && retraces>=2 ? retraces/2 : 0;
    return !sequence && group_result==3 && physical && (scenario!=0 || retraces>1) ? retraces : 0;
}
int n64c_f3d_interp_draw(N64cF3d *f,float alpha)
{
    CHECK(f==(N64cF3d *)&renderer && alpha>=0 && alpha<=1);
    last_alpha=alpha;interp_draws++;
    if (alpha>=1.0f) final_alpha_hits++;
#ifdef N64C_FRAME_TEST_CLOCK
    if (capture_pacing) set_virtual_ns(virtual_ns()+1000000);
#endif
    return scenario!=18 || retraces!=2; /* the latched list's replay fails */
}
int n64c_f3d_interp_present(N64cF3d *f)
{
    CHECK(f==(N64cF3d *)&renderer);interp_presents++;
    if (scenario==18) {
        CHECK(retraces==4 && ownership_count<sizeof ownership_swaps/sizeof *ownership_swaps);
        ownership_swaps[ownership_count++]=0x900|1;
    }
#ifdef N64C_FRAME_TEST_CLOCK
    if (test_clock_active) {
        record_present();
        test_clock.tv_nsec+=present_cost_ns; /* fixed nonzero presentation cost */
        while (test_clock.tv_nsec>=1000000000L) {
            test_clock.tv_sec++;
            test_clock.tv_nsec-=1000000000L;
        }
    }
#endif
    return 1;
}
int n64c_f3d_interp_read(N64cF3d *f,uint32_t *out,uint32_t w,uint32_t h)
{
    CHECK(f==(N64cF3d *)&renderer);
    for (uint32_t i=0;i<w*h;i++) out[i]=0xff00ff00;
    interp_reads++;
    return 1;
}
void n64c_f3d_context_bind(N64cF3d *f,int bind)
{
    CHECK(f==(N64cF3d *)&renderer && context_bound==(bind ? 0 : 1));
    context_bound=bind ? 1 : 0;
}
int n64c_f3d_interp_check(N64cF3d *f,uint32_t w,uint32_t h,uint32_t *d,uint32_t *g) { (void)d;(void)g; CHECK(f==(N64cF3d *)&renderer && w && h);return 0; }
uint32_t n64c_f3d_refresh_hz(N64cF3d *f)
{
    CHECK(f==(N64cF3d *)&renderer);
#ifdef N64C_FRAME_TEST_CLOCK
    if (capture_pacing) return refresh_now;
#endif
    return 144;
}
static N64cF3dLifecycleHook lifecycle_hook;
static void *lifecycle_user;
static int f3d_paused;
static uint64_t f3d_epoch;
#ifdef N64C_FRAME_TEST_CLOCK
static unsigned lifecycle_bg_events, lifecycle_fg_events;
#endif
int n64c_f3d_events(N64cF3d *f)
{
    CHECK(f==(N64cF3d *)&renderer);
    if (scenario==16) {
        const unsigned now=polls*host_retrace_us;
        host_button=now>=host_press_us && now<host_release_us;
        return ++polls<=7;
    }
    if (scenario==17) return ++polls<=rate_retraces;
#ifdef N64C_FRAME_TEST_CLOCK
    if (scenario==19) {
        ++polls;
        /* Run 3 frames, pause for 30s across 2 polls, resume for 3 frames, pause 30s again, resume 3 frames, close. */
        if (polls==4 || polls==9) {
            f3d_paused=1;
            f3d_epoch++;
            lifecycle_bg_events++;
            if (lifecycle_hook) lifecycle_hook(lifecycle_user,1);
        } else if (polls==5 || polls==10) {
            set_virtual_ns(virtual_ns()+30000000000ll); /* 30 seconds elapsed while backgrounded */
        } else if (polls==6 || polls==11) {
            f3d_paused=0;
            f3d_epoch++;
            lifecycle_fg_events++;
            if (lifecycle_hook) lifecycle_hook(lifecycle_user,0);
        }
        return polls<=13;
    }
#endif
    if (scenario==18) return ++polls<=sizeof ownership_vi/sizeof *ownership_vi;
    ++polls;
    return !unlocked || group_result!=3 || retraces<3;
}
/* The options screen's window side: the frame loop only forwards what the screen asks for. */
void n64c_f3d_overlay(N64cF3d *f,const char *text,int selected_line,int max_scale) { (void)f;(void)text;(void)selected_line;(void)max_scale; }
/* The window stand-in realizes a size other than the one asked for (a borderless window takes the display's, a window
 * manager clamps): the display call only records the mode, the sizes are what the "window" decided. */
static int display_calls,display_refuse,display_mode,wide_now,vsync_can=1,vsync_calls,vsync_now,software_now;
int n64c_f3d_is_software(const N64cF3d *f)
{
    CHECK(f==(N64cF3d *)&renderer);
    return software_now;
}
int n64c_f3d_last_deferred(const N64cF3d *f)
{
    (void)f;
    return 0;
}
static N64cF3dScanout last_scanout;
void n64c_f3d_aspect_ratio(N64cF3d *f,int mode) { CHECK(f==(N64cF3d *)&renderer);wide_now=mode; }
void n64c_f3d_widescreen(N64cF3d *f,int on) { n64c_f3d_aspect_ratio(f, on ? N64C_ASPECT_AUTO : N64C_ASPECT_4_3); }
void n64c_f3d_flush_causes(uint64_t counts[N64C_FLUSH_CAUSES],uint64_t all[N64C_FLUSH_CAUSES])
{
    for (int cause=0;cause<N64C_FLUSH_CAUSES;cause++) counts[cause]=all[cause]=0;
}
void n64c_f3d_texture_switches(uint64_t out[8])
{
    for (int k=0;k<8;k++) out[k]=0;
}
void n64c_f3d_opcode_times(uint64_t ns[N64C_OPCODE_SLOTS],uint64_t calls[N64C_OPCODE_SLOTS],
                           uint64_t flushes[N64C_OPCODE_SLOTS],uint64_t flush_tris[N64C_OPCODE_SLOTS])
{
    for (int slot=0;slot<N64C_OPCODE_SLOTS;slot++) ns[slot]=calls[slot]=flushes[slot]=flush_tris[slot]=0;
}
static int current_filter, current_samples, current_brightness;
int n64c_f3d_msaa_supported(N64cF3d *f,int samples)
{
    CHECK(f==(N64cF3d *)&renderer);
    return samples==4;
}
void n64c_f3d_advanced_video(N64cF3d *f,int filter,int samples,int upscale_smooth)
{
    (void)upscale_smooth;
    CHECK(f==(N64cF3d *)&renderer);
    current_filter=filter;
    current_samples=samples;
}
void n64c_f3d_brightness(N64cF3d *f,int percent)
{
    CHECK(f==(N64cF3d *)&renderer);
    current_brightness=percent;
}
int n64c_f3d_monitor(N64cF3d *f,int index,char *error,size_t capacity)
{
    CHECK(f==(N64cF3d *)&renderer);
    (void)index;
    (void)error;
    (void)capacity;
    return 1;
}
void n64c_f3d_topology(const N64cF3d *f,N64cOutputTopology *topology)
{
    CHECK(f==(const N64cF3d *)&renderer);
    memset(topology,0,sizeof *topology);
}
void n64c_f3d_vi_scanout(N64cF3d *f,N64cF3dScanout scanout) { CHECK(f==(N64cF3d *)&renderer);last_scanout=scanout; }
static uint32_t realized_w=1920,realized_h=1080,realized_render_w=960,realized_render_h=540;
int n64c_f3d_display(N64cF3d *f,int mode,uint32_t width,uint32_t height,int percent,int *effective,char *error,size_t capacity)
{
    CHECK(f==(N64cF3d *)&renderer);
    display_calls++;
    if (display_refuse) { snprintf(error,capacity,"no such mode %ux%u",(unsigned)width,(unsigned)height);return 0; }
    display_mode=mode;*effective=percent;
    return 1;
}
void n64c_f3d_sizes(const N64cF3d *f,uint32_t *ww,uint32_t *wh,uint32_t *rw,uint32_t *rh)
{
    CHECK(f==(N64cF3d *)&renderer);
    *ww=realized_w;*wh=realized_h;*rw=realized_render_w;*rh=realized_render_h;
}
void n64c_f3d_max_dimensions(const N64cF3d *f,uint32_t *mw,uint32_t *mh)
{
    CHECK(f==(N64cF3d *)&renderer);
    if (mw) *mw=mock_max_w;
    if (mh) *mh=mock_max_h;
}
static int vrr_can;
int n64c_f3d_vsync(N64cF3d *f,int mode) { CHECK(f==(N64cF3d *)&renderer);vsync_calls++;if (vsync_can) vsync_now=mode==2 && !vrr_can ? 1 : mode;return vsync_now; }
int n64c_f3d_vrr_available(const N64cF3d *f) { CHECK(f==(const N64cF3d *)&renderer);return vrr_can; }
int n64c_f3d_vsync_available(const N64cF3d *f) { CHECK(f==(const N64cF3d *)&renderer);return vsync_can; }
static int shot_pending;
void n64c_f3d_window_shot(N64cF3d *f,const char *path)
{
    CHECK(f==(N64cF3d *)&renderer && shot_dir && !shot_pending);
    char expected[1024];
    snprintf(expected,sizeof expected,"%s/window-000007.ppm",shot_dir);
    CHECK(!strcmp(path,expected));
    shot_pending=1;
}
int n64c_f3d_window_shot_pending(const N64cF3d *f) { (void)f;return 0; }
void n64c_f3d_window_capture_arm(N64cF3d *f)
{
    CHECK(f==(N64cF3d *)&renderer);
    window_capture_armed=1;
    window_capture_valid=0;
    window_capture_phys=window_capture_w=window_capture_h=0;
    window_capture_arms++;
}
int n64c_f3d_window_capture_read(N64cF3d *f,uint32_t phys,uint32_t *out,uint32_t w,uint32_t h)
{
    CHECK(f==(N64cF3d *)&renderer && out!=NULL);
    window_capture_reads++;
    const int ok=window_capture_valid && window_capture_phys==phys && window_capture_w==w && window_capture_h==h;
    window_capture_armed=window_capture_valid=0;
    window_capture_phys=window_capture_w=window_capture_h=0;
    if (!ok) return 0;
    for (uint32_t i=0;i<w*h;i++) out[i]=0xff0000ff;
    return 1;
}
void n64c_f3d_shown_cursor(const N64cF3d *f,int *x,int *y) { (void)f;*x=*y=-1; }
void n64c_f3d_tile_hashes(const N64cF3d *f,uint64_t *out)
{
    (void)f;
    for (unsigned i=0;i<N64C_TRACE_TILES_X*N64C_TRACE_TILES_Y;i++) out[i]=0;
}
void n64c_f3d_set_lifecycle_hook(N64cF3d *f, N64cF3dLifecycleHook hook, void *user)
{
    CHECK(f == (N64cF3d *)&renderer);
    lifecycle_hook = hook;
    lifecycle_user = user;
}
int n64c_f3d_paused(const N64cF3d *f)
{
    CHECK(f == (const N64cF3d *)&renderer);
    return f3d_paused;
}
uint64_t n64c_f3d_lifecycle_epoch(const N64cF3d *f)
{
    CHECK(f == (const N64cF3d *)&renderer);
    return f3d_epoch;
}
void n64c_f3d_quit(N64cF3d *f) { (void)f; }
static N64cF3dAudioDeviceHook audio_device_hook;
void n64c_f3d_set_audio_device_hook(N64cF3dAudioDeviceHook hook) { audio_device_hook=hook; }
/* Window stand-in: records what the VI showed; a live window is closed by its third presentation. */
int n64c_f3d_present(N64cF3d *f,uint32_t phys)
{
    CHECK(f==(N64cF3d *)&renderer);
    if (shot_pending) { shot_retrace=retraces;shot_pending=0; }
    if (window_capture_armed) {
        window_capture_armed=0;
        window_capture_phys=phys;
        window_capture_w=opened_w;
        window_capture_h=opened_h;
        window_capture_valid=(scenario!=4 && phys==0x300);
    }
    shown=phys;presents++;
#ifdef N64C_FRAME_TEST_CLOCK
    record_present();
#endif
    if (scenario==18) {
        CHECK(ownership_count<sizeof ownership_swaps/sizeof *ownership_swaps);
        ownership_swaps[ownership_count++]=phys;
        return 1;
    }
    return !(window_mode && presents>=3 && scenario!=16 && scenario!=17 && scenario!=19);
}
/* Status frames go to a pipe: the stop ends the (forked) process, the parent reads what was shown. */
static int text_fd=-1;
int n64c_f3d_present_text(N64cF3d *f,uint32_t phys,const char *text)
{
    CHECK(f==(N64cF3d *)&renderer && text_fd>=0);
    char line[128];int n=snprintf(line,sizeof line,"%x:%s|",phys,text);
    CHECK(n>0 && (size_t)n<sizeof line && write(text_fd,line,(size_t)n)==n);
    return 1;
}
/* Scheduler stand-in: scenario 13 is a guest halt (the hook already parked the thread), 14 a host stop. */
static int halted;
int n64c_sched_halted(void) { return halted; }
int n64c_sched_on_guest(void) { return 0; }
void n64c_sched_halt(void) { abort(); }
void n64c_sched_run_on_host(void (*fn)(void *), void *arg) { if (fn) fn(arg); }
#if __SIZEOF_POINTER__ > 4
void *n64c_guest_pointer(unsigned int word) { return (void *)(uintptr_t)word; }
unsigned int n64c_guest_word(const void *host) { (void)host; return 0; }
#if __SIZEOF_POINTER__ != 4
int n64c_record_is_host(const void *record) { (void)record; return 1; } /* every task here is a host layout OSTask the test built */
#endif
#endif
u32 n64c_vi_retrace_count(void) { return retraces; }
static const OSViMode *vi_mode;
static u32 vi_rows=221;
static u32 vi_control;
const OSViMode *n64c_vi_mode(void) { return vi_mode; }
u32 n64c_vi_control(void) { return vi_control; }
static f32 vi_scale=1.0f;
f32 n64c_vi_y_scale(void) { return vi_scale; }
u32 n64c_vi_rows(void) { return vi_rows; } /* the VI window the pictures are cut to */
int n64c_frame(void)
{
    retraces++;
#ifdef N64C_FRAME_TEST_CLOCK
    if (capture_pacing) set_virtual_ns(virtual_ns()+(retraces%2 ? 1000000 : 5000000));
#endif
    if (scenario==16) {
        CHECK(polls==retraces);
        /* The game gets the previous read before it starts another SI read. */
        if (si_button && !previous_button) {
            input_edges++;
            input_latency=(retraces-1)*host_retrace_us-host_press_us;
        }
        previous_button=si_button;
        si_button=host_button;
    }
    if (scenario!=2) {
        OSTask task={.type=M_GFXTASK,.data_ptr=(void *)(uintptr_t)0x100,.data_size=32};
        if (scenario==7) task.data_size=3;
        if (scenario>=8 && scenario<=11) task.type=M_AUDTASK;
        if (scenario==9) task.data_size=3;
        if (scenario==10) { task.data_size=8;memcpy(ram+0x100,"\x00\x00\x00\xff\x00\x00\x00\x00",8); } /* opcode 0xff */
        if (scenario==11) task.data_ptr=(void *)(uintptr_t)0x0ff8; /* list runs past RDRAM */
        tasks[task.type](&task,NULL);
        if (scenario==13) { n64c_boot_stop_symbol="func_guest";halted=1; }
        if (scenario==14) n64c_boot_missing("func_host");
    }
    if (scenario==15 && retraces==1) { /* the player opens the options screen inside a game menu */
        OSContPad pad={0};
        n64c_menu_context(N64C_MENU_PAUSE,0);
        n64c_menu_filter(&pad,0);n64c_menu_filter(&pad,1);
    }
    if (shot_dir && retraces==1) shot_due=7;
    if (scenario==18) {
        const u32 physical=ownership_vi[retraces-1];
        if (retraces==5) n64c_menu_sequence_begin();
        presenter(physical ? (void *)(uintptr_t)(0xa0000000u|physical) : NULL,NULL);
        return 1;
    }
    presenter(scenario==3 ? NULL : (void *)(uintptr_t)0xa0000300,NULL);
    return scenario!=1;
}
/* A held retrace: only the picture, no guest work; the first one closes the screen again. */
static int held_frames;
/* The scheduler is mocked here, so the capture's trace hook has nothing to listen to. */
void n64c_sched_trace(void (*sink)(const char *line, void *user), void *user) { (void)sink; (void)user; }
int n64c_frame_held(void)
{
    held_frames++;
    OSContPad pad={0};
    n64c_menu_filter(&pad,0);n64c_menu_filter(&pad,1);
    presenter((void *)(uintptr_t)0xa0000300,NULL);
    return 1;
}
static void start(int mode)
{
    scenario=mode;retraces=0;presents=0;shown=0;render_progress=0;polls=0;
    CHECK(n64c_boot_frame_start(2,2,sizeof ram,window_mode ? 4 : 0,window_mode ? 3 : 0));
    n64c_menu_sequence_end();
}
/* Observed state handed to the settings host at startup. */
static struct { unsigned loads,requests,observes;N64cOptions observed; } host;
static bool host_load(void *c,N64cOptions *o)
{
    (void)c;
    host.loads++;
    o->display.fullscreen=N64C_WIN_FULLSCREEN;
    o->display.width=1920;
    o->display.height=1080;
    return true;
}
static bool host_request(void *c,const N64cOptions *r,N64cOptions *e,char *error,size_t capacity)
{
    (void)c;(void)r;(void)e;(void)error;(void)capacity;
    host.requests++;
    return true;
}
static void host_observe(void *c,const N64cOptions *o) { (void)c;host.observes++;host.observed=*o; }
/* The options screen applies from inside n64c_frame(), with the picture group open. */
static int inside_unlocked_at_apply=-1,inside_ok;
static void apply_inside_group(void)
{
    char error[256];
    N64cPresentationSettings want={.unlock=0,.cap_policy=N64C_CAP_MAX},got;
    inside_ok=n64c_presentation_apply(&want,&got,error,sizeof error) && got.unlock==0 && got.cap_hz==0;
    inside_unlocked_at_apply=(int)unlocked; /* still the old state: the group is open */
}
static void advanced_video_test(void)
{
    N64cAdvancedVideoSettings video={{N64C_FILTER_BILINEAR,8,100}};
    char error[96];
    start(0);
    CHECK(!n64c_advanced_video_validate(&video,error,sizeof error) && strstr(error,"8X MSAA unavailable"));
    n64c_boot_frame_advanced_video(&video);
    CHECK(video.value[N64C_MSAA]==0 && current_samples==0 && current_filter==N64C_FILTER_BILINEAR);
    video.value[N64C_MSAA]=4;
    CHECK(n64c_advanced_video_validate(&video,error,sizeof error));
    n64c_advanced_video_commit(&video);
    n64c_brightness_commit(75);
    float fovy=75.0f;
    CHECK(current_samples==4 && current_brightness==75 && n64c_gu_gameplay_fovy(0.0f,3.0f,&fovy) && fovy==100.0f);
    /* Software renderers default MSAA off at boot even when a saved config requests a supported level. */
    software_now=1;
    video.value[N64C_MSAA]=4;
    n64c_boot_frame_advanced_video(&video);
    CHECK(video.value[N64C_MSAA]==0 && current_samples==0);
    software_now=0;
    n64c_boot_frame_close();
    CHECK(!n64c_gu_gameplay_fovy(0.0f,3.0f,&fovy) && fovy==100.0f);
}
static void letterbox_test(void)
{
    OSViMode mode={.comRegs={.width=480,.vSync=524},.fldRegs={{.yScale=1560,.vStart=(123u<<16)|435}}};
    vi_mode=&mode;vi_rows=238;
    start(0);
    CHECK(n64c_frame() && last_scanout.rows==238 && last_scanout.top==65 &&
          last_scanout.active==312 && last_scanout.total==437);
    mode.comRegs.vSync=624;mode.fldRegs[0].yScale=1346;mode.fldRegs[0].vStart=(155u<<16)|517;
    vi_rows=238;
    CHECK(n64c_frame() && last_scanout.rows==238 && last_scanout.top==90 &&
          last_scanout.active==362 && last_scanout.total==502);
    mode.comRegs.vSync=524;mode.fldRegs[0].yScale=1675;mode.fldRegs[0].vStart=(58u<<16)|495;
    CHECK(n64c_frame() && last_scanout.total==0); /* HIREZ clears the letterbox */
    mode.comRegs.width=284;mode.comRegs.vSync=525;mode.comRegs.ctrl=0x3006;
    vi_control=0x13006;
    mode.fldRegs[0].yScale=1024;mode.fldRegs[0].vStart=(57u<<16)|498;
    mode.fldRegs[1].yScale=1024;mode.fldRegs[1].vStart=(57u<<16)|498;
    mode.fldRegs[1].origin=568;vi_rows=221;
    CHECK(n64c_frame() && last_scanout.source_top==1 && last_scanout.rows==220 &&
          last_scanout.top==12 && last_scanout.active==220 && last_scanout.total==240 &&
          last_scanout.source_width==284 && last_scanout.control==0x13006);
    mode.comRegs.ctrl=0x324e;mode.comRegs.width=480;mode.comRegs.vSync=524;
    mode.fldRegs[0].origin=0;mode.fldRegs[0].yScale=0x0200068b;
    mode.fldRegs[0].vStart=0x003a01ef;
    mode.fldRegs[1].origin=960;mode.fldRegs[1].yScale=0x0200068b;
    mode.fldRegs[1].vStart=0x003c01f1;
    CHECK(n64c_frame() && last_scanout.source_top==0 && last_scanout.source_width==480 &&
          last_scanout.rows==359 && last_scanout.top==25 && last_scanout.active==436 && last_scanout.total==480);
    mode.comRegs.ctrl=0x13006;mode.comRegs.width=320;mode.comRegs.vSync=625;
    mode.fldRegs[0].yScale=768;mode.fldRegs[0].vStart=(95u<<16)|571;
    mode.fldRegs[1].origin=640;mode.fldRegs[1].yScale=768;mode.fldRegs[1].vStart=(95u<<16)|571;
    vi_rows=179;
    CHECK(n64c_frame() && last_scanout.source_top==1 && last_scanout.source_width==320 &&
          last_scanout.rows==179 && last_scanout.top==26 && last_scanout.active==238 && last_scanout.total==288);
    vi_scale=0.5f;
    CHECK(n64c_frame() && last_scanout.rows==90 && last_scanout.active==238);
    const N64cF3dScanout raster=last_scanout;
    N64cDisplaySettings display={.fullscreen=N64C_WIN_WINDOWED,.width=1920,.height=936,.render_scale=100};
    N64cDisplaySettings effective;
    char error[160];
    CHECK(n64c_display_apply(&display,&effective,error,sizeof error) && !wide_now);
    CHECK(n64c_frame() && !memcmp(&last_scanout,&raster,sizeof raster));
    vi_scale=1.0f;
    vi_mode=NULL;vi_rows=221;vi_control=0;
}
/* Presentation and display: what the window realized is what is reported; unlock and cap take effect at the frame
 * boundary (never inside an open picture group); vsync and unlock never touch the guest's retrace count. */
static void presentation_tests(void)
{
    char error[256];
    N64cPresentationSettings want={0},got;
    int policy;u32 hz;
    /* the cap text: auto/1/empty, max, a rate 2..100000 */
    CHECK(n64c_cap_parse(NULL,&policy,&hz) && policy==N64C_CAP_AUTO && hz==0);
    CHECK(n64c_cap_parse("auto",&policy,&hz) && policy==N64C_CAP_AUTO && n64c_cap_parse("1",&policy,&hz) && policy==N64C_CAP_AUTO);
    CHECK(n64c_cap_parse("max",&policy,&hz) && policy==N64C_CAP_MAX && hz==0);
    CHECK(n64c_cap_parse("2",&policy,&hz) && policy==N64C_CAP_FIXED && hz==2);
    CHECK(n64c_cap_parse("100000",&policy,&hz) && policy==N64C_CAP_FIXED && hz==100000);
    CHECK(!n64c_cap_parse("0",&policy,&hz) && !n64c_cap_parse("100001",&policy,&hz) && !n64c_cap_parse("fast",&policy,&hz) && !n64c_cap_parse("90x",&policy,&hz));
    /* caps: unlock is always there, vsync only when the window's swap can wait, and the display's rate rides along */
    start(0);
    N64cPresentationCaps caps;
    n64c_presentation_caps(&caps);
    CHECK(caps.unlock_available==1 && caps.vsync_available==1 && caps.refresh_hz==144);
    vsync_can=0;vsync_now=0;n64c_presentation_caps(&caps);CHECK(caps.vsync_available==0);
    vsync_can=1;
    /* asking what the window can do never changes the swap interval in force: no request reaches it */
    {
        const int calls=vsync_calls;
        vsync_now=1;n64c_presentation_caps(&caps);CHECK(caps.vsync_available==1 && vsync_calls==calls && vsync_now==1);
        vsync_now=0;n64c_presentation_caps(&caps);CHECK(caps.vsync_available==1 && vsync_calls==calls && vsync_now==0);
    }
    /* a refused request changes nothing and says why */
    want=(N64cPresentationSettings){.unlock=2};
    CHECK(!n64c_presentation_apply(&want,&got,error,sizeof error) && *error);
    want=(N64cPresentationSettings){.cap_policy=N64C_CAP_FIXED,.cap_hz=1};
    CHECK(!n64c_presentation_apply(&want,&got,error,sizeof error) && *error);
    want=(N64cPresentationSettings){.cap_policy=N64C_CAP_FIXED,.cap_hz=100001};
    CHECK(!n64c_presentation_apply(&want,&got,error,sizeof error) && *error);
    want=(N64cPresentationSettings){.cap_policy=7};
    CHECK(!n64c_presentation_apply(&want,&got,error,sizeof error) && unlocked==0);
    /* Original stays locked. Fixed and unlimited carry their effective rates, with both swap intervals. */
    want=(N64cPresentationSettings){0};
    CHECK(n64c_presentation_apply(&want,&got,error,sizeof error) && got.unlock==0 && unlocked==0);
    want=(N64cPresentationSettings){.unlock=1,.vsync=1,.cap_policy=N64C_CAP_FIXED,.cap_hz=60};
    CHECK(n64c_presentation_apply(&want,&got,error,sizeof error) && got.unlock==1 && got.vsync==1 && got.cap_hz==60 && vsync_now==1);
    want.cap_hz=120;want.vsync=0;
    CHECK(n64c_presentation_apply(&want,&got,error,sizeof error) && got.cap_hz==120 && got.vsync==0 && vsync_now==0);
    want.cap_policy=N64C_CAP_MAX;want.cap_hz=9;
    CHECK(n64c_presentation_apply(&want,&got,error,sizeof error) && got.cap_policy==N64C_CAP_MAX && got.cap_hz==0);
    want.cap_policy=N64C_CAP_AUTO;
    CHECK(n64c_presentation_apply(&want,&got,error,sizeof error) && got.cap_hz==144);
    software_now=1;
    CHECK(n64c_presentation_apply(&want,&got,error,sizeof error) && got.cap_hz==60);
    software_now=0;
    want.vsync=2;
    CHECK(!n64c_presentation_apply(&want,&got,error,sizeof error) && strstr(error,"are not 0 or 1"));
    vsync_can=0;want.vsync=1;
    CHECK(!n64c_presentation_apply(&want,&got,error,sizeof error) && vsync_now==0 &&
          !strcmp(error,"Unsupported: cap/vsync settings"));
    want.vsync=0;
    CHECK(n64c_presentation_apply(&want,&got,error,sizeof error) && got.vsync==0);
    vsync_can=1;
    /* adaptive: a window that offers it honours vrr; one that does not falls back to plain vsync and says so in the
     * effective result; vrr without vsync is nothing; a bad vrr value is refused */
    vrr_can=1;
    want=(N64cPresentationSettings){.unlock=1,.vsync=1,.vrr=1,.cap_policy=N64C_CAP_AUTO};
    CHECK(n64c_presentation_apply(&want,&got,error,sizeof error) && got.vsync==1 && got.vrr==1 && vsync_now==2);
    n64c_presentation_caps(&caps);CHECK(caps.vrr_available==1);
    vrr_can=0;
    CHECK(n64c_presentation_apply(&want,&got,error,sizeof error) && got.vsync==1 && got.vrr==0 && vsync_now==1);
    n64c_presentation_caps(&caps);CHECK(caps.vrr_available==0 && caps.vsync_available==1);
    vrr_can=1;
    want.vsync=0;
    CHECK(n64c_presentation_apply(&want,&got,error,sizeof error) && got.vsync==0 && got.vrr==0 && vsync_now==0);
    vsync_can=0;n64c_presentation_caps(&caps);CHECK(caps.vrr_available==0);vsync_can=1;
    want.vsync=1;want.vrr=2;
    CHECK(!n64c_presentation_apply(&want,&got,error,sizeof error) && strstr(error,"vrr"));
    vrr_can=0;
    /* before the loop a request is in force at once; in the loop it waits for the frame boundary: applied inside the
     * first picture group it changes nothing until the next frame, and the guest's retraces are those of a locked run */
    start(0);
    unlocked=0;group_begins=0;
    want=(N64cPresentationSettings){.unlock=1,.cap_policy=N64C_CAP_AUTO};
    CHECK(n64c_presentation_apply(&want,&got,error,sizeof error) && unlocked==1);
    in_first_group=apply_inside_group;
    CHECK(n64c_boot_frame_live()==1 && retraces==3);
    CHECK(inside_ok && inside_unlocked_at_apply==1 && unlocked==0 && group_begins==1 && in_first_group==NULL);
    start(0);
    unlocked=0;group_begins=0;
    CHECK(n64c_boot_frame_live()==1 && retraces==3 && group_begins==0 && unlocked==0); /* off stays off: three retraces as ever */
    /* display: the size reported is what the window realized, not what was asked */
    start(0);
    N64cDisplaySettings ask={.fullscreen=N64C_WIN_BORDERLESS,.width=800,.height=600,.render_scale=50,.aspect_ratio=N64C_ASPECT_AUTO},real;
    realized_w=1920;realized_h=1080;realized_render_w=960;realized_render_h=540;
    CHECK(n64c_display_apply(&ask,&real,error,sizeof error));
    CHECK(real.fullscreen==N64C_WIN_BORDERLESS && real.width==1920 && real.height==1080 && real.render_scale==50 && display_mode==N64C_WIN_BORDERLESS);
    const int before_resize=display_calls;
    realized_h=936;realized_render_h=468;
    ask=real;ask.aspect_ratio=N64C_ASPECT_4_3;
    CHECK(n64c_display_apply(&ask,&real,error,sizeof error) && real.width==1920 && real.height==936 &&
          real.render_scale==50 && real.aspect_ratio==N64C_ASPECT_4_3 && display_calls==before_resize);
    realized_w=1000;realized_h=700;realized_render_w=250;realized_render_h=175; /* the window manager clamped it */
    ask=(N64cDisplaySettings){.fullscreen=N64C_WIN_WINDOWED,.width=4000,.height=3000,.render_scale=100};
    CHECK(n64c_display_apply(&ask,&real,error,sizeof error) && real.width==1000 && real.height==700);
    CHECK(real.render_scale==100);
    display_refuse=1;
    CHECK(!n64c_display_apply(&ask,&real,error,sizeof error) && strstr(error,"4000x3000"));
    display_refuse=0;
    ask=real;ask.aspect_ratio=N64C_ASPECT_21_9;
    int prior_display_calls=display_calls;
    CHECK(n64c_display_apply(&ask,&real,error,sizeof error) && real.aspect_ratio==N64C_ASPECT_21_9 && wide_now==N64C_ASPECT_21_9);
    ask.aspect_ratio=N64C_ASPECT_4_3;
    CHECK(n64c_display_apply(&ask,&real,error,sizeof error) && real.aspect_ratio==N64C_ASPECT_4_3 && wide_now==N64C_ASPECT_4_3 &&
          display_calls==prior_display_calls);
    ask.aspect_ratio=N64C_ASPECT_MAX+1;
    CHECK(!n64c_display_apply(&ask,&real,error,sizeof error) && wide_now==N64C_ASPECT_4_3 && strstr(error,"r_aspectRatio"));
    /* startup: the options as the window realized them reach the bound host, display and presentation, never the defaults */
    N64cOptions now;
    /* a load that fails is reported to the caller and the command line size stands in for the saved one */
    n64c_settings_unbind();
    CHECK(!n64c_boot_load_options(&now,800,600,0));
    CHECK(now.display.width==800 && now.display.height==600);
    CHECK(n64c_settings_bind(&host,host_load,host_request,host_observe));
    memset(&host,0,sizeof host);
    realized_w=1280;realized_h=720;realized_render_w=1280;realized_render_h=720;
    CHECK(n64c_boot_load_options(&now,640,480,0));
    CHECK(now.display.width==1920 && now.display.height==1080 && now.display.fullscreen==N64C_WIN_FULLSCREEN);
    CHECK(n64c_boot_load_options(&now,640,480,1));
    CHECK(now.display.width==640 && now.display.height==480 && now.display.fullscreen==N64C_WIN_FULLSCREEN);
    FILE *log=tmpfile();
    CHECK(log!=NULL);
    CHECK(fflush(stderr)==0);
    const int saved_stderr=dup(STDERR_FILENO);
    CHECK(saved_stderr>=0 && dup2(fileno(log),STDERR_FILENO)>=0);
    display_refuse=1;
    n64c_boot_frame_options(&now);
    display_refuse=0;
    n64c_boot_frame_options(&now);
    CHECK(fflush(stderr)==0 && dup2(saved_stderr,STDERR_FILENO)>=0);
    CHECK(close(saved_stderr)==0 && fseek(log,0,SEEK_SET)==0);
    char log_text[1024];
    const size_t log_size=fread(log_text,1,sizeof log_text-1,log);
    log_text[log_size]='\0';
    CHECK(!ferror(log) && fclose(log)==0);
    CHECK(strcmp(log_text,
          "boot-options: start display refused: no such mode 640x480\n"
          "boot-options: start window=windowed 1280x720 unlock=0 scale=100%\n"
          "boot-options: start window=fullscreen 1280x720 unlock=0 scale=100%\n")==0);
    CHECK(host.observes==2 && host.observed.display.fullscreen==N64C_WIN_FULLSCREEN &&
          host.observed.display.width==1280 && host.observed.display.height==720 &&
          host.observed.display.render_scale==100 && host.observed.display.aspect_ratio==N64C_ASPECT_AUTO &&
          wide_now==N64C_ASPECT_AUTO);
    CHECK(now.hud_corners==1 && n64c_hud_corners()==1);
    /* offscreen startup skips fullscreen display switches while still wiring aspect ratio and HUD corners */
    const int offscreen_display_calls=display_calls;
    n64c_boot_frame_host(NULL,NULL,1);
    now.hud_corners=0;
    now.display.aspect_ratio=N64C_ASPECT_4_3;
    n64c_boot_frame_options(&now);
    CHECK(display_calls==offscreen_display_calls && wide_now==N64C_ASPECT_4_3 && n64c_hud_corners()==0);
    now.hud_corners=1;
    now.display.aspect_ratio=N64C_ASPECT_AUTO;
    n64c_boot_frame_options(&now);
    CHECK(display_calls==offscreen_display_calls && wide_now==N64C_ASPECT_AUTO && n64c_hud_corners()==1);
    n64c_boot_frame_host(NULL,NULL,0);
    CHECK(host.requests==0 && host.loads==2);
    n64c_settings_unbind();
    const unsigned observes_before_unbind=host.observes;
    n64c_boot_frame_options(&now);
    CHECK(host.observes==observes_before_unbind);
    unlocked=0;
}
static char activity[128];
static void record_activity(const char *text)
{
    snprintf(activity,sizeof activity,"%s",text);
}
#ifdef N64C_FRAME_TEST_CLOCK
/* One live run under r_vsync 1, r_fpsUnlock 1 and r_fpsCap auto (or a fixed cap when cap_hz > 0): every swap waits
 * for the next refresh of a display that refreshes once every num/den ns while the window reads its rate as hz.
 * phase_offset_ns shifts the display vblank origin before start to test arbitrary startup phase. Returns elapsed
 * virtual wall nanoseconds. */
static long long vsync_display_run(long long num,long long den,uint32_t hz,unsigned vis,int use_fifo,u32 cap_hz,
                                   long long phase_offset_ns)
{
    char error[256];
    start(17);
    capture_pacing=1;fifo=use_fifo;
    blank_num=num;blank_den=den;refresh_now=hz;
    previous_ns=previous_blank=0;intervals=repeated=longest_blanks=0;
    interval_min=interval_max=0;
    const long long wall_start=virtual_ns();
    first_ns=wall_start-phase_offset_ns;
    rate_retraces=vis;
    N64cPresentationSettings want={
        .unlock=1,
        .cap_policy=cap_hz ? N64C_CAP_FIXED : N64C_CAP_AUTO,
        .cap_hz=cap_hz,
        .vsync=1,
    },got;
    CHECK(n64c_presentation_apply(&want,&got,error,sizeof error) && got.vsync==1);
    interp_draws=interp_presents=final_alpha_hits=0;
    CHECK(n64c_boot_frame_live()==1 && retraces==vis && polls==retraces+1);
    CHECK(interp_presents==interp_draws && presents==(game_30hz ? 1u : 0u));
    const long long elapsed=virtual_ns()-wall_start;
    printf("vsync display=%lld/%lld ns read=%u Hz cap=%u fifo=%d: %u retraces, %u pictures, %u repeated, longest=%u, range=%lld..%lld ns\n",
           num,den,(unsigned)hz,(unsigned)cap_hz,use_fifo,retraces,interp_presents,repeated,longest_blanks,
           interval_min,interval_max);
    capture_pacing=0;fifo=0;
    blank_num=50050000ll;blank_den=3;refresh_now=60;
    return elapsed;
}
/* 60 Hz / 90 Hz / 120 Hz / 144 Hz / 240 Hz decoupled vsync pacing without double-waiting, plus 59.94 Hz,
 * misreported Android refresh rates, triple-buffered fast swaps, LTPO adaptive refresh, capped refresh,
 * non-blocking vsync fallback, 30 Hz interpolation alpha exactness, and TAS pacing preservation. */
static void vsync_pacing_tests(void)
{
    enum { TEN_SECONDS=600 }; /* 600 retraces are 10.01 s of the NTSC clock */
    const long long ntsc_10s=TEN_SECONDS*16683333ll;

    /* A 60.000 Hz display read as 60 Hz: zero double-wait, zero repeated refreshes, exact 59.94 Hz sim clock. */
    const long long hz60_elapsed=vsync_display_run(50000000ll,3,60,TEN_SECONDS,1,0,0);
    CHECK(interp_presents>=TEN_SECONDS && interp_presents<=TEN_SECONDS+2 && intervals+1==interp_presents);
    CHECK(repeated==0 && longest_blanks==1);
    CHECK(interval_min>=16666666 && interval_max<=16666667);
    CHECK(hz60_elapsed>=ntsc_10s-20000000ll && hz60_elapsed<=ntsc_10s+50000000ll);

    /* Same 60.000 Hz display over 2002 retraces (33.4 s, past two 1001-VI beat periods): zero hitches, 1.0x sim. */
    const long long beat_elapsed=vsync_display_run(50000000ll,3,60,2002,1,0,0);
    CHECK(interp_presents>=2002 && interp_presents<=2005 && repeated==0 && longest_blanks==1);
    CHECK(interval_min>=16666666 && interval_max<=16666667);
    CHECK(beat_elapsed>=2002ll*16683333ll-20000000ll && beat_elapsed<=2002ll*16683333ll+50000000ll);

    /* Arbitrary mid-refresh startup phase (vblank 1 arrives 4.67 ms after loop start): locks onto vblank with zero hitches. */
    vsync_display_run(50000000ll,3,60,TEN_SECONDS,1,0,12000000ll);
    CHECK(interp_presents>=TEN_SECONDS && interp_presents<=TEN_SECONDS+2 && repeated==0 && longest_blanks==1);
    CHECK(interval_min>=16666666 && interval_max<=16666667);

    /* A 59.96 Hz CVT gamescope display rounded to 60 Hz: zero repeated refreshes, one picture per vblank. */
    vsync_display_run(100000000000ll,5996,60,TEN_SECONDS,1,0,0);
    CHECK(interp_presents>=TEN_SECONDS && interp_presents<=TEN_SECONDS+2 && repeated==0 && longest_blanks==1);

    /* Decoupled presentation also eliminates hitches even when refresh is truncated to 59 Hz on a 60.000 Hz display. */
    const long long trunc59_elapsed=vsync_display_run(50000000ll,3,59,TEN_SECONDS,1,0,0);
    CHECK(interp_presents>=TEN_SECONDS && interp_presents<=TEN_SECONDS+2);
    CHECK(repeated==0 && longest_blanks==1);
    CHECK(trunc59_elapsed>=ntsc_10s-20000000ll && trunc59_elapsed<=ntsc_10s+50000000ll);

    /* A true 59.94006 Hz display read as 60 Hz: exact 59.94 Hz cadence, zero repeated refreshes. */
    vsync_display_run(50050000ll,3,60,TEN_SECONDS,1,0,0);
    CHECK(interp_presents==TEN_SECONDS && repeated==0 && longest_blanks==1);
    CHECK(interval_min>=16683333 && interval_max<=16683334);

    /* A true 120.000 Hz display read as 120 Hz under r_fpsCap=auto: 120 FPS render, exact 1.0x sim clock, zero hitches. */
    const long long hz120_elapsed=vsync_display_run(25000000ll,3,120,TEN_SECONDS,1,0,0);
    CHECK(interp_presents>=TEN_SECONDS*2 && interp_presents<=TEN_SECONDS*2+3 && repeated==0 && longest_blanks==1);
    CHECK(interval_min>=8333333 && interval_max<=8333334);
    CHECK(hz120_elapsed>=ntsc_10s-20000000ll && hz120_elapsed<=ntsc_10s+50000000ll);

    /* Android high-FPS regression: display reports refresh_hz=60 while SurfaceFlinger actually swaps at 120.000 Hz.
     * Simulation MUST stay locked to 1.0x real time (10.01 s for 600 retraces, never 5.0 s or 7.5 s), while display
     * presents smoothly at 120 FPS with zero repeated refreshes. */
    const long long android120_elapsed=vsync_display_run(25000000ll,3,60,TEN_SECONDS,1,0,0);
    CHECK(interp_presents>=TEN_SECONDS*2 && interp_presents<=TEN_SECONDS*2+3 && repeated==0 && longest_blanks==1);
    CHECK(interval_min>=8333333 && interval_max<=8333334);
    CHECK(android120_elapsed>=ntsc_10s-20000000ll && android120_elapsed<=ntsc_10s+50000000ll);

    /* 90 Hz display (both accurately reported as 90 Hz and misreported as 60 Hz): 90 FPS render, 1.0x sim clock. */
    const long long hz90_elapsed=vsync_display_run(100000000ll,9,90,TEN_SECONDS,1,0,0);
    CHECK(interp_presents>=899 && interp_presents<=903 && repeated==0 && longest_blanks==1);
    CHECK(hz90_elapsed>=ntsc_10s-20000000ll && hz90_elapsed<=ntsc_10s+50000000ll);
    const long long android90_elapsed=vsync_display_run(100000000ll,9,60,TEN_SECONDS,1,0,0);
    CHECK(interp_presents>=899 && interp_presents<=903 && repeated==0 && longest_blanks==1);
    CHECK(android90_elapsed>=ntsc_10s-20000000ll && android90_elapsed<=ntsc_10s+50000000ll);

    /* 144 Hz and 240 Hz displays under r_fpsCap=auto: render scales to display rate while sim stays locked at 1.0x. */
    const long long hz144_elapsed=vsync_display_run(1000000000ll,144,144,TEN_SECONDS,1,0,0);
    CHECK(interp_presents>=1438 && interp_presents<=1445 && repeated==0 && longest_blanks==1);
    CHECK(hz144_elapsed>=ntsc_10s-20000000ll && hz144_elapsed<=ntsc_10s+50000000ll);
    const long long hz240_elapsed=vsync_display_run(12500000ll,3,240,TEN_SECONDS,1,0,0);
    /* The mock guest costs 5 ms every other VI, longer than one 4.17 ms refresh, so that refresh is physically
     * missed: 3.5 pictures per VI is the ceiling here (2100), never more than one refresh repeated at a time. */
    CHECK(interp_presents>=2100 && interp_presents<=2406 && longest_blanks<=2);
    CHECK(hz240_elapsed>=ntsc_10s-20000000ll && hz240_elapsed<=ntsc_10s+50000000ll);

    /* Triple-buffered fast eglSwapBuffers (2.0 ms swap return, fifo=0, vsync=1): sim MUST stay locked to 1.0x. */
    present_cost_ns=2000000;
    const long long tb120_elapsed=vsync_display_run(25000000ll,3,120,TEN_SECONDS,0,0,0);
    CHECK(tb120_elapsed>=ntsc_10s-20000000ll && tb120_elapsed<=ntsc_10s+50000000ll);
    CHECK(interp_presents>=1180 && interp_presents<=1230);
    const long long tb60_elapsed=vsync_display_run(25000000ll,3,60,TEN_SECONDS,0,0,0);
    CHECK(tb60_elapsed>=ntsc_10s-20000000ll && tb60_elapsed<=ntsc_10s+50000000ll);
    present_cost_ns=100000;

    /* Adaptive LTPO display reporting 120 Hz while pacing swaps at 60.000 Hz: smooth 60 FPS with 1.0x sim clock. */
    const long long ltpo_elapsed=vsync_display_run(50000000ll,3,120,TEN_SECONDS,1,0,0);
    CHECK(interp_presents>=TEN_SECONDS && interp_presents<=TEN_SECONDS+2 && repeated==0 && longest_blanks==1);
    CHECK(ltpo_elapsed>=9900000000ll && ltpo_elapsed<=10200000000ll);

    /* A 120.000 Hz display with r_fpsCap=60 stays paced at 60 Hz (does not run at 120 Hz). */
    const long long cap60_elapsed=vsync_display_run(25000000ll,3,120,120,1,60,0);
    CHECK(interp_presents>=119 && interp_presents<=121);
    CHECK(cap60_elapsed>=120*16683333ll-20000000ll);

    /* Non-blocking swap (driver overrode vsync off): falls back to wall-clock sleep instead of running uncapped. */
    const long long noblock_elapsed=vsync_display_run(50000000ll,3,60,120,0,0,0);
    /* the first three presents run before two swaps outrun the cap, and a streak of quick swaps must follow it */
    CHECK(interp_presents>=120 && interp_presents<=123+(N64C_SWAP_OUTRUN_STREAK-1));
    CHECK(noblock_elapsed>=119*16683333ll);

    /* TAS playback keeps exact 59.94006 Hz NTSC wall time even under vsync on a 60.000 Hz display. */
    tas_playing=1;
    const long long tas_elapsed=vsync_display_run(50000000ll,3,60,TEN_SECONDS,1,0,0);
    tas_playing=0;
    CHECK(interp_presents>=TEN_SECONDS && interp_presents<=TEN_SECONDS+2);
    CHECK(tas_elapsed>=ntsc_10s-20000000ll);

    /* 30 Hz game (unlock.period=2) under 60.000 Hz vsync reaches alpha=1.0 on the second VI of every
     * game frame (preserving the game-surface reuse fast path) with zero repeated refreshes. */
    game_30hz=1;
    vsync_display_run(50000000ll,3,60,121,1,0,0);
    game_30hz=0;
    CHECK(presents==1 && interp_presents>=120 && interp_presents<=121 && repeated==0 && longest_blanks==1);
    CHECK(final_alpha_hits>=60);

    /* Locked 60 Hz (r_fpsUnlock=0, r_vsync=1) on a 60.000 Hz display avoids double-waiting, and on a 120.000 Hz
     * display stays locked to 1.0x real time (never accelerates to 2x speed). */
    {
        char error[256];
        start(17);
        capture_pacing=1;fifo=1;
        blank_num=50000000ll;blank_den=3;refresh_now=60;
        previous_ns=previous_blank=0;intervals=repeated=longest_blanks=0;
        interval_min=interval_max=0;
        first_ns=virtual_ns();
        rate_retraces=TEN_SECONDS;
        N64cPresentationSettings want={.unlock=0,.cap_policy=N64C_CAP_AUTO,.cap_hz=0,.vsync=1},got;
        CHECK(n64c_presentation_apply(&want,&got,error,sizeof error) && got.vsync==1 && got.unlock==0);
        interp_draws=interp_presents=0;
        CHECK(n64c_boot_frame_live()==1 && retraces==TEN_SECONDS && presents==TEN_SECONDS && interp_presents==0);
        CHECK(repeated==0 && longest_blanks==1);
        CHECK(interval_min>=16666666 && interval_max<=16666667);
        /* Locked mode on a 120.000 Hz display (8.33 ms swaps) must still take 10.01 s for 600 retraces. */
        start(17);
        capture_pacing=1;fifo=1;
        blank_num=25000000ll;blank_den=3;refresh_now=120;
        previous_ns=previous_blank=0;intervals=repeated=longest_blanks=0;
        interval_min=interval_max=0;
        const long long locked120_start=virtual_ns();
        first_ns=locked120_start;
        rate_retraces=TEN_SECONDS;
        CHECK(n64c_presentation_apply(&want,&got,error,sizeof error) && got.vsync==1 && got.unlock==0);
        interp_draws=interp_presents=0;
        CHECK(n64c_boot_frame_live()==1 && retraces==TEN_SECONDS && presents==TEN_SECONDS && interp_presents==0);
        const long long locked120_elapsed=virtual_ns()-locked120_start;
        CHECK(locked120_elapsed>=ntsc_10s-20000000ll && locked120_elapsed<=ntsc_10s+50000000ll);
        capture_pacing=0;fifo=0;
        blank_num=50050000ll;blank_den=3;refresh_now=60;
    }
}
#endif

int main(int argc,char **argv)
{
    CHECK(argc==2);
    /* The fixture owns its output paths, timing, and expected stop behavior. */
    const char *const inherited[]={
        "N64C_FIRST_GFX_DL",
        "N64C_VIEW",
        "N64C_VIEW_FPS",
        "N64C_FPS_UNLOCK_CHECK",
        "N64C_SPEED",
        "N64C_RELEASE_AUDIO_CAPTURE",
        "N64C_MISSING_SWEEP",
    };
    for (size_t i=0;i<sizeof inherited/sizeof inherited[0];i++) CHECK(unsetenv(inherited[i])==0);
    u32 speed=7;
    CHECK(n64c_parse_speed(NULL,&speed) && speed==1);
    CHECK(n64c_parse_speed("0",&speed) && speed==0);
    CHECK(n64c_parse_speed("8",&speed) && speed==8);
    CHECK(!n64c_parse_speed("x",&speed) && !n64c_parse_speed("2x",&speed) && !n64c_parse_speed("1001",&speed));
    u32 pak_ram=7;
    CHECK(n64c_parse_pak(NULL,0x800000u,&pak_ram) && pak_ram==0x800000u);
    CHECK(n64c_parse_pak("",0x400000u,&pak_ram) && pak_ram==0x400000u);
    CHECK(n64c_parse_pak("off",0x800000u,&pak_ram) && pak_ram==0x400000u);
    CHECK(n64c_parse_pak("on",0x400000u,&pak_ram) && pak_ram==0x800000u);
    CHECK(!n64c_parse_pak("ON",0x800000u,&pak_ram) && !n64c_parse_pak("4",0x800000u,&pak_ram));
    struct timespec t0={5,999999999},due;
    CHECK(!n64c_retrace_due(&t0,60,0,&due)); /* uncapped: no wait */
    CHECK(n64c_retrace_due(&t0,60000,1,&due) && due.tv_sec==1006 && due.tv_nsec==999999999); /* 60000 retraces = 1001 s */
    CHECK(n64c_retrace_due(&t0,60000,4,&due) && due.tv_sec==256 && due.tv_nsec==249999999); /* 250.25 s */
    /* The CTest argument selects the build flavour. Each invocation owns its
     * files so an aborted or concurrent run cannot satisfy the duplicate checks. */
    char output[1024];
    int length=snprintf(output,sizeof output,"%s/frame-XXXXXX",argv[1]);
    CHECK(length>0 && (size_t)length<sizeof output && mkdtemp(output)!=NULL);
    char path[sizeof output+sizeof "/frame.ppm"];
    snprintf(path,sizeof path,"%s/frame.ppm",output);
    CHECK(!n64c_boot_frame_start(0,2,sizeof ram,0,0));
    expected_fb_w=2;expected_fb_h=5000;
    CHECK(!n64c_boot_frame_start(2,5000,sizeof ram,0,0));
    CHECK(!renderer);
    expected_fb_w=expected_fb_h=0;
    CHECK(!n64c_boot_frame_start(2,2,1,0,0));
    CHECK(!n64c_boot_frame_start(2,2,sizeof ram,4,0));
    n64c_boot_frame_host(NULL,NULL,1);
    expected_win_w=5000;expected_win_h=3;
    CHECK(!n64c_boot_frame_start(2,2,sizeof ram,5000,3));
    CHECK(!renderer);
    /* 8K (7680x4320) succeeds when the active device reports matching GPU limits and capture obeys the same limit. */
    mock_max_w=16384;mock_max_h=16384;
    expected_win_w=7680;expected_win_h=4320;
    CHECK(n64c_boot_frame_start(2,2,sizeof ram,7680,4320));
    CHECK(!n64c_boot_frame_capture(path,3,20000,4320));
    n64c_boot_frame_close();
    mock_max_w=4096;mock_max_h=4096;
    expected_win_w=expected_win_h=0;
    n64c_boot_frame_host(NULL,NULL,0);
    start(0);
    f3d_reads=0;window_capture_arms=0;window_capture_reads=0;
    CHECK(!n64c_boot_frame_capture(path,0,2,2));
    CHECK(n64c_boot_frame_capture(path,3,2,2));
    CHECK(retraces==3 && presents==3 && shown==0x300);
    CHECK(f3d_reads==0 && window_capture_arms==1 && window_capture_reads==1);
    FILE *f=fopen(path,"rb");CHECK(f!=NULL);
    unsigned char data[24]={0};size_t n=fread(data,1,sizeof data,f);fclose(f);
    CHECK(n==23 && !memcmp(data,"P6\n2 2\n255\n",11));
    for (unsigned i=11;i<23;i+=3) CHECK(data[i]==255 && data[i+1]==0 && data[i+2]==0);
    CHECK(!n64c_boot_frame_capture(path,3,2,2)); /* never overwrite accepted evidence */
    start(0);
    CHECK(!n64c_boot_frame_capture(path,3,2,2)); /* never overwrite even after a fresh capture pass */
    CHECK(unlink(path)==0);
    /* Offscreen capture at explicit WxH opens the capture window at WxH and writes composed pixels at WxH. */
    n64c_boot_frame_host(NULL,NULL,1);
    expected_win_w=8;expected_win_h=6;
    scenario=0;retraces=0;presents=0;shown=0;render_progress=0;polls=0;
    CHECK(n64c_boot_frame_start(2,2,sizeof ram,8,6));
    CHECK(!n64c_boot_stop_hook);
    CHECK(n64c_boot_frame_capture(path,3,8,6));
    f=fopen(path,"rb");CHECK(f!=NULL);
    unsigned char wide_data[160]={0};size_t wide_n=fread(wide_data,1,sizeof wide_data,f);fclose(f);
    CHECK(wide_n==11+8*6*3 && !memcmp(wide_data,"P6\n8 6\n255\n",11));
    for (unsigned i=11;i<11+8*6*3;i+=3) CHECK(wide_data[i]==255 && wide_data[i+1]==0 && wide_data[i+2]==0);
    CHECK(unlink(path)==0);
    scenario=0;retraces=0;presents=0;shown=0;render_progress=0;polls=0;
    CHECK(n64c_boot_frame_start(2,2,sizeof ram,8,6));
    CHECK(!n64c_boot_frame_capture(path,3,4,4)); /* mismatched capture dimensions fail cleanly */
    CHECK(access(path,F_OK)!=0);
    expected_win_w=expected_win_h=0;
    n64c_boot_frame_host(NULL,NULL,0);
    char dlpath[sizeof output+sizeof "/first.dl"];
    snprintf(dlpath,sizeof dlpath,"%s/first.dl",output);
    CHECK(setenv("N64C_FIRST_GFX_DL",dlpath,1)==0);
    uint32_t commands[8]={0xdb060000,0,0xde000000,0x800d0f10,0xdf000000,0,0,0};
    memcpy(ram+0x100,commands,sizeof commands);dump_test=1;
    start(0);CHECK(n64c_boot_frame_capture(path,3,2,2));CHECK(unlink(path)==0);
    FILE *dl=fopen(dlpath,"rb");CHECK(dl!=NULL);
    unsigned char dumped[33];size_t bytes=fread(dumped,1,sizeof dumped,dl);CHECK(fclose(dl)==0);
    CHECK(bytes==32);
    for (unsigned i=0;i<32;i++) CHECK(dumped[i]==(unsigned char)(commands[i/4]>>(8*(i%4))));
    CHECK(ram[0x100]==0xA5); /* snapshot precedes parsing and only the first task is written */
    pid_t duplicate=fork();CHECK(duplicate>=0);
    if (!duplicate) { start(0);(void)n64c_boot_frame_capture(path,3,2,2);_Exit(1); }
    int duplicate_status;CHECK(waitpid(duplicate,&duplicate_status,0)==duplicate);
    CHECK(WIFEXITED(duplicate_status) && WEXITSTATUS(duplicate_status)==78);
    CHECK(unlink(dlpath)==0);CHECK(unsetenv("N64C_FIRST_GFX_DL")==0);dump_test=0;
    for (int mode=1;mode<=4;mode++) {
        start(mode);CHECK(!n64c_boot_frame_capture(path,3,2,2));CHECK(access(path,F_OK)!=0);
        if (mode==3) CHECK(presents==3 && shown==0); /* the VI was blanked: the window shows black */
    }
    window_mode=1;
    start(0);CHECK(n64c_boot_frame_live()==1 && presents==3 && retraces==3 && shown==0x300);
    char pollpath[sizeof output+sizeof "/poll-000007.ppm"];
    snprintf(pollpath,sizeof pollpath,"%s/poll-000007.ppm",output);
    shot_dir=output;
    start(0);CHECK(n64c_boot_frame_live()==1 && shot_retrace==1 && !shot_pending);
    CHECK(unlink(pollpath)==0);
    shot_dir=NULL;
    /* N64C_VIEW: the live loop leaves the presented picture as a 320x240 BMP (bottom-up BGR), renamed into place. */
    char viewpath[sizeof output+sizeof "/view.bmp"],viewtmp[sizeof viewpath+sizeof ".tmp"];
    snprintf(viewpath,sizeof viewpath,"%s/view.bmp",output);
    snprintf(viewtmp,sizeof viewtmp,"%s.tmp",viewpath);
    CHECK(setenv("N64C_VIEW",viewpath,1)==0);
    start(0);CHECK(n64c_boot_frame_live()==1 && presents==3);
    CHECK(unsetenv("N64C_VIEW")==0);
    CHECK(setenv("N64C_SPEED","0",1)==0);
    start(0);CHECK(n64c_boot_frame_live()==1);
    CHECK(unsetenv("N64C_SPEED")==0);
    FILE *bmp=fopen(viewpath,"rb");CHECK(bmp!=NULL);
    static unsigned char image[54+960*240+1];size_t got=fread(image,1,sizeof image,bmp);fclose(bmp);
    CHECK(got==54+960*240 && image[0]=='B' && image[1]=='M' && image[18]==0x40 && image[19]==1 && image[22]==240 && image[28]==24);
    for (size_t i=54;i<got;i+=3) CHECK(image[i]==0 && image[i+1]==0 && image[i+2]==0xff);
    CHECK(access(viewtmp,F_OK)!=0 && unlink(viewpath)==0);
    uint32_t odd[3]={0x00010203,0x00040506,0x00070809};
    CHECK(!n64c_write_bmp(viewpath,odd,0,1));
    CHECK(n64c_write_bmp(viewpath,odd,1,3)); /* rows padded to 4 bytes, last row first */
    bmp=fopen(viewpath,"rb");CHECK(bmp!=NULL);got=fread(image,1,sizeof image,bmp);fclose(bmp);
    CHECK(got==54+12 && image[2]==66 && !memcmp(image+54,"\x07\x08\x09\0\x04\x05\x06\0\x01\x02\x03\0",12));
    CHECK(unlink(viewpath)==0);
    CHECK(n64c_write_bmp_tagged(viewpath,odd,1,3,0x01020304u)); /* the tag rides in the reserved header word */
    bmp=fopen(viewpath,"rb");CHECK(bmp!=NULL);got=fread(image,1,sizeof image,bmp);fclose(bmp);
    CHECK(got==54+12 && !memcmp(image+6,"\x04\x03\x02\x01",4) && image[10]==54);
    CHECK(unlink(viewpath)==0);
    /* Interpolated pictures share the same pre-step event pump as locked presentation. */
    CHECK(unlocked==0 && group_begins==0 && interp_draws==0);
#ifdef N64C_FRAME_TEST_CLOCK
    test_clock_active=1;
#endif
    start(0);
    N64cPresentationSettings unlock_want={.unlock=1,.cap_policy=N64C_CAP_AUTO},unlock_got;
    char unlock_error[256];
    CHECK(n64c_presentation_apply(&unlock_want,&unlock_got,unlock_error,sizeof unlock_error) && unlock_got.unlock==1 && unlock_got.cap_hz==144); /* AUTO: max(refresh 144, 120) */
    CHECK(unlocked==1);
    CHECK(n64c_boot_frame_live()==1 && retraces==3 && group_begins==3 && group_ends==3);
    CHECK(presents==1 && polls==4); /* Three game steps followed by the close event. */
    CHECK(interp_draws>=2 && interp_presents==interp_draws && last_alpha>0);
    start(18);
    ownership_count=0;
    CHECK(n64c_presentation_apply(&unlock_want,&unlock_got,unlock_error,sizeof unlock_error));
    CHECK(n64c_boot_frame_live()==1 && retraces==6);
    CHECK(ownership_count>=6);
    CHECK(ownership_swaps[0]==0x300 && ownership_swaps[1]==0x600 && ownership_swaps[2]==0);
    for (unsigned i=3;i+2<ownership_count;++i) CHECK(ownership_swaps[i]==(0x900|1));
    CHECK(ownership_swaps[ownership_count-2]==0xb00 && ownership_swaps[ownership_count-1]==0xb00);
#ifdef N64C_FRAME_TEST_CLOCK
    test_clock_active=0;
#endif
    u32 fps=0;
    CHECK(n64c_parse_view_fps(NULL,&fps) && fps==60);    /* a viewer of an unlocked run gets 60 pictures a second */
    u32 hz=0;
    CHECK(n64c_unlock_rate(NULL,60,&hz) && hz==120 && n64c_unlock_rate("",144,&hz) && hz==144 && n64c_unlock_rate("1",240,&hz) && hz==240);
    CHECK(n64c_unlock_rate("90",240,&hz) && hz==90 && n64c_unlock_rate("max",60,&hz) && hz==0);
    CHECK(!n64c_unlock_rate("0",60,&hz) && !n64c_unlock_rate("fast",60,&hz) && !n64c_unlock_rate("1x",60,&hz));
    group_result=1;polls=0;presents=0;interp_draws=0;
    start(0);CHECK(n64c_boot_frame_live()==1 && interp_draws==0 && presents==3 && polls==3);
    group_result=3;
#ifdef N64C_FRAME_TEST_CLOCK
    test_clock_active=1;
#endif
    for (int unlock=0;unlock<=1;++unlock) {
        start(16);
        unlock_want.unlock=unlock;
        CHECK(n64c_presentation_apply(&unlock_want,&unlock_got,unlock_error,sizeof unlock_error));
        input_edges=input_latency=0;
        host_button=si_button=previous_button=false;
        interp_draws=0;
        CHECK(n64c_boot_frame_live()==1 && retraces==7 && polls==8);
        printf("frame input timing unlock=%d press_us=%d release_us=%d edges=%u latency_us=%u\n",
               unlock,host_press_us,host_release_us,input_edges,input_latency);
        CHECK(input_edges==1 && input_latency==2*host_retrace_us-1 && !previous_button);
        CHECK((interp_draws!=0)==unlock);
    }
#ifdef N64C_FRAME_TEST_CLOCK
    /* The frame rate cap: with the game at 60 steps a second and the unlock on, every picture the window gets above the
     * game's own is an interpolated one. Two seconds of the virtual clock at each cap count the pictures made. */
    static const unsigned caps[]={30,60,120,144};
    for (unsigned c=0;c<3;c++) {
        unsigned cap=caps[c];
        for (fifo=0;fifo<=1;fifo++) {
            start(17);
            capture_pacing=1;
            previous_ns=0;intervals=0;first_ns=virtual_ns();
            rate_retraces=120;
            N64cPresentationSettings want={.unlock=cap!=30,.cap_policy=N64C_CAP_FIXED,.cap_hz=cap,.vsync=fifo},got;
            CHECK(n64c_presentation_apply(&want,&got,unlock_error,sizeof unlock_error));
            CHECK(n64c_boot_frame_live()==1 && retraces==rate_retraces && polls==retraces+1);
            printf("paced cap=%u fifo=%d intervals=%u range_ns=%lld..%lld\n",cap,fifo,intervals,interval_min,interval_max);
            const int per_vi=cap==120 && !fifo ? 2 : 1;
            CHECK(intervals+1==retraces*(unsigned)per_vi);
            CHECK(interval_min>=16683332/per_vi && interval_max<=16683336/per_vi);
            capture_pacing=0;
        }
    }
    vsync_pacing_tests();
    for (unsigned c=0;c<sizeof caps/sizeof *caps;++c) {
        const unsigned seconds=2,cap=caps[c];
        start(17);
        rate_retraces=60*seconds;
        N64cPresentationSettings fixed={.unlock=1,.cap_policy=N64C_CAP_FIXED,.cap_hz=cap},fixed_got;
        CHECK(n64c_presentation_apply(&fixed,&fixed_got,unlock_error,sizeof unlock_error) && fixed_got.cap_hz==cap);
        interp_draws=interp_presents=group_begins=group_ends=0;
        CHECK(n64c_boot_frame_live()==1);
        printf("frame cap %u: interpolated presentations %u in %u virtual seconds, game presents %u\n",cap,interp_presents,seconds,presents);
        CHECK(interp_presents==interp_draws);
        if (cap<60) {
            CHECK(!unlocked && !group_begins && !group_ends && !interp_draws);
            CHECK(retraces==rate_retraces && presents==rate_retraces);
            continue;
        }
        CHECK(interp_presents>=cap*seconds*9/10 && interp_presents<=cap*seconds*11/10);
        CHECK(interp_presents>=60*seconds*9/10); /* never fewer pictures than the game's own steps */
    }
    /* A slow renderer (~33 FPS: 30 ms per presentation): Quake 3 fixed-timestep decoupling steps multiple
     * simulation ticks per render frame so the game keeps 1.0x real-time speed while presenting continuously. */
    present_cost_ns=30000000;
    start(17);
    rate_retraces=60;
    N64cPresentationSettings slow={.unlock=1,.cap_policy=N64C_CAP_FIXED,.cap_hz=120},slow_got;
    CHECK(n64c_presentation_apply(&slow,&slow_got,unlock_error,sizeof unlock_error));
    interp_draws=interp_presents=0;
    const long long slow_start_ns=virtual_ns();
    CHECK(n64c_boot_frame_live()==1);
    const long long slow_elapsed_ns=virtual_ns()-slow_start_ns;
    printf("frame slow renderer: interpolated presentations %u in 60 game steps (wall=%lld ns)\n",
           interp_presents,slow_elapsed_ns);
    CHECK(interp_presents>=28 && interp_presents<=40 && interp_presents==interp_draws);
    CHECK(slow_elapsed_ns>=950000000ll && slow_elapsed_ns<=1150000000ll);
    present_cost_ns=100000;
    /* Repeated background pauses with 30s wall clock jumps must hold guest retraces while paused
     * and resync the monotonic frame clock on resume with zero catchup burst. */
    start(19);
    f3d_paused=0;
    f3d_epoch=0;
    lifecycle_bg_events=lifecycle_fg_events=0;
    test_clock=(struct timespec){.tv_sec=10,.tv_nsec=0};
    test_clock_active=1;
    capture_pacing=0;
    N64cPresentationSettings bg_cfg={.unlock=0,.cap_policy=N64C_CAP_AUTO,.vsync=0},bg_got;
    CHECK(n64c_presentation_apply(&bg_cfg,&bg_got,unlock_error,sizeof unlock_error));
    const long long bg_start_ns=virtual_ns();
    CHECK(n64c_boot_frame_live()==1);
    const long long bg_elapsed_ns=virtual_ns()-bg_start_ns;
    /* 9 active retraces (polls 1..3, 6..8, 11..13) + 2 background cycles of 30s each + 4 paused yields. */
    CHECK(lifecycle_bg_events==2 && lifecycle_fg_events==2);
    CHECK(retraces==9 && presents==9);
    CHECK(bg_elapsed_ns>=60000000000ll+9*16683333ll);
    CHECK(bg_elapsed_ns<60000000000ll+9*16683333ll+200000000ll);
    test_clock_active=0;
    rate_retraces=0;
#endif
    start(0);CHECK(unlocked==0);
    CHECK(n64c_parse_view_fps(NULL,&fps) && fps==15 && n64c_parse_view_fps("60",&fps) && fps==60);
    CHECK(!n64c_parse_view_fps("0",&fps) && !n64c_parse_view_fps("121",&fps) && !n64c_parse_view_fps("6x",&fps));
    presentation_tests();
    advanced_video_test();
    letterbox_test();
    start(1);CHECK(n64c_boot_frame_live()==0 && retraces==1);
    /* The options screen holds the guest: while it is open the loop presents without a retrace (no poll, no VI, no
     * clock), so a run with the screen opened mid-way reaches the same guest state at the same retrace. */
    { /* Enhanced Menus stays permanently ON even if legacy options carry 0; fix cap at 30 Hz here to exercise the
       * direct-present held-frame path cleanly. */
        N64cOptions off;
        n64c_options_default(&off);
        off.enhanced_menus=0;
        n64c_menu_configure(&off,0,&(N64cPresentationCaps){1,1,60,0});
        CHECK(n64c_enhanced_menus()==1);
    }
    held_frames=0;
    n64c_boot_frame_set_telemetry(&(N64cCrashTelemetryHooks){.set_activity=record_activity});
    start(15);
    {
        char cap_err[128];
        N64cPresentationSettings cap30={.unlock=0,.cap_policy=N64C_CAP_FIXED,.cap_hz=30,.vsync=0},cap_got;
        CHECK(n64c_presentation_apply(&cap30,&cap_got,cap_err,sizeof cap_err));
    }
    CHECK(n64c_boot_frame_live()==1 && held_frames==1 && retraces==2 && presents==3 && !n64c_menu_is_open());
    CHECK(!strcmp(activity,"in Pause menu"));
    n64c_boot_frame_set_telemetry(NULL);
    n64c_menu_context(0,0);
    n64c_boot_frame_close();
    CHECK(!n64c_boot_stop_hook);
    /* A live stop shows itself in both window buffers, then ends in the debugger hold point. */
    const char *want[2]={"300:BOOT STOP\nfunc_guest\nRETRACE 1 TASKS 1|300:BOOT STOP\nfunc_guest\nRETRACE 1 TASKS 1|",
                         "0:BOOT STOP\nfunc_host\nRETRACE 1 TASKS 1|0:BOOT STOP\nfunc_host\nRETRACE 1 TASKS 1|"};
    for (int mode=13;mode<=14;mode++) {
        int fds[2];CHECK(pipe(fds)==0);
        pid_t pid=fork();CHECK(pid>=0);
        if (!pid) { close(fds[0]);text_fd=fds[1];start(mode);(void)n64c_boot_frame_live();_Exit(1); }
        close(fds[1]);
        char got[256]={0};size_t used=0;ssize_t r;
        while (used<sizeof got-1 && (r=read(fds[0],got+used,sizeof got-1-used))>0) used+=(size_t)r;
        close(fds[0]);
        int status;CHECK(waitpid(pid,&status,0)==pid);
        CHECK(WIFEXITED(status) && WEXITSTATUS(status)==78);
        CHECK(!strcmp(got,want[mode-13]));
    }
    window_mode=0;
    start(12);CHECK(n64c_boot_frame_capture(path,3,2,2));CHECK(unlink(path)==0);
    for (int mode=5;mode<=11;mode++) {
        pid_t pid=fork();CHECK(pid>=0);
        if (!pid) { start(mode);(void)n64c_boot_frame_capture(path,3,2,2);_Exit(1); }
        int status;CHECK(waitpid(pid,&status,0)==pid);
        CHECK(WIFEXITED(status) && WEXITSTATUS(status)==78);
        CHECK(access(path,F_OK)!=0);
    }
    /* Progress comes from new graphics reaching a host frame boundary. No
     * sleeps or clock thresholds: idle repaints and audio cannot hide a stall. */
    start(0);
    CHECK(n64c_frame()==1 && render_progress==1);
    presenter((void *)(uintptr_t)0xa0000300,NULL);
    CHECK(render_progress==1);
    OSTask more={.type=M_GFXTASK,.data_ptr=(void *)(uintptr_t)0x100,.data_size=32};
    tasks[M_GFXTASK](&more,NULL);
    CHECK(render_progress==1); /* rendering alone cannot release the watchdog */
    CHECK(n64c_frame()==1 && render_progress==2);
    presenter((void *)(uintptr_t)0xa0000300,NULL);
    CHECK(render_progress==2);
    start(2);
    CHECK(n64c_frame()==1 && render_progress==0); /* retrace without rendering */
    start(3);
    CHECK(n64c_frame()==1 && render_progress==1); /* black VI can still make progress */
    window_mode=1;start(0);
    CHECK(n64c_frame()==1 && n64c_frame()==1 && n64c_frame()==1);
    CHECK(render_progress==2); /* a closed window produces no progress */
    n64c_boot_frame_close();CHECK(!tasks[1] && !tasks[2] && !presenter && !renderer);
    CHECK(!audio_device_hook);
    start(0);
    CHECK(audio_device_hook!=NULL);
    audio_device_hook(1,101);
    audio_device_hook(0,101);
    n64c_boot_frame_close();
    CHECK(!audio_device_hook);
    CHECK(rmdir(output)==0);
    printf("frame checks=%u\n",checks);
    return 0;
}
