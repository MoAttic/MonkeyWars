/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "prompt_line.h"

#include <stdio.h>
#include <string.h>

#include "binding_menu.h"
#include "button_icons.h"
#include "input/in_actions.h"
#include "input/in_seat.h"
#include "motech/status.h"
#include "mwui_menu.h"
#include "steel_caps.h"

enum { KEYS_READ = 8 };

static const char k_unbound[] = "NO KEY BOUND TO CONFIRM";

/**
 * Judges a line snprintf wrote. A line that was cut is emptied: a caller never reads half a keycap.
 * @param out the line
 * @param capacity its size, above 0
 * @param written what snprintf returned
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a line that did not fit
 */
static int whole_line(char *out, size_t capacity, int written)
{
    if (written >= 0 && (size_t)written < capacity)
        return MOTECH_OK;
    out[0] = '\0';
    return MOTECH_ERR_INVALID;
}

/**
 * Writes the inline keycap and the noun into out.
 * @param out the destination
 * @param capacity its size
 * @param cap the steel cap of the input
 * @param noun KEY or BUTTON
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a cap with no key or words that do not fit
 */
static int write_input(char *out, size_t capacity, const SteelCap *cap, const char *noun)
{
    char key[STEEL_CAP_KEY_MAX];
    if (steel_cap_key(cap, key) != 0)
        return MOTECH_ERR_INVALID;
    return whole_line(out, capacity, snprintf(out, capacity, MWUI_CAP_MARK "%s" MWUI_CAP_MARK " %s", key, noun));
}

/**
 * Finds the key of the keyboard or the mouse bound to a menu action. A pad input bound to it is no key: the keyboard
 * family never shows one.
 * @param target an IN_MenuTarget value
 * @return the first such key name, or NULL when the keyboard and the mouse bind nothing to it
 */
static const char *first_keyboard_bind(int target)
{
    const char *keys[KEYS_READ];
    const size_t count = UI_BindingMenuKeys(target, keys, KEYS_READ);
    for (size_t i = 0; i < count; i++)
        if (strncmp(keys[i], "pad", 3) != 0)
            return keys[i];
    return NULL;
}

int prompt_confirm_input(char *out, size_t capacity)
{
    if (!out || capacity == 0)
        return MOTECH_ERR_INVALID;
    out[0] = '\0';
    InputFamily family;
    int status = input_menu_family(&family);
    if (status != MOTECH_OK)
        return status;
    SteelCap cap;
    if (family != INPUT_FAMILY_KBM) {
        steel_cap_for_prompt(family, button_icon_glyph_for_layout(family, IN_SeatLayout(0), PROMPT_CONFIRM), &cap);
        return write_input(out, capacity, &cap, "BUTTON");
    }
    const char *key = first_keyboard_bind(IN_MENU_CONFIRM);
    if (!key) {
        status = whole_line(out, capacity, snprintf(out, capacity, "%s", k_unbound));
        return status == MOTECH_OK ? MOTECH_ERR_NOT_FOUND : status;
    }
    if (steel_cap_for_key_name(key, &cap) < 0)
        return MOTECH_ERR_INVALID;
    return write_input(out, capacity, &cap, strncmp(key, "mouse", 5) ? "KEY" : "BUTTON");
}

/** The pad button the factory binds hold the options action on, the upper face button. */
enum { OPTIONS_PAD_BUTTON = 3 };

int prompt_strap(const char *words, char *out, size_t capacity)
{
    if (!words || !out || capacity == 0)
        return MOTECH_ERR_INVALID;
    out[0] = '\0';
    InputFamily family;
    const int status = input_menu_family(&family);
    if (status != MOTECH_OK)
        return status;
    SteelCap cap;
    int found = -1;
    if (family != INPUT_FAMILY_KBM) {
        found = steel_cap_for_pad_button(family, OPTIONS_PAD_BUTTON, &cap);
    } else {
        const char *bound = first_keyboard_bind(IN_MENU_OPTIONS);
        if (bound)
            found = steel_cap_for_key_name(bound, &cap);
    }
    char key[STEEL_CAP_KEY_MAX];
    if (found < 0)
        return whole_line(out, capacity, snprintf(out, capacity, "%s", words));
    if (steel_cap_key(&cap, key) != 0)
        return MOTECH_ERR_INVALID;
    return whole_line(out, capacity, snprintf(out, capacity, "%s " MWUI_CAP_MARK "%s" MWUI_CAP_MARK, words, key));
}

int prompt_press_confirm(char *out, size_t capacity)
{
    char input[PROMPT_LINE_BYTES];
    const int status = prompt_confirm_input(input, sizeof input);
    if (!out || capacity == 0)
        return MOTECH_ERR_INVALID;
    out[0] = '\0';
    if (status == MOTECH_ERR_NOT_FOUND) {
        const int fit = whole_line(out, capacity, snprintf(out, capacity, "%s", input));
        return fit == MOTECH_OK ? status : fit;
    }
    if (status != MOTECH_OK)
        return status;
    return whole_line(out, capacity, snprintf(out, capacity, "PRESS THE %s", input));
}
