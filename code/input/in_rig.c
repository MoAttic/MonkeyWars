/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The input test rig: virtual gamepads and a key script driven by the input frame count.
 */
#include "in_rig.h"

#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_joystick.h>
#include <SDL3/SDL_scancode.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../debug/dbg_switches.h"
#include "in_actions.h"
#include "in_keymap.h"
#include "in_log.h"
#include "in_sdl.h"

enum { VPAD_SCRIPT_MAX = 512, KEY_SCRIPT_MAX = 64, VSCRIPT_PLUG = -1, VSCRIPT_UNPLUG = -2 };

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

static SDL_Joystick *vpads[IN_PLAYERS];
static PadLine pad_script[VPAD_SCRIPT_MAX];
static int pad_count;
static int pad_next;
static KeyLine key_script[KEY_SCRIPT_MAX];
static int key_count;
static int key_next;
static long rig_frame;

/* A plug line may name the make of the pad: the pad then reports that make's name and USB ids, so SDL maps it to
 * the gamepad type and prompts of that family. Any other word is a plain pad. */
static const struct {
    const char *kind;
    const char *name;
    Uint16 vendor;
    Uint16 product;
} makes[] = {
    {"xbox", "Virtual Xbox 360 pad", 0x045e, 0x028e},
    {"ps5", "Virtual DualSense pad", 0x054c, 0x0ce6},
    {"switch", "Virtual Switch Pro Controller", 0x057e, 0x2009},
};

/**
 * Plugs a virtual pad into a player slot.
 * @param slot Zero based player.
 * @param kind Name of a make in the table, or nullptr for a plain pad.
 */
static void vpad_plug(int slot, const char *kind)
{
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    desc.name = "virtual pad";
    for (size_t i = 0; kind && i < sizeof makes / sizeof makes[0]; ++i) {
        if (strcmp(kind, makes[i].kind))
            continue;
        desc.name = makes[i].name;
        desc.vendor_id = makes[i].vendor;
        desc.product_id = makes[i].product;
    }
    if (vpads[slot])
        return;
    const SDL_JoystickID id = SDL_AttachVirtualJoystick(&desc);
    if (!id) {
        IN_Log(MOTECH_LOG_ERROR, "cannot attach the virtual pad of player %d: %s", slot + 1, SDL_GetError());
        return;
    }
    vpads[slot] = SDL_OpenJoystick(id);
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
    SDL_DetachVirtualJoystick(id);
    vpads[slot] = nullptr;
}

/**
 * Loads the pad script.
 * @param path File named by IN_VPAD_SCRIPT.
 */
static void load_pad_script(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) {
        IN_Log(MOTECH_LOG_ERROR, "cannot read the pad script %s", path);
        return;
    }
    char line[96];
    char name[32];
    char dir[8];
    long frame;
    int player;
    while (pad_count < VPAD_SCRIPT_MAX && fgets(line, sizeof line, f)) {
        dir[0] = 0;
        if (sscanf(line, "%ld %d %31s %7s", &frame, &player, name, dir) < 3)
            continue;
        const bool plug = !strcmp(name, "plug");
        const bool unplug = !strcmp(name, "unplug");
        const SDL_GamepadButton button = plug || unplug ? SDL_GAMEPAD_BUTTON_INVALID : SDL_GetGamepadButtonFromString(name);
        if ((button == SDL_GAMEPAD_BUTTON_INVALID && !plug && !unplug) || player < 1 || player > IN_PLAYERS) {
            IN_Log(MOTECH_LOG_ERROR, "pad script line refused: %s", name);
            continue;
        }
        PadLine *entry = &pad_script[pad_count++];
        entry->frame = frame;
        entry->player = player - 1;
        entry->button = plug ? VSCRIPT_PLUG : unplug ? VSCRIPT_UNPLUG : (int)button;
        snprintf(entry->kind, sizeof entry->kind, "%s", plug ? dir : "");
        entry->down = !strcmp(dir, "down");
    }
    fclose(f);
}

/**
 * Loads the key script.
 * @param path File named by IN_KEY_SCRIPT.
 */
static void load_key_script(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) {
        IN_Log(MOTECH_LOG_ERROR, "cannot read the key script %s", path);
        return;
    }
    char line[64];
    while (key_count < KEY_SCRIPT_MAX && fgets(line, sizeof line, f)) {
        long frame;
        int scancode;
        int down;
        if (sscanf(line, "%ld %d %d", &frame, &scancode, &down) != 3 || scancode <= 0 || scancode >= SDL_SCANCODE_COUNT) {
            IN_Log(MOTECH_LOG_ERROR, "key script line refused: %s", line);
            continue;
        }
        key_script[key_count++] = (KeyLine){frame, scancode, down != 0};
    }
    fclose(f);
}

/**
 * Attaches the virtual pads and loads the scripts named by the environment. Run once as the plugin is built.
 */
void IN_RigStart(void)
{
    const char *virt = dbg_env(IN_DebugVirtualPads);
    const char *pads = dbg_env(IN_DebugVpadScript);
    const char *keys = dbg_env(IN_DebugKeyScript);
    if (virt && atoi(virt) > 0)
        for (int i = 0; i < atoi(virt) && i < IN_PLAYERS; ++i)
            vpad_plug(i, nullptr);
    if (pads && *pads)
        load_pad_script(pads);
    if (keys && *keys)
        load_key_script(keys);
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
        else if (vpads[entry->player])
            SDL_SetJoystickVirtualButton(vpads[entry->player], entry->button, entry->down != 0);
    }
    while (key_next < key_count && key_script[key_next].frame <= rig_frame) {
        const KeyLine *entry = &key_script[key_next++];
        const uint32_t code = IN_KeymapKeyCode(entry->scancode);
        if (!code) {
            IN_Log(MOTECH_LOG_ERROR, "key script scancode %d has no key name", entry->scancode);
            continue;
        }
        const MoTechInputEvent event = {.type = MOTECH_INPUT_BUTTON, .device = MOTECH_DEVICE_KEYBOARD, .code = code, .value = entry->down ? 1.0f : 0.0f};
        (void)IN_SdlPush(&event);
    }
}
