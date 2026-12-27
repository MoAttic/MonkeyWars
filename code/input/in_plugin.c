/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Input plugin: SDL events into MoTechInputEvent, the shared input map, Controller Pak and rumble.
 */
#include "in_plugin.h"

#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_mouse.h>
#include <stdio.h>

#include "in_actions.h"
#include "in_capture.h"
#include "in_keymap.h"
#include "in_life.h"
#include "in_log.h"
#include "in_map.h"
#include "in_pad.h"
#include "in_pak.h"
#include "in_rig.h"
#include "in_script.h"
#include "in_sdl.h"
#include "in_seat.h"
#include "in_tune.h"
#include "motech/engine.h"
#include "sys/sys_engine.h"

enum { KEY_BACKSPACE = 8, KEY_ENTER = 13, HELD_RELEASES_MAX = 128 };

static MoTechInputMap *map;
static IN_MapIds ids;
static MoTechConfig *config;
static MoTechConsole *console;
static uint64_t signature;
static bool frame_open;
static bool scanned;
static bool console_was_open;
static uint32_t menu_edges_pending[IN_PLAYERS];
static uint32_t menu_keys_held[IN_PLAYERS]; /* one bit for each pad key a pad holds, in the layout of the menus */
static bool pointer_press_pending;
static bool pointer_move_pending;
static bool any_button_pending;
static MoTechPointerEvent pointer_queue[IN_POINTER_QUEUE];
static size_t pointer_count;
static uint64_t pointer_serial;

/**
 * Does nothing. A bound key runs its statement as a console command when pressed, and the held state of the
 * statement lives in the input map, which the plugin feeds from the same event before the engine routes it.
 * @param con The console.
 * @param user Unused.
 * @param argc Unused.
 * @param argv Unused.
 */
static void bind_command(MoTechConsole *con, void *user, int argc, const char *const *argv)
{
    (void)con;
    (void)user;
    (void)argc;
    (void)argv;
}

/**
 * Registers the console command of one bind statement.
 * @param name The statement text.
 * @return MOTECH_OK, or MOTECH_ERR_CONTRACT when the console refuses it.
 */
static int register_statement(const char *name)
{
    const int status = motech_console_register(console, name, bind_command, nullptr, "held input target, bound with the bind command");
    if (status < 0) {
        IN_Log(MOTECH_LOG_ERROR, "the console refuses the command %s: %s", name, motech_status_name(status));
        return MOTECH_ERR_CONTRACT;
    }
    return MOTECH_OK;
}

/**
 * Registers the console commands of every bind statement.
 * @return MOTECH_OK, or MOTECH_ERR_CONTRACT.
 */
static int register_statements(void)
{
    char name[40];
    for (int target = 0; target < IN_ACT_GAME_COUNT; ++target) {
        if (!IN_PadTargetCommand(target, name, sizeof name) || register_statement(name) < 0)
            return MOTECH_ERR_CONTRACT;
        for (int player = 0; player < IN_PLAYERS; ++player)
            if (!IN_TargetCommand(player, target, name, sizeof name) || register_statement(name) < 0)
                return MOTECH_ERR_CONTRACT;
    }
    for (int target = 0; target < IN_MENU_COUNT; ++target)
        if (!IN_MenuCommand(target, name, sizeof name) || register_statement(name) < 0)
            return MOTECH_ERR_CONTRACT;
    return MOTECH_OK;
}

/**
 * Frees the map after a failed build.
 */
static void abandon(void)
{
    motech_input_destroy(map);
    map = nullptr;
}

/**
 * Follows the pad keys each pad holds for the menu actions of its seat.
 * @param event Any event. One that is no menu key of a pad changes nothing.
 * @param down True to take presses, false to take releases.
 */
static void menu_keys_follow(const MoTechInputEvent *event, bool down)
{
    if (event->type != MOTECH_INPUT_BUTTON || event->device != MOTECH_DEVICE_GAMEPAD || (event->value != 0.0f) != down)
        return;
    const uint32_t owner = (event->code >> 8u) & 0xFFu, key = event->code & 0xFFu;
    if (owner < IN_PAD_MENU_SEAT || owner >= IN_PAD_MENU_SEAT + IN_PLAYERS || key >= IN_PAD_BUTTONS + IN_PAD_HALF_AXES)
        return;
    uint32_t *held = &menu_keys_held[owner - IN_PAD_MENU_SEAT];
    *held = down ? *held | (1u << key) : *held & ~(1u << key);
}

/**
 * Centres every analog and scripted stick on the map. An open console takes no axis event, so a stick held when it opens
 * would otherwise stay deflected, also after it is let go.
 */
static void centre_sticks(void)
{
    static const uint32_t axes[] = {
        IN_PAD_ANALOG_BASE + 0, IN_PAD_ANALOG_BASE + 1, IN_PAD_ANALOG_BASE + 2, IN_PAD_ANALOG_BASE + 3, /* SDL sticks */
        IN_PAD_SCRIPT_BASE + IN_ACT_STICK_RIGHT, IN_PAD_SCRIPT_BASE + IN_ACT_STICK_UP,
    };
    for (int player = 0; player < IN_PLAYERS; ++player)
        for (size_t i = 0; i < sizeof axes / sizeof axes[0]; ++i) {
            const MoTechInputEvent centre = {
                .type = MOTECH_INPUT_AXIS, .device = MOTECH_DEVICE_GAMEPAD, .code = IN_CODE_PAD(player, axes[i])};
            motech_input_handle_event(map, &centre);
        }
}

/**
 * Starts the frame: edges clear, console transitions release held keys and centre held sticks, and a changed bind table
 * rebuilds the map.
 */
static void frame_begin(void)
{
    if (!scanned) {
        scanned = true;
        (void)IN_SdlScan();
    }
    const bool open = motech_console_is_open(console);
    if (open != console_was_open) {
        console_was_open = open;
        SDL_Window *window = SDL_GetKeyboardFocus();
        if (window) {
            if (open)
                (void)SDL_StartTextInput(window);
            else
                (void)SDL_StopTextInput(window);
        }
        if (open) {
            IN_ClearMenuInputs();
            IN_PadClearPending();
            MoTechInputEvent releases[HELD_RELEASES_MAX];
            const size_t count = IN_SdlHeld(releases, HELD_RELEASES_MAX);
            for (size_t i = 0; i < count; ++i) {
                motech_input_handle_event(map, &releases[i]);
                menu_keys_follow(&releases[i], false);
            }
            centre_sticks();
        }
    }
    motech_input_begin_frame(map);
    IN_RigTick();
    const uint64_t now = IN_KeymapSignature(config);
    if (now != signature) {
        signature = now;
        const int status = IN_KeymapApply(config, map, &ids);
        if (status < 0)
            IN_Log(MOTECH_LOG_ERROR, "the binds are refused: %s", motech_status_name(status));
    }
    IN_PadBeginFrame();
    (void)IN_PakFlush(0);
}

/**
 * Queues one pointer event with the next serial and the pointer where the window holds it. A move that follows a queued
 * move replaces it, since only the newest position matters. A full queue refuses the event and names it on the log.
 * @param kind The event kind.
 * @param button The button of a press or release.
 * @param wheel The signed wheel notches of a wheel event, else 0.
 */
static void pointer_push(MoTechPointerEventKind kind, MoTechPointerButton button, int wheel)
{
    float x = 0.0f, y = 0.0f;
    (void)SDL_GetMouseState(&x, &y);
    const MoTechPointerEvent event = {.serial = ++pointer_serial, .kind = kind, .button = button, .point = {x, y}, .wheel = wheel};
    if (kind == MOTECH_POINTER_MOVE && pointer_count > 0 && pointer_queue[pointer_count - 1].kind == MOTECH_POINTER_MOVE) {
        pointer_queue[pointer_count - 1] = event;
        return;
    }
    if (pointer_count >= IN_POINTER_QUEUE) {
        IN_Log(MOTECH_LOG_ERROR, "the pointer queue is full and refuses event %llu", (unsigned long long)event.serial);
        return;
    }
    pointer_queue[pointer_count++] = event;
}

/**
 * Turns one mouse input event into the pointer events of the menus: a move, a primary press and release, a wheel notch
 * and a secondary press, which is back.
 * @param event The event the map just took.
 */
static void pointer_record(const MoTechInputEvent *event)
{
    if (event->device != MOTECH_DEVICE_MOUSE)
        return;
    if (event->type == MOTECH_INPUT_MOTION) {
        pointer_push(MOTECH_POINTER_MOVE, MOTECH_POINTER_PRIMARY, 0);
        return;
    }
    if (event->type != MOTECH_INPUT_BUTTON)
        return;
    const bool down = event->value != 0.0f;
    if (event->code == IN_KeymapMouseCode(SDL_BUTTON_LEFT))
        pointer_push(down ? MOTECH_POINTER_PRESS : MOTECH_POINTER_RELEASE, MOTECH_POINTER_PRIMARY, 0);
    else if (down && event->code == IN_KeymapMouseCode(SDL_BUTTON_RIGHT))
        pointer_push(MOTECH_POINTER_BACK, MOTECH_POINTER_SECONDARY, 0);
    else if (down && event->code == IN_CODE_WHEEL_UP)
        pointer_push(MOTECH_POINTER_WHEEL, MOTECH_POINTER_PRIMARY, 1);
    else if (down && event->code == IN_CODE_WHEEL_DOWN)
        pointer_push(MOTECH_POINTER_WHEEL, MOTECH_POINTER_PRIMARY, -1);
}

/**
 * Reads the menu actions every seat holds.
 * @param out Receives one bit for each IN_MenuTarget of each seat.
 */
static void menu_snapshot(uint32_t out[IN_PLAYERS])
{
    for (int seat = 0; seat < IN_PLAYERS; ++seat) {
        out[seat] = 0;
        for (int target = 0; target < IN_MENU_COUNT; ++target)
            if (IN_MenuDown(seat, target))
                out[seat] |= 1u << (unsigned)target;
    }
}

/**
 * Runs the bind of a gamepad button. The binds name a button of any pad, while the event also carries its player, so the
 * engine finds no bind for it and the plugin hands the config the button alone. The menu copy of a press and a scripted
 * press run nothing.
 * @param event Any event. One that is no button of a pad changes nothing.
 */
static void run_pad_bind(const MoTechInputEvent *event)
{
    if (event->type != MOTECH_INPUT_BUTTON || event->device != MOTECH_DEVICE_GAMEPAD)
        return;
    const uint32_t owner = (event->code >> 8u) & 0xFFu, key = event->code & 0xFFu;
    if (owner >= IN_PLAYERS || key >= IN_PAD_BUTTONS + IN_PAD_HALF_AXES)
        return;
    MoTechInputEvent button = *event;
    button.code = key;
    (void)motech_config_handle_input(config, &button);
}

/**
 * Tells whether a press only runs a console command. Such a press plays nothing and answers no prompt, so it does not end a bot
 * match that any button ends.
 * @param event A press.
 * @return True when its key is bound to console commands alone.
 */
static bool runs_command_alone(const MoTechInputEvent *event)
{
    MoTechInputSource source = {.type = MOTECH_INPUT_BUTTON, .device = event->device, .code = event->code};
    if (event->device == MOTECH_DEVICE_GAMEPAD) {
        const uint32_t owner = (event->code >> 8u) & 0xFFu, key = event->code & 0xFFu;
        source.code = key;
        /* The menu copy names the button by its meaning. The bind belongs to the button under the thumb. */
        if (owner >= IN_PAD_MENU_SEAT && owner < IN_PAD_MENU_SEAT + IN_PLAYERS)
            source.code = (uint32_t)IN_SeatMenuIndex(IN_SeatLayout((int)owner - IN_PAD_MENU_SEAT), (int)key);
    }
    return IN_KeymapCommandOnly(config, source);
}

/**
 * Feeds one event to the binding capture first, then to the map or, while the console is open, to its line editor.
 * @param event The event just taken from the ring.
 * @return True when the capture took the event, so the engine must not see it and run the bind of the key.
 */
static bool feed(const MoTechInputEvent *event)
{
    menu_keys_follow(event, false); /* a key let go is let go, whoever takes the event */
    if (IN_CaptureFeed(event))
        return true;
    if (!motech_console_is_open(console)) {
        uint32_t before[IN_PLAYERS], after[IN_PLAYERS];
        menu_snapshot(before);
        IN_PadDown pad_before;
        IN_PadSnapshot(&pad_before);
        motech_input_handle_event(map, event);
        menu_keys_follow(event, true);
        IN_PadLatch(&pad_before);
        menu_snapshot(after);
        for (int seat = 0; seat < IN_PLAYERS; ++seat)
            menu_edges_pending[seat] |= after[seat] & ~before[seat];
        if (event->type == MOTECH_INPUT_BUTTON && event->value != 0.0f) {
            if (!runs_command_alone(event))
                any_button_pending = true;
            if (event->device == MOTECH_DEVICE_MOUSE && event->code == IN_KeymapMouseCode(SDL_BUTTON_LEFT))
                pointer_press_pending = true;
            if (event->device == MOTECH_DEVICE_MOUSE &&
                (event->code == IN_CODE_WHEEL_UP || event->code == IN_CODE_WHEEL_DOWN))
                IN_PadWheel(event->code == IN_CODE_WHEEL_UP);
        } else if (event->type == MOTECH_INPUT_MOTION && event->device == MOTECH_DEVICE_MOUSE) {
            pointer_move_pending = true;
        }
        pointer_record(event);
        run_pad_bind(event);
        return false;
    }
    if (event->type == MOTECH_INPUT_BUTTON && event->device == MOTECH_DEVICE_KEYBOARD && event->value != 0.0f) {
        if (event->code == KEY_ENTER)
            (void)motech_console_submit(console);
        else if (event->code == KEY_BACKSPACE)
            motech_console_input_backspace(console);
    }
    return false;
}

/**
 * Hands out the next input event.
 * @param self Unused.
 * @param event Receives the event.
 * @return 1 when an event was written, 0 when the frame is drained.
 */
static int poll(void *self, MoTechInputEvent *event)
{
    (void)self;
    if (!map)
        return 0;
    if (!frame_open) {
        frame_open = true;
        frame_begin();
    }
    while (IN_SdlPop(event))
        if (!feed(event))
            return 1;
    IN_PadEndFrame();
    frame_open = false;
    return 0;
}

static const MoTechInputApi input_api = {.self = nullptr, .poll = poll};

/**
 * Builds the MoTech Input plugin descriptor backed by SDL3 input polling. The binds are the ones the config holds: the
 * owner of the engine runs IN_KeymapFactory and config.cfg before.
 * @return Plugin descriptor ready for motech_engine_register_plugin, or a descriptor of kind none when the plugin
 * could not be built, which the registry refuses.
 */
MoTechPluginInfo IN_Plugin(void)
{
    const MoTechPluginInfo info = {.table = {(uint32_t)sizeof(MoTechPluginInfo),
                                             ((uint32_t)MOTECH_ABI_MAJOR << 16u) | (uint32_t)MOTECH_ABI_MINOR},
                                   .kind = MOTECH_PLUGIN_INPUT,
                                   .api_size = sizeof input_api,
                                   .name = "monkeywars-input",
                                   .api = &input_api};
    if (map)
        return info;
    MoTechEngine *engine = Sys_Engine();
    if (!engine) {
        IN_Log(MOTECH_LOG_ERROR, "the Input plugin needs the engine and Sys_Main has not created it");
        return (MoTechPluginInfo){0};
    }
    config = motech_engine_config(engine);
    console = motech_engine_console(engine);
    map = motech_input_create();
    if (!map) {
        IN_Log(MOTECH_LOG_ERROR, "the input map could not be created");
        return (MoTechPluginInfo){0};
    }
    int status = IN_MapDefine(map, &ids);
    if (status >= 0)
        status = IN_KeymapInit();
    if (status >= 0)
        status = IN_TuneRegister(motech_engine_cvars(engine));
    if (status >= 0)
        status = IN_PakInit(motech_engine_cvars(engine), motech_engine_fs(engine));
    if (status >= 0)
        status = register_statements();
    for (int player = 0; status >= 0 && player < IN_PLAYERS; ++player)
        if (!IN_LookScheme(player, 2))
            status = MOTECH_ERR_CONTRACT;
    if (status < 0) {
        IN_Log(MOTECH_LOG_ERROR, "the Input plugin could not be built: %s", motech_status_name(status));
        abandon();
        return (MoTechPluginInfo){0};
    }
    IN_RigStart();
    return info;
}

/**
 * Returns the MoTech Input API table.
 * @return Pointer to the static MoTechInputApi table.
 */
const MoTechInputApi *IN_InputApi(void)
{
    return &input_api;
}

/**
 * Returns the shared MoTech input action and axis map.
 * @return Active MoTechInputMap pointer, or nullptr before initialization.
 */
MoTechInputMap *IN_Map(void)
{
    return map;
}

/**
 * Returns the ids of the shared map.
 * @return The ids, or nullptr before IN_Plugin built the map.
 */
const IN_MapIds *IN_Ids(void)
{
    return map ? &ids : nullptr;
}

/**
 * Gives the config that holds the binds.
 * @return The engine config, or nullptr before the plugin was built.
 */
MoTechConfig *IN_Config(void)
{
    return map ? config : nullptr;
}

/**
 * Triggers Rumble Pak haptic feedback for the given player slot.
 * @param player Zero based player index.
 * @param strength Normalized rumble strength from 0.0 to 1.0.
 * @param milliseconds Rumble duration in milliseconds.
 * @return MOTECH_OK on success or a negative MoTechStatus error code.
 */
int IN_Rumble(int player, float strength, uint32_t milliseconds)
{
    return IN_SdlRumble(player, strength, milliseconds);
}

bool IN_MenuDown(int seat, int target)
{
    static const int scripted[IN_MENU_COUNT] = {
        IN_ACT_DUP, IN_ACT_DDOWN, IN_ACT_DLEFT, IN_ACT_DRIGHT, IN_ACT_A, IN_ACT_B, IN_ACT_CUP,
    };
    if (!map || seat < 0 || seat >= IN_PLAYERS || target < 0 || target >= IN_MENU_COUNT)
        return false;
    return (menu_keys_held[seat] & IN_KeymapMenuPadKeys(target)) != 0u ||
           (seat == 0 && motech_input_action_down(map, ids.menu[target])) ||
           (IN_ScriptPresent(seat) && motech_input_action_down(map, ids.action[seat][scripted[target]]));
}

uint32_t IN_ConsumeMenuEdges(int seat)
{
    if (seat < 0 || seat >= IN_PLAYERS)
        return 0;
    const uint32_t edges = menu_edges_pending[seat];
    menu_edges_pending[seat] = 0;
    return edges;
}

bool IN_ConsumePointerPress(void)
{
    const bool pressed = pointer_press_pending;
    pointer_press_pending = false;
    return pressed;
}

bool IN_ConfirmPressed(void)
{
    bool pressed = pointer_press_pending;
    for (int seat = 0; seat < IN_PLAYERS; ++seat)
        pressed = pressed || (menu_edges_pending[seat] & (1u << (unsigned)IN_MENU_CONFIRM)) != 0u;
    return pressed;
}

bool IN_ConsumePointerMove(void)
{
    const bool moved = pointer_move_pending;
    pointer_move_pending = false;
    return moved;
}

bool IN_ConsumeAnyButtonPress(void)
{
    const bool pressed = any_button_pending;
    any_button_pending = false;
    return pressed;
}

size_t IN_DrainPointerEvents(MoTechPointerEvent *out, size_t capacity)
{
    size_t count = 0;
    if (out)
        count = capacity < pointer_count ? capacity : pointer_count;
    for (size_t i = 0; i < count; ++i)
        out[i] = pointer_queue[i];
    for (size_t i = count; i < pointer_count; ++i)
        pointer_queue[i - count] = pointer_queue[i];
    pointer_count -= count;
    return count;
}

void IN_ClearMenuInputs(void)
{
    pointer_count = 0; /* the serial keeps growing so a stream never sees one twice */
    for (int seat = 0; seat < IN_PLAYERS; ++seat)
        menu_edges_pending[seat] = 0;
    pointer_press_pending = false;
    pointer_move_pending = false;
    any_button_pending = false;
}

/**
 * Saves the Controller Pak cards, closes the gamepads and frees the input map.
 * The engine owner calls it once after the game mod shut down.
 */
void IN_Shutdown(void)
{
    if (IN_PakShutdown() < 0)
        IN_Log(MOTECH_LOG_ERROR, "a Controller Pak could not be saved at shutdown");
    IN_RigStop();
    IN_SdlShutdown();
    if (map)
        abandon();
    IN_ClearMenuInputs();
    for (int seat = 0; seat < IN_PLAYERS; ++seat)
        menu_keys_held[seat] = 0;
    IN_PadClearPending();
    frame_open = scanned = console_was_open = false;
    signature = 0;
}
