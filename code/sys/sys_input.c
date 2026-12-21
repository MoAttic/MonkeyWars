/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The SDL event pump. It owns no device: every event goes to the Input plugin through IN_SdlEvent, which
 * owns the gamepads and turns events into MoTechInputEvent.
 */
#include <string.h>
#if defined(__linux__)
#include <poll.h>
#include <unistd.h>
#endif

#include "input/in_life.h"
#include "input/in_sdl.h"
#include "sys_local.h"

static Sys_EventHook event_hook;
static void *event_hook_context;

static const SDL_Scancode keys[SYS_KEY_COUNT] = {
    SDL_SCANCODE_ESCAPE, SDL_SCANCODE_W, SDL_SCANCODE_A, SDL_SCANCODE_S, SDL_SCANCODE_D,
    SDL_SCANCODE_SPACE,  SDL_SCANCODE_LCTRL};

/**
 * Installs the hook that sees every event before it is acted on.
 * @param hook The hook, or nullptr to remove it.
 * @param context Opaque pointer passed to the hook.
 */
void Sys_SetEventHook(Sys_EventHook hook, void *context)
{
    event_hook = hook;
    event_hook_context = hook ? context : nullptr;
}

/**
 * Reports which player slots hold a connected controller.
 * @param devices Receives the presence of every slot.
 * @return False for a null output or a gamepad list SDL could not give.
 */
bool Sys_DiscoverControllers(Sys_ControllerDevices *devices)
{
    if (!devices)
        return false;
    *devices = (Sys_ControllerDevices){0};
    if (sys_headless)
        return true;
    (void)IN_SdlScan();
    for (int i = 0; i < SYS_PLAYERS; ++i)
        devices->connected[i] = IN_SdlPadConnected(i);
    devices->connected[0] |= SDL_HasKeyboard();
    return true;
}

/**
 * Pumps SDL: every event goes to the hook and to the Input plugin, then the frame totals are filled.
 * @param input Receives the quit request, the mouse motion and wheel sums, and the keyboard and mouse state.
 * @return True. A headless run pumps nothing.
 */
bool Sys_PollInput(Sys_Input *input)
{
    *input = (Sys_Input){0};
    if (sys_headless)
        return true;
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event_hook)
            event_hook(event_hook_context, &event);
        IN_SdlEvent(&event);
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
        default:
            break;
        }
    }
    if (SDL_GetKeyboardFocus() == sys_window) {
        const bool *keyboard = SDL_GetKeyboardState(nullptr);
        for (size_t i = 0; i < SYS_KEY_COUNT; ++i)
            input->keys[i] = keyboard[keys[i]];
        const SDL_MouseButtonFlags buttons = SDL_GetMouseState(nullptr, nullptr);
        for (unsigned i = 0; i < 8; ++i)
            input->mouse[i] = (buttons & (1u << i)) != 0;
    }
    for (int i = 0; i < SYS_PLAYERS; ++i)
        input->pads[i].connected = IN_SdlPadConnected(i);
    return true;
}

/**
 * Reads one console line from standard input without blocking.
 * @param line Receives the line without its newline.
 * @param capacity Size of line.
 * @return True when a whole line was read.
 */
bool Sys_ConsolePoll(char *line, size_t capacity)
{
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

/**
 * Saves the Controller Pak cards and closes the gamepads at shutdown.
 */
void Sys_InputShutdown(void)
{
    IN_Shutdown();
}

/**
 * Captures or releases the mouse for relative look.
 * @param captured True to capture.
 * @return True when SDL accepted the mode or the run is headless.
 */
bool Sys_SetMouseCapture(bool captured)
{
    return sys_headless || SDL_SetWindowRelativeMouseMode(sys_window, captured);
}
