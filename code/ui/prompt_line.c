/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "prompt_line.h"

#include <stdio.h>
#include <string.h>

#include "binding_menu.h"
#include "button_icons.h"
#include "input/in_actions.h"
#include "input/in_seat.h"
#include "motech/status.h"

enum { KEYS_READ = 8, LABEL_BYTES = 32 };

static const char k_unbound[] = "NO KEY BOUND TO CONFIRM";

/**
 * Writes quoted label and noun into out.
 * @param out the destination
 * @param capacity its size
 * @param label the name of the input
 * @param noun KEY or BUTTON
 * @return MOTECH_OK, or MOTECH_ERR_INVALID when the words do not fit
 */
static int write_input(char *out, size_t capacity, const char *label, const char *noun)
{
    const int n = snprintf(out, capacity, "'%s' %s", label, noun);
    return n > 0 && (size_t)n < capacity ? MOTECH_OK : MOTECH_ERR_INVALID;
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
    if (family != INPUT_FAMILY_KBM) {
        const PromptGlyph glyph = button_icon_glyph_for_layout(family, IN_SeatLayout(0), PROMPT_CONFIRM);
        const char *label = button_icon_label(family, glyph);
        return label ? write_input(out, capacity, label, "BUTTON") : MOTECH_ERR_INVALID;
    }
    const char *keys[KEYS_READ];
    if (UI_BindingMenuKeys(IN_MENU_CONFIRM, keys, KEYS_READ) == 0) {
        status = snprintf(out, capacity, "%s", k_unbound) < (int)capacity ? MOTECH_ERR_NOT_FOUND : MOTECH_ERR_INVALID;
        return status;
    }
    char label[LABEL_BYTES];
    UI_BindingLabel(keys[0], label, sizeof label);
    return write_input(out, capacity, label, strncmp(keys[0], "mouse", 5) ? "KEY" : "BUTTON");
}

int prompt_press_confirm(char *out, size_t capacity)
{
    char input[PROMPT_LINE_BYTES];
    const int status = prompt_confirm_input(input, sizeof input);
    if (!out || capacity == 0)
        return MOTECH_ERR_INVALID;
    out[0] = '\0';
    if (status == MOTECH_ERR_NOT_FOUND)
        return snprintf(out, capacity, "%s", input) < (int)capacity ? status : MOTECH_ERR_INVALID;
    if (status != MOTECH_OK)
        return status;
    return snprintf(out, capacity, "PRESS THE %s", input) < (int)capacity ? MOTECH_OK : MOTECH_ERR_INVALID;
}
