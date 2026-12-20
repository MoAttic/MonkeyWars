/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_NATIVE_UI_FILTER_H
#define N64C_NATIVE_UI_FILTER_H

#ifdef __cplusplus
extern "C" {
#endif

/* How the native 2D renderer samples the textures of the interface: the HUD, text, menu art and sprites. 3D world textures
 * have their own Texture Filter row and are not touched. */
typedef enum {
    N64C_UI_FILTER_SHARP = 0, /* nearest: every texel stays a hard square, as the cartridge's own rectangles draw */
    N64C_UI_FILTER_SMOOTH = 1 /* linear: texels blend, which hides stair steps when the picture is scaled up */
} N64cUiFilter;

/* The mode the cvar ui_smoothFilter holds. A value that is no mode is Smooth. Safe from any thread. */
void n64c_ui_filter_set(int mode);
int n64c_ui_filter_get(void);

/* True when a 2D texture draws with linear sampling in the mode now set. */
int n64c_ui_filter_linear(void);

#ifdef __cplusplus
}
#endif
#endif
