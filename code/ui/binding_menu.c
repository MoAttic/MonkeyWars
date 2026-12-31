/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Key Bindings editor over the config binds.
 */
#include "binding_menu.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "input/in_actions.h"
#include "input/in_capture.h"
#include "input/in_keymap.h"
#include "input/in_life.h"
#include "input/in_seat.h"
#include "input/in_tune.h"
#include "motech/cvar.h"
#include "motech/engine.h"
#include "motech/status.h"
#include "steel_caps.h"
#include "sys/sys_engine.h"
#include "qcommon/com_format.h"

enum { ERROR_BYTES = 160 };

typedef struct Pending {
    bool menu;
    int player;
    int target;
    char command[IN_KEYMAP_COMMAND_MAX]; /* the console command to bind, empty for a target */
    char replaced[IN_CAPTURE_NAME]; /* the key the caught one takes the place of, empty for none */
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
    Com_Text(error_text, sizeof error_text, "%s: %s", what, motech_status_name(status)); /* a long reason is cut */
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
 * @param replaced The key name the caught key takes the place of, or nullptr to add a key.
 * @return True when the capture started, false for a bad target or while another capture runs.
 */
bool UI_BindingCapture(int player, int target, const char *replaced)
{
    const bool seated = player >= 0 && player < IN_PLAYERS;
    if (!IN_Config() || !seated || !IN_TargetName(target))
        return false;
    if (!IN_CaptureBegin())
        return false;
    pending = (Pending){.menu = false, .player = player, .target = target};
    Com_Text(pending.replaced, sizeof pending.replaced, "%s", replaced ? replaced : "");
    return true;
}

/**
 * Starts capturing the next key, mouse button or gamepad button for a menu target.
 * @param target An IN_MenuTarget value.
 * @param replaced The key name the caught key takes the place of, or nullptr to add a key.
 * @return True when the capture started, false for a bad target or while another capture runs.
 */
bool UI_BindingCaptureMenu(int target, const char *replaced)
{
    if (!IN_Config() || !IN_MenuTargetName(target))
        return false;
    if (!IN_CaptureBegin())
        return false;
    pending = (Pending){.menu = true, .player = IN_PLAYER_MENU, .target = target};
    Com_Text(pending.replaced, sizeof pending.replaced, "%s", replaced ? replaced : "");
    return true;
}

/**
 * Starts capturing the next key, mouse button or gamepad button for a console command.
 * @param command The command text.
 * @param replaced The key name the caught key takes the place of, or nullptr to add a key.
 * @return True when the capture started, false while another capture runs or for a command the console does not have.
 */
bool UI_BindingCaptureCommand(const char *command, const char *replaced)
{
    MoTechEngine *engine = Sys_Engine();
    if (!IN_Config() || !engine)
        return false;
    const int status = IN_KeymapCommandCheck(motech_engine_console(engine), motech_engine_cvars(engine), command);
    if (status < 0)
        return refuse(command ? command : "command", status);
    Pending asked = {0};
    if (snprintf(asked.command, sizeof asked.command, "%s", command) >= (int)sizeof asked.command ||
        snprintf(asked.replaced, sizeof asked.replaced, "%s", replaced ? replaced : "") >= (int)sizeof asked.replaced)
        return refuse(command, MOTECH_ERR_FULL);
    if (!IN_CaptureBegin())
        return false;
    pending = asked;
    return true;
}

/**
 * Drops the key the caught one takes the place of. A pad button never takes the place of a key, nor a key of a pad button,
 * so a press on the other device adds a bind.
 * @param key The key just bound.
 * @return MOTECH_OK, or the refusal of the config.
 */
static int drop_replaced(const char *key)
{
    const char *old = pending.replaced;
    if (!old[0] || !strcmp(old, key) || !strncmp(old, "pad", 3) != !strncmp(key, "pad", 3))
        return MOTECH_OK;
    return pending.command[0] ? IN_KeymapReleaseCommand(IN_Config(), old, pending.command)
                              : IN_KeymapRelease(IN_Config(), old, pending.player, pending.target);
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
        if (pending.command[0])
            status = IN_KeymapAssignCommand(IN_Config(), key, pending.command);
        else
            status = pending.menu ? IN_KeymapAssignMenu(IN_Config(), key, pending.target)
                                  : IN_KeymapAssign(IN_Config(), key, player, pending.target);
    }
    if (status >= 0)
        status = drop_replaced(key);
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
 * Restores the factory binds, the default tuning of every input row and the usual confirm button of every player, and saves
 * config.cfg.
 * @return True when everything was applied and saved.
 */
bool UI_ControlsReset(void)
{
    MoTechEngine *engine = Sys_Engine();
    if (!engine) {
        Com_Text(error_text, sizeof error_text, "controls: no engine is up");
        return false;
    }
    MoTechCvarRegistry *cvars = motech_engine_cvars(engine);
    for (int row = 0; row < IN_TUNE_COUNT; ++row)
        for (int seat = 0; seat < (IN_TuneIsSeatRow(row) ? IN_PLAYERS : 1); ++seat) {
            const char *name = IN_TuneName(seat, row);
            const MoTechCvar *cvar = name ? motech_cvar_find(cvars, name) : nullptr;
            const int status = cvar ? motech_cvar_set(cvars, name, cvar->reset) : MOTECH_ERR_NOT_FOUND;
            if (status < 0)
                return refuse(name ? name : "tune", status);
        }
    for (int seat = 0; seat < IN_PLAYERS; ++seat) {
        const int status = IN_SeatLayoutSet(seat, MOTECH_SEAT_SOUTH_CONFIRM);
        if (status < 0)
            return refuse("confirm button", status);
    }
    return UI_BindingReset();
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
 * Lists the keys that run a console command.
 * @param command The command text.
 * @param names Receives up to capacity key names.
 * @param capacity Size of names.
 * @return The number of keys written.
 */
size_t UI_BindingCommandKeys(const char *command, const char *names[], size_t capacity)
{
    return IN_Config() ? IN_KeymapCommandKeysFor(IN_Config(), command, names, capacity) : 0;
}

/**
 * Formats a key name for display, upper case with the pad buttons named by their position.
 * @param key A MoTech key name.
 * @param out Receives the label.
 * @param capacity Size of out, UI_BINDING_LABEL is enough.
 */
void UI_BindingLabel(const char *key, char *out, size_t capacity)
{
    if (capacity == 0)
        return;
    if (!strncmp(key, "pad", 3) && isdigit((unsigned char)key[3])) {
        char *end = nullptr;
        const unsigned long pad = strtoul(key + 3, &end, 10);
        if (*end == '\0' && pad < sizeof pad_labels / sizeof pad_labels[0]) {
            Com_Text(out, capacity, "%s", pad_labels[pad]); /* a small out cuts the label */
            return;
        }
    }
    if (!strncmp(key, "mouse", 5)) {
        Com_Text(out, capacity, "MOUSE %s", key + 5);
        return;
    }
    size_t i = 0;
    for (; key[i] && i + 1 < capacity; ++i)
        out[i] = (char)toupper((unsigned char)key[i]);
    out[i] = '\0';
}

/**
 * Fills a MWUI_CAP node that shows the keycap of a bound key.
 * @param key A MoTech key name the node keeps.
 * @param node Receives the node.
 * @return True when the node was filled.
 */
bool UI_BindingCapNode(const char *key, MwuiNode *node)
{
    if (!key || !key[0] || !node)
        return false;
    *node = (MwuiNode){.kind = MWUI_CAP, .value_key = key, .min_h = (float)STEEL_CAP_H};
    return true;
}

/**
 * Reads one input tuning row for the Controls pages.
 * @param player Zero based player, which picks the seat table of a gamepad row.
 * @param row An IN_Tune value.
 * @return The value of the row, clamped to its range.
 */
int UI_BindingTuneGet(int player, int row)
{
    return IN_TuneGet(player, row);
}

/**
 * Writes one input tuning row through the engine cvars.
 * @param player Zero based player, which picks the seat table of a gamepad row.
 * @param row An IN_Tune value.
 * @param value The new value, which must lie inside the range of the row.
 * @return True when the cvar took the value, false for a bad row, a value out of range or a refused cvar. A refusal
 * leaves its reason in UI_BindingError.
 */
bool UI_BindingTuneSet(int player, int row, int value)
{
    int minimum = 0;
    int maximum = 0;
    if (!IN_TuneRange(row, &minimum, &maximum)) {
        Com_Text(error_text, sizeof error_text, "tune: row %d does not exist", row);
        return false;
    }
    const char *name = IN_TuneName(player, row);
    if (!name) {
        Com_Text(error_text, sizeof error_text, "tune: player %d has no row %d", player, row);
        return false;
    }
    if (value < minimum || value > maximum) {
        Com_Text(error_text, sizeof error_text, "tune: %s takes %d to %d, not %d", name, minimum, maximum, value);
        return false;
    }
    MoTechEngine *engine = Sys_Engine();
    if (!engine) {
        Com_Text(error_text, sizeof error_text, "tune: no engine is up");
        return false;
    }
    char text[16];
    Com_Text(text, sizeof text, "%d", value); /* any int fits */
    const int status = motech_cvar_set(motech_engine_cvars(engine), name, text);
    if (status < 0)
        return refuse(name, status);
    error_text[0] = '\0';
    return true;
}

/**
 * Gives the reason of the last refused edit.
 * @return The text, empty after a success.
 */
const char *UI_BindingError(void)
{
    return error_text;
}
