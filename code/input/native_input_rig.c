/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The input rig of the debug flavour (native_input_rig.h). Linked only when RAGE_DEBUG_SWITCHES is on, in place of
 * native_input_rig_off.c. It also holds the input log (NATIVE_INPUT_LOG). */
#ifdef NATIVE_INPUT_SDL3
#include "../debug/native_debug_switches.h"
#include "native_input.h"
#include "native_input_rig.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { VPAD_MAX = NATIVE_PLAYERS, VPAD_SCRIPT_MAX = 512 };
static SDL_Joystick *vpads[VPAD_MAX];
static struct { long frame; int port, button, down; char kind[8]; } vscript[VPAD_SCRIPT_MAX];
/* A plug line may name the pad's make, "FRAME PORT plug xbox|ps5|switch": the pad then reports that make's name and USB ids,
 * so SDL maps the pad to that family's gamepad type and prompts. Any other word is a plain pad. */
static const struct { const char *kind, *name; Uint16 vendor, product; } vpad_makes[] = {
    {"xbox", "Virtual Xbox 360 pad", 0x045e, 0x028e},
    {"ps5", "Virtual DualSense pad", 0x054c, 0x0ce6},
    {"switch", "Virtual Switch Pro Controller", 0x057e, 0x2009},
};
static int vscript_count, vscript_next;
static long vframe;
enum { VSCRIPT_PLUG = -1, VSCRIPT_UNPLUG = -2 };
static void vpad_plug(int slot, const char *kind)
{
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    desc.name = "n64c virtual pad";
    for (size_t i = 0; kind && i < sizeof vpad_makes / sizeof *vpad_makes; ++i) {
        if (strcmp(kind, vpad_makes[i].kind)) continue;
        desc.name = vpad_makes[i].name;
        desc.vendor_id = vpad_makes[i].vendor;
        desc.product_id = vpad_makes[i].product;
    }
    if (vpads[slot]) return;
    SDL_JoystickID id = SDL_AttachVirtualJoystick(&desc);
    if (id) vpads[slot] = SDL_OpenJoystick(id);
}
static void vpad_unplug(int slot)
{
    if (!vpads[slot]) return;
    SDL_JoystickID id = SDL_GetJoystickID(vpads[slot]);
    SDL_CloseJoystick(vpads[slot]);
    SDL_DetachVirtualJoystick(id);
    vpads[slot] = NULL;
}
static void vpad_attach(int count)
{
    for (int i = 0; i < count && i < VPAD_MAX; ++i) vpad_plug(i, NULL);
}
static void vpad_load_script(const char *path)
{
    FILE *f = fopen(path, "r");
    char line[96], name[32], dir[8];
    long frame;
    int port;
    vscript_count = vscript_next = 0;
    vframe = 0;
    while (f && vscript_count < VPAD_SCRIPT_MAX && fgets(line, sizeof line, f)) {
        dir[0] = 0;
        if (sscanf(line, "%ld %d %31s %7s", &frame, &port, name, dir) < 3) continue;
        const int plug = !strcmp(name, "plug"), unplug = !strcmp(name, "unplug");
        SDL_GamepadButton b = plug || unplug ? SDL_GAMEPAD_BUTTON_INVALID : SDL_GetGamepadButtonFromString(name);
        if ((b == SDL_GAMEPAD_BUTTON_INVALID && !plug && !unplug) || port < 1 || port > VPAD_MAX) continue;
        vscript[vscript_count].frame = frame;
        vscript[vscript_count].port = port - 1;
        vscript[vscript_count].button = plug ? VSCRIPT_PLUG : unplug ? VSCRIPT_UNPLUG : (int)b;
        snprintf(vscript[vscript_count].kind, sizeof vscript[vscript_count].kind, "%s", plug ? dir : "");
        vscript[vscript_count++].down = !strcmp(dir, "down");
    }
    if (f) fclose(f);
}

void native_input_rig_start(void)
{
    const char *virt = n64c_debug_env(NativeDebugVirtualPads), *script = n64c_debug_env(NativeDebugVpadScript);
    if (virt && atoi(virt) > 0) vpad_attach(atoi(virt));
    if (script && *script) vpad_load_script(script);
}

void native_input_rig_stop(void)
{
    for (int i = 0; i < VPAD_MAX; ++i) vpad_unplug(i);
    vscript_count = vscript_next = 0;
}

void native_input_rig_tick(void)
{
    ++vframe;
    while (vscript_next < vscript_count && vscript[vscript_next].frame <= vframe) {
        const int port = vscript[vscript_next].port, button = vscript[vscript_next].button;
        if (button == VSCRIPT_PLUG) vpad_plug(port, vscript[vscript_next].kind);
        else if (button == VSCRIPT_UNPLUG) vpad_unplug(port);
        else if (vpads[port]) SDL_SetJoystickVirtualButton(vpads[port], button, vscript[vscript_next].down != 0);
        ++vscript_next;
    }
}

static struct { long poll; int code, down; } key_script[NATIVE_RIG_KEYS_MAX];
static int key_script_count, key_script_next, key_script_state;
static bool key_script_down[SDL_SCANCODE_COUNT];

int native_input_rig_keys(long poll, int has_focus, bool *held, int count, int *pressed, int cap)
{
    if (key_script_state == 0) {
        key_script_state = -1;
        const char *path = n64c_debug_env(NativeDebugKeyScript);
        FILE *f = path && *path ? fopen(path, "r") : NULL;
        char line[64];
        while (f && key_script_count < NATIVE_RIG_KEYS_MAX && fgets(line, sizeof line, f)) {
            long at;
            int code, down;
            if (sscanf(line, "%ld %d %d", &at, &code, &down) != 3 || code <= 0 || code >= SDL_SCANCODE_COUNT) continue;
            key_script[key_script_count].poll = at;
            key_script[key_script_count].code = code;
            key_script[key_script_count++].down = down != 0;
        }
        const int opened = f != NULL;
        if (f) fclose(f);
        if (path && *path) fprintf(stderr, "input: key script %s opened %d lines %d\n", path, opened, key_script_count);
        if (key_script_count) key_script_state = 1;
    }
    if (key_script_state < 0) return -1;
    int fresh = 0;
    while (key_script_next < key_script_count && key_script[key_script_next].poll <= poll) {
        const int code = key_script[key_script_next].code, down = key_script[key_script_next].down;
        key_script_down[code] = down != 0;
        if (down && fresh < cap) pressed[fresh++] = code;
        fprintf(stderr, "input: key script poll %ld key %d %s focus %d\n", poll, code, down ? "down" : "up", has_focus);
        ++key_script_next;
    }
    for (int key = 0; key < count && key < SDL_SCANCODE_COUNT; ++key) held[key] = key_script_down[key];
    return fresh;
}

/* The input log (NATIVE_INPUT_LOG): each line prints when the thing it reports changes, or at the event it names. */
static bool log_on(void)
{
    return n64c_debug_env(NativeDebugInputLog) != NULL;
}
void native_input_rig_log_ports(const int *present, SDL_Gamepad *const *pads, int count)
{
    if (!log_on()) return;
    static int last_mask = -1, last_pads = -1;
    int mask = 0, pad_mask = 0;
    for (int p = 0; p < count; ++p) {
        mask |= present[p] << p;
        pad_mask |= (pads[p] != NULL) << p;
    }
    if (mask != last_mask || pad_mask != last_pads)
        fprintf(stderr, "input: ports present 0x%x, gamepad on ports 0x%x\n", mask, pad_mask);
    last_mask = mask;
    last_pads = pad_mask;
}
void native_input_rig_log_pad_open(SDL_Gamepad *pad, const char *id, int port, int nintendo_confirm, unsigned aliased_triggers)
{
    if (!log_on()) return;
    char *mapping = SDL_GetGamepadMapping(pad);
    const char *name = SDL_GetGamepadName(pad);
    fprintf(stderr, "input: pad %s plays port %d opened name='%s' nintendo_confirm=%d aliased_triggers=0x%x mapping=%s\n",
            id, port, name ? name : "?", nintendo_confirm, aliased_triggers, mapping ? mapping : "(none)");
    SDL_free(mapping);
}
void native_input_rig_log_drain(int context, int focused)
{
    if (!log_on()) return;
    fprintf(stderr, "input: drain context %d focused %d mouse state 0x%x\n", context, focused,
            (unsigned)SDL_GetMouseState(NULL, NULL));
}
void native_input_rig_log_pad_button(unsigned which, int button, int context)
{
    if (!log_on()) return;
    fprintf(stderr, "input: pad button down id=%u button=%d context=%d\n", which, button, context);
}
void native_input_rig_log_wheel(int port, int key, int held, int mode)
{
    if (!log_on()) return;
    static int last_key = -1, last_held = -1;
    if (last_key != key || last_held != held)
        fprintf(stderr, "input: wheel port %d key %d held %d mode %d\n", port, key, held, mode);
    last_key = key;
    last_held = held;
}
void native_input_rig_log_keyboard(int port, int context, int focus, int scheme)
{
    if (!log_on()) return;
    static int last_port = -2, last_context = -1, last_focus = -1;
    if (port != last_port || context != last_context || focus != last_focus)
        fprintf(stderr, "input: keyboard and mouse port %d context %d focus %d scheme %d\n", port, context, focus, scheme);
    last_port = port;
    last_context = context;
    last_focus = focus;
}
#endif
