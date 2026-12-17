/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The 1:1 edition of the options screen (n64c_menu_edition.h): the pause options as the oracle build shows them, with
 * its own pointer dispatch. Linked only when RAGE_NATIVE_SETTINGS is off; the native build links n64c_menu_native.c in
 * its place. */
#include "n64c_menu_edition.h"
#include "n64c_menu_pointer.h"
#include "gfx/n64c_world_scale.h"
#include <stdio.h>
#include <string.h>

N64cOptions n64c_menu_committed;

int n64c_menu_ed_touch_disabled(void)
{
    return 0;
}

void n64c_menu_ed_default_options(N64cOptions *o)
{
    (void)o;
}

void n64c_menu_ed_unbound_locked(void)
{
}

void n64c_menu_ed_configure_locked(void)
{
}

int n64c_menu_ed_ask_defers_all(unsigned *what, unsigned *todo)
{
    (void)what;
    (void)todo;
    return 0;
}

N64cMenuRect n64c_menu_ed_pointer_view(enum N64cPointerPage page, N64cMenuRect rect, int width, int height,
                                       enum N64cPointerRaster raster)
{
    (void)page;
    (void)width;
    (void)height;
    (void)raster;
    return rect;
}

int n64c_menu_ed_pointer_step_delta(enum N64cPointerAction action)
{
    (void)action;
    return 0;
}

void n64c_menu_ed_pointer_retargeted_locked(void)
{
}

int n64c_menu_ed_keeps_hover_after_click(void)
{
    return 0;
}

float n64c_menu_ed_pointer_x_margin(void)
{
    return 0.0f;
}

void n64c_menu_pointer_dispatch(enum N64cPointerAction action, int hit, int focused, int value_row,
                                N64cPointerFocus focus, N64cPointerRoute route, void *target)
{
    int event;
    if (action == N64C_POINTER_BACK) event = N64C_MENU_BACK;
    else {
        if (hit < 0) return;
        const int delta = n64c_menu_pointer_delta(action);
        const int wheel = action == N64C_POINTER_WHEEL_UP || action == N64C_POINTER_WHEEL_DOWN;
        if (hit != focused && (!delta || value_row || (wheel && focused < 0))) focus(hit);
        if (action == N64C_POINTER_CONFIRM) event = N64C_MENU_CONFIRM;
        else if (delta && (value_row || wheel))
            event = value_row ? (delta > 0 ? N64C_MENU_RIGHT : N64C_MENU_LEFT)
                              : (delta > 0 ? N64C_MENU_UP : N64C_MENU_DOWN);
        else return;
    }
    route(target, event, 1);
    route(target, event, 0);
}

void n64c_menu_context(unsigned flags, int screen)
{
    pthread_mutex_lock(&n64c_menu_lock);
    if (n64c_menu_menus != flags || n64c_menu_screen_index != screen) n64c_menu_invalidate_pointer_locked();
    n64c_menu_menus = flags;
    n64c_menu_screen_index = screen;
    pthread_mutex_unlock(&n64c_menu_lock);
}

int n64c_menu_ed_row_at(int mobile, int index)
{
    static const int desktop[] = {N64C_ROW_RESUME, N64C_ROW_WINDOW, N64C_ROW_RESOLUTION, N64C_ROW_SCALE, N64C_ROW_UNLOCK, N64C_ROW_CAP, N64C_ROW_VSYNC, N64C_ROW_QUIT};
    static const int phone[] = {N64C_ROW_RESUME, N64C_ROW_SCALE, N64C_ROW_UNLOCK, N64C_ROW_CAP, N64C_ROW_VSYNC, N64C_ROW_QUIT};
    return mobile ? phone[index] : desktop[index];
}

int n64c_menu_ed_row_count(int mobile)
{
    return mobile ? 6 : 8;
}

int n64c_menu_ed_scale_top(void)
{
    return N64C_WORLD_SCALE_NATIVE;
}

const char *n64c_menu_ed_row_label(int row, int quit_armed)
{
    (void)row;
    return quit_armed ? "PRESS A AGAIN TO QUIT" : "QUIT GAME";
}

size_t n64c_menu_ed_footer(char *buf, size_t cap)
{
    return (size_t)snprintf(buf, cap, "\nUP/DOWN SELECT  LEFT/RIGHT CHANGE\nA OK  B GO BACK");
}
