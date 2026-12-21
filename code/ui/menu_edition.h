/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The seam between the options screen core (menu.c) and the native menu unit (menu_native.c). The core holds
 * the options model, the pointer queue and the pause-menu rows; menu_native.c holds the rest. This header is
 * internal to those two files. A hook that says "locked" runs with the menu lock held and must not take it again. */
#ifndef MENU_EDITION_H
#define MENU_EDITION_H

#include "menu.h"
#include "menu_pointer.h"
#include <pthread.h>
#include <stddef.h>

/* ---- what the core shares with its edition ---- */
extern pthread_mutex_t menu_lock;
extern MwuiOptions menu_committed; /* the options in force, defined by the edition (its starting values differ) */
extern unsigned menu_menus;        /* the N64C_MENU_* flags the game reported */
extern int menu_screen_index;      /* the game's screen the port last reported */
void menu_invalidate_pointer_locked(void);
int menu_host_bound_locked(void);
PresentationCaps menu_window_caps_locked(void);

/* ---- what the edition gives the core ---- */
/* The edition's own starting options, over the shared defaults. */
void menu_ed_default_options(MwuiOptions *o);
/* A host unbound. Locked. */
void menu_ed_unbound_locked(void);
/* The menu is configured afresh, before the core clears its own state. Locked. */
void menu_ed_configure_locked(void);
/* An options request is posted. The edition may take bits out of what and into todo. Returns nonzero when nothing is
 * left to post. Locked. */
int menu_ed_ask_defers_all(unsigned *what, unsigned *todo);
/* The viewport of a pointer page, in pixels, as the edition presents it. Called with a window size above zero. */
MenuRect menu_ed_pointer_view(enum PointerPage page, MenuRect rect, int width, int height,
                                       enum PointerRaster raster);
/* One step of an action the edition adds to the shared ones (zero for none). */
int menu_ed_pointer_step_delta(enum PointerAction action);
/* The pointer moved to another screen or root. Locked. */
void menu_ed_pointer_retargeted_locked(void);
/* Nonzero when a hover queued behind a click survives it. */
int menu_ed_keeps_hover_after_click(void);
/* Extra horizontal fraction outside [0, 1) accepted by menu_pointer_inside (e.g. widened Controller Pak). */
float menu_ed_pointer_x_margin(void);
/* The pause menu's rows for a desktop or phone window, in order. */
int menu_ed_row_at(int mobile, int index);
int menu_ed_row_count(int mobile);
/* The highest render scale choice a left or right press reaches. */
int menu_ed_scale_top(void);
/* The label of the row the edition words itself (the quit row). The text stays valid until the next
 * call. Locked. */
const char *menu_ed_row_label(int row, int quit_armed);
/* Writes the footer lines of the screen into buf and returns their length, as snprintf does. Locked. */
size_t menu_ed_footer(char *buf, size_t cap);

#endif
