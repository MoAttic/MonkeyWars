/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Screen 25, the Quickmatch notice, as a declarative screen of the game mod. It names a panel and its lines and nothing
 * about how they are drawn: the engine (shim/render/native_ui.h) solves and submits whatever tree a screen hands it. The
 * panel is the Main Menu's width, 156 design units. The text keys resolve to the cartridge's own strings through the
 * host's text lookup. */
#ifndef MWUI_SCREEN_NOTICE_H
#define MWUI_SCREEN_NOTICE_H

#include "mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The game's screen id of the notice. */
#define MWUI_NOTICE_SCREEN 25
/* The most lines the notice shows. */
#define MWUI_NOTICE_MAX_LINES 4
/* The Main Menu's panel width in design units. */
#define MWUI_NOTICE_PANEL_W 156

/* The notice tree for a number of lines, 1 to MWUI_NOTICE_MAX_LINES. The text keys are "notice.line0" and on. The tree
 * is constant: the returned node points into static storage. A count outside the range answers a tree of the nearest
 * count. */
MwuiNode mwui_screen_notice(int lines);

/* The rect the notice takes in a window at a scale: its measured size, centred. False when the tree cannot be measured. */
bool mwui_screen_notice_view(int lines, const MwuiTheme *theme, MwuiRect window, float scale, MwuiRect *view);

#ifdef __cplusplus
}
#endif

#endif
