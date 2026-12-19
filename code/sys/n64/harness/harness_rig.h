/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The frame loop's rig calls the harness implements (the harness variant's stand-in for shim/boot/frame_rig.c), and the
 * frame loop's own functions it reads. Declared here with the harness's own types only, so harness.c includes no
 * renderer header. The signatures are the loop's: frame.c calls these by name. */
#ifndef RAGE_HARNESS_RIG_H
#define RAGE_HARNESS_RIG_H
#include "frame.h"
#include <stdint.h>

/* ---- read by the harness, defined by frame.c */
/* The presented image scaled to width x height (caller frees), NULL when never rendered. shown: the window's picture. */
uint32_t *n64c_frame_read_presented(u32 width, u32 height, int quiet, int shown);

/* ---- called by the loop, defined by harness.c */
int n64c_frame_rig_speed(u32 *speed);
void n64c_frame_rig_unlock(N64cPresentationSettings *presentation);
void n64c_frame_rig_live_open(void);
void n64c_frame_rig_live_close(void);
void n64c_frame_rig_first_gfx(void *data_ptr, u32 data_size);
void n64c_frame_rig_shot(void);
void n64c_frame_rig_view(int force);
void n64c_frame_rig_interval(void);
int n64c_frame_rig_traces_cursor(void);
void n64c_frame_rig_picture(int interpolated);
void n64c_frame_rig_unlock_check(int live);
void n64c_frame_rig_report(void);
void n64c_frame_rig_flush(void);
#endif
