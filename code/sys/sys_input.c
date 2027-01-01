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

#include <SDL3/SDL_events.h>
#include <stdio.h>

#include "motech/engine.h"
#include "motech/pointer.h"
#include "qcommon/com_screen.h"

#include "input/in_life.h"
#include "input/in_look.h"
#include "input/in_orientation.h"
#include "input/in_sdl.h"
#include "sys_engine.h"
#include "sys_local.h"
#include "sys_video_policy.h"
#include "ui/ui_cursor.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

static Sys_EventHook event_hook;
static void *event_hook_context;
/* The refusal of a Screen Orientation is said once. */
static bool orientation_refused;
/* What the window holds now. The mouse is captured relative only while the decision says so. */
static bool mouse_captured;
static bool cursor_shown = true;
/* The pointer entered the window or the window took the focus, so the system cursor state is applied once more. */
static bool cursor_stale;
/* A refused pointer mapping is reported once until the mapping answers again. */
static bool pointer_refused;
static MoTechCaptureDecision last_decision;
/* Whether the player last used a gamepad, rather than the mouse. */
static bool pad_used_last;

/** The pad takes over: the cursor hides at the end of this poll and the menus drop their pointer. */
static void note_pad_used(void)
{
    pad_used_last = true;
    UI_ScenePointerRest();
}

/**
 * Keeps which of the gamepad and the mouse the player used last.
 * @param event The event.
 */
static void note_pointing_device(const SDL_Event *event)
{
    switch (event->type) {
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        note_pad_used();
        break;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        if (Sys_PadAxisUsed(event->gaxis.value))
            note_pad_used();
        break;
    case SDL_EVENT_MOUSE_MOTION:
        if (event->motion.xrel != 0.0f || event->motion.yrel != 0.0f)
            pad_used_last = false;
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_WHEEL:
        pad_used_last = false;
        break;
    default:
        break;
    }
}

/**
 * Sets the relative mouse mode and keeps what SDL accepted.
 * @param captured True to capture.
 * @return True when SDL accepted the mode.
 */
static bool set_relative(bool captured)
{
    if (mouse_captured == captured)
        return true;
    if (!SDL_SetWindowRelativeMouseMode(sys_window, captured)) {
        (void)fprintf(stderr, "sys_input: relative mouse mode %d refused: %s\n", captured, SDL_GetError());
        return false;
    }
    mouse_captured = captured;
    IN_SdlMouseCaptured(captured);
    return true;
}

/**
 * Maps the mouse from the window into the render target.
 * @param mapped Receives the point in target pixels.
 * @param picture_h Receives the height of the picture inside its letterbox, in window units.
 * @return True when the point is on the picture. False in the letterbox bars or when a size cannot be read.
 */
static bool pointer_on_target(MoTechPointerPoint *mapped, float *picture_h)
{
    MoTechPointerPoint point = {0.0f, 0.0f};
    (void)SDL_GetMouseState(&point.x, &point.y);
    int window_w = 0;
    int window_h = 0;
    uint32_t target_w = 0;
    uint32_t target_h = 0;
    if (!SDL_GetWindowSize(sys_window, &window_w, &window_h) || !Sys_RenderTargetSize(&target_w, &target_h))
        return false;
    IN_OrientationPlace(&point.x, &point.y, (float)window_w, (float)window_h);
    Com_ScreenUpright(&window_w, &window_h);
    const MoTechPointerSurface surface = {(float)window_w, (float)window_h, (float)target_w, (float)target_h};
    const int status = motech_pointer_map(surface, point, mapped);
    const bool refused = status != MOTECH_OK && status != MOTECH_ERR_NOT_FOUND;
    if (refused && !pointer_refused)
        (void)fprintf(stderr, "sys_input: the menu pointer was not mapped: %s\n", motech_status_name(status));
    pointer_refused = refused;
    if (status == MOTECH_OK)
        *picture_h = SDL_min(surface.window_h, surface.window_w * surface.target_h / surface.target_w);
    return status == MOTECH_OK;
}

/**
 * Hands the menu cursor its cvars, the picture and the pointer of this poll. The binding is renewed each time, because
 * UI_Shutdown clears it.
 */
static void menu_pointer(void)
{
    MoTechEngine *engine = Sys_Engine();
    if (engine)
        UI_CursorBind(motech_engine_cvars(engine));
    MoTechPointerPoint mapped = {0.0f, 0.0f};
    float picture_h = 0.0f;
    const bool present = SDL_GetMouseFocus() == sys_window && !pad_used_last && pointer_on_target(&mapped, &picture_h);
    UI_CursorPictureSet(picture_h);
    UI_CursorPointerSet(mapped.x, mapped.y, present, last_decision.capture_relative);
}

/**
 * Decides the capture from the window and the game, and applies it. The mouse is captured only when a mouse exists and the
 * window is focused and active with no menu, console, pause or touch mode up. Every other state releases it. The raw input
 * row takes effect here, before the next capture.
 */
static void apply_capture(void)
{
    const SDL_WindowFlags flags = SDL_GetWindowFlags(sys_window);
    const bool active = (flags & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_HIDDEN)) == 0 && (flags & SDL_WINDOW_INPUT_FOCUS) != 0;
    const bool menu_open = UI_ScreenTop(UI_LAYER_MENU) >= 0;
    last_decision = IN_LookCaptureDecide(SDL_HasMouse(), SDL_GetKeyboardFocus() == sys_window, active, menu_open);
    (void)IN_SdlMouseRaw();
    (void)set_relative(last_decision.capture_relative);
    menu_pointer();
    const bool show = Sys_SystemCursorShown(last_decision.show_system_cursor, (flags & SDL_WINDOW_FULLSCREEN) != 0,
                                            menu_open, pad_used_last);
    if (show != cursor_shown || cursor_stale) {
        if (show ? SDL_ShowCursor() : SDL_HideCursor())
            cursor_shown = show;
        /* SDL skips a show or hide it already holds. A null cursor makes it draw its state again. */
        if (cursor_stale)
            (void)SDL_SetCursor(nullptr);
        cursor_stale = false;
    }
}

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
 * Adds one event to the totals of the frame.
 * @param input The totals.
 * @param event The event.
 */
static void note_event(Sys_Input *input, const SDL_Event *event)
{
    switch (event->type) {
    case SDL_EVENT_QUIT:
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        input->quit = true;
        break;
    case SDL_EVENT_MOUSE_MOTION:
        input->mouse_x += event->motion.xrel;
        input->mouse_y += event->motion.yrel;
        break;
    case SDL_EVENT_MOUSE_WHEEL:
        input->wheel += event->wheel.y;
        break;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        (void)set_relative(false);
        break;
    case SDL_EVENT_WINDOW_MOUSE_ENTER:
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
        cursor_stale = true;
        break;
    default:
        break;
    }
}

/**
 * Pumps SDL: every event goes to the hook and to the Input plugin, then the frame totals are filled.
 * @param input Receives the quit request, the mouse motion and wheel sums, and the keyboard and mouse state.
 * @return True. A headless run pumps nothing.
 */
bool Sys_PollInput(Sys_Input *input)
{
    if (!input)
        return false;
    *input = (Sys_Input){0};
    if (sys_headless)
        return true;
    MoTechEngine *engine = Sys_Engine();
    if (engine && !IN_OrientationSync(motech_engine_cvars(engine)) && !orientation_refused) {
        orientation_refused = true;
        (void)fputs("sys_input: Screen Orientation is refused\n", stderr);
    }
    int window_w = 0;
    int window_h = 0;
    if (Com_ScreenTurns() != 0u && !SDL_GetWindowSize(sys_window, &window_w, &window_h))
        return false;
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        IN_OrientationEvent(&event, window_w, window_h);
        if (event_hook)
            event_hook(event_hook_context, &event);
        IN_SdlEvent(&event);
        note_pointing_device(&event);
        note_event(input, &event);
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
    apply_capture();
    return true;
}

/**
 * Reads one console line from standard input without blocking.
 * @param line Receives the line without its newline.
 * @param capacity Size of line.
 * @return True when a whole line was read. False for no buffer.
 */
bool Sys_ConsolePoll(char *line, size_t capacity)
{
    if (!line || capacity == 0)
        return false;
#if defined(__linux__)
    static char pending[256];
    static size_t length;
    static bool discard;
    struct pollfd descriptor = {.fd = STDIN_FILENO, .events = POLLIN};
    for (size_t i = 0; i < sizeof(pending); ++i) {
        if (poll(&descriptor, 1, 0) <= 0 || ((unsigned)descriptor.revents & (unsigned)POLLIN) == 0u)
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
    /* The window goes away next, so a later start must not read this one's capture state. */
    mouse_captured = false;
    IN_SdlMouseCaptured(false);
    cursor_shown = true;
    cursor_stale = false;
    pointer_refused = false;
    last_decision = (MoTechCaptureDecision){0};
    UI_CursorPointerSet(0.0f, 0.0f, false, false);
}

/**
 * Captures or releases the mouse for relative look. A capture the policy of the last poll does not allow is refused.
 * @param captured True to capture.
 * @return True when SDL accepted the mode or the run is headless, false for a capture the policy refuses.
 */
bool Sys_SetMouseCapture(bool captured)
{
    if (sys_headless)
        return true;
    if (captured && !last_decision.capture_relative)
        return false;
    return set_relative(captured);
}
