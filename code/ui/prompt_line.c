/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "prompt_line.h"

#include <stdio.h>
#include <stdlib.h>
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

int prompt_confirm_cap(char *out, size_t capacity)
{
    char line[PROMPT_LINE_BYTES];
    const int status = prompt_confirm_input(line, sizeof line);
    if (!out || capacity == 0)
        return MOTECH_ERR_INVALID;
    out[0] = '\0';
    if (status != MOTECH_OK)
        return status;
    /* The line is the keycap between its two marks and then the noun. */
    const char *end = strrchr(line, MWUI_CAP_MARK[0]);
    return whole_line(out, capacity, snprintf(out, capacity, "%.*s", (int)(end - line) + 1, line));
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

/** The pad keys that are buttons. A higher pad key number is a trigger or a stick direction. The keys count the buttons in the
 * order of SDL without the guide button, which is the last of them. */
enum { PAD_KEY_GUIDE = 14, PAD_BUTTON_KEYS = 15, PAD_BUTTON_GUIDE = 5 };

/**
 * Finds the pad button the config binds to a menu action.
 * @param target an IN_MenuTarget value
 * @return the SDL button of the first pad key that is one, or -1 when no pad button is bound to it
 */
static int first_pad_button(int target)
{
    const char *keys[KEYS_READ];
    const size_t count = UI_BindingMenuKeys(target, keys, KEYS_READ);
    for (size_t i = 0; i < count; i++) {
        if (strncmp(keys[i], "pad", 3) != 0)
            continue;
        char *end = NULL;
        const long button = strtol(keys[i] + 3, &end, 10);
        const bool number = end != keys[i] + 3 && *end == '\0';
        if (number && button >= 0 && button < PAD_BUTTON_KEYS) {
            if (button == PAD_KEY_GUIDE)
                return PAD_BUTTON_GUIDE;
            return (int)button + (button >= PAD_BUTTON_GUIDE ? 1 : 0);
        }
    }
    return -1;
}

/**
 * Finds the cap of the input a menu action is bound to for the family Player 1 plays on.
 * @param target an IN_MenuTarget value
 * @param family the family of Player 1
 * @param cap receives the cap
 * @return true when the action is bound to an input that has a cap
 */
static bool bound_cap(int target, InputFamily family, SteelCap *cap)
{
    if (family != INPUT_FAMILY_KBM) {
        const int button = first_pad_button(target);
        return button >= 0 && steel_cap_for_pad_button(family, button, cap) >= 0;
    }
    const char *bound = first_keyboard_bind(target);
    return bound && steel_cap_for_key_name(bound, cap) >= 0;
}

/**
 * Writes words and the inline keycap of the input a menu action is bound to.
 * @param target an IN_MenuTarget value
 * @param family the family of Player 1
 * @param words the words before the cap, which may be empty
 * @param out the destination, not NULL
 * @param capacity its size, above 0
 * @return MOTECH_OK, also for an action with no bound input, whose line holds the words alone, or MOTECH_ERR_INVALID
 */
static int write_bound(int target, InputFamily family, const char *words, char *out, size_t capacity)
{
    SteelCap cap;
    if (!bound_cap(target, family, &cap))
        return whole_line(out, capacity, snprintf(out, capacity, "%s", words));
    char key[STEEL_CAP_KEY_MAX];
    if (steel_cap_key(&cap, key) != 0)
        return MOTECH_ERR_INVALID;
    return whole_line(out, capacity,
                      snprintf(out, capacity, "%s%s" MWUI_CAP_MARK "%s" MWUI_CAP_MARK, words, words[0] ? " " : "", key));
}

int prompt_strap(const char *words, char *out, size_t capacity)
{
    if (!words || !out || capacity == 0)
        return MOTECH_ERR_INVALID;
    out[0] = '\0';
    InputFamily family;
    const int status = input_menu_family(&family);
    return status == MOTECH_OK ? write_bound(IN_MENU_OPTIONS, family, words, out, capacity) : status;
}

int prompt_turn(int right, char *out, size_t capacity)
{
    if (!out || capacity == 0)
        return MOTECH_ERR_INVALID;
    out[0] = '\0';
    InputFamily family;
    const int status = input_menu_family(&family);
    if (status != MOTECH_OK)
        return status;
    if (family == INPUT_FAMILY_LEGACY)
        return whole_line(out, capacity, snprintf(out, capacity, "%s", right ? "< OR >" : "MOVE STICK"));
    const int target = right ? IN_MENU_RIGHT : IN_MENU_LEFT;
    SteelCap cap;
    if (!bound_cap(target, family, &cap))
        return whole_line(out, capacity, snprintf(out, capacity, "%s", right ? "OR RIGHT" : "PRESS LEFT"));
    return write_bound(target, family, right ? "OR" : "PRESS", out, capacity);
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
