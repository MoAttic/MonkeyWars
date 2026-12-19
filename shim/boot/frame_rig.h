/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The frame loop's test rig (n64c_debug.h): frame_rig.c in a build with RAGE_DEBUG_SWITCHES on, frame_rig_off.c without it.
 * The live loop (frame.c) calls the n64c_frame_rig_* functions at the points where a test watches or steers it, and the rig
 * reads the loop only through the n64c_frame_* functions below. */
#ifndef N64C_BOOT_FRAME_RIG_H
#define N64C_BOOT_FRAME_RIG_H
#include "frame.h"
#include "../render/native_host.h"
#include <stdint.h>
#include <stdio.h>

/* ---- read by the rig, defined by frame.c */
N64cNativeHost *n64c_frame_native_host(void);
/* 1 once a picture was presented by a task that was accepted. */
int n64c_frame_has_picture(void);
/* The presented image scaled to width x height (caller frees), NULL when never rendered. shown: the window's picture. */
uint32_t *n64c_frame_read_presented(u32 width,u32 height,int quiet,int shown);
/* The presented image as a binary PPM; never replaces an existing file. */
int n64c_frame_write_presented(const char *path,u32 width,u32 height);
/* A new file for writing that must not exist yet. */
FILE *n64c_frame_fopen_new(const char *path);
/* 1 while the frame-rate unlock machinery runs, with the rate it presents at (*hz, 0: no limit) and the cap policy in force. */
int n64c_frame_unlock(u32 *hz,int *cap_policy);

/* ---- called by the loop, defined by the rig */
/* The speed of the run (N64C_SPEED, default 1). 0 with the reason on stderr for a text that is no speed. */
int n64c_frame_rig_speed(u32 *speed);
/* The starting presentation of the run (before the loop): N64C_FPS_UNLOCK unlocks it, and its text (a rate, max or 1) is the cap. */
void n64c_frame_rig_unlock(N64cPresentationSettings *presentation);
/* Once as the live loop starts: the viewer, the audio tap, the alpha 1 check and the frame time trace open. */
void n64c_frame_rig_live_open(void);
/* Once as the live loop ends. */
void n64c_frame_rig_live_close(void);
/* The first graphics task's display list (host pointer and bytes), written to a file when N64C_FIRST_GFX_DL names one. */
void n64c_frame_rig_first_gfx(void *data_ptr,u32 data_size);
/* The picture of the guest poll a movie asked for (N64C_TAS_SHOT_*), at each presentation. */
void n64c_frame_rig_shot(void);
/* The viewer's picture (N64C_VIEW), when it is due or force. */
void n64c_frame_rig_view(int force);
/* The viewer's interval, from the unlock state, before each frame. */
void n64c_frame_rig_interval(void);
/* 1 when the frame time trace (N64C_FPS_TRACE) asks the renderer for the cursor tiles of each picture. */
int n64c_frame_rig_traces_cursor(void);
/* A picture reached the window: one line of the frame time trace (N64C_FPS_TRACE). */
void n64c_frame_rig_picture(int interpolated);
/* The unlock machinery drew a picture at alpha 1: compare it with the game's own (N64C_FPS_UNLOCK_CHECK). live: it draws. */
void n64c_frame_rig_unlock_check(int live);
/* The check's summary, with the run's report. */
void n64c_frame_rig_report(void);
/* The trace file reaches the disk. */
void n64c_frame_rig_flush(void);

/* 24-bit BMP of width x height pixels (0x00BBGGRR, top row first), the format N64C_VIEW writes; the tagged form puts tag in the
 * header's reserved word (bytes 6..9, little-endian). n64c_parse_view_fps reads N64C_VIEW_FPS (1..120, default 15, 60 while
 * the unlock runs), 0 for anything else. */
int n64c_write_bmp(const char *path,const uint32_t *pixels,u32 width,u32 height);
int n64c_write_bmp_tagged(const char *path,const uint32_t *pixels,u32 width,u32 height,u32 tag);
int n64c_parse_view_fps(const char *text,u32 *fps);
#endif
