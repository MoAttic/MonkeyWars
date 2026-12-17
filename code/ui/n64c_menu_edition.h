/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The seam between the options screen (n64c_menu.c) and the edition that plays it. The core holds what both editions do:
 * the options model, the pointer queue and the pause-menu rows. An edition unit holds the rest and is the only place the
 * two differ: n64c_menu_native.c is linked for the Enhanced edition, n64c_menu_oracle.c for the 1:1 edition, never both.
 * This header is internal to those three files. A hook that says "locked" runs with the menu lock held and must not take
 * it again. */
#ifndef N64C_MENU_EDITION_H
#define N64C_MENU_EDITION_H

#include "n64c_menu.h"
#include "n64c_menu_pointer.h"
#include <pthread.h>
#include <stddef.h>

/* ---- what the core shares with its edition ---- */
extern pthread_mutex_t n64c_menu_lock;
extern N64cOptions n64c_menu_committed; /* the options in force, defined by the edition (its starting values differ) */
extern unsigned n64c_menu_menus;        /* the N64C_MENU_* flags the game reported */
extern int n64c_menu_screen_index;      /* the game's screen the port last reported */
void n64c_menu_invalidate_pointer_locked(void);
int n64c_menu_host_bound_locked(void);
N64cPresentationCaps n64c_menu_window_caps_locked(void);

/* ---- what the edition gives the core ---- */
/* Extra screens that suppress gameplay touches on a mobile window. */
int n64c_menu_ed_touch_disabled(void);
/* The edition's own starting options, over the shared defaults. */
void n64c_menu_ed_default_options(N64cOptions *o);
/* A host unbound. Locked. */
void n64c_menu_ed_unbound_locked(void);
/* The menu is configured afresh, before the core clears its own state. Locked. */
void n64c_menu_ed_configure_locked(void);
/* An options request is posted. The edition may take bits out of what and into todo. Returns nonzero when nothing is
 * left to post. Locked. */
int n64c_menu_ed_ask_defers_all(unsigned *what, unsigned *todo);
/* The viewport of a pointer page, in pixels, as the edition presents it. Called with a window size above zero. */
N64cMenuRect n64c_menu_ed_pointer_view(enum N64cPointerPage page, N64cMenuRect rect, int width, int height,
                                       enum N64cPointerRaster raster);
/* One step of an action the edition adds to the shared ones (zero for none). */
int n64c_menu_ed_pointer_step_delta(enum N64cPointerAction action);
/* The pointer moved to another screen or root. Locked. */
void n64c_menu_ed_pointer_retargeted_locked(void);
/* Nonzero when a hover queued behind a click survives it. */
int n64c_menu_ed_keeps_hover_after_click(void);
/* Extra horizontal fraction outside [0, 1) accepted by n64c_menu_pointer_inside (e.g. widened Controller Pak). */
float n64c_menu_ed_pointer_x_margin(void);
/* The pause menu's rows for a desktop or phone window, in order. */
int n64c_menu_ed_row_at(int mobile, int index);
int n64c_menu_ed_row_count(int mobile);
/* The highest render scale choice a left or right press reaches. */
int n64c_menu_ed_scale_top(void);
/* The label of the row the edition words itself (the quit row). The text stays valid until the next
 * call. Locked. */
const char *n64c_menu_ed_row_label(int row, int quit_armed);
/* Writes the footer lines of the screen into buf and returns their length, as snprintf does. Locked. */
size_t n64c_menu_ed_footer(char *buf, size_t cap);

#endif
