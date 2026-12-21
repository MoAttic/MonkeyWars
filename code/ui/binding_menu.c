/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Game Bindings editor over the config binds.
 */
#include "binding_menu.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "input/in_actions.h"
#include "input/in_capture.h"
#include "input/in_keymap.h"
#include "input/in_life.h"
#include "motech/status.h"

enum { ERROR_BYTES = 160 };

typedef struct Pending {
    bool menu;
    int player;
    int target;
} Pending;

static Pending pending;
static char error_text[ERROR_BYTES];

static const char *const pad_labels[26] = {
    "SOUTH",   "EAST",     "WEST",     "NORTH",     "BACK",     "START",    "LS CLICK", "RS CLICK", "LB",
    "RB",      "DPAD UP",  "DPAD DOWN", "DPAD LEFT", "DPAD RIGHT", "GUIDE", "MISC",     "LS LEFT",  "LS RIGHT",
    "LS UP",   "LS DOWN",  "RS LEFT",  "RS RIGHT", "RS UP",     "RS DOWN",  "LT",       "RT"};

/**
 * Records the reason of a refused edit.
 * @param what What was tried.
 * @param status The status MoTech returned.
 * @return False, so a caller can return it.
 */
static bool refuse(const char *what, int status)
{
    snprintf(error_text, sizeof error_text, "%s: %s", what, motech_status_name(status));
    return false;
}

/**
 * Saves config.cfg after an edit.
 * @param what What was edited, for the reason of a refusal.
 * @return True when the file was saved.
 */
static bool save(const char *what)
{
    const int status = motech_config_save(IN_Config(), "config.cfg");
    if (status < 0)
        return refuse(what, status);
    error_text[0] = '\0';
    return true;
}

/**
 * Starts capturing the next key, mouse button or gamepad button for a game target.
 * @param player Zero based player. A gamepad button applies to the pad of every player.
 * @param target An IN_Target value.
 * @return True when the capture started, false for a bad target or while another capture runs.
 */
bool UI_BindingCapture(int player, int target)
{
    if (!IN_Config() || player < 0 || player >= IN_PLAYERS || !IN_TargetName(target))
        return false;
    if (!IN_CaptureBegin())
        return false;
    pending = (Pending){.menu = false, .player = player, .target = target};
    return true;
}

/**
 * Starts capturing the next key, mouse button or gamepad button for a menu target.
 * @param target An IN_MenuTarget value.
 * @return True when the capture started, false for a bad target or while another capture runs.
 */
bool UI_BindingCaptureMenu(int target)
{
    if (!IN_Config() || !IN_MenuTargetName(target))
        return false;
    if (!IN_CaptureBegin())
        return false;
    pending = (Pending){.menu = true, .player = IN_PLAYER_MENU, .target = target};
    return true;
}

/**
 * Polls the running capture and applies the key it caught.
 * @return 0 while waiting, 1 when the bind was applied and saved, -1 when the capture was cancelled or refused. A
 * refusal leaves its reason in UI_BindingError.
 */
int UI_BindingPoll(void)
{
    char key[IN_CAPTURE_NAME];
    const int result = IN_CapturePoll(key);
    if (result <= 0)
        return result;
    MoTechInputSource source;
    int status = motech_config_key_parse(key, &source);
    if (status == MOTECH_OK) {
        const int player = source.device == MOTECH_DEVICE_GAMEPAD ? IN_PLAYER_ANY : pending.player;
        status = pending.menu ? IN_KeymapAssignMenu(IN_Config(), key, pending.target)
                              : IN_KeymapAssign(IN_Config(), key, player, pending.target);
    }
    if (status < 0) {
        refuse("bind", status);
        return -1;
    }
    return save("save config.cfg") ? 1 : -1;
}

/**
 * Cancels a running capture.
 */
void UI_BindingCancel(void)
{
    IN_CaptureCancel();
}

/**
 * Drops one key bind and saves config.cfg.
 * @param key A MoTech key name.
 * @return True when the bind was dropped and saved.
 */
bool UI_BindingUnbind(const char *key)
{
    if (!IN_Config())
        return false;
    const int status = motech_config_unbind(IN_Config(), key);
    if (status < 0)
        return refuse("unbind", status);
    return save("save config.cfg");
}

/**
 * Restores the factory binds and saves config.cfg.
 * @return True when the factory binds were applied and saved.
 */
bool UI_BindingReset(void)
{
    if (!IN_Config())
        return false;
    motech_config_unbind_all(IN_Config());
    const int status = IN_KeymapFactory(IN_Config());
    if (status < 0)
        return refuse("factory binds", status);
    return save("save config.cfg");
}

/**
 * Lists the keys bound to a game target.
 * @param player Zero based player.
 * @param target An IN_Target value.
 * @param names Receives up to capacity key names.
 * @param capacity Size of names.
 * @return The number of keys written.
 */
size_t UI_BindingKeys(int player, int target, const char *names[], size_t capacity)
{
    return IN_Config() ? IN_KeymapKeysFor(IN_Config(), player, target, names, capacity) : 0;
}

/**
 * Lists the keys bound to a menu target.
 * @param target An IN_MenuTarget value.
 * @param names Receives up to capacity key names.
 * @param capacity Size of names.
 * @return The number of keys written.
 */
size_t UI_BindingMenuKeys(int target, const char *names[], size_t capacity)
{
    return IN_Config() ? IN_KeymapMenuKeysFor(IN_Config(), target, names, capacity) : 0;
}

/**
 * Formats a key name for display, upper case with the pad buttons named by their position.
 * @param key A MoTech key name.
 * @param out Receives the label.
 * @param capacity Size of out, UI_BINDING_LABEL is enough.
 */
void UI_BindingLabel(const char *key, char *out, size_t capacity)
{
    unsigned pad = 0;
    if (sscanf(key, "pad%u", &pad) == 1 && pad < sizeof pad_labels / sizeof pad_labels[0]) {
        snprintf(out, capacity, "%s", pad_labels[pad]);
        return;
    }
    if (!strncmp(key, "mouse", 5)) {
        snprintf(out, capacity, "MOUSE %s", key + 5);
        return;
    }
    size_t i = 0;
    for (; key[i] && i + 1 < capacity; ++i)
        out[i] = (char)toupper((unsigned char)key[i]);
    out[i] = '\0';
}

/**
 * Gives the reason of the last refused edit.
 * @return The text, empty after a success.
 */
const char *UI_BindingError(void)
{
    return error_text;
}
