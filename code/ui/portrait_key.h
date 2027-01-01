/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The picture key of a portrait number.
 */
#ifndef UI_PORTRAIT_KEY_H
#define UI_PORTRAIT_KEY_H

#include <stdio.h>

#include "assets/pack_arsenal.h"
#include "assets/pack_cast.h"
#include "qcommon/com_format.h"

/**
 * Writes the picture key of a portrait number.
 * @param portrait An archive record, or PACK_PORTRAIT_FIRST plus the number of a pack character.
 * @param out Receives "0035" for 35 and "icon/64" for 10064.
 */
static inline void UI_PortraitKey(int portrait, char out[16]) {
    if (portrait >= PACK_PORTRAIT_FIRST) {
        Com_Text(out, 16, "icon/%d", portrait - PACK_PORTRAIT_FIRST);
    } else {
        Com_Text(out, 16, "%04d", portrait);
    }
}

#endif
