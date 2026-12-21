/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The cartridge's own design numbers, named once. A menu page the cartridge lays out is 284 by 222 surface pixels, its
 * picture is 4:3 and its row ratio is read over 1080 screen rows. These are the guest's art, never a window shape: the
 * live window comes from the Container layout (container.h), and no other file writes these literals. */
#ifndef DESIGN_H
#define DESIGN_H

/* The surface the cartridge lays every menu page on. */
#define DESIGN_MENU_W 284
#define DESIGN_MENU_H 222
/* The cartridge's extracted console rails (left/right wide: 100x217, right narrow bezel: 26x209). */
#define DESIGN_RAIL_W 100
#define DESIGN_RAIL_H 217
#define DESIGN_BEZEL_W 26
#define DESIGN_BEZEL_H 209
/* Where the console pages settle their art on the menu surface (the Trial Catalog, Player Stats and Pause Bay pages):
 * the left rail's top left, the right rail's left edge, the narrow bezel's top left, and the rows of the healed rock that
 * is the glass. A frame whose list carries the art reads it there instead; these hold before the art first draws. */
#define DESIGN_RAIL_X 2
#define DESIGN_RAIL_Y 2
#define DESIGN_RIGHT_RAIL_X 182
#define DESIGN_BEZEL_X 264
#define DESIGN_BEZEL_Y 5
#define DESIGN_ROCK_Y 18
#define DESIGN_ROCK_H 183
/* Bay cutouts as fractions of the 100x217 left/right rails (matching container.c). */
#define DESIGN_LEFT_BAY_X0 0.180f
#define DESIGN_LEFT_BAY_X1 0.830f
#define DESIGN_RIGHT_BAY_X0 0.160f
#define DESIGN_RIGHT_BAY_X1 0.810f
#define DESIGN_UPPER_BAY_Y0 0.060f
#define DESIGN_UPPER_BAY_Y1 0.419f
#define DESIGN_LOWER_BAY_Y0 0.581f
#define DESIGN_LOWER_BAY_Y1 0.935f
/* Portrait 010 metallic medallion bar right-socket center as fraction of bar width. */
#define DESIGN_BAR_SOCKET_X 0.90f
/* The cartridge's frontend menu preview camera parameters (CAMERA.c:1067-1135). */
#define DESIGN_MENU_CAMERA_FOV_DEG 45.0f
#define DESIGN_MENU_CAMERA_SLOPE_SCALE 1.2792794f
#define DESIGN_MENU_CAMERA_NEAR 16.0f
#define DESIGN_MENU_CAMERA_FAR 7168.0f
/* The picture aspect the cartridge's art is drawn for. */
#define DESIGN_ASPECT_W 4
#define DESIGN_ASPECT_H 3
#define DESIGN_ASPECT ((float)DESIGN_ASPECT_W / (float)DESIGN_ASPECT_H)
/* The screen rows the pak page's row measurements were taken over. */
#define DESIGN_REFERENCE_ROWS 1080
/* The window a fresh settings file opens. */
#define DESIGN_DEFAULT_WINDOW_W 640
#define DESIGN_DEFAULT_WINDOW_H 480
/* The cursor steps up one texel scale each this many screen lines, rounded to the nearest (2x at 720, 3x at 1080). */
#define DESIGN_CURSOR_LINES_PER_STEP 360

#endif
