/* SPDX-License-Identifier: GPL-3.0-or-later */
/* C entry point registering the widescreen 2D item placement rules (native_ui_place.h) into native_present.c. */
#include "native_ui_place.h"

extern "C" bool n64c_native_ui_item_place(const N64cListPlace *place, bool fill, float target_width,
                                          float target_height, float rect[4], float uv[4]) {
    return N64c::Native::UiItemPlace(place, fill, target_width, target_height, rect, uv);
}
