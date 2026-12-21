/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_FILTER_H
#define UI_FILTER_H

#ifdef __cplusplus
extern "C" {
#endif

/* How the native 2D renderer samples the textures of the interface: the HUD, text, menu art and sprites. 3D world textures
 * have their own Texture Filter row and are not touched. */
typedef enum {
    UI_FILTER_SHARP = 0, /* nearest: every texel stays a hard square, as the cartridge's own rectangles draw */
    UI_FILTER_SMOOTH = 1 /* linear: texels blend, which hides stair steps when the picture is scaled up */
} UI_Filter;

/* The mode the cvar ui_smoothFilter holds. A value that is no mode is Smooth. Safe from any thread. */
void UI_FilterSet(int mode);
int UI_FilterGet(void);

/* True when a 2D texture draws with linear sampling in the mode now set. */
int UI_FilterLinear(void);

#ifdef __cplusplus
}
#endif
#endif
