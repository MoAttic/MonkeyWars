/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "fake_pads.h"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_joystick.h>
#include <SDL3/SDL_properties.h>
#include <SDL3/SDL_stdinc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* A run attaches and pulls pads many times, and an id is never given twice. A pulled pad frees its
 * slot once its gamepad handles are closed. */
enum { PADS = 16, PROPERTIES = 0x7fffffff };

/** One fake pad. SDL keeps both handle types opaque, so each handle points at the pad itself. */
typedef struct Pad {
    SDL_JoystickID id; /* 0 while the slot is free */
    Uint16 vendor;
    Uint16 product;
    char name[64];
    void *userdata;
    bool(SDLCALL *rumble)(void *userdata, Uint16 low, Uint16 high);
    bool buttons[SDL_GAMEPAD_BUTTON_COUNT];
    Sint16 axes[SDL_GAMEPAD_AXIS_COUNT];
    int opened; /* gamepad handles held */
} Pad;

static Pad pads[PADS];
static SDL_JoystickID next_id = 1;

/* The linker option --wrap sends each SDL call to the symbol in the quotes, so every fake takes
 * that symbol. */
SDL_InitFlags Real_WasInit(SDL_InitFlags flags) __asm__("__real_SDL_WasInit");
bool Real_GetBooleanProperty(SDL_PropertiesID props, const char *name,
                             bool fallback) __asm__("__real_SDL_GetBooleanProperty");
SDL_InitFlags Fake_WasInit(SDL_InitFlags flags) __asm__("__wrap_SDL_WasInit");
void Fake_UpdateJoysticks(void) __asm__("__wrap_SDL_UpdateJoysticks");
SDL_JoystickID *Fake_GetJoysticks(int *count) __asm__("__wrap_SDL_GetJoysticks");
SDL_JoystickID *Fake_GetGamepads(int *count) __asm__("__wrap_SDL_GetGamepads");
bool Fake_IsJoystickVirtual(SDL_JoystickID id) __asm__("__wrap_SDL_IsJoystickVirtual");
SDL_JoystickID
Fake_Attach(const SDL_VirtualJoystickDesc *desc) __asm__("__wrap_SDL_AttachVirtualJoystick");
bool Fake_Detach(SDL_JoystickID id) __asm__("__wrap_SDL_DetachVirtualJoystick");
SDL_Joystick *Fake_OpenJoystick(SDL_JoystickID id) __asm__("__wrap_SDL_OpenJoystick");
void Fake_CloseJoystick(SDL_Joystick *joystick) __asm__("__wrap_SDL_CloseJoystick");
SDL_JoystickID Fake_GetJoystickID(SDL_Joystick *joystick) __asm__("__wrap_SDL_GetJoystickID");
SDL_Joystick *Fake_GetJoystickFromID(SDL_JoystickID id) __asm__("__wrap_SDL_GetJoystickFromID");
bool Fake_SetButton(SDL_Joystick *joystick, int button,
                    bool down) __asm__("__wrap_SDL_SetJoystickVirtualButton");
bool Fake_SetAxis(SDL_Joystick *joystick, int axis,
                  Sint16 value) __asm__("__wrap_SDL_SetJoystickVirtualAxis");
SDL_Gamepad *Fake_OpenGamepad(SDL_JoystickID id) __asm__("__wrap_SDL_OpenGamepad");
void Fake_CloseGamepad(SDL_Gamepad *gamepad) __asm__("__wrap_SDL_CloseGamepad");
bool Fake_SetGamepadPlayerIndex(SDL_Gamepad *gamepad,
                                int player) __asm__("__wrap_SDL_SetGamepadPlayerIndex");
const char *Fake_GetGamepadName(SDL_Gamepad *gamepad) __asm__("__wrap_SDL_GetGamepadName");
SDL_GamepadType Fake_GetGamepadType(SDL_Gamepad *gamepad) __asm__("__wrap_SDL_GetGamepadType");
Uint16 Fake_GetGamepadVendor(SDL_Gamepad *gamepad) __asm__("__wrap_SDL_GetGamepadVendor");
Uint16 Fake_GetGamepadProduct(SDL_Gamepad *gamepad) __asm__("__wrap_SDL_GetGamepadProduct");
SDL_GamepadButtonLabel
Fake_GetGamepadButtonLabel(SDL_Gamepad *gamepad,
                           SDL_GamepadButton button) __asm__("__wrap_SDL_GetGamepadButtonLabel");
bool Fake_GamepadConnected(SDL_Gamepad *gamepad) __asm__("__wrap_SDL_GamepadConnected");
SDL_PropertiesID
Fake_GetGamepadProperties(SDL_Gamepad *gamepad) __asm__("__wrap_SDL_GetGamepadProperties");
bool Fake_GetBooleanProperty(SDL_PropertiesID props, const char *name,
                             bool fallback) __asm__("__wrap_SDL_GetBooleanProperty");
bool Fake_RumbleGamepad(SDL_Gamepad *gamepad, Uint16 low, Uint16 high,
                        Uint32 ms) __asm__("__wrap_SDL_RumbleGamepad");

void FakePads_Start(void) {
    if (!SDL_InitSubSystem(SDL_INIT_EVENTS)) {
        (void)fputs("fake pads: the event queue does not start\n", stderr);
        abort();
    }
}

/** @return The attached pad of an id, or NULL. */
static Pad *find(SDL_JoystickID id) {
    for (int i = 0; id != 0 && i < PADS; ++i)
        if (pads[i].id == id)
            return &pads[i];
    return NULL;
}

/** @return The pad a joystick or gamepad handle stands for, or NULL once it was pulled. */
static Pad *live(const void *handle) {
    const Pad *pad = handle;
    return pad != NULL && pad->id != 0 ? find(pad->id) : NULL;
}

static void report(SDL_Event *event) {
    if (!SDL_PushEvent(event)) {
        (void)fputs("fake pads: the event queue refuses an event\n", stderr);
        abort();
    }
}

static void report_device(Uint32 type, SDL_JoystickID id) {
    SDL_Event event = {0};
    event.gdevice.type = type;
    event.gdevice.which = id;
    report(&event);
}

SDL_InitFlags Fake_WasInit(SDL_InitFlags flags) {
    return Real_WasInit(flags) | (flags & (SDL_INIT_GAMEPAD | SDL_INIT_JOYSTICK));
}

/* A change is reported when it is made. */
void Fake_UpdateJoysticks(void) {}

/* The ids in the order the pads were attached, with a 0 after the last, which the caller frees with
 * SDL_free. */
SDL_JoystickID *Fake_GetJoysticks(int *count) {
    SDL_JoystickID *ids = SDL_calloc(PADS + 1, sizeof *ids);
    if (ids == NULL)
        return NULL;
    int listed = 0;
    for (SDL_JoystickID id = 1; id < next_id && listed < PADS; ++id)
        if (find(id) != NULL)
            ids[listed++] = id;
    if (count != NULL)
        *count = listed;
    return ids;
}

SDL_JoystickID *Fake_GetGamepads(int *count) {
    return Fake_GetJoysticks(count);
}

bool Fake_IsJoystickVirtual(SDL_JoystickID id) {
    return find(id) != NULL;
}

SDL_JoystickID Fake_Attach(const SDL_VirtualJoystickDesc *desc) {
    for (int i = 0; i < PADS; ++i) {
        if (pads[i].id != 0 || pads[i].opened > 0)
            continue;
        pads[i] = (Pad){.id = next_id++,
                        .vendor = desc->vendor_id,
                        .product = desc->product_id,
                        .userdata = desc->userdata,
                        .rumble = desc->Rumble};
        (void)SDL_strlcpy(pads[i].name, desc->name != NULL ? desc->name : "", sizeof pads[i].name);
        report_device(SDL_EVENT_GAMEPAD_ADDED, pads[i].id);
        return pads[i].id;
    }
    return 0;
}

bool Fake_Detach(SDL_JoystickID id) {
    Pad *pad = find(id);
    if (pad == NULL)
        return false;
    pad->id = 0;
    report_device(SDL_EVENT_GAMEPAD_REMOVED, id);
    return true;
}

SDL_Joystick *Fake_OpenJoystick(SDL_JoystickID id) {
    return (SDL_Joystick *)(void *)find(id);
}

void Fake_CloseJoystick(SDL_Joystick *joystick) {
    (void)joystick;
}

SDL_JoystickID Fake_GetJoystickID(SDL_Joystick *joystick) {
    const Pad *pad = live(joystick);
    return pad != NULL ? pad->id : 0;
}

SDL_Joystick *Fake_GetJoystickFromID(SDL_JoystickID id) {
    return Fake_OpenJoystick(id);
}

/* Button n of a virtual gamepad is gamepad button n. Only a change is reported. */
bool Fake_SetButton(SDL_Joystick *joystick, int button, bool down) {
    Pad *pad = live(joystick);
    if (pad == NULL || button < 0 || button >= SDL_GAMEPAD_BUTTON_COUNT)
        return false;
    if (pad->buttons[button] != down) {
        pad->buttons[button] = down;
        SDL_Event event = {0};
        event.gbutton.type = down ? SDL_EVENT_GAMEPAD_BUTTON_DOWN : SDL_EVENT_GAMEPAD_BUTTON_UP;
        event.gbutton.which = pad->id;
        event.gbutton.button = (Uint8)button;
        event.gbutton.down = down;
        report(&event);
    }
    return true;
}

bool Fake_SetAxis(SDL_Joystick *joystick, int axis, Sint16 value) {
    Pad *pad = live(joystick);
    if (pad == NULL || axis < 0 || axis >= SDL_GAMEPAD_AXIS_COUNT)
        return false;
    if (pad->axes[axis] != value) {
        pad->axes[axis] = value;
        SDL_Event event = {0};
        event.gaxis.type = SDL_EVENT_GAMEPAD_AXIS_MOTION;
        event.gaxis.which = pad->id;
        event.gaxis.axis = (Uint8)axis;
        event.gaxis.value = value;
        report(&event);
    }
    return true;
}

SDL_Gamepad *Fake_OpenGamepad(SDL_JoystickID id) {
    Pad *pad = find(id);
    if (pad != NULL)
        ++pad->opened;
    return (SDL_Gamepad *)(void *)pad;
}

void Fake_CloseGamepad(SDL_Gamepad *gamepad) {
    /* A pulled pad still takes its close. */
    Pad *pad = (Pad *)(void *)gamepad;
    if (pad != NULL && pad->opened > 0)
        --pad->opened;
}

bool Fake_SetGamepadPlayerIndex(SDL_Gamepad *gamepad, int player) {
    (void)player;
    return live(gamepad) != NULL;
}

const char *Fake_GetGamepadName(SDL_Gamepad *gamepad) {
    const Pad *pad = live(gamepad);
    return pad != NULL ? pad->name : NULL;
}

SDL_GamepadType Fake_GetGamepadType(SDL_Gamepad *gamepad) {
    return live(gamepad) != NULL ? SDL_GAMEPAD_TYPE_STANDARD : SDL_GAMEPAD_TYPE_UNKNOWN;
}

Uint16 Fake_GetGamepadVendor(SDL_Gamepad *gamepad) {
    const Pad *pad = live(gamepad);
    return pad != NULL ? pad->vendor : 0;
}

Uint16 Fake_GetGamepadProduct(SDL_Gamepad *gamepad) {
    const Pad *pad = live(gamepad);
    return pad != NULL ? pad->product : 0;
}

SDL_GamepadButtonLabel Fake_GetGamepadButtonLabel(SDL_Gamepad *gamepad, SDL_GamepadButton button) {
    (void)gamepad;
    (void)button;
    return SDL_GAMEPAD_BUTTON_LABEL_UNKNOWN;
}

bool Fake_GamepadConnected(SDL_Gamepad *gamepad) {
    const Pad *pad = live(gamepad);
    return pad != NULL && pad->opened > 0;
}

SDL_PropertiesID Fake_GetGamepadProperties(SDL_Gamepad *gamepad) {
    return live(gamepad) != NULL ? (SDL_PropertiesID)PROPERTIES : 0;
}

bool Fake_GetBooleanProperty(SDL_PropertiesID props, const char *name, bool fallback) {
    if (props != (SDL_PropertiesID)PROPERTIES)
        return Real_GetBooleanProperty(props, name, fallback);
    return strcmp(name, SDL_PROP_GAMEPAD_CAP_RUMBLE_BOOLEAN) == 0 || fallback;
}

bool Fake_RumbleGamepad(SDL_Gamepad *gamepad, Uint16 low, Uint16 high, Uint32 ms) {
    (void)ms;
    const Pad *pad = live(gamepad);
    return pad != NULL && (pad->rumble == NULL || pad->rumble(pad->userdata, low, high));
}
