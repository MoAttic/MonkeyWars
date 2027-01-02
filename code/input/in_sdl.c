/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The one SDL gamepad owner and the translation of SDL events into MoTechInputEvent.
 */
#include "in_sdl.h"

#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_keyboard.h>
#include <math.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

#include "in_actions.h"
#include "in_keymap.h"
#include "in_log.h"
#include "in_pad.h"
#include "in_plugin.h"
#include "in_ranges.h"
#include "in_runner.h"
#include "in_seat.h"
#include "in_touch.h"
#include "in_tune.h"
#include "motech/engine.h"
#include "motech/utf8.h"
#include "sys/sys_engine.h"
#include "ui/name_entry.h"

enum { RING_SIZE = 1024, HELD_MAX = 256, STICK_AXES = 4, TRIGGER_FIRST = 4, HALF_BASE = 16, WHEEL_NOTCHES_MAX = 16, SPARE_PADS = 8 };

typedef struct Pad {
    SDL_Gamepad *pad;
    SDL_JoystickID id;
    bool half[IN_PAD_HALF_AXES];
    bool deflected[SDL_GAMEPAD_AXIS_COUNT]; /* the axes whose last analog value was not zero */
} Pad;

/** A connected pad no player holds. It stays open and speaks for the spare menu seat alone. */
typedef struct Spare {
    SDL_Gamepad *pad;
    SDL_JoystickID id;
    MoTechSeatLayout layout;
    uint32_t keys; /* one bit for each menu key it holds down */
} Spare;

typedef struct Held {
    uint32_t device;
    uint32_t code;
} Held;

static Pad pads[IN_PLAYERS];
static Spare spares[SPARE_PADS];
static MoTechInputEvent ring[RING_SIZE];
static _Atomic size_t ring_head;
static _Atomic size_t ring_tail;
static _Atomic unsigned dropped;
static Held held[HELD_MAX];
static size_t held_count;
static float wheel_rest; /* the wheel travel short of a whole notch, as fine wheels and touchpads send it */

/**
 * Queues one event, dropping it and counting the drop when the ring is full.
 * @param event The event.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a value or delta that is not finite, or MOTECH_ERR_FULL.
 */
static int queue(const MoTechInputEvent *event)
{
    if (!isfinite(event->value) || !isfinite(event->dx) || !isfinite(event->dy))
        return MOTECH_ERR_INVALID;
    const size_t head = atomic_load_explicit(&ring_head, memory_order_relaxed);
    const size_t next = (head + 1) % RING_SIZE;
    if (next == atomic_load_explicit(&ring_tail, memory_order_acquire)) {
        atomic_fetch_add(&dropped, 1);
        return MOTECH_ERR_FULL;
    }
    ring[head] = *event;
    atomic_store_explicit(&ring_head, next, memory_order_release);
    return MOTECH_OK;
}

/**
 * Records a button as held or released.
 * @param device Device of the button.
 * @param code Code of the button.
 * @param down True for a press.
 */
static void track(uint32_t device, uint32_t code, bool down)
{
    for (size_t i = 0; i < held_count; ++i) {
        if (held[i].device == device && held[i].code == code) {
            if (!down)
                held[i] = held[--held_count];
            return;
        }
    }
    if (down && held_count < HELD_MAX)
        held[held_count++] = (Held){device, code};
}

/**
 * Queues one button event and tracks it once queued, so a release the full ring refused stays held and is sent again by
 * the next release of every held button.
 * @param device Device of the button.
 * @param code Code of the button.
 * @param down True for a press.
 */
static void emit_button(uint32_t device, uint32_t code, bool down)
{
    const MoTechInputEvent event = {.type = MOTECH_INPUT_BUTTON, .device = device, .code = code, .value = down ? 1.0f : 0.0f};
    if (queue(&event) == MOTECH_OK)
        track(device, code, down);
}

/**
 * Queues the events of one gamepad button, for its player and for the menu actions of its seat. The player keeps the
 * physical button. The menu gets the button the confirm layout of the seat gives the same meaning, so a seat that confirms
 * on east presses the menu confirm bind with its east button.
 * @param player Zero based player.
 * @param index Pad key number.
 * @param down True for a press.
 */
static void emit_pad(int player, int index, bool down)
{
    if (down)
        IN_SeatInputPad(player);
    emit_button(MOTECH_DEVICE_GAMEPAD, IN_CODE_PAD(player, index), down);
    emit_button(MOTECH_DEVICE_GAMEPAD, IN_CODE_PAD(IN_PAD_MENU_SEAT + player, IN_SeatMenuIndex(IN_SeatLayout(player), index)), down);
}

/**
 * Maps an SDL gamepad button to the pad key number the config names.
 * @param button SDL button.
 * @return The key number, or -1 for a button the config cannot name.
 */
static int pad_index(SDL_GamepadButton button)
{
    static const SDL_GamepadButton named[] = {
        SDL_GAMEPAD_BUTTON_SOUTH,         SDL_GAMEPAD_BUTTON_EAST,           SDL_GAMEPAD_BUTTON_WEST,
        SDL_GAMEPAD_BUTTON_NORTH,         SDL_GAMEPAD_BUTTON_BACK,           SDL_GAMEPAD_BUTTON_START,
        SDL_GAMEPAD_BUTTON_LEFT_STICK,    SDL_GAMEPAD_BUTTON_RIGHT_STICK,    SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,
        SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, SDL_GAMEPAD_BUTTON_DPAD_UP,       SDL_GAMEPAD_BUTTON_DPAD_DOWN,
        SDL_GAMEPAD_BUTTON_DPAD_LEFT,     SDL_GAMEPAD_BUTTON_DPAD_RIGHT,     SDL_GAMEPAD_BUTTON_GUIDE,
        SDL_GAMEPAD_BUTTON_MISC1};
    for (size_t i = 0; i < sizeof named / sizeof named[0]; ++i)
        if (named[i] == button)
            return (int)i;
    return -1;
}

/**
 * Tells whether a player number names a slot.
 * @param player Zero based player.
 * @return True for a slot.
 */
static bool player_valid(int player)
{
    return player >= 0 && player < IN_PLAYERS;
}

/**
 * Finds the player slot of an SDL joystick id.
 * @param id The id.
 * @return The slot, or -1.
 */
static int slot_of(SDL_JoystickID id)
{
    for (int i = 0; i < IN_PLAYERS; ++i)
        if (pads[i].pad && pads[i].id == id)
            return i;
    return -1;
}

/**
 * Finds the spare pad of an SDL joystick id.
 * @param id The id.
 * @return Its place among the spares, or -1.
 */
static int spare_of(SDL_JoystickID id)
{
    for (int i = 0; i < SPARE_PADS; ++i)
        if (spares[i].pad && spares[i].id == id)
            return i;
    return -1;
}

/**
 * Presses or releases one key of the spare menu seat. A key another spare pad still holds stays down.
 * @param spare The pad.
 * @param key Menu key number.
 * @param down True for a press.
 */
static void spare_key(Spare *spare, int key, bool down)
{
    const uint32_t bit = 1u << (unsigned)key;
    spare->keys = down ? spare->keys | bit : spare->keys & ~bit;
    bool held_elsewhere = false;
    for (int i = 0; i < SPARE_PADS; ++i)
        held_elsewhere = held_elsewhere || (spares[i].keys & bit) != 0u;
    if (down || !held_elsewhere)
        emit_button(MOTECH_DEVICE_GAMEPAD, IN_CODE_PAD(IN_PAD_MENU_SEAT + IN_MENU_SEAT_SPARE, key), down);
}

/**
 * Releases the keys a spare pad holds and closes it.
 * @param at Its place among the spares.
 */
static void spare_close(int at)
{
    for (int key = 0; key < IN_PAD_BUTTONS + IN_PAD_HALF_AXES; ++key)
        if ((spares[at].keys & (1u << (unsigned)key)) != 0u)
            spare_key(&spares[at], key, false);
    SDL_CloseGamepad(spares[at].pad);
    spares[at] = (Spare){0};
}

/**
 * Opens a pad no player holds as a spare. A real controller stays closed in an automatic run.
 * @param id The SDL joystick id.
 */
static void spare_open(SDL_JoystickID id)
{
    if (slot_of(id) >= 0 || spare_of(id) >= 0 || IN_RunnerRefuses(id))
        return;
    int at = 0;
    while (at < SPARE_PADS && spares[at].pad)
        ++at;
    if (at == SPARE_PADS) {
        IN_Log(MOTECH_LOG_ERROR, "the gamepad %u stays closed, %d pads have no player already", (unsigned)id, SPARE_PADS);
        return;
    }
    SDL_Gamepad *pad = SDL_OpenGamepad(id);
    if (!pad) {
        IN_Log(MOTECH_LOG_ERROR, "cannot open the gamepad %u: %s", (unsigned)id, SDL_GetError());
        return;
    }
    const bool east_is_a = SDL_GetGamepadButtonLabel(pad, SDL_GAMEPAD_BUTTON_EAST) == SDL_GAMEPAD_BUTTON_LABEL_A;
    spares[at] = (Spare){.pad = pad, .id = id, .layout = east_is_a ? MOTECH_SEAT_EAST_CONFIRM : MOTECH_SEAT_SOUTH_CONFIRM};
    SDL_SetGamepadPlayerIndex(pad, -1);
}

/**
 * Opens a pad in an empty slot.
 * @param slot The player slot.
 * @param id The SDL joystick id.
 * @return MOTECH_OK, MOTECH_ERR_UNSUPPORTED for a real controller in an automatic run, MOTECH_ERR_IO for a pad SDL cannot
 * open, or the refusal of the seat.
 */
static int open_pad_in(int slot, SDL_JoystickID id)
{
    if (IN_RunnerRefuses(id)) {
        IN_Log(MOTECH_LOG_INFO, "the runner leaves the gamepad %u closed, it is not virtual", (unsigned)id);
        return MOTECH_ERR_UNSUPPORTED;
    }
    SDL_Gamepad *pad = SDL_OpenGamepad(id);
    if (!pad) {
        IN_Log(MOTECH_LOG_ERROR, "cannot open the gamepad %u: %s", (unsigned)id, SDL_GetError());
        return MOTECH_ERR_IO;
    }
    const int status = IN_SeatBind(slot, pad);
    if (status != MOTECH_OK) {
        SDL_CloseGamepad(pad);
        return status;
    }
    const int spare = spare_of(id);
    if (spare >= 0)
        spare_close(spare);
    pads[slot] = (Pad){.pad = pad, .id = id};
    SDL_SetGamepadPlayerIndex(pad, slot);
    const char *name = SDL_GetGamepadName(pad);
    IN_Log(MOTECH_LOG_INFO, "player %d plays on %s", slot + 1, name ? name : "an unnamed gamepad");
    return MOTECH_OK;
}

/**
 * Opens a pad in the first free slot, or as a spare when every slot is taken.
 * @param id The SDL joystick id.
 * @return True when a player took the pad.
 */
static bool open_pad(SDL_JoystickID id)
{
    if (slot_of(id) >= 0)
        return false;
    for (int i = 0; i < IN_PLAYERS; ++i)
        if (!pads[i].pad)
            return open_pad_in(i, id) == MOTECH_OK;
    spare_open(id);
    return false;
}

/**
 * Tells a press of the scenario runner from a press of a device. The runner keeps its own record of what it holds, so no
 * device event releases its presses.
 * @param button A held button.
 * @return True for a scripted press.
 */
static bool scripted(Held button)
{
    return button.device == MOTECH_DEVICE_GAMEPAD && (button.code & 0xFFu) >= IN_PAD_SCRIPT_BASE;
}

/**
 * Releases every held button of a player, centres its deflected axes and closes the pad.
 * @param slot The player slot.
 */
static void close_pad(int slot)
{
    /* Downwards, since a release moves the last held button into its place and a refused one stays where it is. */
    for (size_t i = held_count; i-- > 0;) {
        const uint32_t owner = (held[i].code >> 8u) & 0xFFu;
        const bool owned = owner == (uint32_t)slot || owner == (uint32_t)(IN_PAD_MENU_SEAT + slot);
        if (held[i].device == MOTECH_DEVICE_GAMEPAD && !scripted(held[i]) && owned)
            emit_button(MOTECH_DEVICE_GAMEPAD, held[i].code, false);
    }
    for (int axis = 0; axis < SDL_GAMEPAD_AXIS_COUNT; ++axis) {
        if (!pads[slot].deflected[axis])
            continue;
        const MoTechInputEvent centre = {.type = MOTECH_INPUT_AXIS,
                                         .device = MOTECH_DEVICE_GAMEPAD,
                                         .code = IN_CODE_PAD(slot, IN_PAD_ANALOG_BASE + axis)};
        (void)queue(&centre);
    }
    IN_SeatUnbind(slot);
    SDL_CloseGamepad(pads[slot].pad);
    pads[slot] = (Pad){0};
}

/**
 * Raises or drops one derived half axis button with a hysteresis of a tenth.
 * @param slot Player slot.
 * @param index Pad key number of the half axis, 16 to 25.
 * @param level Axis magnitude in the direction of the half, 0 to 1.
 * @param threshold Level at which the button goes down.
 */
static void half_axis(int slot, int index, float level, float threshold)
{
    bool *down = &pads[slot].half[index - HALF_BASE];
    if (!*down && level >= threshold) {
        *down = true;
        emit_pad(slot, index, true);
    } else if (*down && level < threshold - 0.1f) {
        *down = false;
        emit_pad(slot, index, false);
    }
}

/**
 * Raises or drops one trigger button by the threshold and hysteresis of the seat of the pad.
 * @param slot Player slot.
 * @param index Pad key number of the trigger, 24 or 25.
 * @param level Trigger travel, 0 to 1.
 */
static void trigger_axis(int slot, int index, float level)
{
    bool *down = &pads[slot].half[index - HALF_BASE];
    const bool now = IN_SeatTriggerDown(slot, level, *down);
    if (now != *down) {
        *down = now;
        emit_pad(slot, index, now);
    }
}

/**
 * Translates one gamepad axis event.
 * @param slot Player slot.
 * @param axis SDL axis number.
 * @param raw Raw axis value.
 */
static void gamepad_axis(int slot, int axis, int16_t raw)
{
    /* An axis past the gamepad ones would land on the codes of the scripted presses. */
    if (axis < 0 || axis >= SDL_GAMEPAD_AXIS_COUNT)
        return;
    pads[slot].deflected[axis] = raw != 0;
    const float value = raw < 0 ? (float)raw / 32768.0f : (float)raw / 32767.0f;
    const MoTechInputEvent event = {.type = MOTECH_INPUT_AXIS,
                                    .device = MOTECH_DEVICE_GAMEPAD,
                                    .code = IN_CODE_PAD(slot, IN_PAD_ANALOG_BASE + axis),
                                    .value = value};
    (void)queue(&event);
    if (axis < STICK_AXES) {
        const float stick = (float)IN_BUTTON_THRESHOLD_FACTORY_RAW / 32767.0f;
        half_axis(slot, HALF_BASE + axis * 2, value < 0 ? -value : 0.0f, stick);
        half_axis(slot, HALF_BASE + axis * 2 + 1, value > 0 ? value : 0.0f, stick);
    } else if (axis < TRIGGER_FIRST + 2) {
        trigger_axis(slot, HALF_BASE + 8 + (axis - TRIGGER_FIRST), value);
    }
}

/**
 * Presses or releases the menu key of one half of a stick of a spare pad.
 * @param spare The pad.
 * @param index Pad key number of the half axis.
 * @param level Axis magnitude in the direction of the half, 0 to 1.
 */
static void spare_half(Spare *spare, int index, float level)
{
    const float threshold = (float)IN_BUTTON_THRESHOLD_FACTORY_RAW / 32767.0f;
    const bool down = (spare->keys & (1u << (unsigned)index)) != 0u;
    if (!down && level >= threshold)
        spare_key(spare, index, true);
    else if (down && level < threshold - 0.1f)
        spare_key(spare, index, false);
}

/**
 * Translates one axis event of a spare pad. Only the sticks move menus.
 * @param spare The pad.
 * @param axis SDL axis number.
 * @param raw Raw axis value.
 */
static void spare_axis(Spare *spare, int axis, int16_t raw)
{
    if (axis < 0 || axis >= STICK_AXES)
        return;
    const float value = raw < 0 ? (float)raw / 32768.0f : (float)raw / 32767.0f;
    spare_half(spare, HALF_BASE + axis * 2, value < 0 ? -value : 0.0f);
    spare_half(spare, HALF_BASE + axis * 2 + 1, value > 0 ? value : 0.0f);
}

/**
 * Gives the console of the engine.
 * @return The console, or nullptr before the engine exists.
 */
static MoTechConsole *console(void)
{
    MoTechEngine *engine = Sys_Engine();
    return engine ? motech_engine_console(engine) : nullptr;
}

/**
 * Tells whether the console takes the keyboard.
 * @return True while the console is open.
 */
static bool console_open(void)
{
    MoTechConsole *c = console();
    return c && motech_console_is_open(c);
}

static IN_TypingFn typing;
static bool mouse_captured; /* the window holds the mouse in relative mode, so its motion is look */

void IN_SdlMouseCaptured(bool captured)
{
    mouse_captured = captured;
}

void IN_TypingSet(IN_TypingFn take)
{
    typing = take;
}

static SDL_Window *text_window; /* the window text input was started on, nullptr while it is not wanted */

/**
 * Finds the window that text input belongs to. Touch gives Android no keyboard focus, so the primary window stands in.
 * @return The window with the keyboard focus, else the oldest window, else nullptr before there is one.
 */
static SDL_Window *text_target(void)
{
    SDL_Window *window = SDL_GetKeyboardFocus();
    if (window)
        return window;
    int count = 0;
    SDL_Window **windows = SDL_GetWindows(&count);
    if (!windows)
        return nullptr;
    window = count > 0 ? windows[count - 1] : nullptr; /* SDL lists the newest window first */
    SDL_free((void *)windows);
    return window;
}

static bool name_tapped; /* the screen was tapped while this name entry was up */

/**
 * Starts text input on a window, which raises the on screen keyboard also when the player had dismissed it.
 * @param window The window.
 */
static void text_start(SDL_Window *window)
{
    if (!SDL_StartTextInput(window))
        IN_Log(MOTECH_LOG_ERROR, "SDL refuses text input: %s", SDL_GetError());
}

/**
 * Takes a finger that touches a screen one can type on. A name entry gets its keyboard by this tap alone, so a controller
 * stays the default. A tap on any other screen asks for nothing.
 * @param event Any event.
 */
static void screen_tapped(const SDL_Event *event)
{
    if (event->type != SDL_EVENT_FINGER_DOWN)
        return;
    const bool name_up = name_entry_screen_up() != 0;
    const bool over = console_open();
    if (name_up && !over)
        name_tapped = true;
    const bool typing_screen = name_up || over;
    if (text_window && typing_screen)
        text_start(text_window);
}

void IN_SdlTextInput(bool console_up)
{
    if (name_entry_screen_up() == 0)
        name_tapped = false; /* the next name entry starts with the keyboard closed */
    const bool wanted = console_up || name_tapped;
    SDL_Window *target = wanted ? text_target() : nullptr;
    const bool waiting = wanted && !target; /* with no window yet the next frame asks again */
    const bool kept = target && target == text_window;
    if (waiting || kept)
        return;
    if (text_window)
        (void)SDL_StopTextInput(text_window);
    text_window = target;
    if (target)
        text_start(target);
}

/**
 * Offers a key press to the text entry. The console comes first: while it is open no entry is typed into. While SDL text
 * input is active the characters arrive as text, so the press of a character the name takes is only kept from the binds.
 * @param event A key press.
 * @return True when the entry took the key.
 */
static bool typed(const SDL_KeyboardEvent *event)
{
    if (!typing || console_open())
        return false;
    const SDL_Scancode code = event->scancode;
    if (code == SDL_SCANCODE_RETURN || code == SDL_SCANCODE_KP_ENTER)
        return typing(IN_TYPED_CONFIRM, 0);
    if (code == SDL_SCANCODE_BACKSPACE)
        return typing(IN_TYPED_BACKSPACE, 0);
    if (code == SDL_SCANCODE_ESCAPE || code == SDL_SCANCODE_AC_BACK) /* the Back button of Android */
        return typing(IN_TYPED_CANCEL, 0);
    if (event->key == 0 || (event->key & (SDLK_SCANCODE_MASK | SDLK_EXTENDED_MASK)) != 0)
        return false; /* a key that types no character */
    if (text_window && SDL_TextInputActive(text_window))
        return name_entry_screen_up() && name_entry_char((int)event->key) != 0;
    return typing(IN_TYPED_CHAR, (int)event->key);
}

/**
 * Gives typed text to the open console, else to the text entry one code point at a time. An on screen keyboard may send
 * several characters at once. The console takes printable ASCII alone, since its commands have nothing else, and the entry says
 * which characters it takes. A control character or a broken sequence is dropped.
 * @param text The text as SDL delivered it, in UTF-8.
 */
static void text_typed(const char *text)
{
    if (!text)
        return;
    MoTechConsole *c = console();
    const bool to_console = c && motech_console_is_open(c);
    const size_t size = strlen(text);
    for (size_t at = 0; at < size;) {
        const uint32_t typed_code = motech_utf8_next(text, size, &at);
        const bool control = typed_code < ' ' || typed_code == 0x7F;
        if (control || typed_code == MOTECH_UTF8_BROKEN)
            continue;
        if (to_console && typed_code < 0x7F) {
            const char one[2] = {(char)typed_code, '\0'};
            motech_console_input_text(c, one);
        } else if (!to_console && typing) {
            (void)typing(IN_TYPED_CHAR, (int)typed_code);
        }
    }
}

/** Log lines the open console scrolls for each notch of the wheel. */
enum { CONSOLE_WHEEL_LINES = 3 };

/**
 * Edits the line of the open console at its cursor.
 * @param c The console.
 * @param scancode The key.
 * @return True for a key that edits.
 */
static bool console_edit_key(MoTechConsole *c, SDL_Scancode scancode)
{
    switch ((int)scancode) {
    case SDL_SCANCODE_BACKSPACE: motech_console_input_backspace(c); return true;
    case SDL_SCANCODE_DELETE: motech_console_input_delete(c); return true;
    case SDL_SCANCODE_LEFT: motech_console_input_move(c, MOTECH_CONSOLE_MOVE_LEFT); return true;
    case SDL_SCANCODE_RIGHT: motech_console_input_move(c, MOTECH_CONSOLE_MOVE_RIGHT); return true;
    case SDL_SCANCODE_HOME: motech_console_input_move(c, MOTECH_CONSOLE_MOVE_HOME); return true;
    case SDL_SCANCODE_END: motech_console_input_move(c, MOTECH_CONSOLE_MOVE_END); return true;
    default: return false;
    }
}

/**
 * Edits the line of the open console, recalls its history or scrolls its log. It runs with the event, as typed text does, so
 * keys and text take effect in the order they were typed. A held key repeats, except Enter.
 * @param key A key press or its repeat.
 * @return True when the console took the key.
 */
static bool console_key(const SDL_KeyboardEvent *key)
{
    MoTechConsole *c = console();
    if (!c || !motech_console_is_open(c))
        return false;
    switch ((int)key->scancode) {
    case SDL_SCANCODE_RETURN:
    case SDL_SCANCODE_KP_ENTER:
        if (!key->repeat)
            (void)motech_console_submit(c); /* a command that fails has said so in the log */
        return true;
    case SDL_SCANCODE_UP: motech_console_history_previous(c); return true;
    case SDL_SCANCODE_DOWN: motech_console_history_next(c); return true;
    case SDL_SCANCODE_PAGEUP: motech_console_scroll_pages(c, 1); return true;
    case SDL_SCANCODE_PAGEDOWN: motech_console_scroll_pages(c, -1); return true;
    default: return console_edit_key(c, key->scancode);
    }
}

/**
 * Turns wheel travel into notch presses, or scrolls the open console. Travel short of a notch waits for more in the same
 * direction.
 * @param travel Finite wheel travel, up is positive.
 */
static void wheel_travel(float travel)
{
    const bool turned_up = travel > 0 && wheel_rest < 0;
    const bool turned_down = travel < 0 && wheel_rest > 0;
    if (turned_up || turned_down)
        wheel_rest = 0;
    wheel_rest += fmaxf(-(float)WHEEL_NOTCHES_MAX, fminf((float)WHEEL_NOTCHES_MAX, travel));
    const float whole = truncf(wheel_rest);
    wheel_rest -= whole;
    MoTechConsole *c = console();
    if (c && motech_console_is_open(c)) {
        motech_console_scroll(c, (ptrdiff_t)whole * CONSOLE_WHEEL_LINES);
        return;
    }
    const uint32_t code = whole > 0 ? IN_CODE_WHEEL_UP : IN_CODE_WHEEL_DOWN;
    for (int i = abs((int)whole); i > 0; --i) {
        emit_button(MOTECH_DEVICE_MOUSE, code, true);
        emit_button(MOTECH_DEVICE_MOUSE, code, false);
    }
}

/**
 * Translates a press or a release of a key.
 * @param key The key event.
 */
static void key_event(const SDL_KeyboardEvent *key)
{
    if (key->down && !key->repeat)
        IN_SeatInputKeyboard(0); /* any key, bound or not, is the keyboard speaking */
    if (key->down && console_key(key))
        return;
    if (key->repeat)
        return;
    if (key->down && typed(key))
        return;
    const uint32_t code = IN_KeymapKeyCode((int)key->scancode);
    if (code)
        emit_button(MOTECH_DEVICE_KEYBOARD, code, key->down);
    const bool number = key->scancode >= SDL_SCANCODE_1 && key->scancode <= SDL_SCANCODE_0;
    if (key->down && number && !console_open())
        IN_PadNumberKey((int)(key->scancode - SDL_SCANCODE_1) + 1);
}

/**
 * Translates a press or a release of a mouse button.
 * @param button The button event.
 */
static void mouse_button_event(const SDL_MouseButtonEvent *button)
{
    if (button->down)
        IN_SeatInputKeyboard(0);
    const uint32_t code = IN_KeymapMouseCode(button->button);
    if (code)
        emit_button(MOTECH_DEVICE_MOUSE, code, button->down);
}

/**
 * Translates a move of the mouse.
 * @param moved The motion event.
 */
static void mouse_motion_event(const SDL_MouseMotionEvent *moved)
{
    /* A free pointer still moves the menus, which read its place, but it has no counts to turn the view by. */
    MoTechInputEvent motion = {.type = MOTECH_INPUT_MOTION, .device = MOTECH_DEVICE_MOUSE};
    if (mouse_captured) {
        motion.dx = moved->xrel;
        motion.dy = moved->yrel;
    }
    IN_SeatInputKeyboard(0);
    (void)queue(&motion);
}

/**
 * Translates an event of a gamepad.
 * @param event The event as SDL delivered it, of any kind.
 */
static void gamepad_event(const SDL_Event *event)
{
    switch (event->type) {
    case SDL_EVENT_GAMEPAD_ADDED:
        (void)open_pad(event->gdevice.which);
        return;
    case SDL_EVENT_GAMEPAD_REMOVED: {
        const int slot = slot_of(event->gdevice.which);
        const int spare = spare_of(event->gdevice.which);
        if (slot >= 0)
            close_pad(slot);
        if (spare >= 0)
            spare_close(spare);
        return;
    }
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_GAMEPAD_BUTTON_UP: {
        const int slot = slot_of(event->gbutton.which);
        const int spare = spare_of(event->gbutton.which);
        const int index = pad_index((SDL_GamepadButton)event->gbutton.button);
        if (slot >= 0 && index >= 0)
            emit_pad(slot, index, event->gbutton.down);
        if (spare >= 0 && index >= 0)
            spare_key(&spares[spare], IN_SeatMenuIndex(spares[spare].layout, index), event->gbutton.down);
        return;
    }
    case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
        const int slot = slot_of(event->gaxis.which);
        const int spare = spare_of(event->gaxis.which);
        if (slot >= 0)
            gamepad_axis(slot, event->gaxis.axis, event->gaxis.value);
        if (spare >= 0)
            spare_axis(&spares[spare], event->gaxis.axis, event->gaxis.value);
        return;
    }
    default:
        return;
    }
}

/**
 * Releases every button a device holds, since the window does not see its release.
 */
static void focus_lost(void)
{
    wheel_rest = 0;
    for (size_t i = held_count; i-- > 0;)
        if (!scripted(held[i]))
            emit_button(held[i].device, held[i].code, false);
}

/**
 * Translates one SDL event and queues the input events it makes.
 * @param event The event as SDL delivered it.
 */
void IN_SdlEvent(const SDL_Event *event)
{
    if (!event)
        return;
    screen_tapped(event);
    if (IN_TapEvent(event) || IN_TouchEvent(event))
        return;
    switch (event->type) {
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
        key_event(&event->key);
        return;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        mouse_button_event(&event->button);
        return;
    case SDL_EVENT_MOUSE_MOTION:
        mouse_motion_event(&event->motion);
        return;
    case SDL_EVENT_MOUSE_WHEEL:
        IN_SeatInputKeyboard(0);
        if (isfinite(event->wheel.y))
            wheel_travel(event->wheel.y);
        return;
    case SDL_EVENT_TEXT_INPUT:
        text_typed(event->text.text);
        return;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        focus_lost();
        return;
    default:
        gamepad_event(event);
        return;
    }
}

/**
 * Queues one event made by the plugin, such as a scripted press of the scenario runner.
 * @param event The event to queue.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for no event or a value or delta that is not finite, or MOTECH_ERR_FULL.
 */
int IN_SdlPush(const MoTechInputEvent *event)
{
    if (!event)
        return MOTECH_ERR_INVALID;
    const int status = queue(event);
    if (status == MOTECH_OK && event->type == MOTECH_INPUT_BUTTON)
        track(event->device, event->code, event->value != 0.0f);
    return status;
}

/**
 * Takes the oldest queued event.
 * @param out Receives the event.
 * @return 1 when an event was written, 0 when the ring is empty.
 */
int IN_SdlPop(MoTechInputEvent *out)
{
    const size_t tail = atomic_load_explicit(&ring_tail, memory_order_relaxed);
    if (!out || tail == atomic_load_explicit(&ring_head, memory_order_acquire))
        return 0;
    *out = ring[tail];
    atomic_store_explicit(&ring_tail, (tail + 1) % RING_SIZE, memory_order_release);
    return 1;
}

/**
 * Lists a release event for every button that is held down.
 * @param out Receives up to capacity events.
 * @param capacity Size of out.
 * @return The number of events written.
 */
size_t IN_SdlHeld(MoTechInputEvent *out, size_t capacity)
{
    size_t count = 0;
    for (size_t i = 0; out && i < held_count && count < capacity; ++i)
        out[count++] = (MoTechInputEvent){.type = MOTECH_INPUT_BUTTON, .device = held[i].device, .code = held[i].code};
    return count;
}

/**
 * Counts the events dropped because the ring was full.
 * @return The number dropped since start.
 */
unsigned IN_SdlDropped(void)
{
    return atomic_load(&dropped);
}

/**
 * Lists the connected gamepads a player may take.
 * @param count Receives the number of ids.
 * @return The ids, which the caller frees with SDL_free, or nullptr with the SDL error set.
 */
static SDL_JoystickID *pad_ids(int *count)
{
    SDL_JoystickID *ids = SDL_GetGamepads(count);
    if (!ids)
        return nullptr;
    int kept = 0;
    for (int i = 0; i < *count; ++i)
        if (!IN_RunnerRefuses(ids[i]))
            ids[kept++] = ids[i];
    *count = kept;
    return ids;
}

/**
 * Opens as a spare every connected gamepad a change of seats left without a player.
 */
static void keep_spares(void)
{
    int count = 0;
    SDL_JoystickID *ids = pad_ids(&count);
    if (!ids) {
        IN_Log(MOTECH_LOG_ERROR, "cannot list the gamepads: %s", SDL_GetError());
        return;
    }
    for (int i = 0; i < count; ++i)
        spare_open(ids[i]);
    SDL_free(ids);
}

/**
 * Opens every connected gamepad that no slot holds yet.
 * @return The number of pads opened.
 */
int IN_SdlScan(void)
{
    if (!SDL_WasInit(SDL_INIT_GAMEPAD))
        return 0;
    int count = 0;
    SDL_JoystickID *ids = pad_ids(&count);
    if (!ids) {
        IN_Log(MOTECH_LOG_ERROR, "cannot list the gamepads: %s", SDL_GetError());
        return 0;
    }
    int opened = 0;
    for (int i = 0; i < count; ++i)
        opened += open_pad(ids[i]);
    SDL_free(ids);
    return opened;
}

/**
 * Moves the pads of the players past the first down over an empty slot, so the players plugged in stay in a row.
 * @return MOTECH_OK, or the refusal of a pad that did not open again.
 */
static int close_gaps(void)
{
    for (int slot = 1; slot < IN_PLAYERS; ++slot) {
        int from = slot;
        while (from < IN_PLAYERS && !pads[from].pad)
            ++from;
        if (from == slot)
            continue;
        if (from == IN_PLAYERS)
            return MOTECH_OK;
        const SDL_JoystickID id = pads[from].id;
        close_pad(from);
        const int status = open_pad_in(slot, id);
        if (status != MOTECH_OK)
            return status;
    }
    return MOTECH_OK;
}

/**
 * Plugs a player in on the first connected pad no player holds, or takes the pad of a player away. The players above a
 * player that left move down.
 * @param player Zero based player from 1 on. The first player is always plugged in.
 * @param on True to plug the player in.
 * @return MOTECH_OK, also when the player is in that state already, MOTECH_ERR_INVALID for the first player or a player
 * out of range, MOTECH_ERR_NOT_FOUND when no pad is free, or the refusal of the pad.
 */
int IN_SdlSeatPlug(int player, bool on)
{
    if (player < 1 || player >= IN_PLAYERS)
        return MOTECH_ERR_INVALID;
    if ((pads[player].pad != nullptr) == on)
        return MOTECH_OK;
    if (!on) {
        close_pad(player);
        const int closed = close_gaps();
        keep_spares();
        return closed;
    }
    int count = 0;
    SDL_JoystickID *ids = pad_ids(&count);
    if (!ids) {
        IN_Log(MOTECH_LOG_ERROR, "cannot list the gamepads: %s", SDL_GetError());
        return MOTECH_ERR_IO;
    }
    int status = MOTECH_ERR_NOT_FOUND;
    for (int i = 0; i < count && status == MOTECH_ERR_NOT_FOUND; ++i)
        if (slot_of(ids[i]) < 0)
            status = open_pad_in(player, ids[i]);
    SDL_free(ids);
    return status;
}

/**
 * Steps through a ring of choices.
 * @param at The choice that holds, or -1 for none.
 * @param choices The number of choices.
 * @param delta Minus one or one.
 * @return The next choice, the same one when there is no other.
 */
static int next_choice(int at, int choices, int delta)
{
    if (choices == 0)
        return at;
    if (at < 0)
        return delta < 0 ? choices - 1 : 0;
    const int offset = delta < 0 ? choices - 1 : 1;
    return (at + offset) % choices;
}

/**
 * Finds a pad in a list.
 * @param ids The list.
 * @param count Its length.
 * @param id The pad, 0 for none.
 * @return The last place it stands at, or -1.
 */
static int listed_at(const SDL_JoystickID *ids, int count, SDL_JoystickID id)
{
    int at = -1;
    for (int i = 0; id && i < count; ++i)
        if (ids[i] == id)
            at = i;
    return at;
}

/**
 * Gives a player another pad. A pad another player holds changes places with the pad of this player.
 * @param player Zero based player.
 * @param own The pad of the player, 0 for none.
 * @param wanted The pad to take, 0 for none.
 * @return MOTECH_OK or the refusal of a pad.
 */
static int swap_pads(int player, SDL_JoystickID own, SDL_JoystickID wanted)
{
    const int holder = wanted ? slot_of(wanted) : -1;
    if (own)
        close_pad(player);
    if (holder >= 0)
        close_pad(holder);
    int status = wanted ? open_pad_in(player, wanted) : MOTECH_OK;
    if (status == MOTECH_OK && holder >= 0 && own)
        status = open_pad_in(holder, own);
    if (status == MOTECH_OK)
        status = close_gaps();
    keep_spares();
    return status;
}

/**
 * Turns the input of a player to the next connected one. The first player also has the keyboard and mouse alone, which
 * frees its pad. A pad another player holds changes places with the pad of this player.
 * @param player Zero based player.
 * @param delta Minus one or one.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a player or delta out of range, MOTECH_ERR_NOT_FOUND when there is no other
 * input, or the refusal of a pad.
 */
int IN_SdlSeatTurn(int player, int delta)
{
    const bool step = delta == 1 || delta == -1;
    if (!player_valid(player) || !step)
        return MOTECH_ERR_INVALID;
    int count = 0;
    SDL_JoystickID *ids = pad_ids(&count);
    if (!ids) {
        IN_Log(MOTECH_LOG_ERROR, "cannot list the gamepads: %s", SDL_GetError());
        return MOTECH_ERR_IO;
    }
    /* Choice 0 of the first player is the keyboard and mouse alone, so its pads start one later. */
    const int first_pad = player == 0 ? 1 : 0;
    const int choices = count + first_pad;
    const SDL_JoystickID own = pads[player].pad ? pads[player].id : 0;
    const int at = listed_at(ids, count, own) + first_pad;
    const int next = next_choice(at, choices, delta);
    const SDL_JoystickID wanted = next >= first_pad && next < choices ? ids[next - first_pad] : 0;
    SDL_free(ids);
    return next == at ? MOTECH_ERR_NOT_FOUND : swap_pads(player, own, wanted);
}

/**
 * Tests a player slot for a connected gamepad.
 * @param player Zero based player.
 * @return True when a pad is open in the slot.
 */
bool IN_SdlPadConnected(int player)
{
    return player_valid(player) && pads[player].pad && SDL_GamepadConnected(pads[player].pad);
}

/**
 * Tests a player slot for a rumble motor.
 * @param player Zero based player.
 * @return True when the pad of the slot reports a rumble motor.
 */
bool IN_SdlRumblePresent(int player)
{
    return IN_SdlPadConnected(player) &&
           SDL_GetBooleanProperty(SDL_GetGamepadProperties(pads[player].pad), SDL_PROP_GAMEPAD_CAP_RUMBLE_BOOLEAN, false);
}

/**
 * Names the pad of a player slot.
 * @param player Zero based player.
 * @return The name SDL gives the pad, or nullptr for an empty slot.
 */
const char *IN_SdlPadName(int player)
{
    return player >= 0 && player < IN_PLAYERS && pads[player].pad ? SDL_GetGamepadName(pads[player].pad) : nullptr;
}

/**
 * Tells whether the pad of a slot is the one virtual pad a vibration test named.
 * @param slot Player slot.
 * @return True when the slot holds a pad of that name.
 */
static bool named_pad(int slot)
{
    return pads[slot].pad && IN_RunnerNames(slot, SDL_GetGamepadVendor(pads[slot].pad), SDL_GetGamepadProduct(pads[slot].pad));
}

/**
 * Tells whether the pad of a player slot may vibrate in an automatic run. Of several pads of the named make only the first
 * seated one does.
 * @param player Zero based player.
 * @return True for the named virtual pad.
 */
bool IN_SdlRunnerVibrates(int player)
{
    if (player < 0 || player >= IN_PLAYERS || !named_pad(player))
        return false;
    for (int below = 0; below < player; ++below)
        if (named_pad(below))
            return false;
    return true;
}

/**
 * Starts or stops rumble on the pad of a player slot.
 * @param player Zero based player.
 * @param strength 0.0 to 1.0, 0 stops the motor.
 * @param milliseconds Duration.
 * @return MOTECH_OK, also for a seat an automatic run keeps still, or a negative MoTechStatus.
 */
int IN_SdlRumble(int player, float strength, uint32_t milliseconds)
{
    const bool within = strength >= 0.0f && strength <= 1.0f;
    if (!player_valid(player) || !within)
        return MOTECH_ERR_INVALID;
    if (!IN_SdlPadConnected(player))
        return MOTECH_ERR_NOT_FOUND;
    if (IN_RunnerActive() && !IN_SdlRunnerVibrates(player))
        return MOTECH_OK;
    if (!IN_SdlRumblePresent(player))
        return MOTECH_ERR_UNSUPPORTED;
    uint16_t motor;
    const int status = IN_SeatMotor(player, strength, &motor);
    if (status != MOTECH_OK)
        return status;
    if (strength > 0.0f && motor == 0)
        return MOTECH_OK;
    if (!SDL_RumbleGamepad(pads[player].pad, motor, motor, milliseconds)) {
        IN_Log(MOTECH_LOG_ERROR, "rumble on player %d failed: %s", player + 1, SDL_GetError());
        return MOTECH_ERR_IO;
    }
    return MOTECH_OK;
}

/**
 * Applies the raw input row to the relative mouse of SDL. The hint is set only when the row changed.
 * @return True when SDL holds the state of the row.
 */
bool IN_SdlMouseRaw(void)
{
    static int applied = -1; /* the row SDL was last given, -1 before the first */
    static bool holds;
    const int raw = IN_TuneGet(0, IN_TUNE_MOUSE_RAW);
    if (raw == applied)
        return holds;
    applied = raw;
    holds = SDL_SetHint(SDL_HINT_MOUSE_RELATIVE_SYSTEM_SCALE, raw ? "0" : "1");
    if (!holds)
        IN_Log(MOTECH_LOG_ERROR, "SDL refuses raw input %d for the relative mouse", raw);
    return holds;
}

/**
 * Closes every pad and empties the ring.
 */
void IN_SdlShutdown(void)
{
    name_tapped = false;
    IN_SdlTextInput(false);
    for (int i = 0; i < IN_PLAYERS; ++i)
        if (pads[i].pad)
            close_pad(i);
    for (int i = 0; i < SPARE_PADS; ++i)
        if (spares[i].pad)
            spare_close(i);
    held_count = 0;
    wheel_rest = 0;
    atomic_store(&ring_tail, atomic_load(&ring_head));
}
