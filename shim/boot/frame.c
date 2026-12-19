/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Public original-source frame capture. No replay inputs or fabricated tasks. Graphics tasks run
 * through the Fast3D renderer (fast3d/n64c_f3d.h) on an offscreen window; the capture reads back
 * the composed window picture the VI last presented. */
#ifdef RAGE_NATIVE_RELEASE_AUDIO
#include "mixer/release_audio_runtime.h"
#endif
#include "frame.h"
#include "loop_clock.h"
#include "frame_rig.h"
#include "stop.h"
#include "trace.h"
#include "n64c_f3d.h"
#include "ui/n64c_menu.h"
#include "ui/n64c_screens.h"
#include "../gfx/n64c_lights.h"
#include "../render/native_overlay_text.h"
#include "ui/n64c_notice.h"
#include "../core/n64c_gu.h"
#include "../core/n64c_memory.h"
#include "../core/n64c_trace_hash.h"
void n64c_sched_trace(void (*sink)(const char *line, void *user), void *user);
#include "../debug/n64c_diag.h"
#include "../debug/n64c_tas.h"
#include "../core/n64c_wake.h"
#include "../debug/n64c_hook.h"
#include "../gfx/n64c_dltrace.h"
#include "../debug/n64c_prof.h"
#include "../audio/snd_sdl.h"
#include "os/n64c_host.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
/* A new file for writing that must not exist yet (fopen's "wbx"; the C runtime of Windows has no "x"). */
FILE *n64c_frame_fopen_new(const char *path)
{
#ifdef _WIN32
    const int fd=_open(path,_O_WRONLY|_O_CREAT|_O_EXCL|_O_BINARY,0644);
    return fd<0 ? NULL : _fdopen(fd,"wb");
#else
    return fopen(path,"wbx");
#endif
}

static struct {
    u32 tasks,audio_tasks,ram_bytes,shown;
    u32 submitted,gfx_submitted,progress_tasks,capture_retrace;
    int closed,window; /* window: a live run with a visible window (vsync means something there) */
    u64 commands;
    u64 ops[256]; /* the commands of every graphics task, by opcode */
    u64 generated; /* the commands the walker made for the tasks (n64c_dl.h), which the renderer also runs */
    void *presented;
    uint8_t *ram;
    N64cF3d *f3d;
    N64cGfxMem memory;
} frame;

/* The audio the boot log counts. The original's audio tasks never run when the native mixer plays, so the count that
 * means something there is the mixer blocks made; without the native mixer it stays the audio tasks. */
static u32 audio_count(void)
{
#ifdef RAGE_NATIVE_RELEASE_AUDIO
    return (u32)release_audio_blocks_mixed();
#else
    return frame.audio_tasks;
#endif
}

/* A task the native handlers refuse ends the boot; run-on (the walk's diagnostic boot) records it and drops the task. */
static void task_stop(const char *subject,const char *message)
{
    if (n64c_diag_stop && n64c_diag_stop(subject,1)) return;
    fprintf(stderr,"boot-frame: %s\n",message);
    _Exit(78);
}
/* Capture the first submitted list before the renderer or SP completion can release it.
 * Oracle DL files contain little-endian 32-bit words, including unmodified addresses. */
#if __SIZEOF_POINTER__ > 4
static void task_data(const OSTask *task, u32 *dl_word, void **host_ptr, u32 *size)
{
    if (!task) { *dl_word = 0; *host_ptr = NULL; *size = 0; return; }
    if (!n64c_record_is_host(task)) { /* the layout the task was tagged with, not one read off where it lies */
        const N64cGuestTask *gt = (const N64cGuestTask *)task;
        *dl_word = gt->data_ptr;
        *host_ptr = n64c_guest_pointer(gt->data_ptr);
        *size = gt->data_size;
    } else {
        *dl_word = (u32)(uintptr_t)task->data_ptr;
        *host_ptr = task->data_ptr;
        *size = task->data_size;
    }
}
#else
static void task_data(const OSTask *task, u32 *dl_word, void **host_ptr, u32 *size)
{
    if (!task) { *dl_word = 0; *host_ptr = NULL; *size = 0; return; }
    *dl_word = (u32)(uintptr_t)task->data_ptr;
    *host_ptr = task->data_ptr;
    *size = task->data_size;
}
#endif
/* The native present run beside the interpreter (frame.h), set by the host for a harness run. */
static N64cFrameNativeHooks native_hooks;
static void first_graphics(const OSTask *task)
{
    u32 dl_word = 0, data_size = 0;
    void *data_ptr = NULL;
    task_data(task, &dl_word, &data_ptr, &data_size);
    fprintf(stderr,"boot-gfx: first submit seq=%u retrace=%u data=0x%08x bytes=%u audio_before=%u\n",
            frame.submitted,n64c_vi_retrace_count(),dl_word,data_size,audio_count());
    if (n64c_trace_event) n64c_trace_event("first graphics submission");
    n64c_frame_rig_first_gfx(data_ptr,data_size);
}
static void graphics_on_host(void *arg)
{
    OSTask *task = arg;
    frame.submitted++;
    if (!frame.gfx_submitted++) first_graphics(task);
    u32 dl_word = 0, data_size = 0;
    void *data_ptr = NULL;
    task_data(task, &dl_word, &data_ptr, &data_size);
    if (!task || !data_ptr || !data_size || data_size%8) {
        task_stop("gfx-task-invalid","invalid graphics task");
        return;
    }
    N64cDlStats stats;
    FILE *draw_trace=n64c_tas_draw_trace();
    if (draw_trace) n64c_dltrace_begin(draw_trace);
    N64C_ZONE(zg,"gfx-submit");
    /* Offscreen and scripted captures use ordered RDP reads for cartridge pixel parity.
     * Interactive windows draw the same rectangles through Fast3D with the rest of the task. */
    const u32 dl=dl_word;
    const char *capture_dir=n64c_tas_shot_dir();
    int commands=!frame.window || (capture_dir && *capture_dir)
        ? n64c_f3d_run_task(frame.f3d,&frame.memory,dl,n64c_memory_physical(task),&stats)
        : n64c_f3d_run(frame.f3d,&frame.memory,dl,&stats);
    N64C_ZONE_END(zg);
    if (draw_trace) {
        n64c_dltrace_begin(NULL);
        fclose(draw_trace);
    }
    if (commands<=0) {
        if (n64c_f3d_paused(frame.f3d)) return;
        task_stop("gfx-task-refused","graphics renderer refused task");
        return;
    }
    if (stats.unknown) {
        char subject[32],message[64];
        snprintf(subject,sizeof subject,"gfx-opcode-0x%02x",stats.unknown_op);
        snprintf(message,sizeof message,"unhandled graphics opcode 0x%02x",stats.unknown_op);
        task_stop(subject,message);
        return;
    }
    if (!frame.tasks && n64c_trace_event) n64c_trace_event("first graphics task");
    if (native_hooks.task) native_hooks.task(&frame.memory,dl);
    frame.tasks++;
    frame.commands+=(u32)commands;
    for (int op=0;op<256;op++) __atomic_fetch_add(&frame.ops[op],stats.by_op[op],__ATOMIC_RELAXED);
    __atomic_fetch_add(&frame.generated,stats.generated,__ATOMIC_RELAXED);
}
static void graphics(OSTask *task,void *user)
{
    (void)user;
    /* Keep all GL rendering and presentation on the host thread to avoid per-tick MakeCurrent ping-pong. */
    n64c_sched_run_on_host(graphics_on_host,task);
}
static void unsupported_task(OSTask *task,void *user)
{
    (void)user;
    char subject[32],message[64];
    snprintf(subject,sizeof subject,"task-type-%u",(unsigned)task->type);
    snprintf(message,sizeof message,"task type %u has no native handler",(unsigned)task->type);
    task_stop(subject,message);
}
/* Frame-rate unlock (frame.h): `live` while the current game frame draws the same scene as the one before, so its
 * interpolated pictures are what the window shows; the VI's own present then only polls events. */
static struct {
    int on,live,final_shown,drawn;
    u32 last_n,period;
    uint64_t commit_tick;
    long long cost_ns;
    unsigned long long flips,groups,interpolated;
    u32 hz;
    struct timespec t0;
    u64 replay_serial;
} unlock;
/* Enhanced Menus: while a game menu is up and the option is On, the frame-rate unlock machinery runs whatever the
 * frame rate setting says, so the window shows menus at the display rate. Off never sets it. */
static int menu_boost;
static long long ns_since(const struct timespec *a,const struct timespec *b)
{
    return (long long)(b->tv_sec-a->tv_sec)*1000000000ll+(b->tv_nsec-a->tv_nsec);
}
/* The presentation settings (n64c_menu.h): present_now is what the frame module has in force; a request that reaches
 * the live loop waits in present_next until the loop is between two frames (no picture group open). Nothing here is
 * read by the guest: its clock, the VI, audio and input polls run as without it. */
static N64cPresentationSettings present_now,present_next;
static int present_pending,live_running,display_mode,display_aspect_ratio,display_scale;
static N64cCrashTelemetryHooks telemetry;
static char telemetry_last_activity[128];
static char telemetry_pre_pause_activity[128];

void n64c_boot_frame_set_telemetry(const N64cCrashTelemetryHooks *hooks)
{
    if (hooks) telemetry=*hooks;
    else memset(&telemetry,0,sizeof telemetry);
}

static void telemetry_set_activity(const char *activity)
{
    if (!activity || !activity[0]) return;
    if (strcmp(telemetry_last_activity,activity)==0) return;
    snprintf(telemetry_last_activity,sizeof telemetry_last_activity,"%s",activity);
    if (telemetry.set_activity) telemetry.set_activity(activity);
}

static void telemetry_record_step(const char *step)
{
    if (step && step[0] && telemetry.record_step) telemetry.record_step(step);
}

static void telemetry_refresh_peripherals(void)
{
    if (telemetry.refresh_peripherals) telemetry.refresh_peripherals();
}

/* A frame completed, held or played: the crash handler's hang watchdog beat (Sys_CrashFrame). */
static void telemetry_frame_done(void)
{
    if (telemetry.frame_done) telemetry.frame_done();
}
/* Presentation pacing state. Simulation ticks are driven exclusively by the monotonic N64cLoopClock
 * in n64c_boot_frame_live; render deadlines and display swaps never re-anchor or accelerate simulation. */
static struct {
    long long end,swap;
    u32 refresh;
    u32 speed; /* active simulation pace; 0: uncapped/no wall pacing */
    u32 swaps; /* window swaps completed */
    long long last_pres_ns; /* wall duration of the most recent interpolated present call */
} pacing;

/* The virtual clock (n64c_frame_virtual_clock): a run that must not depend on the host's speed steps time itself. Time
 * moves only when a picture is drawn (by one step) and when the loop sleeps (to its deadline), so the pictures shown
 * between two game ticks are the same on every host. Off: the monotonic clock. */
static struct {
    int on;
    long long now_ns;
    long long step_ns;
} vclock;

void n64c_frame_virtual_clock(u32 picture_hz)
{
    vclock.on=picture_hz>0;
    vclock.now_ns=0;
    vclock.step_ns=picture_hz ? 1000000000ll/(long long)picture_hz : 0;
}

static void clock_now(struct timespec *now)
{
    if (vclock.on) {
        if (!vclock.now_ns) {
            clock_gettime(CLOCK_MONOTONIC,now);
            vclock.now_ns=(long long)now->tv_sec*1000000000ll+now->tv_nsec;
        }
        now->tv_sec=(time_t)(vclock.now_ns/1000000000ll);
        now->tv_nsec=(long)(vclock.now_ns%1000000000ll);
        return;
    }
    clock_gettime(CLOCK_MONOTONIC,now);
}

static long long wall_ns(void)
{
    struct timespec now;
    clock_now(&now);
    return (long long)now.tv_sec*1000000000ll+now.tv_nsec;
}

static void sleep_ns(uint64_t deadline_ns)
{
    if (!deadline_ns || n64c_wake_requested()) return;
    if (vclock.on) {
        if ((long long)deadline_ns>vclock.now_ns) vclock.now_ns=(long long)deadline_ns;
        return;
    }
    struct timespec due={(time_t)(deadline_ns/1000000000ull),(long)(deadline_ns%1000000000ull)};
    n64c_host_sleep_until(&due);
}

/* Hold a drawn picture until its slot. A swap that waits for the display gets no deadline (0): the display paces it. */
static void wait_swap(long long deadline)
{
    if (!deadline || n64c_wake_requested()) return;
    sleep_ns((uint64_t)deadline);
}
static N64cFrameConsoleText console_text;
void n64c_boot_frame_set_console_text(N64cFrameConsoleText source) { console_text=source; }
/* The options screen (n64c_menu.h): applies what it changed since the last retrace and hands the renderer its text. */
static void menu_update(void)
{
    N64cOptions now;
    const unsigned what=n64c_menu_take(&now);
    static const char *const window_modes[]={"windowed","borderless","fullscreen"};
    /* the host's request already applied the display and the presentation; the applied result is the step's output */
    if (what&N64C_DO_WINDOW) fprintf(stderr,"boot-options: applied window=%s %ux%u\n",window_modes[now.display.fullscreen%3],now.display.width,now.display.height);
    if (what&N64C_DO_QUIT) { fprintf(stderr,"boot-frame: quit from the options screen\n");n64c_f3d_quit(frame.f3d); }
    char text[640];
    int selected,scale;
    const size_t n=n64c_menu_text(text,sizeof text,&selected,&scale);
    /* The host's one line of news (an update notice) shows only on the game's main menu with the options screen closed. */
    char notice[160];
    const int news=n==0 && n64c_menu_current()==N64C_MENU_MAIN && n64c_notice_get(notice,sizeof notice)>0;
    /* An open console covers the news line and yields to the options screen. */
    int console_selected=-1,console_scale=2;
    const char *console=n==0 && console_text ? console_text(&console_selected,&console_scale) : NULL;
    /* With the native menu switch on, the game draws the overlay in its own list, in its canonical font
       (render/native_overlay_text.h), and the window draws none. Off, the window draws it. */
    if (n64c_native_overlay_text_wanted()) {
        if (console) n64c_native_overlay_text_set(console,console_selected,console_scale);
        else n64c_native_overlay_text_set(n ? text : news ? notice : NULL,selected,n ? scale : 2);
        n64c_f3d_overlay(frame.f3d,NULL,-1,2);
    } else if (console) n64c_f3d_overlay(frame.f3d,console,console_selected,console_scale);
    else n64c_f3d_overlay(frame.f3d,n ? text : news ? notice : NULL,selected,n ? scale : 2);
    static int was_open;
    if (n!=0 && !was_open) {
        fprintf(stderr,"boot-options: options screen opened\n");
        telemetry_set_activity("in Options overlay");
        telemetry_record_step("Opened Options overlay");
    } else if (n==0 && was_open) {
        fprintf(stderr,"boot-options: options screen closed\n");
        telemetry_record_step("Closed Options overlay");
    }
    static char row_shown[80];
    char row[80]="";
    if (n!=0 && n64c_menu_is_open() && selected>=0) { /* the highlighted line as drawn: a row's label and its value */
        const char *at=text;
        for (int i=0;i<selected && at;i++) { at=strchr(at,'\n'); if (at) at++; }
        if (at) snprintf(row,sizeof row,"%.*s",(int)strcspn(at,"\n"),at);
    }
    if (strcmp(row,row_shown)) { if (row[0]) fprintf(stderr,"boot-options: selected %s\n",row); snprintf(row_shown,sizeof row_shown,"%s",row); }
    const int closed=was_open && !n;
    was_open=n!=0;
    static unsigned shown;
    static int shown_screen=-1;
    const unsigned context=n64c_menu_current();
    const int screen=n64c_menu_screen();
    if (context!=shown || screen!=shown_screen) { /* every screen change is a line: a driver waits on progress, not on press counts */
        fprintf(stderr,"boot-options: game menu %s screen %d\n",context==N64C_MENU_PAUSE ? "pause" : context==N64C_MENU_MAIN ? "main" : "none",screen);
        shown=context;
        shown_screen=screen;
    }
    static int shown_owner=-2;
    static int was_match=-1;
    static int last_tele_context=-1,last_tele_owner=-2,last_tele_match=-1,last_level=-1;
    const N64cMenuPresentation pres=n64c_menu_presentation();
    const int owner=pres.owner;
    const int in_match=pres.in_match;
    if (owner!=shown_owner) { /* which options page is open, for a driver that checks the pages it visited */
        fprintf(stderr,"boot-options: menu owner %d\n",owner);
        shown_owner=owner;
    }
    if (was_match>=0 && in_match!=was_match) {
        telemetry_record_step(in_match ? "Started match" : "Exited match");
    }
    was_match=in_match;
    if (!was_open && (closed || last_tele_context!=(int)pres.context || last_tele_owner!=owner ||
                      last_tele_match!=in_match || last_level!=pres.level)) {
        last_level=pres.level;
        last_tele_context=(int)pres.context;
        last_tele_owner=owner;
        last_tele_match=in_match;
        const N64cScreen *scr=n64c_screen_find(owner);
        char act[128]="",step[128]="";
        if (pres.context==N64C_MENU_PAUSE) {
            if (scr && (scr->pause==N64C_PAUSE_ROOT || scr->pause==N64C_PAUSE_UNATTACHED)) {
                snprintf(act,sizeof act,"in Pause menu");
                snprintf(step,sizeof step,"Opened Pause menu");
            } else if (scr && scr->name) {
                snprintf(act,sizeof act,"in Pause > %s",scr->name);
                snprintf(step,sizeof step,"Opened %s (from Pause)",scr->name);
            } else {
                snprintf(act,sizeof act,"in Pause menu");
            }
        } else if (pres.context==N64C_MENU_MAIN) {
            if (scr && (scr->pause==N64C_PAUSE_ROOT || (scr->needs & N64C_NEEDS_TITLE_PRESS))) {
                snprintf(act,sizeof act,"on Title screen");
                snprintf(step,sizeof step,"Entered Title screen");
            } else if (scr && scr->name) {
                snprintf(act,sizeof act,"in %s",scr->name);
                snprintf(step,sizeof step,"Entered %s",scr->name);
            } else {
                snprintf(act,sizeof act,"in menu");
            }
        } else if (in_match) {
            snprintf(act,sizeof act,"in match on level %d",pres.level);
            snprintf(step,sizeof step,"Playing level %d",pres.level);
        } else {
            snprintf(act,sizeof act,"in gameplay");
        }
        if (act[0]) telemetry_set_activity(act);
        if (step[0]) telemetry_record_step(step);
    }
}
static N64cF3dScanout vi_raster(const OSViMode *mode)
{
    const u32 width=mode->comRegs.width,format=mode->comRegs.ctrl%4,sync=mode->comRegs.vSync%1024;
    if (!width || width>1280 || format<2 || (sync!=524 && sync!=525 && sync!=624 && sync!=625))
        return (N64cF3dScanout){0};
    const int pal=sync>=624;
    const int stride=1+(mode->comRegs.ctrl>>6)%2;
    const int first=pal ? 44 : 34;
    const int total=(pal ? 288 : 240)*stride;
    const u32 pitch=width*(format==2 ? 2u : 4u);
    const f32 yscale=n64c_vi_y_scale();
    int top=total,bottom=0;
    u32 source_begin=UINT32_MAX,source_end=0;
    for (int index=2-stride; index<2; index++) {
        const OSViFieldRegs field=mode->fldRegs[index];
        const int start=(int)((field.vStart>>16)%1024);
        const int end=(int)(field.vStart%1024);
        const int lines=(end-start)/2;
        /* Interlaced fields alternate output rows. Present their combined
         * spatial coverage from the completed color image. */
        const int offset=start-first;
        const int output=stride==1 ? (offset+(offset>=0))/2 : offset/2*2+1-index;
        const int skipped=output<0 ? (-output+stride-1)/stride : 0;
        const int first_row=output+skipped*stride;
        if (skipped>=lines || first_row>=total) continue;
        const int fitting=(total-1-first_row)/stride+1;
        const int count=lines-skipped<fitting ? lines-skipped : fitting;
        const f32 step=(field.yScale%4096)*yscale;
        if (!(step>=1.0f && step<4096.0f) || field.origin%pitch)
            return (N64cF3dScanout){0};
        const u32 scale=(u32)step;
        const u32 start_phase=(field.yScale>>16)%4096;
        const u32 source=(field.origin/pitch)*1024+start_phase+(u32)skipped*scale;
        const u32 end_source=source+(u32)count*scale;
        const int end_row=first_row+(count-1)*stride+1;
        if (first_row<top) top=first_row;
        if (end_row>bottom) bottom=end_row;
        if (source<source_begin) source_begin=source;
        if (end_source>source_end) source_end=end_source;
    }
    if (bottom<=top || source_end<=source_begin)
        return (N64cF3dScanout){0};
    const u32 source_top=source_begin/1024;
    return (N64cF3dScanout){.rows=(source_end+1023)/1024-source_top,
                           .top=(u32)top,.active=(u32)(bottom-top),.total=(u32)total,
                           .source_top=source_top,.source_width=width};
}

/* The legacy letterbox maps the cartridge's HPF1 timings relative to HIREZ. */
static N64cF3dScanout vi_scanout(void)
{
    const OSViMode *mode=n64c_vi_mode();
    if (!mode) return (N64cF3dScanout){0};
    const N64cF3dScanout raster=vi_raster(mode);
    if (raster.total) return raster;
    if (mode->comRegs.width!=480) return (N64cF3dScanout){0};
    enum { NTSC_MPAL_VSYNC=524, PAL_VSYNC=624 };
    u32 scale,first,last;
    switch (mode->comRegs.vSync) {
    case NTSC_MPAL_VSYNC: scale=(240u<<11)/315;first=58;last=495;break;
    case PAL_VSYNC: scale=(240u<<11)/365;first=65;last=567;break;
    default: return (N64cF3dScanout){0};
    }
    if ((mode->fldRegs[0].yScale&0xfffu)!=scale) return (N64cF3dScanout){0};
    const u32 v=mode->fldRegs[0].vStart,top=(v>>16)&0x3ffu,bottom=v&0x3ffu;
    const u32 rows=n64c_vi_rows();
    if (!rows || top<first || bottom>last || bottom<=top) return (N64cF3dScanout){0};
    return (N64cF3dScanout){.rows=rows,.top=top-first,.active=bottom-top,.total=last-first};
}

static int flip_vi(u32 physical)
{
    if (live_running) wait_swap(pacing.end);
    if (!n64c_f3d_present(frame.f3d,physical)) return 0;
    pacing.swaps++;
    n64c_frame_rig_picture(0);
    unlock.flips++;
    return 1;
}

/* Every retrace the window shows what the VI shows: the colour image it was last given (black while
 * it is blanked or that image was never drawn). */
static void present(void *fb,void *user)
{
    (void)user;
    frame.presented=fb;
    u32 physical=fb ? n64c_memory_physical(fb) : 0;
    N64C_ZONE(zp,"present");
    menu_update();
    N64cF3dScanout scanout=vi_scanout();
    const OSViMode *mode=n64c_vi_mode();
    if (mode) {
        scanout.horizontal=n64c_f3d_vi_horizontal(mode->comRegs.hStart,mode->comRegs.xScale,mode->comRegs.vSync);
        scanout.control=n64c_vi_control();
    }
    n64c_f3d_vi_scanout(frame.f3d,scanout);
    if (live_running) n64c_frame_rig_shot();
    if (!live_running && !n64c_f3d_events(frame.f3d)) frame.closed=1;
    if (frame.capture_retrace && n64c_vi_retrace_count()==frame.capture_retrace)
        n64c_f3d_window_capture_arm(frame.f3d);
    /* Decide which picture to swap after all tasks and the VI latch have been observed. */
    if (!(live_running && unlock.on) && !flip_vi(physical)) frame.closed=1;
    N64C_ZONE_END(zp);
    /* Only new, successfully rendered work across a frame boundary proves
     * progress. An idle VI repaint must not conceal a blocked game thread. */
    if (!frame.closed && frame.tasks!=frame.progress_tasks) {
        frame.progress_tasks=frame.tasks;
        if (n64c_diag_rendered_frame) n64c_diag_rendered_frame();
    }
    if (fb && frame.tasks && !frame.shown++)
        fprintf(stderr,"boot-step: first presentation retrace=%u surface=0x%08x tasks=%u\n",
                n64c_vi_retrace_count(),physical,frame.tasks);
}
/* What the window shows once the run has stopped: the VI's last image under the stop's own status text,
 * in both buffers of the double-buffered window, so it stays on screen while a debugger holds the process. */
static void show_stop(const char *symbol)
{
    char text[256];
    snprintf(text,sizeof text,"BOOT STOP\n%s\nRETRACE %u TASKS %u",symbol ? symbol : "?",
             n64c_vi_retrace_count(),frame.tasks);
    n64c_frame_rig_view(1);
    u32 physical=frame.presented ? n64c_memory_physical(frame.presented) : 0;
    for (int i=0;i<2;i++) (void)n64c_f3d_present_text(frame.f3d,physical,text);
    fprintf(stderr,"boot-step: stop shown: %s\n",symbol ? symbol : "?");
    if (n64c_trace_summary) n64c_trace_summary();
    fflush(stderr);
}
/* Live stop hook. The window belongs to the host thread: a stop on a guest thread parks that thread and the
 * live loop shows it when the retrace returns; a stop on the host thread (original boot) shows it at once. */
static void live_stop(const char *symbol)
{
    if (n64c_sched_on_guest()) n64c_sched_halt();
    show_stop(symbol);
}
static struct {
    const char *shaders,*settings;
    int offscreen;
    char renderer[16],adapter[N64C_TOPOLOGY_NAME]; /* r_renderer and r_adapter, read once before the window opens */
    char audio_device[N64C_TOPOLOGY_NAME],audio_channels[16],audio_spatial[16];
    int audio_set;
} host;
void n64c_boot_frame_host(const char *shaders,const char *settings,int offscreen)
{
    host.shaders=shaders;host.settings=settings;host.offscreen=offscreen;
}
void n64c_boot_frame_output(const char *renderer,const char *adapter)
{
    snprintf(host.renderer,sizeof host.renderer,"%s",renderer ? renderer : "auto");
    snprintf(host.adapter,sizeof host.adapter,"%s",adapter ? adapter : "auto");
}
void n64c_boot_frame_audio(const char *device,const char *channels,const char *spatial)
{
    snprintf(host.audio_device,sizeof host.audio_device,"%s",device && device[0] ? device : "auto");
    snprintf(host.audio_channels,sizeof host.audio_channels,"%s",channels && channels[0] ? channels : "auto");
    snprintf(host.audio_spatial,sizeof host.audio_spatial,"%s",spatial && spatial[0] ? spatial : "off");
    host.audio_set=1;
#ifdef RAGE_NATIVE_RELEASE_AUDIO
    (void)release_audio_output(host.audio_device,host.audio_channels,host.audio_spatial);
#endif
}
bool n64c_boot_frame_audio_wav(const char *path)
{
#ifdef RAGE_NATIVE_RELEASE_AUDIO
    return release_audio_capture_wav(path);
#else
    (void)path;
    return false;
#endif
}
/* The topology the options screen lists: monitors, renderers, adapters and live audio playback devices. */
static void publish_topology(void)
{
    N64cOutputTopology topology;
    n64c_f3d_topology(frame.f3d,&topology);
#ifdef RAGE_NATIVE_RELEASE_AUDIO
    char devices[N64C_TOPOLOGY_MAX][MIXOUT_DEVICE_NAME];
    const size_t count=release_audio_devices(devices,N64C_TOPOLOGY_MAX);
    topology.audio_devices=(int)count;
    for (size_t i=0;i<count;++i)
        snprintf(topology.audio_device[i],sizeof topology.audio_device[i],"%s",devices[i]);
#endif
    n64c_settings_output_topology(&topology);
}
bool n64c_output_apply(const N64cOutputSettings *requested,N64cOutputSettings *effective,char *error,size_t capacity)
{
    static const char *const layout_names[N64C_LAYOUTS]={"auto","mono","stereo","5.1","7.1"};
    static const char *const spatial_names[N64C_SPATIALS]={"off","hrtf","surround"};
    if (!frame.f3d) { snprintf(error,capacity,"the window is not open");return false; }
    if (requested->speaker_layout<0 || requested->speaker_layout>=N64C_LAYOUTS ||
        requested->spatial<0 || requested->spatial>=N64C_SPATIALS) {
        snprintf(error,capacity,"invalid audio output choice");
        return false;
    }
    if (!n64c_f3d_monitor(frame.f3d,requested->monitor,error,capacity)) return false;
    const char *device=requested->audio_device[0] ? requested->audio_device : "auto";
    const char *channels=layout_names[requested->speaker_layout];
    const char *spatial=spatial_names[requested->spatial];
    const int audio_changed=!host.audio_set || strcmp(host.audio_device,device)!=0 ||
                            strcmp(host.audio_channels,channels)!=0 || strcmp(host.audio_spatial,spatial)!=0;
    if (audio_changed) {
#ifdef RAGE_NATIVE_RELEASE_AUDIO
        if (!release_audio_output(device,channels,spatial)) {
            snprintf(error,capacity,"the audio output change was refused");
            return false;
        }
#endif
        snprintf(host.audio_device,sizeof host.audio_device,"%s",device);
        snprintf(host.audio_channels,sizeof host.audio_channels,"%s",channels);
        snprintf(host.audio_spatial,sizeof host.audio_spatial,"%s",spatial);
        host.audio_set=1;
        char step[128];
        snprintf(step,sizeof step,"Changed audio output (%.64s, %.10s, spatial=%.12s)",device,channels,spatial);
        telemetry_record_step(step);
    }
    if (present_now.vsync && frame.f3d) {
        pacing.refresh=n64c_f3d_refresh_hz(frame.f3d);
    }
    publish_topology();
    telemetry_refresh_peripherals();
    *effective=*requested;
    return true;
}
static void on_lifecycle_pause(void *user,int paused)
{
    (void)user;
#ifdef RAGE_NATIVE_RELEASE_AUDIO
    release_audio_pause(paused);
#endif
    if (paused) {
        snprintf(telemetry_pre_pause_activity,sizeof telemetry_pre_pause_activity,"%s",telemetry_last_activity);
        telemetry_set_activity("backgrounded (paused)");
        telemetry_record_step("App backgrounded (paused)");
    } else {
        if (telemetry_pre_pause_activity[0]) telemetry_set_activity(telemetry_pre_pause_activity);
        telemetry_record_step("App resumed from background");
    }
    telemetry_refresh_peripherals();
}

static void on_audio_device_event(int added,uint32_t device_id)
{
#ifdef RAGE_NATIVE_RELEASE_AUDIO
    if (added) (void)release_audio_hotplug_added(device_id);
    else (void)release_audio_hotplug_removed(device_id);
#else
    (void)added;
    (void)device_id;
#endif
    if (frame.f3d) publish_topology();
}
static int dims_valid(u32 width,u32 height)
{
    return width>0 && height>0 && width<=(u32)INT_MAX && height<=(u32)INT_MAX &&
           (size_t)width<=SIZE_MAX/sizeof(uint32_t)/(size_t)height;
}

static int fits_gpu_limits(const N64cF3d *f3d,u32 width,u32 height)
{
    if (!dims_valid(width,height)) return 0;
    u32 max_w=0,max_h=0;
    if (f3d) n64c_f3d_max_dimensions(f3d,&max_w,&max_h);
    if (max_w && width>max_w) return 0;
    if (max_h && height>max_h) return 0;
    return 1;
}
int n64c_boot_frame_start(u32 width,u32 height,u32 ram_bytes,u32 window_width,u32 window_height)
{
    if (!window_width!=!window_height) return 0;
    if (!dims_valid(width,height)) return 0;
    if (window_width && !dims_valid(window_width,window_height)) return 0;
    void *base=n64c_memory_ram(0,ram_bytes);
    if (!base || !ram_bytes) return 0;
    n64c_boot_frame_close();
    frame.ram=base;frame.ram_bytes=ram_bytes;
    const int live=window_width!=0;
    const N64cF3dConfig config={.window_w=live ? window_width : width,.window_h=live ? window_height : height,
                                .fb_w=width,.fb_h=height,.software=!live || host.offscreen,
                                .offscreen=!live || host.offscreen,.shaders=host.shaders,.settings=host.settings,
                                .trace_cursor=n64c_frame_rig_traces_cursor(),
                                .renderer=host.renderer,.adapter=host.adapter
                                };
    if (!(frame.f3d=n64c_f3d_open(&config))) { n64c_boot_frame_close();return 0; }
    const u32 target_w=live ? window_width : width,target_h=live ? window_height : height;
    if (!fits_gpu_limits(frame.f3d,width,height) || !fits_gpu_limits(frame.f3d,target_w,target_h)) {
        u32 max_w=0,max_h=0;
        n64c_f3d_max_dimensions(frame.f3d,&max_w,&max_h);
        fprintf(stderr,"boot-frame: requested %ux%u (fb %ux%u) exceeds GPU limit %ux%u\n",
                target_w,target_h,width,height,max_w,max_h);
        n64c_boot_frame_close();
        return 0;
    }
    n64c_f3d_set_lifecycle_hook(frame.f3d,on_lifecycle_pause,NULL);
    n64c_f3d_set_audio_device_hook(on_audio_device_event);
    frame.memory=(N64cGfxMem){base,ram_bytes-1,0};
    n64c_set_task_handler(M_GFXTASK,graphics,NULL);
    n64c_set_task_handler(M_AUDTASK,unsupported_task,NULL);
    n64c_set_present(present,NULL);
    unlock.on=0;unlock.live=0;unlock.hz=0;menu_boost=0;
    present_now=present_next=(N64cPresentationSettings){.cap_policy=N64C_CAP_AUTO};
    present_pending=live_running=0;display_mode=N64C_WIN_WINDOWED;display_aspect_ratio=N64C_ASPECT_AUTO;display_scale=100;
#if defined(__ANDROID__)
    display_mode=N64C_WIN_FULLSCREEN;
#endif
    n64c_f3d_unlock(frame.f3d,0);
    frame.window=live && !host.offscreen;
    if (frame.window) n64c_boot_stop_hook=live_stop;
    return 1;
}
/* What the window realized: its drawable pixels and the render scale the target really has (the window may differ from
 * what was asked: borderless and fullscreen take the display's size, a window manager may clamp). */
static void display_realized(N64cDisplaySettings *out,int fallback_scale)
{
    u32 window_w=0,window_h=0,render_w=0,render_h=0;
    n64c_f3d_sizes(frame.f3d,&window_w,&window_h,&render_w,&render_h);
    out->fullscreen=display_mode;out->aspect_ratio=display_aspect_ratio;
    out->width=window_w;out->height=window_h;
    (void)fallback_scale;
    out->render_scale=display_scale;
}
/* The window the display settings last took (what a failed apply goes back to is the window's own, in n64c_f3d_display).
 * *effective is what the window realized afterwards, not what was asked. */
bool n64c_display_apply(const N64cDisplaySettings *requested,N64cDisplaySettings *effective,char *error,size_t capacity)
{
    if (!frame.f3d) { snprintf(error,capacity,"the window is not open");return false; }
    if (requested->aspect_ratio<N64C_ASPECT_AUTO || requested->aspect_ratio>N64C_ASPECT_MAX) {
        snprintf(error,capacity,"settings: invalid r_aspectRatio");
        return false;
    }
    int scale=requested->render_scale;
    N64cDisplaySettings current;
    display_realized(&current,scale);
    const bool resize=requested->fullscreen==N64C_WIN_WINDOWED &&
        (requested->width!=current.width || requested->height!=current.height);
    if ((requested->fullscreen!=current.fullscreen || resize || scale!=current.render_scale) &&
        !n64c_f3d_display(frame.f3d,requested->fullscreen,requested->width,requested->height,scale,&scale,error,capacity))
        return false;
    display_mode=requested->fullscreen;
    display_scale=scale;
    display_aspect_ratio=requested->aspect_ratio;
    n64c_f3d_aspect_ratio(frame.f3d,display_aspect_ratio);
    if (present_now.vsync) {
        pacing.refresh=n64c_f3d_refresh_hz(frame.f3d);
    }
    display_realized(effective,scale);
    publish_topology();
    {
        static const char *const modes[]={"windowed","borderless","fullscreen"};
        char step[128];
        snprintf(step,sizeof step,"Changed display (%s %ux%u, scale %d%%)",
                 modes[effective->fullscreen%3],effective->width,effective->height,effective->render_scale);
        telemetry_record_step(step);
    }
    telemetry_refresh_peripherals();
    return true;
}
static u32 cap_rate(const N64cPresentationSettings *p)
{
    u32 hz=0;
    if (p->cap_policy==N64C_CAP_FIXED) return p->cap_hz;
    if (p->cap_policy==N64C_CAP_AUTO) {
        if (n64c_f3d_is_software(frame.f3d)) return n64c_vi_nominal_hz(1);
        (void)n64c_unlock_rate(NULL,n64c_f3d_refresh_hz(frame.f3d),&hz);
    }
    return hz; /* MAX: no limit */
}
bool n64c_cap_parse(const char *text,int *policy,u32 *hz)
{
    *hz=0;
    if (!text || !*text || !strcmp(text,"1") || !strcmp(text,"auto")) { *policy=N64C_CAP_AUTO;return true; }
    if (!strcmp(text,"max")) { *policy=N64C_CAP_MAX;return true; }
    char *end;
    const unsigned long v=strtoul(text,&end,10);
    if (*end || v<N64C_CAP_HZ_MIN || v>N64C_CAP_HZ_MAX) return false;
    *policy=N64C_CAP_FIXED;*hz=(u32)v;
    return true;
}
void n64c_presentation_caps(N64cPresentationCaps *caps)
{
    *caps=(N64cPresentationCaps){0};
    if (!frame.f3d) return;
    caps->unlock_available=1;
    caps->refresh_hz=n64c_f3d_refresh_hz(frame.f3d);
    caps->vsync_available=frame.window && n64c_f3d_vsync_available(frame.f3d); /* can the swap wait for the display */
    caps->vrr_available=caps->vsync_available && n64c_f3d_vrr_available(frame.f3d); /* ... adaptively */
}
static void unlock_rate_setup(void)
{
    unlock.hz=0;
    pacing.refresh=present_now.vsync && frame.f3d ? n64c_f3d_refresh_hz(frame.f3d) : 0;
    if (!unlock.on) return;
    unlock.hz=cap_rate(&present_now);
    if (unlock.hz) fprintf(stderr,"boot-fps: unlock on, %u pictures a second at most\n",unlock.hz);
    else fprintf(stderr,"boot-fps: unlock on, unlimited\n");
}
/* Enhanced can interpolate two consecutive VIs of the same 30 Hz game picture at 60 Hz. */
static void unlock_configure(u32 n)
{
    const u32 vi_hz=n64c_vi_nominal_hz(1);
    unlock.on=(present_now.unlock || menu_boost) &&
              (present_now.cap_policy!=N64C_CAP_FIXED || present_now.cap_hz>=vi_hz);
    n64c_f3d_unlock(frame.f3d,unlock.on);
    unlock.live=0;unlock.last_n=n-1;
    unlock.replay_serial=0;
    unlock_rate_setup();
    if (!unlock.on) fprintf(stderr,"boot-fps: unlock off\n");
}
/* Apply settings between frames, with no picture group open. */
static void present_commit(u32 n)
{
    present_now=present_next;present_pending=0;
    unlock_configure(n);
}
/* Native menus and title prompt state queried by the frame loop. */
static int menu_wants_boost(void)
{
    return n64c_enhanced_menus() && n64c_menu_current()!=0;
}
static int title_prompt_up(void)
{
    return n64c_menu_title_active();
}
/* Between two frames: follow the game menu and the option. A user who already unlocked keeps the settings as they are. */
static void menu_boost_sync(u32 n)
{
    const int want=menu_wants_boost();
    if (want==menu_boost) return;
    menu_boost=want;
    if (present_now.unlock) return;
    unlock_configure(n);
}
bool n64c_presentation_apply(const N64cPresentationSettings *requested,N64cPresentationSettings *effective,char *error,size_t capacity)
{
    if (!frame.f3d) { snprintf(error,capacity,"the window is not open");return false; }
    if ((requested->unlock!=0 && requested->unlock!=1) || (requested->vsync!=0 && requested->vsync!=1) ||
        (requested->vrr!=0 && requested->vrr!=1)) {
        snprintf(error,capacity,"unlock %d, vsync %d and vrr %d are not 0 or 1",requested->unlock,requested->vsync,
                 requested->vrr);
        return false;
    }
    if (requested->cap_policy<N64C_CAP_AUTO || requested->cap_policy>N64C_CAP_FIXED ||
        (requested->cap_policy==N64C_CAP_FIXED && (requested->cap_hz<N64C_CAP_HZ_MIN || requested->cap_hz>N64C_CAP_HZ_MAX))) {
        snprintf(error,capacity,"frame cap %d/%u is not auto, max or %d..%d",requested->cap_policy,(unsigned)requested->cap_hz,
                 N64C_CAP_HZ_MIN,N64C_CAP_HZ_MAX);
        return false;
    }
    N64cPresentationSettings out=*requested;
    /* The swap mode: 0 off, 1 vsync, 2 adaptive. A window without adaptive vsync honours it as plain vsync (the
     * fallback), so the effective vrr reads 0 there and the pictures keep the vsync pacing. */
    const int mode=requested->vsync ? (requested->vrr ? 2 : 1) : 0;
    const int swap=frame.window ? n64c_f3d_vsync(frame.f3d,mode) : 0;
    if ((swap!=0)!=(requested->vsync!=0)) {
        snprintf(error,capacity,"Unsupported: cap/vsync settings");
        return false;
    }
    out.vsync=swap!=0;
    out.vrr=swap==2;
    out.cap_hz=cap_rate(&out);
    present_next=out;present_pending=1;
    if (!live_running) present_commit(1); /* before the loop there is no frame to wait for */
    *effective=out;
    return true;
}
void n64c_boot_frame_presentation(const N64cPresentationSettings *start)
{
    char error[256];
    N64cPresentationSettings effective;
    if (n64c_presentation_apply(start,&effective,error,sizeof error)) return;
    fprintf(stderr,"boot-options: start presentation refused: %s\n",error);
    if (start->vsync==1) {
        /* A saved swap interval can be unavailable on a different context. Still apply the saved cap. */
        N64cPresentationSettings fallback=*start;
        fallback.vsync=0;
        if (!n64c_presentation_apply(&fallback,&effective,error,sizeof error))
            fprintf(stderr,"boot-options: start presentation refused: %s\n",error);
    }
}
bool n64c_advanced_video_validate(const N64cAdvancedVideoSettings *requested,char *error,size_t capacity)
{
    for (int i=0;i<N64C_VIDEO_ADVANCED_FIELDS;i++) {
        if (requested->value[i]!=n64c_advanced_video_clamp(i,requested->value[i])) {
            snprintf(error,capacity,"settings: invalid advanced video value");
            return false;
        }
    }
    const int msaa=requested->value[N64C_MSAA];
    if (msaa && !n64c_f3d_msaa_supported(frame.f3d,msaa)) {
        snprintf(error,capacity,"settings: %dX MSAA unavailable on this device",msaa);
        return false;
    }
    return true;
}

void n64c_advanced_video_commit(const N64cAdvancedVideoSettings *settings)
{
    n64c_f3d_advanced_video(frame.f3d,settings->value[N64C_TEXTURE_FILTER],settings->value[N64C_MSAA],
                            settings->value[N64C_WORLD_SMOOTH]);
    n64c_gu_set_player_fov(0,settings->value[N64C_FOV]);
    n64c_lights_set_enabled(settings->value[N64C_DYNAMIC_LIGHTING]);
}

void n64c_player_fov_commit(const int fov[N64C_PLAYER_SLOTS])
{
    for (int p=0;p<N64C_PLAYER_SLOTS;++p)
        n64c_gu_set_player_fov(p,fov[p]);
}

void n64c_boot_frame_advanced_video(N64cAdvancedVideoSettings *settings)
{
    if (settings->value[N64C_MSAA]>0 && n64c_f3d_is_software(frame.f3d)) {
        fprintf(stderr,"boot-options: software renderer detected; starting with MSAA off\n");
        settings->value[N64C_MSAA]=0;
    }
    char error[96];
    if (!n64c_advanced_video_validate(settings,error,sizeof error)) {
        fprintf(stderr,"boot-options: %s; starting with MSAA off\n",error);
        settings->value[N64C_MSAA]=0;
    }
    n64c_advanced_video_commit(settings);
}

void n64c_brightness_commit(int brightness)
{
    n64c_f3d_brightness(frame.f3d,brightness);
}

void n64c_boot_frame_options(const N64cOptions *now)
{
    bool apply_display=now->display.render_scale!=100;
#ifdef __ANDROID__
    const int mobile=1;
#else
    const int mobile=0;
    if (!host.offscreen)
        apply_display=apply_display || now->display.fullscreen!=N64C_WIN_WINDOWED;
#endif
    static const char *const modes[]={"windowed","borderless","fullscreen"};
    if (!host.offscreen) {
        char error[256];
        if (!n64c_f3d_monitor(frame.f3d,now->output.monitor,error,sizeof error))
            fprintf(stderr,"boot-options: start monitor refused: %s\n",error);
    }
    if (apply_display) {
        char error[256];
        N64cDisplaySettings effective;
        if (!n64c_display_apply(&now->display,&effective,error,sizeof error))
            fprintf(stderr,"boot-options: start display refused: %s\n",error);
    } else {
        display_aspect_ratio=now->display.aspect_ratio;
        n64c_f3d_aspect_ratio(frame.f3d,display_aspect_ratio);
    }
    if (n64c_options_video_features() & N64C_VIDEO_ADVANCED) {
        unsigned levels=0;
        if (n64c_f3d_msaa_supported(frame.f3d,2)) levels|=N64C_VIDEO_MSAA_2X;
        if (n64c_f3d_msaa_supported(frame.f3d,4)) levels|=N64C_VIDEO_MSAA_4X;
        if (n64c_f3d_msaa_supported(frame.f3d,8)) levels|=N64C_VIDEO_MSAA_8X;
        n64c_settings_video_msaa_caps(levels);
    }
    n64c_player_fov_commit(now->player_fov);
    /* what the window really is now, whatever was asked, goes to the host and the screen */
    N64cOptions realized=*now;
    display_realized(&realized.display,100);
    realized.presentation=present_now;
    fprintf(stderr,"boot-options: start window=%s %ux%u unlock=%d scale=%d%%\n",
            modes[realized.display.fullscreen%3],realized.display.width,realized.display.height,
            realized.presentation.unlock,realized.display.render_scale);
    N64cPresentationCaps caps;
    n64c_presentation_caps(&caps);
    n64c_settings_observe(&realized);
    publish_topology();
    n64c_menu_configure(&realized,mobile,&caps);
    telemetry_refresh_peripherals();
}
/* The VI shows whichever color image it was given; double buffering presents an earlier rendered surface,
 * never the last one by assumption. Reads it back scaled to width x height (caller frees), NULL when never rendered. */
static uint32_t *read_presented(u32 width,u32 height,int quiet,int shown)
{
    u32 physical=n64c_memory_physical(frame.presented);
    uint32_t *pixels=malloc((size_t)width*height*sizeof *pixels);
    if (!pixels) return NULL;
    /* shown: the window's picture (the live viewer); otherwise the VI's, which a movie's shots compare */
    if (shown && unlock.live && unlock.drawn && n64c_f3d_interp_read(frame.f3d,pixels,width,height)) return pixels;
    if (!n64c_f3d_read(frame.f3d,physical,pixels,width,height,n64c_vi_rows())) {
        if (!quiet) fprintf(stderr,"boot-frame: presented surface 0x%08x was never rendered\n",physical);
        free(pixels);
        return NULL;
    }
    return pixels;
}
/* Writes RGBA8 pixels (red in the low byte, top row first) as a binary PPM; never replaces an existing file. */
static int write_ppm(const char *path,const uint32_t *pixels,u32 width,u32 height)
{
    FILE *out=n64c_frame_fopen_new(path);
    if (!out) { perror("boot-frame output");return 0; }
    int ok=fprintf(out,"P6\n%u %u\n255\n",width,height)>0;
    for (size_t i=0;i<(size_t)width*height && ok;i++) {
        unsigned char rgb[3]={(unsigned char)pixels[i],(unsigned char)(pixels[i]>>8),(unsigned char)(pixels[i]>>16)};
        ok=fwrite(rgb,1,3,out)==3;
    }
    if (fclose(out)) ok=0;
    if (!ok) (void)remove(path);
    return ok;
}
/* Writes the presented surface as a binary PPM; never replaces an existing file. */
static int write_presented(const char *path,u32 width,u32 height)
{
    uint32_t *pixels=read_presented(width,height,0,0);
    if (!pixels) return 0;
    const int ok=write_ppm(path,pixels,width,height);
    free(pixels);
    return ok;
}
/* Writes the composed window picture retained on the target retrace; never replaces an existing file. */
static int write_window_capture(const char *path,u32 width,u32 height)
{
    const u32 physical=n64c_memory_physical(frame.presented);
    uint32_t *pixels=malloc((size_t)width*height*sizeof *pixels);
    if (!pixels) return 0;
    if (!n64c_f3d_window_capture_read(frame.f3d,physical,pixels,width,height)) {
        u32 ww=0,wh=0,rw=0,rh=0;
        n64c_f3d_sizes(frame.f3d,&ww,&wh,&rw,&rh);
        if (ww && wh && (ww!=width || wh!=height))
            fprintf(stderr,"boot-frame: composed window %ux%u does not match requested capture %ux%u\n",
                    ww,wh,width,height);
        else
            fprintf(stderr,"boot-frame: presented surface 0x%08x was never rendered\n",physical);
        free(pixels);
        return 0;
    }
    const int ok=write_ppm(path,pixels,width,height);
    free(pixels);
    return ok;
}

/* The determinism oracle of a capture run: every scheduler trace line, and the lines of the two threads the game sees
 * (the game thread, id 1, and the scheduler thread, id 7) with a tick marker per frame. A worker thread may be replaced by
 * a native step and move the first hash. The second must not move. */
typedef struct { N64cTraceHash all, game; } SchedOracle;
enum { ORACLE_GAME_THREAD=1, ORACLE_SCHEDULER_THREAD=7 };
static void sched_oracle_sink(const char *line,void *user)
{
    SchedOracle *o=user;
    n64c_trace_hash_line(&o->all,line);
    const char *space=strrchr(line,' ');
    const int id=space ? atoi(space+1) : -1;
    if (id==ORACLE_GAME_THREAD || id==ORACLE_SCHEDULER_THREAD) n64c_trace_hash_line(&o->game,line);
}

/* One guest tick, the same for a capture run and the live loop: the audio worker's share first, then the guest frame (a
 * held frame runs no audio and no guest thread). Returns 1 while the guest lives, 0 when it has no live thread and -1
 * when the audio worker failed. */
static int run_guest_tick(int held)
{
#ifdef RAGE_NATIVE_RELEASE_AUDIO
    if (!held && !release_audio_service()) return -1;
#endif
    return held ? n64c_frame_held() : n64c_frame();
}

int n64c_boot_frame_capture(const char *path,u32 retrace,u32 width,u32 height)
{
    if (!path || !retrace || !frame.f3d || !fits_gpu_limits(frame.f3d,width,height)) return 0;
    frame.capture_retrace=retrace;
    /* The order of guest thread events from here to the capture retrace, as a hash: the determinism oracle that keeps
     * the thread and message order fixed while workers are replaced. */
    SchedOracle oracle;
    n64c_trace_hash_reset(&oracle.all);
    n64c_trace_hash_reset(&oracle.game);
    n64c_sched_trace(sched_oracle_sink,&oracle);
    while (n64c_vi_retrace_count()<retrace && !n64c_wake_requested()) {
        const int alive=run_guest_tick(0);
        if (alive<0) { n64c_sched_trace(NULL,NULL);frame.capture_retrace=0;return 0; }
        if (!alive) {
            n64c_sched_trace(NULL,NULL);
            frame.capture_retrace=0;
            fprintf(stderr,"boot-frame: no live original threads\n");
            return 0;
        }
        char mark[32];
        snprintf(mark,sizeof mark,"tick %u",n64c_vi_retrace_count());
        n64c_trace_hash_line(&oracle.game,mark);
        telemetry_frame_done();
    }
    n64c_sched_trace(NULL,NULL);
    fprintf(stderr,"boot-frame: sched trace retrace=%u hash=%016llx lines=%llu game=%016llx game_lines=%llu\n",retrace,
            (unsigned long long)oracle.all.value,(unsigned long long)oracle.all.lines,
            (unsigned long long)oracle.game.value,(unsigned long long)oracle.game.lines);
    frame.capture_retrace=0;
    if (n64c_vi_retrace_count()!=retrace || !frame.tasks || !frame.presented) {
        fprintf(stderr,"boot-frame: no accepted presentation at retrace %u\n",retrace);
        return 0;
    }
    if (!write_window_capture(path,width,height)) return 0;
    u32 physical=n64c_memory_physical(frame.presented);
    fprintf(stderr,"boot-frame: retrace=%u tasks=%u audio=%u commands=%llu surface=0x%08x\n",
            retrace,frame.tasks,audio_count(),(unsigned long long)frame.commands,physical);
    return 1;
}
int n64c_retrace_due(const struct timespec *start,u32 n,u32 speed,struct timespec *due)
{
    if (!speed) return 0;
    uint64_t ns=(uint64_t)start->tv_nsec+n64c_vi_elapsed_ns(n,(uint32_t)speed);
    due->tv_sec=start->tv_sec+(time_t)(ns/1000000000u);
    due->tv_nsec=(long)(ns%1000000000u);
    return 1;
}
int n64c_parse_speed(const char *text,u32 *speed)
{
    if (!text || !*text) { *speed=1; return 1; }
    char *end;
    unsigned long v=strtoul(text,&end,10);
    if (*end || v>1000) return 0;
    *speed=(u32)v;
    return 1;
}
int n64c_parse_pak(const char *text,u32 profile_bytes,u32 *ram)
{
    if (!text || !*text) *ram=profile_bytes;
    else if (!strcmp(text,"on")) *ram=0x800000u;
    else if (!strcmp(text,"off")) *ram=0x400000u;
    else return 0;
    return 1;
}
/* A paused or closing window waits a host poll period for the next event, never a VI. A wake request ends it. */
static void idle_poll_wait(void)
{
    sleep_ns(n64c_idle_poll_due_ns((uint64_t)wall_ns()));
}
int n64c_unlock_rate(const char *text,u32 refresh_hz,u32 *hz)
{
    if (!text || !*text || !strcmp(text,"1")) { *hz=n64c_unlock_default_hz(refresh_hz);return 1; }
    if (!strcmp(text,"max")) { *hz=0;return 1; }
    char *end;
    unsigned long v=strtoul(text,&end,10);
    if (*end || v<2 || v>100000) return 0;
    *hz=(u32)v;
    return 1;
}
/* Frame-rate unlock: a game frame that drew the same scene as the one before is shown from the previous frame's
 * placement to its own over the simulation ticks until the next game frame commits, driven by the monotonic
 * simulation accumulator alpha rather than display swap timing. */
static void unlock_commit(u32 n,uint64_t sim_ticks)
{
    const int groups=n64c_f3d_group_end(frame.f3d);
    if (groups&1) {
        unlock.groups++;
        unlock.period=n64c_unlock_period(n-unlock.last_n);
        unlock.last_n=n;
    }
    const u32 physical=frame.presented ? n64c_memory_physical(frame.presented) : 0;
    const u64 serial=n64c_f3d_interp_select(frame.f3d,physical,title_prompt_up());
    const int changed=serial!=unlock.replay_serial;
    unlock.replay_serial=serial;
    unlock.live=serial!=0;
    if (changed && unlock.live) {
        unlock.commit_tick=sim_ticks;
        unlock.final_shown=unlock.drawn=0;
    }
    if (!unlock.live && !frame.closed && !flip_vi(physical))
        frame.closed=1;
    if (!changed) return;
    n64c_frame_rig_unlock_check(unlock.live);
}
static int flip_interpolated(float alpha)
{
    const int measure=!present_now.vsync;
    const long long t_draw=measure ? wall_ns() : 0;
    if (!n64c_f3d_interp_draw(frame.f3d,alpha)) {
        unlock.live=0;
        const u32 physical=frame.presented ? n64c_memory_physical(frame.presented) : 0;
        if (!flip_vi(physical)) frame.closed=1;
        return 0;
    }
    if (vclock.on) vclock.now_ns+=vclock.step_ns; /* the picture took one step of the virtual clock */
    const long long draw_ns=measure ? wall_ns()-t_draw : 0;
    unlock.drawn=1;
    wait_swap(pacing.swap);
    const long long t_pres=wall_ns();
    if (!n64c_f3d_interp_present(frame.f3d)) { frame.closed=1;return 0; }
    const long long pres_ns=wall_ns()-t_pres;
    pacing.last_pres_ns=pres_ns>=0 ? pres_ns : 0;
    if (measure) {
        const long long took=draw_ns+pacing.last_pres_ns;
        if (took>=0) unlock.cost_ns=n64c_cost_average(unlock.cost_ns,took);
    }
    pacing.swaps++;
    n64c_frame_rig_picture(1);
    unlock.flips++;unlock.interpolated++;
    if (alpha>=1.0f) unlock.final_shown=1;
    n64c_frame_rig_view(0);
    return 1;
}

typedef struct {
    long long render_next_ns;  /* next slot of a slot-paced picture (vsync off, or a vsync swap that does not wait) */
    long long last_present_ns; /* monotonic wall time when the previous interpolated present completed */
    long long prior_present_ns; /* the same for the present before it */
    u32 unheld_hz;             /* under vsync: the slot rate once the swaps outran the cap, 0: the swap waits */
    u32 outrun_streak;         /* swaps in a row that returned inside the cap's shortest period (pacing.h) */
} RenderPacer;

static void render_pacer_reset(RenderPacer *pacer)
{
    pacer->render_next_ns=0;
    pacer->last_present_ns=0;
    pacer->prior_present_ns=0;
    pacer->unheld_hz=0;
    pacer->outrun_streak=0;
}

/* Present one interpolated picture on the slots slot_period_ns apart (pacing.h n64c_slot_plan): the vsync-off
 * presentation at a rate, and a vsync presentation whose swap does not wait for the display. The picture is drawn,
 * then waits for its slot (wait_swap). Returns 1 if a frame was presented, 0 if it yielded to wait for the next tick. */
static int present_on_slots(const N64cLoopClock *sim,u32 pace,int ran_sim_tick,RenderPacer *pacer,
                            long long slot_period_ns,uint64_t next_sim_ns)
{
    if (!pacer->render_next_ns) pacer->render_next_ns=(long long)sim->last_ns+slot_period_ns;
    const long long now=wall_ns();
    if (!ran_sim_tick && (uint64_t)pacer->render_next_ns>next_sim_ns && next_sim_ns>(uint64_t)now) {
        N64C_ZONE(zw,"retrace-wait");
        sleep_ns(next_sim_ns);
        N64C_ZONE_END(zw);
        return 0;
    }
    /* A draw that ran past its slot is shown when it is done, and its alpha counts from that actual time (under VRR the
     * display refreshes then): the slots never push a late picture back onto a fixed step. */
    pacer->render_next_ns=n64c_vrr_present_ns(now,pacer->render_next_ns);
    const uint64_t ahead_ns=(uint64_t)pacer->render_next_ns>sim->last_ns
                                ? (uint64_t)pacer->render_next_ns-sim->last_ns : 0;
    const double lead_vis=n64c_lead_vis(ahead_ns,pace);
    const float alpha=n64c_sim_interp_alpha(sim->tick.ticks,n64c_loop_clock_alpha(sim),
                                            unlock.commit_tick,unlock.period,lead_vis);
    pacing.swap=pacer->render_next_ns;
    const int ok=flip_interpolated(alpha);
    pacing.swap=0;
    if (!ok) return 0;
    pacer->last_present_ns=wall_ns();
    pacer->render_next_ns+=slot_period_ns;
    return 1;
}

/* Present one decoupled interpolated frame using the fixed-timestep simulation clock's continuous alpha.
 * Never modifies or re-anchors sim. Returns 1 if a frame was presented, 0 if it yielded to wait for the next tick. */
static int present_decoupled(const N64cLoopClock *sim,u32 pace,int ran_sim_tick,RenderPacer *pacer)
{
    const uint64_t unit=n64c_sim_clock_unit();
    const uint64_t next_sim_ns=sim->last_ns+n64c_loop_clock_next_ns(sim);
    const u32 cap_hz=present_now.cap_policy==N64C_CAP_FIXED ? present_now.cap_hz
                    : present_now.cap_policy==N64C_CAP_MAX ? 0u : unlock.hz;
    N64cSlotPlan plan;
    const long long slot_period_ns=(cap_hz && n64c_slot_plan(cap_hz,pace,&plan)) ? plan.period_ns : 0;

    if (!present_now.vsync) {
        if (slot_period_ns>0) return present_on_slots(sim,pace,ran_sim_tick,pacer,slot_period_ns,next_sim_ns);
        /* Unlimited software presentation (N64C_CAP_MAX, vsync off). */
        const uint64_t now=(uint64_t)wall_ns();
        if (!ran_sim_tick && (unlock.final_shown ||
                              (unlock.drawn && unlock.cost_ns>0 && now+(uint64_t)unlock.cost_ns>=next_sim_ns))) {
            N64C_ZONE(zw,"retrace-wait");
            sleep_ns(next_sim_ns);
            N64C_ZONE_END(zw);
            return 0;
        }
        const uint64_t ahead_ns=now>sim->last_ns ? now-sim->last_ns : 0;
        const double lead_vis=(double)ahead_ns*(double)OS_VI_NTSC_HZ_NUM*(double)pace/(double)unit;
        const float alpha=n64c_sim_interp_alpha(sim->tick.ticks,n64c_loop_clock_alpha(sim),
                                                unlock.commit_tick,unlock.period,lead_vis);
        pacing.swap=0;
        const int ok=flip_interpolated(alpha);
        if (!ok) return 0;
        pacer->last_present_ns=wall_ns();
        return 1;
    }

    /* Variable refresh: the display refreshes when a picture arrives, so the pictures go on slots of the cap held a few Hz
     * under the display's maximum (n64c_vrr_pace_hz), each shown at its actual time. There is no refresh to snap to and
     * no swap to read for a wait: the swap returns when the picture is taken. */
    if (present_now.vrr) {
        N64cSlotPlan vrr;
        const u32 pace_hz=n64c_vrr_pace_hz(cap_hz,pacing.refresh);
        if (pace_hz && n64c_slot_plan(pace_hz,pace,&vrr)) {
            pacer->unheld_hz=0;
            return present_on_slots(sim,pace,ran_sim_tick,pacer,vrr.period_ns,next_sim_ns);
        }
    }

    /* Hardware vsync: the swap waits for the display, and the display paces the pictures. The display's refresh is
     * the window's whole-Hz query (pacing.h n64c_display_period_ns), never measured from the swaps. */
    const u32 refresh=pacing.refresh;
    const u32 unheld_hz=n64c_vsync_unheld_hz(cap_hz,refresh);
    if (pacer->unheld_hz && pacer->unheld_hz!=unheld_hz) { /* the cap or the refresh changed: read the swap again */
        pacer->unheld_hz=0;
        pacer->render_next_ns=0;
    }
    N64cSlotPlan unheld;
    if (pacer->unheld_hz && n64c_slot_plan(pacer->unheld_hz,pace,&unheld))
        return present_on_slots(sim,pace,ran_sim_tick,pacer,unheld.period_ns,next_sim_ns);

    const long long display_ns=n64c_display_period_ns(refresh,pace);
    /* A fixed cap below the display's refresh: the swap alone would show a picture every refresh. Wait so the swap
     * lands on the refresh nearest the cap's slot, half a refresh before the slot's end. */
    if (present_now.cap_policy==N64C_CAP_FIXED && refresh>cap_hz && slot_period_ns>0 && pacer->last_present_ns>0) {
        const long long target=pacer->last_present_ns+slot_period_ns-n64c_vsync_snap_ns(present_now.vrr,display_ns);
        const long long now=wall_ns();
        if (now<target) {
            if (!ran_sim_tick && (uint64_t)target>next_sim_ns && next_sim_ns>(uint64_t)now) {
                N64C_ZONE(zw,"retrace-wait");
                sleep_ns(next_sim_ns);
                N64C_ZONE_END(zw);
                return 0;
            }
            N64C_ZONE(zw,"retrace-wait");
            sleep_ns((uint64_t)target);
            N64C_ZONE_END(zw);
        }
    }

    /* The picture reaches the display one refresh after the last, or one slot when a fixed cap's slot is longer. The
     * rate that estimate counts in bounds how far it can be off (n64c_interp_alpha_snap). */
    long long picture_ns=display_ns;
    u32 lead_hz=refresh ? refresh : n64c_vi_nominal_hz(pace);
    if (present_now.cap_policy==N64C_CAP_FIXED && slot_period_ns>picture_ns) {
        picture_ns=slot_period_ns;
        lead_hz=cap_hz;
    }
    const uint64_t t_now=(uint64_t)wall_ns();
    uint64_t est_present_ns=pacer->last_present_ns>0
                                ? (uint64_t)(pacer->last_present_ns+picture_ns)
                                : t_now+(uint64_t)picture_ns;
    if (est_present_ns<t_now) est_present_ns=t_now;
    const uint64_t ahead_ns=est_present_ns>sim->last_ns ? est_present_ns-sim->last_ns : 0;
    const double lead_vis=(double)ahead_ns*(double)OS_VI_NTSC_HZ_NUM*(double)pace/(double)unit;
    const float alpha=n64c_interp_alpha_snap(n64c_sim_interp_alpha(sim->tick.ticks,n64c_loop_clock_alpha(sim),
                                                                   unlock.commit_tick,unlock.period,lead_vis),lead_hz);

    pacing.swap=0;
    const int ok=flip_interpolated(alpha);
    if (!ok) return 0;
    const long long after_ns=wall_ns();
    const long long prior_ns=pacer->prior_present_ns;
    pacer->prior_present_ns=pacer->last_present_ns;
    pacer->last_present_ns=after_ns;

    /* Whether the swap waits is read from the swaps, and it sets no period. A swap that waits completes at most one
     * picture a refresh, so two pictures inside the shortest period the whole-Hz cap stands for
     * (n64c_rate_period_min_ns) mean the swap does not wait (the driver overrode vsync off, or a queued swap returns
     * at once) unless the display outruns the cap twice over. From then on the pictures go on the slots of the cap held
     * to the refresh (n64c_vsync_unheld_hz). A display that refreshes faster than it reads (a phone that reads 60 Hz and
     * swaps at 120 Hz) still completes one picture a refresh and keeps its own rate. */
    /* One quick pair is not enough: a burst of queued swaps after a stall or a return to the front would latch the
     * slot pacing for good. It takes N64C_SWAP_OUTRUN_STREAK quick pairs in a row. */
    pacer->outrun_streak=present_now.vrr ? 0 : n64c_swap_outrun_streak(pacer->outrun_streak,prior_ns,after_ns,cap_hz);
    if (pacer->outrun_streak>=N64C_SWAP_OUTRUN_STREAK) {
        pacer->unheld_hz=unheld_hz;
        pacer->render_next_ns=0;
    }
    return 1;
}

static u32 live_speed;
static void fps_report(const char *why,u32 speed)
{
    struct timespec now;
    clock_now(&now);
    double wall=(double)ns_since(&unlock.t0,&now)/1e9;
    n64c_frame_rig_flush();
    if (wall<=0) return;
    n64c_frame_rig_report();
    fprintf(stderr,"boot-fps: %s unlock=%d speed=%u retrace=%u wall=%.2f presented=%llu (%.1f/s) game=%llu (%.1f/s) interpolated=%llu\n",
            why,unlock.on,speed,n64c_vi_retrace_count(),wall,unlock.flips,unlock.flips/wall,
            (unsigned long long)frame.tasks,frame.tasks/wall,unlock.interpolated);
}
void n64c_boot_run_ended(void)
{
    fps_report("ended",live_speed);
}
void n64c_boot_frame_gbi(unsigned long long *tasks,unsigned long long *commands)
{
    if (tasks) *tasks=__atomic_load_n(&frame.tasks,__ATOMIC_RELAXED);
    if (commands) *commands=__atomic_load_n(&frame.commands,__ATOMIC_RELAXED);
}
_Static_assert(N64C_FLUSH_CAUSES==17,"frame.h declares the flush causes as 17");
void n64c_boot_frame_flush_causes(unsigned long long counts[N64C_FLUSH_CAUSES],unsigned long long all[N64C_FLUSH_CAUSES])
{
    uint64_t c[N64C_FLUSH_CAUSES],a[N64C_FLUSH_CAUSES];
    n64c_f3d_flush_causes(c,a);
    for (int cause=0;cause<N64C_FLUSH_CAUSES;cause++) { counts[cause]=c[cause]; all[cause]=a[cause]; }
}
void n64c_boot_frame_texture_switches(unsigned long long out[8])
{
    uint64_t t[8];
    n64c_f3d_texture_switches(t);
    for (int k=0;k<8;k++) out[k]=t[k];
}
void n64c_boot_frame_gbi_times(unsigned long long ns[N64C_OPCODE_SLOTS],unsigned long long calls[N64C_OPCODE_SLOTS],
                               unsigned long long flushes[N64C_OPCODE_SLOTS],unsigned long long flush_tris[N64C_OPCODE_SLOTS])
{
    uint64_t n[N64C_OPCODE_SLOTS],c[N64C_OPCODE_SLOTS],f[N64C_OPCODE_SLOTS],t[N64C_OPCODE_SLOTS];
    n64c_f3d_opcode_times(n,c,f,t);
    for (int slot=0;slot<N64C_OPCODE_SLOTS;slot++) {
        ns[slot]=n[slot];
        calls[slot]=c[slot];
        flushes[slot]=f[slot];
        flush_tris[slot]=t[slot];
    }
}
unsigned long long n64c_boot_frame_gbi_generated(void)
{
    return __atomic_load_n(&frame.generated,__ATOMIC_RELAXED);
}
void n64c_boot_frame_gbi_ops(unsigned long long ops[256])
{
    for (int op=0;op<256;op++) ops[op]=__atomic_load_n(&frame.ops[op],__ATOMIC_RELAXED);
}
int n64c_boot_frame_live(void)
{
    u32 speed;
    if (!n64c_frame_rig_speed(&speed)) return 0;
    n64c_frame_rig_live_open();
    struct timespec start;
    clock_now(&start);
    live_speed=speed;
    unlock.t0=start;unlock.flips=unlock.groups=unlock.interpolated=0;unlock.last_n=0;unlock.cost_ns=0;
    unlock.commit_tick=0;
    live_running=1;
    unlock_rate_setup();
    const u32 run_speed=speed; /* the speed a release (live input handed back) returns to */
    unsigned gate_seen=n64c_tas_gate_epoch();
    int held_seen=0; /* the options screen holds the guest: no poll, no VI, no clock while it is open */
    int bg_seen=0; /* app is backgrounded or GL surface is paused: hold guest, audio, and clock */
    uint64_t lifecycle_epoch=n64c_f3d_lifecycle_epoch(frame.f3d);

    N64cLoopClock sim;
    const uint64_t start_ns=(uint64_t)start.tv_sec*1000000000ull+(uint64_t)start.tv_nsec;
    n64c_loop_clock_init(&sim,speed,start_ns);
    n64c_loop_clock_prime(&sim);
    RenderPacer pacer={0};
    u32 sim_n=0;
    /* The oracle of a scenario run: the same hashes as a capture run, over the whole live run to the window close. */
    static SchedOracle live_oracle;
    n64c_trace_hash_reset(&live_oracle.all);
    n64c_trace_hash_reset(&live_oracle.game);
    n64c_sched_trace(sched_oracle_sink,&live_oracle);

    while (!frame.closed) {
        int events_polled=0;
        if (bg_seen) {
            if (!n64c_f3d_events(frame.f3d)) {
                frame.closed=1;
                break;
            }
            if (n64c_f3d_paused(frame.f3d)) {
                telemetry_frame_done();
                idle_poll_wait();
                continue;
            }
            bg_seen=0;
            lifecycle_epoch=n64c_f3d_lifecycle_epoch(frame.f3d);
            events_polled=1;
            const uint64_t resume_ns=(uint64_t)wall_ns();
            pacing.end=pacing.swap=0;
            pacing.speed=0;
            pacing.swaps=0;
            unlock.live=0;
            unlock.drawn=0;
            unlock.final_shown=0;
            unlock.last_n=sim_n;
            unlock.replay_serial=0;
            unlock.commit_tick=sim.tick.ticks;
            unlock.cost_ns=0;
            render_pacer_reset(&pacer);
            const int held_now=n64c_menu_is_open();
            const u32 resume_pace=held_now ? 1 : n64c_tas_gate_seeking() ? 0 : speed;
            n64c_loop_clock_reset(&sim,resume_pace,resume_ns);
            n64c_loop_clock_prime(&sim);
        }

        const uint64_t epoch_now=n64c_f3d_lifecycle_epoch(frame.f3d);
        if (epoch_now!=lifecycle_epoch) {
            lifecycle_epoch=epoch_now;
            const uint64_t resume_ns=(uint64_t)wall_ns();
            pacing.end=pacing.swap=0;
            pacing.speed=0;
            pacing.swaps=0;
            unlock.live=0;
            unlock.drawn=0;
            unlock.final_shown=0;
            unlock.last_n=sim_n;
            unlock.replay_serial=0;
            unlock.commit_tick=sim.tick.ticks;
            unlock.cost_ns=0;
            render_pacer_reset(&pacer);
            const int held_now=n64c_menu_is_open();
            const u32 resume_pace=held_now ? 1 : n64c_tas_gate_seeking() ? 0 : speed;
            n64c_loop_clock_reset(&sim,resume_pace,resume_ns);
            n64c_loop_clock_prime(&sim);
        }

        int clock_reanchored=0;
        if (speed!=1 && n64c_tas_live_taken()) {
            fprintf(stderr,"boot-frame: live input: real time from retrace %u\n",n64c_vi_retrace_count());
            speed=live_speed=1;
            clock_reanchored=1;
        }
        if (speed!=run_speed && n64c_tas_live_released()) {
            fprintf(stderr,"boot-frame: live input released: speed %u from retrace %u\n",run_speed,n64c_vi_retrace_count());
            speed=live_speed=run_speed;
            clock_reanchored=1;
        }
        if (n64c_tas_gate_epoch()!=gate_seen) { /* held or released: pace from here, not from the time spent held */
            gate_seen=n64c_tas_gate_epoch();
            clock_reanchored=1;
        }
        const int held=n64c_menu_is_open();
        if (held!=held_seen) { /* held or resumed: pace from here (real time while held), never catch up on the hold */
            held_seen=held;
            clock_reanchored=1;
        }
        const u32 pace=held ? 1 : n64c_tas_gate_seeking() ? 0 : speed;
        if (clock_reanchored || pace!=sim.speed) {
            n64c_loop_clock_reset(&sim,pace,(uint64_t)wall_ns());
            n64c_loop_clock_prime(&sim);
            render_pacer_reset(&pacer);
        }

        /* Advance the monotonic fixed-timestep simulation clock (0..N ticks due). */
        const uint64_t now_ns=(uint64_t)wall_ns();
        const N64cLoopStep step=n64c_loop_clock_advance(&sim,now_ns,N64C_SIM_MAX_STEPS_DEFAULT);

        int ran_sim_tick=0;
        const uint64_t burst_start_ns=now_ns;
        int burst_live_gpu=0;
        for (u32 s=0;s<step.steps && !frame.closed;++s) {
            /* Publish host input before the guest can start this retrace's SI read. */
            if (!events_polled) {
                if (!n64c_f3d_events(frame.f3d)) {
                    frame.closed=1;
                    break;
                }
            }
            events_polled=0;
            if (n64c_f3d_paused(frame.f3d)) {
                bg_seen=1;
                unlock.live=0;
                unlock.drawn=0;
                unlock.final_shown=0;
                pacing.end=pacing.swap=0;
                pacing.speed=0;
                render_pacer_reset(&pacer);
                n64c_loop_clock_reset(&sim,pace,(uint64_t)wall_ns());
                telemetry_frame_done();
                idle_poll_wait();
                break;
            }
            sim_n++;
            menu_boost_sync(sim_n);
            if (present_pending) {
                present_commit(sim_n); /* between two frames: no picture group is open */
                render_pacer_reset(&pacer);
            }
            if (pace && s+1==step.steps && !present_now.vsync) {
                pacing.end=(long long)(sim.last_ns+n64c_loop_clock_next_ns(&sim));
            } else {
                pacing.end=0;
            }
            pacing.speed=pace;
            n64c_frame_rig_interval();
            const u32 tasks_before=frame.tasks;
            if (unlock.on) n64c_f3d_group_begin(frame.f3d);
            N64C_ZONE(zf,"frame");
            const int alive=run_guest_tick(held);
            if (alive<0) { n64c_sched_trace(NULL,NULL);return 0; }
            if (!held) {
                char mark[32];
                snprintf(mark,sizeof mark,"tick %u",n64c_vi_retrace_count());
                n64c_trace_hash_line(&live_oracle.game,mark);
            }
            telemetry_frame_done(); /* a frame completed, held or played: the hang watchdog's beat */
            N64C_ZONE_END(zf);
            N64C_FRAME_MARK();
            if (sim_n%60==0) N64C_PROFILE_MEMORY();
            const uint64_t tick_now=sim.tick.ticks-(uint64_t)(step.steps-1-s);
            if (unlock.on) unlock_commit(sim_n,tick_now);
            if (frame.tasks!=tasks_before && !n64c_f3d_last_deferred(frame.f3d))
                burst_live_gpu=1;
            if (n64c_sched_halted()) {
                show_stop(n64c_boot_stop_symbol);
                if (n64c_coverage_dump) n64c_coverage_dump();
                n64c_boot_stopped();
            }
            if (!alive) {
                fprintf(stderr,"boot-frame: no live original threads at retrace %u\n",n64c_vi_retrace_count());
                return 0;
            }
            N64C_ZONE(zv,"view-write");
            n64c_frame_rig_view(0);
            N64C_ZONE_END(zv);
            if (sim_n%600==0) {
                fps_report("running",speed);
                fprintf(stderr,"boot-step: retrace=%u tasks=%u audio=%u commands=%llu\n",n64c_vi_retrace_count(),
                        frame.tasks,audio_count(),(unsigned long long)frame.commands);
            }
            ran_sim_tick=1;
            /* If Options opened or closed mid-burst, stop stepping so the new hold policy takes effect cleanly. */
            if (n64c_menu_is_open()!=held) {
                n64c_loop_clock_drop_steps(&sim,step.steps-1-s);
                break;
            }
            /* In paced unlocked mode, if a slow non-deferred live GPU render already exceeded one VI period,
             * present it immediately instead of stacking 2-4 unpresented GPU frames in a catch-up death spiral. */
            if (unlock.on && unlock.live && !held && pace>0) {
                const uint64_t burst_now=(uint64_t)wall_ns();
                const uint64_t burst_elapsed=burst_now>burst_start_ns ? burst_now-burst_start_ns : 0;
                if (n64c_sim_clock_burst_should_yield(burst_live_gpu,s,step.steps,burst_elapsed,pace)) {
                    n64c_loop_clock_drop_steps(&sim,step.steps-1-s);
                    break;
                }
            }
        }
        if (frame.closed || bg_seen) continue;
        if (n64c_wake_requested()) continue;

        if (!pace) {
            /* A fast movie has no display interval. Present its requested menu picture
             * through the same window capture as a paced interpolated frame. */
            if (menu_boost && unlock.live && !frame.closed && n64c_f3d_window_shot_pending(frame.f3d)) {
                (void)flip_interpolated(1.0f);
            }
            continue;
        }

        if (unlock.on && unlock.live && !held) {
            (void)present_decoupled(&sim,pace,ran_sim_tick,&pacer);
        } else {
            /* Locked mode, non-interpolatable frame, or Options hold: wait strictly for the next simulation tick. */
            const uint64_t wait_ns=n64c_loop_clock_next_ns(&sim);
            const uint64_t due_ns=sim.last_ns+wait_ns;
            if (wait_ns>0 && due_ns>(uint64_t)wall_ns()) {
                N64C_ZONE(zw,"retrace-wait");
                sleep_ns(due_ns);
                N64C_ZONE_END(zw);
            }
        }
    }
    live_running=0;
    fps_report("closed",speed);
    n64c_frame_rig_live_close();
    n64c_sched_trace(NULL,NULL);
    fprintf(stderr,"boot-frame: sched trace live retrace=%u hash=%016llx lines=%llu game=%016llx game_lines=%llu\n",
            n64c_vi_retrace_count(),(unsigned long long)live_oracle.all.value,(unsigned long long)live_oracle.all.lines,
            (unsigned long long)live_oracle.game.value,(unsigned long long)live_oracle.game.lines);
    fprintf(stderr,"boot-frame: window closed at retrace %u\n",n64c_vi_retrace_count());
    return 1;
}
void n64c_boot_frame_close(void)
{
    n64c_f3d_set_audio_device_hook(NULL);
    n64c_boot_stop_hook=NULL;
    n64c_set_present(NULL,NULL);
    n64c_set_task_handler(M_GFXTASK,NULL,NULL);
    n64c_set_task_handler(M_AUDTASK,NULL,NULL);
    if (frame.f3d) n64c_f3d_set_lifecycle_hook(frame.f3d,NULL,NULL);
#ifdef RAGE_NATIVE_RELEASE_AUDIO
    release_audio_pause(0);
#endif
    n64c_f3d_close(frame.f3d);
    n64c_gu_set_fov(N64C_FOV_ORIGINAL);
    frame=(typeof(frame)){0};
    live_running=0;
}

/* ---- what the rig reads of the loop (frame_rig.h) */
N64cF3d *n64c_frame_f3d(void) { return frame.f3d; }
int n64c_frame_has_picture(void) { return frame.presented && frame.tasks; }
uint32_t *n64c_frame_read_presented(u32 width,u32 height,int quiet,int shown) { return read_presented(width,height,quiet,shown); }
int n64c_frame_write_presented(const char *path,u32 width,u32 height)
{
    const int ok=write_presented(path,width,height);
    if (ok && native_hooks.capture) (void)native_hooks.capture(path); /* the native picture of the same shot, beside it */
    return ok;
}
void n64c_boot_frame_set_native(const N64cFrameNativeHooks *hooks)
{
    native_hooks=hooks ? *hooks : (N64cFrameNativeHooks){0};
}
int n64c_frame_unlock(u32 *hz,int *cap_policy)
{
    if (hz) *hz=unlock.hz;
    if (cap_policy) *cap_policy=present_now.cap_policy;
    return unlock.on;
}
size_t n64c_boot_frame_format_display(const char *gpu_name,char *out,size_t cap)
{
    if (!out || cap==0) return 0;
    out[0]='\0';
    static const char *const modes[]={"windowed","borderless","fullscreen"};
    const char *gpu=(gpu_name && gpu_name[0]) ? gpu_name : "not initialized";
    u32 win_w=0,win_h=0,ren_w=0,ren_h=0;
    u32 hz=0;
    if (frame.f3d) {
        n64c_f3d_sizes(frame.f3d,&win_w,&win_h,&ren_w,&ren_h);
        hz=n64c_f3d_refresh_hz(frame.f3d);
    }
    int n=0;
    if (win_w && win_h) {
        static const char *const aspects[]={"auto","4:3","16:9","16:10","21:9"};
        const int aspect_idx = (display_aspect_ratio >= 0 && display_aspect_ratio <= N64C_ASPECT_MAX)
            ? display_aspect_ratio : 0;
        n=snprintf(out,cap,
                   "  GPU: %s\n"
                   "  Display: %s %ux%u (render %ux%u, scale %d%%) | refresh=%u Hz | aspect=%s | vsync=%s\n",
                   gpu,modes[display_mode%3],win_w,win_h,ren_w,ren_h,display_scale,hz,
                   aspects[aspect_idx],present_now.vsync ? "on" : "off");
    } else {
        n=snprintf(out,cap,"  GPU: %s\n  Display: not opened\n",gpu);
    }
    return n>0 ? ((size_t)n<cap ? (size_t)n : cap-1) : 0;
}
