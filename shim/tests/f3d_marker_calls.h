/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The interpreter's own marker emitters (shim/fast3d/n64c_f3d.cpp), declared for the Fast3D tests that still drive the
 * interpreter with them. The game and the native renderer call the n64c_native_ ones (gfx/n64c_native_markers.h); this
 * header and the tests that include it go with Fast3D. */
#ifndef N64C_TEST_F3D_MARKER_CALLS_H
#define N64C_TEST_F3D_MARKER_CALLS_H
#include "ui/n64c_hud.h"
#ifdef __cplusplus
extern "C" {
#endif
void n64c_f3d_hud_begin(int anchor, const void *root, const void *cursor, int viewport_count);
void n64c_f3d_hud_end(const void *cursor);
void n64c_f3d_panel_begin(const void *root, const void *cursor, int viewport_count, float left, float right);
void n64c_f3d_panel_begin_player(const void *root, const void *cursor, int viewport_count, int player, float left, float right);
void n64c_f3d_panel_end(const void *root, const void *cursor, int viewport_count);
void n64c_f3d_border_begin(int side, const void *root, const void *cursor);
void n64c_f3d_border_end(const void *cursor);
void n64c_f3d_world_range(const void *root, const void *begin, const void *end, const void *camera, const void *projection);
void n64c_f3d_camera_cut(const void *camera);
void n64c_f3d_menu_section(const void *root, const void *cursor, int begin);
void n64c_f3d_menu_page(const void *page, const void *cursor);
void n64c_f3d_menu_item(const void *first, const void *last, const void *widget, unsigned part, unsigned pak_part);
void n64c_f3d_menu_cursor(int x, int y);
void n64c_f3d_menu_art(const void *first, const void *last, int image, int top, int bottom, int left, int right, int alpha);
void n64c_f3d_full_wide_range(const void *root, const void *begin, const void *end);
void n64c_f3d_menu_font_range(const void *root, const void *begin, const void *end);
void n64c_f3d_menu_frame_edge(int right_side, int native_x, int alpha);
#ifdef __cplusplus
}
#endif
#endif
