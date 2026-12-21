/* SPDX-License-Identifier: GPL-3.0-or-later */
/* C entry point registering the widescreen 2D item placement rules (native_ui_place.h) into native_present.c. */
#include "native_ui_place.h"

extern "C" bool R_ItemPlace(const R_ListPlace *place, bool fill, float target_width,
                                          float target_height, float rect[4], float uv[4]) {
    return N64c::Native::UiItemPlace(place, fill, target_width, target_height, rect, uv);
}
