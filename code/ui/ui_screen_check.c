/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Contract validator for declarative UI_ScreenDef descriptors.
 */
#include "ui/ui_screen.h"

#include "qcommon/com_format.h"

/**
 * Writes a refusal reason into the caller's buffer when one was given.
 * @param why Optional output buffer.
 * @param capacity Capacity of why in bytes.
 * @param message Reason text to copy.
 */
static void ui_screen_why(char *why, size_t capacity, const char *message) {
    if (why && capacity > 0) {
        Com_Text(why, capacity, "%s", message);
    }
}

/**
 * Tells whether a type is one a screen may take in its consoles.
 * @param type The type.
 * @return True for a known type whose animations slide steel.
 */
static bool ui_screen_steel(const UI_ScreenType *type) {
    return UI_ScreenTypeCheck(type) == MOTECH_OK && type->in_anim->frame == MENU_FRAME_STEEL;
}

/**
 * Validates one declarative UI_ScreenDef before registration or screen open.
 * @param def Screen descriptor to validate.
 * @param why Optional error string output buffer.
 * @param capacity Capacity of why in bytes.
 * @return MOTECH_OK when valid or MOTECH_ERR_INVALID.
 */
int UI_ScreenCheck(const UI_ScreenDef *def, char *why, size_t capacity) {
    if (!def) {
        ui_screen_why(why, capacity, "screen definition is null");
        return MOTECH_ERR_INVALID;
    }
    if (def->owner < 0) {
        ui_screen_why(why, capacity, "screen owner must be non-negative");
        return MOTECH_ERR_INVALID;
    }
    if (!def->name || def->name[0] == '\0') {
        ui_screen_why(why, capacity, "screen name must be non-empty");
        return MOTECH_ERR_INVALID;
    }
    if (def->backdrop < UI_BACKDROP_BLACK || def->backdrop >= UI_BACKDROP_COUNT) {
        ui_screen_why(why, capacity, "screen backdrop out of range");
        return MOTECH_ERR_INVALID;
    }
    if (def->layer < UI_LAYER_HUD || def->layer >= UI_LAYER_COUNT) {
        ui_screen_why(why, capacity, "screen layer out of range");
        return MOTECH_ERR_INVALID;
    }
    if (!def->build) {
        ui_screen_why(why, capacity, "screen build callback is null");
        return MOTECH_ERR_INVALID;
    }
    if (!def->text) {
        ui_screen_why(why, capacity, "screen text callback is null");
        return MOTECH_ERR_INVALID;
    }
    if (UI_ScreenTypeCheck(def->type) != MOTECH_OK) {
        ui_screen_why(why, capacity, "screen type is missing or refused");
        return MOTECH_ERR_INVALID;
    }
    if (def->console_type && !ui_screen_steel(def->console_type)) {
        ui_screen_why(why, capacity, "console type is refused or moves no steel");
        return MOTECH_ERR_INVALID;
    }
    return MOTECH_OK;
}
