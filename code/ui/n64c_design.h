/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The cartridge's own design numbers, named once. A menu page the cartridge lays out is 284 by 222 surface pixels, its
 * picture is 4:3 and its row ratio is read over 1080 screen rows. These are the guest's art, never a window shape: the
 * live window comes from the Container layout (n64c_container.h), and no other file writes these literals. */
#ifndef N64C_DESIGN_H
#define N64C_DESIGN_H

/* The surface the cartridge lays every menu page on. */
#define N64C_DESIGN_MENU_W 284
#define N64C_DESIGN_MENU_H 222
/* The picture aspect the cartridge's art is drawn for. */
#define N64C_DESIGN_ASPECT_W 4
#define N64C_DESIGN_ASPECT_H 3
#define N64C_DESIGN_ASPECT ((float)N64C_DESIGN_ASPECT_W / (float)N64C_DESIGN_ASPECT_H)
/* The screen rows the pak page's row measurements were taken over. */
#define N64C_DESIGN_REFERENCE_ROWS 1080
/* The window a fresh settings file opens. */
#define N64C_DESIGN_DEFAULT_WINDOW_W 640
#define N64C_DESIGN_DEFAULT_WINDOW_H 480
/* The cursor steps up one texel scale each this many screen lines, rounded to the nearest (2x at 720, 3x at 1080). */
#define N64C_DESIGN_CURSOR_LINES_PER_STEP 360

#endif
