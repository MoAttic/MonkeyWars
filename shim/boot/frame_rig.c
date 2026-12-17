/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The frame loop's test rig (frame_rig.h, n64c_debug.h): what the live loop and its presentation do for a test and no
 * player asks for. A picture of the poll a movie reached, a viewer's picture of the run, a per-picture frame time trace,
 * the first display list written to a file, the options screen driven by a script, a check that the unlock machinery at
 * alpha 1 draws the game's own picture, the run's speed and the audio tap. Linked only when RAGE_DEBUG_SWITCHES is on, in
 * place of frame_rig_off.c. It reads the loop only through the n64c_frame_* functions of frame.c. */
#include "frame.h"
#include "frame_rig.h"
#include "../debug/n64c_debug_switches.h"
#include "n64c_f3d.h"
#include "ui/n64c_menu.h"
#include "../core/n64c_memory.h"
#include "../debug/n64c_tas.h"
#include "../audio/n64c_audio.h"
#include "os/n64c_host.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <time.h>

#define F3D (n64c_frame_f3d())

/* Movie comparison shots are small: enough to see a wrong screen, cheap to write every few polls. */
#define TAS_SHOT_WIDTH 320
#define TAS_SHOT_HEIGHT 240


/* N64C_FPS_TRACE=file: one line per picture the window got once the run is paced (poll, CLOCK_MONOTONIC ns, 1 when
 * the picture was interpolated), for frame-time percentiles. */
static FILE *fps_trace;
void n64c_frame_rig_picture(int interpolated)
{
    if (!fps_trace || n64c_tas_gate_seeking()) return;
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC,&now);
    fprintf(fps_trace,"%ld,%lld,%d",n64c_tas_poll_count(),(long long)now.tv_sec*1000000000ll+now.tv_nsec,interpolated);
#if RAGE_NATIVE_SETTINGS
    int x,y;
    n64c_f3d_shown_cursor(F3D,&x,&y);
    fprintf(fps_trace,",%d,%d",x,y);
    uint64_t tiles[N64C_TRACE_TILES_X*N64C_TRACE_TILES_Y];
    n64c_f3d_tile_hashes(F3D,tiles);
    for (unsigned i=0;i<N64C_TRACE_TILES_X*N64C_TRACE_TILES_Y;i++) fprintf(fps_trace,",%llx",(unsigned long long)tiles[i]);
#endif
    fputc('\n',fps_trace);
}
void n64c_frame_rig_shot(void)
{
    const long shot=n64c_tas_take_shot();
    if (shot<0 || !n64c_frame_has_picture()) return;

    char path[1024];
    const char *dir=n64c_tas_shot_dir();
    const int named=n64c_tas_shot_window(shot);
    const OSViMode *mode=n64c_vi_mode();
    const u32 width=named ? N64C_VI_TICKS : TAS_SHOT_WIDTH;
    const u32 height=named && mode ? n64c_f3d_vi_raster_height(mode->comRegs.vSync,mode->comRegs.ctrl) : TAS_SHOT_HEIGHT;
    snprintf(path,sizeof path,"%s/poll-%06ld.ppm",dir,shot);
    if (!n64c_frame_write_presented(path,width,height)) fprintf(stderr,"n64c-tas: shot %ld failed\n",shot);
    if (named) {
        snprintf(path,sizeof path,"%s/window-%06ld.ppm",dir,shot);
        n64c_f3d_window_shot(F3D,path);
    }
}


static void put_le(unsigned char *p,uint32_t v,int bytes)
{
    for (int i=0;i<bytes;i++) p[i]=(unsigned char)(v>>(8*i));
}
int n64c_write_bmp(const char *path,const uint32_t *pixels,u32 width,u32 height)
{
    return n64c_write_bmp_tagged(path,pixels,width,height,0);
}
int n64c_write_bmp_tagged(const char *path,const uint32_t *pixels,u32 width,u32 height,u32 tag)
{
    if (!path || !pixels || !width || !height || width>(u32)INT32_MAX || height>(u32)INT32_MAX) return 0;
    const uint64_t row64=((uint64_t)width*3u+3u)&~(uint64_t)3u;
    if (row64>UINT32_MAX || row64*(uint64_t)height>(uint64_t)UINT32_MAX-54u) return 0;
    const u32 row=(u32)row64,size=54u+(u32)(row64*(uint64_t)height);
    unsigned char head[54]={'B','M'};
    put_le(head+2,size,4);put_le(head+6,tag,4);put_le(head+10,54,4);put_le(head+14,40,4);
    put_le(head+18,width,4);put_le(head+22,height,4);put_le(head+26,1,2);put_le(head+28,24,2);
    put_le(head+34,row*height,4);
    unsigned char *line=calloc(1,row);
    FILE *out=line ? fopen(path,"wb") : NULL;
    int ok=out && fwrite(head,1,sizeof head,out)==sizeof head;
    for (u32 y=height;ok && y-->0;) { /* bottom-up rows, BGR */
        const uint32_t *src=pixels+(size_t)y*width;
        for (u32 x=0;x<width;x++) {
            line[3*x]=(unsigned char)(src[x]>>16);line[3*x+1]=(unsigned char)(src[x]>>8);line[3*x+2]=(unsigned char)src[x];
        }
        ok=fwrite(line,1,row,out)==row;
    }
    free(line);
    if (out && fclose(out)) ok=0;
    if (!ok && out) (void)remove(path);
    return ok;
}
/* N64C_VIEW: the latest presented picture for a live viewer, replaced whole (written beside it, then renamed) at
 * most the explicit presentation cap or, with AUTO/ORIGINAL, the legacy N64C_VIEW_FPS (15 by default, 60 for
 * live input or an unlocked run). The BMP's reserved header word carries n64c_tas_live_seq.
 * Host-only: guest RAM and the virtual clock are untouched, so the per-poll RAM hashes are the same with it on. */
#define VIEW_FPS_DEFAULT 15
#define VIEW_TIMER_SLACK_NS 2000000ll
static struct {
    const char *path;
    char tmp[1024];
    struct timespec last;
    long long interval_ns;
    u32 requested_fps;
    int written,failed;
} view;
int n64c_parse_view_fps(const char *text,u32 *fps)
{
    if (!text || !*text) { *fps=n64c_frame_unlock(NULL,NULL) ? 60 : VIEW_FPS_DEFAULT; return 1; }
    char *end;
    unsigned long v=strtoul(text,&end,10);
    if (*end || v<1 || v>120) return 0;
    *fps=(u32)v;
    return 1;
}
void n64c_frame_rig_interval(void)
{
    if (!view.path) return;
    u32 hz;
    int cap;
    const int on=n64c_frame_unlock(&hz,&cap);
    if (on && cap!=N64C_CAP_AUTO) {
        view.interval_ns=hz ? 1000000000ll/hz : 0;
    } else {
        const u32 fps=n64c_tas_live_taken() ? 60 : view.requested_fps ? view.requested_fps :
                      on ? 60 : VIEW_FPS_DEFAULT;
        /* A timer wakes a little after its due time. The interval is shortened by that slack so a picture due at a
         * retrace is not pushed to the next one. The slack is the debug viewer's own allowance, not a measured value. */
        view.interval_ns=1000000000ll/fps-VIEW_TIMER_SLACK_NS;
    }
}
static void view_open(void)
{
    const char *path=n64c_debug_env(N64cDebugView);
    view=(typeof(view)){0};
    if (!path || !*path) return;
    const char *rate=n64c_debug_env(N64cDebugViewFps);
    if (rate && *rate && !n64c_parse_view_fps(rate,&view.requested_fps)) {
        fprintf(stderr,"boot-frame: view fps must be 1..120, got %s; using %d\n",rate,VIEW_FPS_DEFAULT);
        view.requested_fps=VIEW_FPS_DEFAULT;
    }
    if (snprintf(view.tmp,sizeof view.tmp,"%s.tmp",path)>=(int)sizeof view.tmp) {
        fprintf(stderr,"boot-frame: view path too long\n");
        return;
    }
    view.path=path;
    n64c_frame_rig_interval();
}
void n64c_frame_rig_view(int force)
{
    if (!view.path || view.failed || !n64c_frame_has_picture()) return;
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC,&now);
    if (!force && view.written &&
        (long long)(now.tv_sec-view.last.tv_sec)*1000000000ll+(now.tv_nsec-view.last.tv_nsec)<view.interval_ns) return;
    /* Early on the VI can show a surface not drawn yet: no picture this time, try again next interval. */
    uint32_t *pixels=n64c_frame_read_presented(TAS_SHOT_WIDTH,TAS_SHOT_HEIGHT,1,1);
    if (!pixels) return;
    view.last=now;view.written=1;
    int ok=n64c_write_bmp_tagged(view.tmp,pixels,TAS_SHOT_WIDTH,TAS_SHOT_HEIGHT,(u32)n64c_tas_live_seq()) &&
           !rename(view.tmp,view.path);
    free(pixels);
    if (!ok) {
        view.failed=1; /* one warning, never a stop: the viewer is not the run */
        fprintf(stderr,"n64c-view: cannot write %s; view off\n",view.path);
    }
}

/* The alpha 1 check: with N64C_FPS_UNLOCK_CHECK set, each picture the unlock machinery draws at alpha 1 is compared with the
 * game's own, and a directory in the switch keeps both pictures of the first differences. */
#define CHECK_W 284
#define CHECK_H 222
static unsigned long long checked,mismatched;
static int worst,check_on;
void n64c_frame_rig_unlock_check(int live)
{
    if (check_on && live && n64c_f3d_interp_draw(F3D,1.0f)) { /* debug: the machinery at alpha 1 is the game's own picture */
        static uint32_t drawn[CHECK_W*CHECK_H],game[CHECK_W*CHECK_H];
        int bad=n64c_f3d_interp_check(F3D,CHECK_W,CHECK_H,drawn,game);
        if (bad>=0) {
            checked++;
            if (bad) {
                mismatched++;if (bad>worst) worst=bad;
                const char *dir=n64c_debug_env(N64cDebugFpsUnlockCheck);
                if (dir && dir[0]=='/' && mismatched<=12) { /* a directory: keep both pictures of the first differences */
                    char path[1100];
                    snprintf(path,sizeof path,"%s/drawn-%03llu.bmp",dir,mismatched);
                    (void)n64c_write_bmp(path,drawn,CHECK_W,CHECK_H);
                    snprintf(path,sizeof path,"%s/game-%03llu.bmp",dir,mismatched);
                    (void)n64c_write_bmp(path,game,CHECK_W,CHECK_H);
                }
            }
        }
    }
}
void n64c_frame_rig_report(void)
{
    if (check_on)
        fprintf(stderr,"boot-fps-check: pictures at alpha 1 compared with the game's own: %llu, differing %llu, worst %d pixels of %d\n",
                checked,mismatched,worst,CHECK_W*CHECK_H);
}

/* The first graphics task's display list, as little-endian words, to the file the switch names. */
void n64c_frame_rig_first_gfx(void *data_ptr,u32 data_size)
{
    const char *path=n64c_debug_env(N64cDebugFirstGfxDl);
    if (!path || !*path) return;
    u32 physical=data_ptr ? n64c_memory_physical(data_ptr) : 0;
    const unsigned char *data=data_ptr && data_size && !(data_size%8)
        ? n64c_memory_ram(physical,data_size) : NULL;
    FILE *out=data ? n64c_frame_fopen_new(path) : NULL;
    int ok=out!=NULL;
    for (u32 i=0;ok && i<data_size;i+=4) {
        u32 word;memcpy(&word,data+i,4);
        unsigned char le[4]={(unsigned char)word,(unsigned char)(word>>8),
                            (unsigned char)(word>>16),(unsigned char)(word>>24)};
        ok=fwrite(le,1,4,out)==4;
    }
    if (out && fclose(out)) ok=0;
    if (!ok) {
        fprintf(stderr,"boot-frame: first graphics dump failed: %s\n",path);
        fflush(stderr);
        _Exit(78);
    }
}

int n64c_frame_rig_speed(u32 *speed)
{
    if (n64c_parse_speed(n64c_debug_env(N64cDebugSpeed),speed)) return 1;
    fprintf(stderr,"boot-frame: speed must be 0..1000, got %s\n",n64c_debug_env(N64cDebugSpeed));
    return 0;
}

void n64c_frame_rig_unlock(N64cPresentationSettings *presentation)
{
    const char *env=n64c_debug_env(N64cDebugFpsUnlock);
    if (!env || !*env || !strcmp(env,"0")) return;
    presentation->unlock=1;
    if (!n64c_cap_parse(env,&presentation->cap_policy,&presentation->cap_hz)) {
        fprintf(stderr,"boot-frame: fps unlock must be a rate, max or 1, got %s; using the default\n",env);
        presentation->cap_policy=N64C_CAP_AUTO;presentation->cap_hz=0;
    }
}

void n64c_frame_rig_live_open(void)
{
    view_open();
#ifndef RAGE_NO_SDK_AUDIO
    const char *audio_out=n64c_debug_env(N64cDebugReleaseAudioCapture);
    if (audio_out && *audio_out && !n64c_audio_tap(audio_out))
        fprintf(stderr,"boot-frame: cannot write release audio capture %s\n",audio_out);
#endif
    checked=mismatched=0;worst=0;
    check_on=n64c_debug_env(N64cDebugFpsUnlockCheck) && *n64c_debug_env(N64cDebugFpsUnlockCheck) && strcmp(n64c_debug_env(N64cDebugFpsUnlockCheck),"0");
    const char *trace_path=n64c_debug_env(N64cDebugFpsTrace);
    if (fps_trace) { fclose(fps_trace);fps_trace=NULL; }
    if (trace_path && *trace_path && (fps_trace=fopen(trace_path,"w"))) {
        fputs("poll,monotonic_ns,interpolated",fps_trace);
#if RAGE_NATIVE_SETTINGS
        fputs(",cursor_x_quarters,cursor_y_quarters",fps_trace);
#endif
        fputc('\n',fps_trace);
    }
}
int n64c_frame_rig_traces_cursor(void)
{
    return n64c_debug_env(N64cDebugFpsTrace)!=NULL;
}
void n64c_frame_rig_flush(void)
{
    if (fps_trace) fflush(fps_trace);
}
void n64c_frame_rig_live_close(void)
{
    if (fps_trace) { fclose(fps_trace);fps_trace=NULL; }
}
