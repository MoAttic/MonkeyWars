/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_NATIVE_BIND_CAPS_H
#define N64C_NATIVE_BIND_CAPS_H

#include "ui/n64c_steel_caps.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The widgets that draw a steel cap in place of their text: the Game Bindings cells. The options page binds a cap to
 * a cell's widget, and the game's own text widget draw asks for it by the widget. A null cap unbinds the widget. */
void n64c_native_ui_bind_cap_set(const void *widget, const N64cSteelCap *cap);
void n64c_native_ui_bind_cap_clear(void); /* unbinds every cap and the focus */
int n64c_native_ui_bind_cap_get(const void *widget, N64cSteelCap *cap);

/* The one Game Bindings cell that holds the focus: the text widget draw puts the Player Stats gold corner brackets
 * around it, reaching extend menu units past its right edge (the [X] that cell gives its right end to). focused 0
 * releases the widget if it held the focus. Get answers whether widget holds the focus and stores the reach. */
void n64c_native_ui_bind_focus_set(const void *widget, int focused, int extend);
int n64c_native_ui_bind_focus_get(const void *widget, int *extend);

/* The pulse of the Player Stats cursor (menu resource 563) the brackets copy: 30 either side of 220 alpha, one turn
 * every 2 pi / 3.33 seconds, as Frontend_AnimateSlotSelectionMenu drives it. */
int n64c_native_ui_bind_bracket_alpha(double seconds);

#ifdef __cplusplus
}
#endif

#endif
