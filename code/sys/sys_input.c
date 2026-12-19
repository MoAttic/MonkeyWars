/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys_local.h"
#include <string.h>
#if defined(__linux__)
#include <poll.h>
#include <unistd.h>
#endif

static SDL_Gamepad *pads[SYS_PLAYERS];
static Sys_EventHook event_hook;
static void *event_hook_context;
void Sys_SetEventHook(Sys_EventHook hook, void *context) {
    event_hook = hook;
    event_hook_context = hook ? context : NULL;
}
static const SDL_Scancode keys[SYS_KEY_COUNT] = {
    SDL_SCANCODE_ESCAPE, SDL_SCANCODE_W, SDL_SCANCODE_A, SDL_SCANCODE_S, SDL_SCANCODE_D,
    SDL_SCANCODE_SPACE,  SDL_SCANCODE_LCTRL};
static void add_gamepad(SDL_JoystickID id) {
    for (size_t i = 0; i < SYS_PLAYERS; ++i)
        if (pads[i] && SDL_GetGamepadID(pads[i]) == id)
            return;
    for (size_t i = 0; i < SYS_PLAYERS; ++i)
        if (!pads[i]) {
            pads[i] = SDL_OpenGamepad(id);
            return;
        }
}
bool Sys_DiscoverControllers(Sys_ControllerDevices *devices) {
    if (!devices)
        return false;
    /* Native saves are files; pads and keyboards expose no physical paks. */
    *devices = (Sys_ControllerDevices){0};
    if (sys_headless)
        return true;
    int count = 0;
    SDL_JoystickID *ids = SDL_GetGamepads(&count);
    if (!ids)
        return false;
    for (int i = 0; i < count; ++i)
        add_gamepad(ids[i]);
    SDL_free(ids);
    for (size_t i = 0; i < SYS_PLAYERS; ++i)
        devices->connected[i] = pads[i] && SDL_GamepadConnected(pads[i]);
    devices->connected[0] |= SDL_HasKeyboard();
    return true;
}

bool Sys_PollInput(Sys_Input *input) {
    *input = (Sys_Input){0};
    if (sys_headless)
        return true;
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event_hook)
            event_hook(event_hook_context, &event);
        switch (event.type) {
        case SDL_EVENT_QUIT:
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
            input->quit = true;
            break;
        case SDL_EVENT_MOUSE_MOTION:
            input->mouse_x += event.motion.xrel;
            input->mouse_y += event.motion.yrel;
            break;
        case SDL_EVENT_MOUSE_WHEEL:
            input->wheel += event.wheel.y;
            break;
        case SDL_EVENT_GAMEPAD_ADDED:
            add_gamepad(event.gdevice.which);
            break;
        case SDL_EVENT_GAMEPAD_REMOVED:
            for (size_t i = 0; i < SYS_PLAYERS; ++i) {
                if (pads[i] && SDL_GetGamepadID(pads[i]) == event.gdevice.which) {
                    SDL_CloseGamepad(pads[i]);
                    pads[i] = NULL;
                }
            }
            break;
        default:
            break;
        }
    }
    if (SDL_GetKeyboardFocus() == sys_window) {
        const bool *keyboard = SDL_GetKeyboardState(NULL);
        for (size_t i = 0; i < SYS_KEY_COUNT; ++i)
            input->keys[i] = keyboard[keys[i]];
        SDL_MouseButtonFlags buttons = SDL_GetMouseState(NULL, NULL);
        for (unsigned i = 0; i < 8; ++i)
            input->mouse[i] = (buttons & (1u << i)) != 0;
    }
    for (size_t i = 0; i < SYS_PLAYERS; ++i) {
        if (!pads[i])
            continue;
        input->pads[i].connected = true;
        const SDL_GamepadButton buttons[] = {
            SDL_GAMEPAD_BUTTON_DPAD_UP,   SDL_GAMEPAD_BUTTON_DPAD_DOWN,
            SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT,
            SDL_GAMEPAD_BUTTON_SOUTH,     SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER};
        for (size_t b = 0; b < sizeof(buttons) / sizeof(buttons[0]); ++b)
            input->pads[i].buttons[b] = SDL_GetGamepadButton(pads[i], buttons[b]);
        for (int a = 0; a < SDL_GAMEPAD_AXIS_COUNT && a < SYS_PAD_AXES; ++a) {
            int16_t raw = SDL_GetGamepadAxis(pads[i], (SDL_GamepadAxis)a);
            input->pads[i].axes[a] =
                raw < -8000 || raw > 8000 ? (float)raw / (raw < 0 ? 32768.0f : 32767.0f) : 0;
            if (Sys_IfaceFault("input"))
                input->pads[i].axes[a] = -input->pads[i].axes[a];
        }
    }
    return true;
}
bool Sys_ConsolePoll(char *line, size_t capacity) {
#if defined(__linux__)
    static char pending[256];
    static size_t length;
    static bool discard;
    struct pollfd descriptor = {.fd = STDIN_FILENO, .events = POLLIN};
    for (size_t i = 0; i < sizeof(pending); ++i) {
        if (poll(&descriptor, 1, 0) <= 0 || !(descriptor.revents & POLLIN))
            break;
        char value;
        if (read(STDIN_FILENO, &value, 1) != 1)
            break;
        if (value == '\n') {
            if (discard || length + 1 > capacity) {
                length = 0;
                discard = false;
                continue;
            }
            memcpy(line, pending, length);
            line[length] = '\0';
            length = 0;
            return true;
        }
        if (value == '\r')
            continue;
        if (length + 1 < sizeof(pending))
            pending[length++] = value;
        else
            discard = true;
    }
#else
    (void)line;
    (void)capacity;
#endif
    return false;
}
void Sys_InputShutdown(void) {
    for (size_t i = 0; i < SYS_PLAYERS; ++i) {
        if (pads[i])
            SDL_CloseGamepad(pads[i]);
        pads[i] = NULL;
    }
}

bool Sys_SetMouseCapture(bool captured) {
    return sys_headless || SDL_SetWindowRelativeMouseMode(sys_window, captured);
}
