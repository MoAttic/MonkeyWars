/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_BIND_CAPS_H
#define UI_BIND_CAPS_H

#include "ui/steel_caps.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The widgets that draw a steel cap in place of their text: the Game Bindings cells. The options page binds a cap to
 * a cell's widget, and the game's own text widget draw asks for it by the widget. A null cap unbinds the widget. */
void UI_BindCapSet(const void *widget, const SteelCap *cap);
void UI_BindCapClear(void); /* unbinds every cap and the focus */
int UI_BindCapGet(const void *widget, SteelCap *cap);

/* The one Game Bindings cell that holds the focus: the text widget draw puts the Player Stats gold corner brackets
 * around it, reaching extend menu units past its right edge (the [X] that cell gives its right end to). focused 0
 * releases the widget if it held the focus. Get answers whether widget holds the focus and stores the reach. */
void UI_BindFocusSet(const void *widget, int focused, int extend);
int UI_BindFocusGet(const void *widget, int *extend);

/* The pulse of the Player Stats cursor (menu resource 563) the brackets copy: 30 either side of 220 alpha, one turn
 * every 2 pi / 3.33 seconds, as Frontend_AnimateSlotSelectionMenu drives it. */
int UI_BindBracketAlpha(double seconds);

#ifdef __cplusplus
}
#endif

#endif
