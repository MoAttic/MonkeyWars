/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The frame loop's test rig (frame_rig.c) in a build with RAGE_DEBUG_SWITCHES off: the run has the speed of a player's game,
 * no viewer, no trace, no shot and no check. */
#include "frame_rig.h"

int n64c_frame_rig_speed(u32 *speed)
{
    *speed = 1;
    return 1;
}
void n64c_frame_rig_unlock(N64cPresentationSettings *presentation) { (void)presentation; }
void n64c_frame_rig_live_open(void) {}
void n64c_frame_rig_live_close(void) {}
void n64c_frame_rig_first_gfx(void *data_ptr, u32 data_size) { (void)data_ptr; (void)data_size; }
void n64c_frame_rig_shot(void) {}
void n64c_frame_rig_view(int force) { (void)force; }
void n64c_frame_rig_interval(void) {}
int n64c_frame_rig_traces_cursor(void) { return 0; }
void n64c_frame_rig_picture(int interpolated) { (void)interpolated; }
void n64c_frame_rig_unlock_check(int live) { (void)live; }
void n64c_frame_rig_report(void) {}
void n64c_frame_rig_flush(void) {}
