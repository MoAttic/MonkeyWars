/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Input plugin: SDL events into MoTechInputEvent, the shared input map, Controller Pak and rumble.
 */
#include "in_plugin.h"

#include <SDL3/SDL_keyboard.h>
#include <stdio.h>

#include "in_capture.h"
#include "in_keymap.h"
#include "in_life.h"
#include "in_log.h"
#include "in_map.h"
#include "in_pad.h"
#include "in_pak.h"
#include "in_rig.h"
#include "in_sdl.h"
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
 * Starts the frame: edges clear, console transitions release held keys and a changed bind table rebuilds the map.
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
            MoTechInputEvent releases[HELD_RELEASES_MAX];
            const size_t count = IN_SdlHeld(releases, HELD_RELEASES_MAX);
            for (size_t i = 0; i < count; ++i)
                motech_input_handle_event(map, &releases[i]);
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
 * Feeds one event to the binding capture first, then to the map or, while the console is open, to its line editor.
 * @param event The event just taken from the ring.
 */
static void feed(const MoTechInputEvent *event)
{
    if (IN_CaptureFeed(event))
        return;
    if (!motech_console_is_open(console)) {
        motech_input_handle_event(map, event);
        return;
    }
    if (event->type == MOTECH_INPUT_BUTTON && event->device == MOTECH_DEVICE_KEYBOARD && event->value != 0.0f) {
        if (event->code == KEY_ENTER)
            (void)motech_console_submit(console);
        else if (event->code == KEY_BACKSPACE)
            motech_console_input_backspace(console);
    }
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
    if (IN_SdlPop(event)) {
        feed(event);
        return 1;
    }
    IN_PadEndFrame();
    frame_open = false;
    return 0;
}

static const MoTechInputApi input_api = {.self = nullptr, .poll = poll};

/**
 * Builds the MoTech Input plugin descriptor backed by SDL3 input polling.
 * @return Plugin descriptor ready for motech_engine_register_plugin, or a descriptor of kind none when the plugin
 * could not be built, which the registry refuses.
 */
MoTechPluginInfo IN_Plugin(void)
{
    const MoTechPluginInfo info = {MOTECH_PLUGIN_INPUT, MOTECH_ABI_VERSION, "monkeywars-input", &input_api};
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
    if (status >= 0)
        status = IN_KeymapFactory(config);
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
    frame_open = scanned = console_was_open = false;
    signature = 0;
}
