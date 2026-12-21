/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The seam between the options screen core (ui_menu.c) and the native menu unit (ui_frontend.c). The core holds
 * the options model, the pointer queue and the pause-menu rows; ui_frontend.c holds the rest. This header is
 * internal to those two files. A hook that says "locked" runs with the menu lock held and must not take it again. */
#ifndef MENU_EDITION_H
#define MENU_EDITION_H

#include "ui_menu.h"
#include "ui_pointer.h"
#include <pthread.h>
#include <stddef.h>

/* ---- what the core shares with its edition ---- */
extern pthread_mutex_t menu_lock;
extern MwuiOptions UI_MenuCommitted; /* the options in force, defined by the edition (its starting values differ) */
extern unsigned menu_menus;        /* the N64C_MENU_* flags the game reported */
extern int menu_screen_index;      /* the game's screen the port last reported */
void UI_MenuInvalidatePointerLocked(void);
int UI_MenuHostBoundLocked(void);
PresentationCaps UI_MenuWindowCapsLocked(void);

/* ---- what the edition gives the core ---- */
/* The edition's own starting options, over the shared defaults. */
void UI_EditionDefaultOptions(MwuiOptions *o);
/* A host unbound. Locked. */
void UI_EditionUnboundLocked(void);
/* The menu is configured afresh, before the core clears its own state. Locked. */
void UI_EditionConfigureLocked(void);
/* An options request is posted. The edition may take bits out of what and into todo. Returns nonzero when nothing is
 * left to post. Locked. */
int UI_EditionAskDefersAll(unsigned *what, unsigned *todo);
/* The viewport of a pointer page, in pixels, as the edition presents it. Called with a window size above zero. */
MenuRect UI_EditionPointerView(enum PointerPage page, MenuRect rect, int width, int height,
                                       enum PointerRaster raster);
/* One step of an action the edition adds to the shared ones (zero for none). */
int UI_EditionPointerStepDelta(enum PointerAction action);
/* The pointer moved to another screen or root. Locked. */
void UI_EditionPointerRetargetedLocked(void);
/* Nonzero when a hover queued behind a click survives it. */
int UI_EditionKeepsHoverAfterClick(void);
/* Extra horizontal fraction outside [0, 1) accepted by UI_PointerInside (e.g. widened Controller Pak). */
float UI_EditionPointerXMargin(void);
/* The pause menu's rows for a desktop or phone window, in order. */
int UI_EditionRowAt(int mobile, int index);
int UI_EditionRowCount(int mobile);
/* The highest render scale choice a left or right press reaches. */
int UI_EditionScaleTop(void);
/* The label of the row the edition words itself (the quit row). The text stays valid until the next
 * call. Locked. */
const char *UI_EditionRowLabel(int row, int quit_armed);
/* Writes the footer lines of the screen into buf and returns their length, as snprintf does. Locked. */
size_t UI_EditionFooter(char *buf, size_t cap);

#endif
