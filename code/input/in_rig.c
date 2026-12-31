/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The input test rig: virtual gamepads and a key script driven by the input frame count.
 */
#include "in_rig.h"

#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_joystick.h>
#include <SDL3/SDL_scancode.h>
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../debug/dbg_switches.h"
#include "in_actions.h"
#include "in_keymap.h"
#include "in_log.h"
#include "in_runner.h"
#include "in_sdl.h"
#include "qcommon/com_format.h"

enum { VPAD_SCRIPT_MAX = 512, KEY_SCRIPT_MAX = 64, VSCRIPT_PLUG = -1, VSCRIPT_UNPLUG = -2 };
enum { LINE_BYTES = 96, WORDS_MAX = 5 };

typedef struct PadLine {
    long frame;
    int player;
    int button;
    int down;
    char kind[8];
} PadLine;

typedef struct KeyLine {
    long frame;
    int scancode;
    int down;
} KeyLine;

/** Takes the words of one script line, false to refuse the line. */
typedef bool (*ScriptLineFn)(char *const words[], int count);

static SDL_Joystick *vpads[IN_PLAYERS];
static PadLine pad_script[VPAD_SCRIPT_MAX];
static int pad_count;
static int pad_next;
static KeyLine key_script[KEY_SCRIPT_MAX];
static int key_count;
static int key_next;
static long rig_frame;

/**
 * Takes the rumble of a virtual pad, which has no motor, and names it on the log so a vibration test can read it.
 * @param userdata The player number of the pad.
 * @param low Low frequency motor speed.
 * @param high High frequency motor speed.
 * @return True.
 */
static bool SDLCALL vpad_rumble(void *userdata, Uint16 low, Uint16 high)
{
    IN_Log(MOTECH_LOG_INFO, "the virtual pad of player %d rumbles %u %u", (int)(intptr_t)userdata, (unsigned)low, (unsigned)high);
    return true;
}

/**
 * Plugs a virtual pad into a player slot.
 * @param slot Zero based player.
 * A plug line may name the make of the pad (in_runner.h). Any other word is a plain pad.
 * @param kind The word of a make, or nullptr for a plain pad.
 */
static void vpad_plug(int slot, const char *kind)
{
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    desc.name = "virtual pad";
    desc.userdata = (void *)(intptr_t)(slot + 1);
    desc.Rumble = vpad_rumble;
    const IN_VirtualMake *make = IN_RunnerMake(kind);
    if (make) {
        desc.name = make->name;
        desc.vendor_id = make->vendor;
        desc.product_id = make->product;
    }
    if (vpads[slot])
        return;
    const SDL_JoystickID id = SDL_AttachVirtualJoystick(&desc);
    if (!id) {
        IN_Log(MOTECH_LOG_ERROR, "cannot attach the virtual pad of player %d: %s", slot + 1, SDL_GetError());
        return;
    }
    vpads[slot] = SDL_OpenJoystick(id);
    if (!vpads[slot]) {
        IN_Log(MOTECH_LOG_ERROR, "cannot open the virtual pad of player %d: %s", slot + 1, SDL_GetError());
        (void)SDL_DetachVirtualJoystick(id);
    }
}

/**
 * Unplugs the virtual pad of a player slot.
 * @param slot Zero based player.
 */
static void vpad_unplug(int slot)
{
    if (!vpads[slot])
        return;
    const SDL_JoystickID id = SDL_GetJoystickID(vpads[slot]);
    SDL_CloseJoystick(vpads[slot]);
    (void)SDL_DetachVirtualJoystick(id);
    vpads[slot] = nullptr;
}

/**
 * Reads a whole decimal number.
 * @param word The text, all of which must be the number.
 * @param low Smallest value accepted.
 * @param high Largest value accepted.
 * @param out Receives the number.
 * @return True when the word is a number inside the limits.
 */
static bool parse_number(const char *word, long low, long high, long *out)
{
    char *end = nullptr;
    errno = 0;
    const long value = strtol(word, &end, 10);
    const bool whole = end != word && *end == '\0';
    const bool inside = errno != ERANGE && value >= low && value <= high;
    if (!whole || !inside)
        return false;
    *out = value;
    return true;
}

/**
 * Takes the button words of a pad script line: "BUTTON down|up".
 * @param words Words of the line.
 * @param count Number of words.
 * @param entry Receives the button and its direction.
 * @return True for a known button and direction.
 */
static bool button_words(char *const words[], int count, PadLine *entry)
{
    const SDL_GamepadButton button = SDL_GetGamepadButtonFromString(words[2]);
    if (button == SDL_GAMEPAD_BUTTON_INVALID || count != 4)
        return false;
    const bool down = strcmp(words[3], "down") == 0;
    if (!down && strcmp(words[3], "up") != 0)
        return false;
    entry->button = (int)button;
    entry->down = down;
    return true;
}

/**
 * Takes a pad script line: "FRAME PLAYER BUTTON down|up", "FRAME PLAYER plug [KIND]" or "FRAME PLAYER unplug".
 * @param words Words of the line.
 * @param count Number of words.
 * @return True when the line was stored.
 */
static bool add_pad_line(char *const words[], int count)
{
    long frame = 0;
    long player = 0;
    const bool sized = count >= 3 && count <= 4;
    if (pad_count >= VPAD_SCRIPT_MAX || !sized)
        return false;
    if (!parse_number(words[0], 0, LONG_MAX, &frame) || !parse_number(words[1], 1, IN_PLAYERS, &player))
        return false;
    PadLine entry = {.frame = frame, .player = (int)player - 1};
    if (strcmp(words[2], "plug") == 0) {
        entry.button = VSCRIPT_PLUG;
        Com_Text(entry.kind, sizeof entry.kind, "%s", count == 4 ? words[3] : "");
    } else if (strcmp(words[2], "unplug") == 0) {
        if (count != 3)
            return false;
        entry.button = VSCRIPT_UNPLUG;
    } else if (!button_words(words, count, &entry)) {
        return false;
    }
    /* The tick reads in order, so a line goes behind every waiting line of its frame or an earlier one. */
    int at = pad_count++;
    for (; at > pad_next && pad_script[at - 1].frame > frame; --at)
        pad_script[at] = pad_script[at - 1];
    pad_script[at] = entry;
    return true;
}

/**
 * Takes a key script line: "FRAME SCANCODE 1|0".
 * @param words Words of the line.
 * @param count Number of words.
 * @return True when the line was stored.
 */
static bool add_key_line(char *const words[], int count)
{
    long frame = 0;
    long scancode = 0;
    long down = 0;
    if (key_count >= KEY_SCRIPT_MAX || count != 3)
        return false;
    if (!parse_number(words[0], 0, LONG_MAX, &frame) || !parse_number(words[1], 1, SDL_SCANCODE_COUNT - 1, &scancode) ||
        !parse_number(words[2], 0, 1, &down))
        return false;
    int at = key_count++;
    for (; at > key_next && key_script[at - 1].frame > frame; --at)
        key_script[at] = key_script[at - 1];
    key_script[at] = (KeyLine){frame, (int)scancode, (int)down};
    return true;
}

/**
 * Cuts a line into words at its blanks.
 * @param line The line, changed in place.
 * @param words Receives up to WORDS_MAX words.
 * @return The number of words, WORDS_MAX when there are that many or more.
 */
static int split(char *line, char *words[WORDS_MAX])
{
    int count = 0;
    bool inside = false;
    for (char *at = line; *at != '\0' && count < WORDS_MAX; ++at) {
        if (strchr(" \t\r\v\f", *at)) {
            *at = '\0';
            inside = false;
        } else if (!inside) {
            words[count++] = at;
            inside = true;
        }
    }
    return count;
}

/**
 * Reads the next line of a script without its newline.
 * @param f The script.
 * @param line Receives the start of the line.
 * @param whole Receives false for a line that does not fit or holds a NUL byte.
 * @return False at the end of the file.
 */
static bool read_line(FILE *f, char line[LINE_BYTES], bool *whole)
{
    if (feof(f) || ferror(f))
        return false;
    int c = fgetc(f);
    if (c == EOF)
        return false;
    size_t length = 0;
    *whole = true;
    while (c != '\n') {
        if (c != '\0' && length + 1 < LINE_BYTES)
            line[length++] = (char)c;
        else
            *whole = false;
        c = fgetc(f);
        if (c == EOF)
            break;
    }
    line[length] = '\0';
    return true;
}

/**
 * Reads a script file line by line. Blank lines and lines starting with # are skipped. Every other line the taker refuses,
 * and every such line too long to read whole, is named on the log.
 * @param path File to read.
 * @param what Name of the script for the log.
 * @param take Takes the words of a line.
 * @return MOTECH_OK, MOTECH_ERR_IO for a file that cannot be read, or MOTECH_ERR_INVALID when a line was refused.
 */
static int load_script(const char *path, const char *what, ScriptLineFn take)
{
    FILE *f = fopen(path, "r");
    if (!f) {
        IN_Log(MOTECH_LOG_ERROR, "cannot read the %s script %s", what, path);
        return MOTECH_ERR_IO;
    }
    int status = MOTECH_OK;
    char line[LINE_BYTES];
    bool whole = true;
    for (unsigned long number = 1; read_line(f, line, &whole); ++number) {
        char *words[WORDS_MAX] = {0};
        const int count = split(line, words);
        /* A comment of any length says nothing. */
        const bool comment = count > 0 && words[0][0] == '#';
        const bool blank = whole && count == 0;
        if (comment || blank)
            continue;
        if (!whole || !take(words, count)) {
            IN_Log(MOTECH_LOG_ERROR, "%s script line %lu refused", what, number);
            status = MOTECH_ERR_INVALID;
        }
    }
    if (ferror(f)) {
        IN_Log(MOTECH_LOG_ERROR, "reading the %s script %s failed", what, path);
        status = MOTECH_ERR_IO;
    }
    if (fclose(f) != 0)
        IN_Log(MOTECH_LOG_ERROR, "closing the %s script %s failed", what, path);
    return status;
}

int IN_RigLoad(const char *pad_path, const char *key_path)
{
    const int pads = pad_path ? load_script(pad_path, "pad", add_pad_line) : MOTECH_OK;
    const int keys = key_path ? load_script(key_path, "key", add_key_line) : MOTECH_OK;
    return pads != MOTECH_OK ? pads : keys;
}

/**
 * Attaches the virtual pads and loads the scripts named by the environment. Run once as the plugin is built.
 */
void IN_RigStart(void)
{
    const char *virt = dbg_env(IN_DebugVirtualPads);
    long count = 0;
    if (virt && !parse_number(virt, 0, INT_MAX, &count))
        IN_Log(MOTECH_LOG_ERROR, "the virtual pad count %s is not a number of pads", virt);
    for (int i = 0; i < count && i < IN_PLAYERS; ++i)
        vpad_plug(i, nullptr);
    /* Each refusal is named on the log as it is read. The lines that were taken still run. */
    (void)IN_RigLoad(dbg_env(IN_DebugVpadScript), dbg_env(IN_DebugKeyScript));
}

/**
 * Detaches the virtual pads and drops the scripts.
 */
void IN_RigStop(void)
{
    for (int i = 0; i < IN_PLAYERS; ++i)
        vpad_unplug(i);
    pad_count = pad_next = key_count = key_next = 0;
    rig_frame = 0;
}

/**
 * Applies the script lines due at the next input frame. Run once per polled frame.
 */
void IN_RigTick(void)
{
    ++rig_frame;
    while (pad_next < pad_count && pad_script[pad_next].frame <= rig_frame) {
        const PadLine *entry = &pad_script[pad_next++];
        if (entry->button == VSCRIPT_PLUG)
            vpad_plug(entry->player, entry->kind);
        else if (entry->button == VSCRIPT_UNPLUG)
            vpad_unplug(entry->player);
        else if (vpads[entry->player] &&
                 !SDL_SetJoystickVirtualButton(vpads[entry->player], entry->button, entry->down != 0))
            IN_Log(MOTECH_LOG_ERROR, "the virtual pad of player %d refuses a button: %s", entry->player + 1, SDL_GetError());
    }
    while (key_next < key_count && key_script[key_next].frame <= rig_frame) {
        const KeyLine *entry = &key_script[key_next++];
        const uint32_t code = IN_KeymapKeyCode(entry->scancode);
        if (!code) {
            IN_Log(MOTECH_LOG_ERROR, "key script scancode %d has no key name", entry->scancode);
            continue;
        }
        const MoTechInputEvent event = {.type = MOTECH_INPUT_BUTTON, .device = MOTECH_DEVICE_KEYBOARD, .code = code, .value = entry->down ? 1.0f : 0.0f};
        if (IN_SdlPush(&event) != MOTECH_OK)
            IN_Log(MOTECH_LOG_ERROR, "key script scancode %d is lost, the event ring is full", entry->scancode);
    }
}
