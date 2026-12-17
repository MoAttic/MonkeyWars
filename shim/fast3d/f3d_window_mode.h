/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef F3D_WINDOW_MODE_H
#define F3D_WINDOW_MODE_H

#include <SDL3/SDL_video.h>
#include "ui/n64c_menu.h"

typedef struct {
    int x, y, w, h;
} N64cWindowRect;

static inline SDL_WindowFlags n64c_window_mode_flags(int mode)
{
    switch (mode) {
    case N64C_WIN_WINDOWED: return SDL_WINDOW_RESIZABLE;
    case N64C_WIN_BORDERLESS: return SDL_WINDOW_BORDERLESS;
    case N64C_WIN_FULLSCREEN: return SDL_WINDOW_FULLSCREEN;
    default: return 0;
    }
}

/* Fit a windowed client rectangle visibly inside a display's usable bounds, accounting for frame borders.
 * When leaving fullscreen or borderless, a saved windowed size that fits inside usable bounds is restored;
 * otherwise a full-display request steps down to 80% of usable client space (preserving aspect) so the title
 * bar and window borders stay on-screen rather than hanging off the top edge or looking fullscreen. */
static inline N64cWindowRect n64c_windowed_fit(int req_w, int req_h,
                                               int saved_w, int saved_h,
                                               int usable_x, int usable_y, int usable_w, int usable_h,
                                               int border_top, int border_left, int border_bottom, int border_right,
                                               int leaving_fullscreen)
{
    int w = req_w > 0 ? req_w : 1;
    int h = req_h > 0 ? req_h : 1;
    if (usable_w <= 0 || usable_h <= 0)
        return (N64cWindowRect){usable_x, usable_y, w, h};
    const int bt = border_top > 0 ? border_top : 0;
    const int bl = border_left > 0 ? border_left : 0;
    const int bb = border_bottom > 0 ? border_bottom : 0;
    const int br = border_right > 0 ? border_right : 0;
    const int max_w = usable_w > bl + br ? usable_w - bl - br : 1;
    const int max_h = usable_h > bt + bb ? usable_h - bt - bb : 1;

    if (leaving_fullscreen && (w >= max_w || h >= max_h)) {
        if (saved_w > 0 && saved_h > 0 && saved_w <= max_w && saved_h <= max_h) {
            w = saved_w;
            h = saved_h;
        } else {
            const int target_w = max_w * 4 / 5 > 0 ? max_w * 4 / 5 : max_w;
            const int target_h = max_h * 4 / 5 > 0 ? max_h * 4 / 5 : max_h;
            if ((long long)w * target_h >= (long long)h * target_w) {
                h = (int)(((long long)h * target_w + w / 2) / w);
                w = target_w;
            } else {
                w = (int)(((long long)w * target_h + h / 2) / h);
                h = target_h;
            }
            if (w < 1)
                w = 1;
            if (h < 1)
                h = 1;
        }
    }
    if (w > max_w)
        w = max_w;
    if (h > max_h)
        h = max_h;

    int x = usable_x + bl + (max_w - w) / 2;
    int y = usable_y + bt + (max_h - h) / 2;
    if (x < usable_x + bl)
        x = usable_x + bl;
    if (y < usable_y + bt)
        y = usable_y + bt;
    return (N64cWindowRect){x, y, w, h};
}
#endif
