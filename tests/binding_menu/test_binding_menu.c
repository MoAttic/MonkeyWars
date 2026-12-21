/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "ui/binding_menu.h"
#include "input/native_input.h"
#include "../test_check.h"
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_keyboard.h>
#include <stdlib.h>
#include <string.h>

#ifndef MENU_ARCHIVE_TEST
#define main binding_menu_game_entry
#include "../../code/sys/n64/game_entry.c"
#include "../console_host_stubs.h"
#undef main
#else
#include "ui/menu.h"
#include "sys/n64/native_controls.h"
#endif

/* Real binding module, commands, cvars and config serializer; only filesystem,
 * SDL key naming and event-driven capture seams are mocked. */
static char disk[16384];
static bool fail_write;
static unsigned writes;
void Sys_Log(const char *message) { (void)message; }
void Sys_Free(void *memory) { free(memory); }
bool Com_FSInit(Com_Filesystem *files, const char *directory) {
    snprintf(files->root, sizeof(files->root), "%s", directory);
    return true;
}
void Com_FSShutdown(Com_Filesystem *files) { files->root[0] = '\0'; }
bool Com_FSPath(const Com_Filesystem *files, const char *name, char *out, size_t capacity) {
    int length = snprintf(out, capacity, "%s/%s", files->root, name);
    return length >= 0 && (size_t)length < capacity;
}
void *Com_FSLoad(const Com_Filesystem *files, const char *name, size_t maximum, size_t *size) {
    (void)files;
    *size = 0;
    if (strcmp(name, COM_CONFIG) || !disk[0])
        return NULL;
    *size = strlen(disk);
    Test_Check(*size <= maximum, "config read bound");
    char *copy = malloc(*size + 1);
    Test_Check(copy != NULL, "config allocation");
    memcpy(copy, disk, *size + 1);
    return copy;
}
void *Sys_LoadFile(const char *path, size_t maximum, size_t *size) {
    (void)path;
    (void)maximum;
    *size = 0;
    return NULL;
}
bool Sys_WriteFile(const char *path, const void *buffer, size_t size) {
    Test_Check(!strcmp(path, "user/" COM_CONFIG), "single archive store");
    ++writes;
    if (fail_write)
        return false;
    Test_Check(size < sizeof(disk), "archive bound");
    memcpy(disk, buffer, size);
    disk[size] = '\0';
    return true;
}

static unsigned checks, cancels;
static unsigned __attribute__((unused)) starts;
static int capture_result;
static int __attribute__((unused)) capture_device, capture_kbm_starts, capture_kbm_motion;
static bool capture_available = true;
static NativeBind captured;
const char *SDL_GetScancodeName(SDL_Scancode code) {
    return code > 0 && code < SDL_SCANCODE_COUNT ? "test key" : "";
}
/* The binding console reads control names through these; the entry never runs a command here. */
SDL_Scancode SDL_GetScancodeFromName(const char *name) { (void)name; return SDL_SCANCODE_UNKNOWN; }
SDL_GamepadAxis SDL_GetGamepadAxisFromString(const char *name) { (void)name; return SDL_GAMEPAD_AXIS_INVALID; }
SDL_GamepadButton SDL_GetGamepadButtonFromString(const char *name) { (void)name; return SDL_GAMEPAD_BUTTON_INVALID; }
const char *SDL_GetGamepadStringForAxis(SDL_GamepadAxis axis) { (void)axis; return NULL; }
const char *SDL_GetGamepadStringForButton(SDL_GamepadButton button) { (void)button; return NULL; }
/* The game's profile and cheat calls the console reads: no profile in use and every cheat locked. */
int Award_Present(int profile) { (void)profile; return 0; }
int Award_Get(int profile, int bank, int index) { (void)profile; (void)bank; (void)index; return 0; }
void Award_Set(int profile, int bank, int index, int on) { (void)profile; (void)bank; (void)index; (void)on; }
int Cheat_IsOn(int i) { (void)i; return 0; }
void Cheat_Set(int i, int on) { (void)i; (void)on; }
int Cheat_Need(int i) { (void)i; return 0; }
int Cheat_Total(void) { return 0; }
int Cheat_Locked(int i) { (void)i; return 1; }
void Cheat_UnlockAll(void) {}
int native_input_capture_begin(int device) {
    ++starts;
    capture_device = device;
    return capture_available;
}
int native_input_capture_begin_kbm(int allow_motion) {
    ++starts;
    ++capture_kbm_starts;
    capture_device = NATIVE_DEV_KEYBOARD;
    capture_kbm_motion = allow_motion;
    return capture_available;
}
int native_input_capture_poll(NativeBind *out) {
    if (capture_result == 1)
        *out = captured;
    return capture_result;
}
void native_input_capture_cancel(void) { ++cancels; }
static void check(bool condition, const char *message) {
    ++checks;
    Test_Check(condition, message);
}
#ifdef MENU_ARCHIVE_TEST
static NativeBinds window_binds;
static In_BindingMenu *window_menu;
static SDL_EventFilter window_filter;
static void *window_filter_context;
static SDL_Keymod window_mods;
static int window_owner = NATIVE_EDIT_BINDINGS_PAGE;
NativeBinds *native_input_binds(void) { return &window_binds; }
/* The pads that play the first two ports. Ports 3 and 4 have none. */
static const char *window_pad[NATIVE_PLAYERS] = {"pad:aa:1", "pad:bb:1", "", ""};
int native_input_pad_label_swap(const char *pad_id) { (void)pad_id; return 0; }
const char *native_input_port_pad_id(int port) { return port >= 0 && port < NATIVE_PLAYERS ? window_pad[port] : ""; }
bool native_input_binds_commit(char *error, size_t capacity)
{
    if (In_BindingMenuRequest(window_menu, &window_binds, error, capacity)) return true;
    window_binds = window_menu->bindings->accepted;
    return false;
}
void native_bind_label(const NativeBind *bind, char *out, size_t capacity) { (void)bind; (void)out; (void)capacity; }
int native_look_current_scheme(int player) { (void)player; return 2; }
unsigned menu_take(MwuiOptions *now) { (void)now; return 0; }
MenuPresentation menu_presentation(void) { return (MenuPresentation){.owner = window_owner}; }
bool SDL_IsMainThread(void) { return true; }
bool SDL_AddEventWatch(SDL_EventFilter filter, void *context) { (void)filter; (void)context; return true; }
void SDL_RemoveEventWatch(SDL_EventFilter filter, void *context) { (void)filter; (void)context; }
bool SDL_GetEventFilter(SDL_EventFilter *filter, void **context)
{
    *filter = window_filter;
    *context = window_filter_context;
    return window_filter != NULL;
}
void SDL_SetEventFilter(SDL_EventFilter filter, void *context)
{
    window_filter = filter;
    window_filter_context = context;
}
SDL_Keymod SDL_GetModState(void) { return window_mods; }
static Uint64 window_ticks;
Uint64 SDL_GetTicks(void) { return window_ticks; }

/* The shim's device table and the controls store, as the window thread and the settings file hold them. */
static struct {
    NativeInputAssignLoadFn load;
    NativeInputAssignRequestFn request;
    int bound, locks, lock_state, sets, autos, buzzes, devices, plugs, plug_on, defaults, refreshes;
    char set_id[NATIVE_ASSIGN_ID_MAX], buzz_id[NATIVE_ASSIGN_ID_MAX], plug_id[NATIVE_ASSIGN_ID_MAX],
        defaults_id[NATIVE_ASSIGN_ID_MAX], heartbeat_id[NATIVE_ASSIGN_ID_MAX];
    int set_player;
    bool refuse;
    unsigned context, press;
    int match; /* the game's own report that a match is on */
    NativeInputDevice device[ASSIGNVIEW_ROWS];
} shim_assign;
/* A store holds every value in its range, as the real one does. */
static N64cControlSettings controls_store = {.mouse = {.sensitivity = 8}, .gamepad_default = {.look_sensitivity = 16}};
bool native_input_assign_bind(void *context, NativeInputAssignLoadFn load, NativeInputAssignRequestFn request)
{
    (void)context;
    shim_assign.load = load;
    shim_assign.request = request;
    shim_assign.bound++;
    return true;
}
unsigned menu_current(void) { return shim_assign.context; }
int menu_match_running(void) { return shim_assign.match; }
void native_input_match_lock(int locked)
{
    shim_assign.locks++;
    shim_assign.lock_state = locked;
}
int native_input_devices(NativeInputDevice *out, int capacity)
{
    const int count = shim_assign.devices < capacity ? shim_assign.devices : capacity;
    for (int i = 0; i < count; ++i) out[i] = shim_assign.device[i];
    return count;
}
int native_input_assign_is_auto(void) { return 1; }
unsigned native_input_last_pad_serial(void) { return shim_assign.press; }
const char *native_input_last_pad(void) { return "pad:aa:1"; }
bool native_input_assign_set(const char *id, int player, char *error, size_t capacity)
{
    shim_assign.sets++;
    snprintf(shim_assign.set_id, sizeof shim_assign.set_id, "%s", id);
    shim_assign.set_player = player;
    if (shim_assign.refuse) snprintf(error, capacity, "%s", "no such input");
    return !shim_assign.refuse;
}
bool native_input_assign_auto(char *error, size_t capacity)
{
    (void)error;
    (void)capacity;
    shim_assign.autos++;
    return true;
}
int native_input_identify(const char *id)
{
    shim_assign.buzzes++;
    snprintf(shim_assign.buzz_id, sizeof shim_assign.buzz_id, "%s", id);
    return 1;
}
static int shim_pulse_player;
void native_input_configure_pulse_player(int player)
{
    shim_pulse_player = player;
}
static int shim_heartbeat_player, shim_player_plugs, shim_player_plug_player, shim_player_plug_on, shim_gives,
    shim_give_player, shim_stages, shim_staged, shim_saves;
static char shim_give_id[NATIVE_ASSIGN_ID_MAX];
void native_input_focus_heartbeat(const char *id, int player)
{
    snprintf(shim_assign.heartbeat_id, sizeof shim_assign.heartbeat_id, "%s", id ? id : "");
    shim_heartbeat_player = player;
}
bool native_input_assign_player_plug(int player, bool on, char *error, size_t capacity)
{
    (void)error;
    (void)capacity;
    shim_player_plugs++;
    shim_player_plug_player = player;
    shim_player_plug_on = on;
    return true;
}
bool native_input_assign_player_give(int player, const char *id, char *error, size_t capacity)
{
    (void)error;
    (void)capacity;
    shim_gives++;
    shim_give_player = player;
    snprintf(shim_give_id, sizeof shim_give_id, "%s", id);
    return true;
}
void native_input_assign_stage(bool staged)
{
    shim_stages++;
    shim_staged = staged;
}
bool native_input_assign_save(char *error, size_t capacity)
{
    (void)error;
    (void)capacity;
    shim_saves++;
    shim_staged = 0;
    return true;
}
bool native_input_refresh_devices(void)
{
    shim_assign.refreshes++;
    return !shim_assign.refuse;
}
bool native_input_assign_plug(const char *id, int on, char *error, size_t capacity)
{
    (void)error;
    (void)capacity;
    shim_assign.plugs++;
    shim_assign.plug_on = on;
    snprintf(shim_assign.plug_id, sizeof shim_assign.plug_id, "%s", id);
    return true;
}
bool native_input_assign_defaults(const char *id, char *error, size_t capacity)
{
    (void)error;
    (void)capacity;
    shim_assign.defaults++;
    snprintf(shim_assign.defaults_id, sizeof shim_assign.defaults_id, "%s", id);
    return true;
}
void NativeControls_Get(N64cControlSettings *out) { *out = controls_store; }
bool NativeControls_Set(const N64cControlSettings *settings, char *why, size_t capacity)
{
    (void)why;
    (void)capacity;
    controls_store = *settings;
    return true;
}
N64cStoredPad *N64cControls_FindPad(N64cControlSettings *settings, const char *id)
{
    for (int i = 0; i < settings->pad_count; ++i)
        if (!strcmp(settings->pads[i].id, id)) return &settings->pads[i];
    return NULL;
}
N64cStoredPad *N64cControls_TouchPad(N64cControlSettings *settings, const char *id)
{
    for (int i = 0; i < settings->pad_count; ++i)
        if (!strcmp(settings->pads[i].id, id)) return &settings->pads[i];
    N64cStoredPad *pad = &settings->pads[settings->pad_count++];
    snprintf(pad->id, sizeof pad->id, "%s", id);
    pad->player = N64C_CTL_UNSET;
    return pad;
}
/* The settings store's Options staging (native_settings.c): this archive test saves through config.cfg at once. */
void NativeSettings_Stage(void) {}
void NativeSettings_Keep(Com_Context *common) { (void)common; }
bool NativeSettings_Dirty(Com_Context *common)
{
    (void)common;
    return false;
}
bool NativeSettings_Restore(Com_Context *common)
{
    (void)common;
    return false;
}
bool NativeSettings_Commit(Com_Context *common) { return Com_WriteConfig(common, COM_CONFIG); }
void NativeSettings_Discard(Com_Context *common) { (void)common; }
bool options_reload(void) { return true; }

static void assign_bridge_test(void)
{
    AssignView view;
    char error[96];
    NativeAssignStore store;
    check(shim_assign.bound >= 1 && shim_assign.load && shim_assign.request,
          "the menu registers the assignment store callbacks with the shim");

    /* The store callbacks carry the choices between the shim and the controls store. */
    memset(&controls_store, 0, sizeof controls_store);
    controls_store.mouse.sensitivity = 80;
    controls_store.gamepad_default.look_sensitivity = 16;
    controls_store.auto_assign = 0;
    controls_store.kbm_player = 2;
    N64cStoredPad *old = N64cControls_TouchPad(&controls_store, "pad:old:1");
    old->player = 3;
    N64cStoredPad *kept = N64cControls_TouchPad(&controls_store, "pad:aa:1");
    kept->player = 1;
    kept->settings.look_sensitivity = 9;
    check(shim_assign.load(NULL, &store) && !store.auto_assign && store.kbm_player == 2 && store.pad_count == 2 &&
              !strcmp(store.pad[1].id, "pad:aa:1") && store.pad[1].player == 1,
          "the load callback reads the stored assignment");
    store.auto_assign = 1;
    store.kbm_player = NATIVE_ASSIGN_UNSET;
    store.pad_count = 1;
    snprintf(store.pad[0].id, sizeof store.pad[0].id, "pad:aa:1");
    store.pad[0].player = 4;
    check(shim_assign.request(NULL, &store, error, sizeof error) && controls_store.auto_assign &&
              controls_store.kbm_player == N64C_CTL_UNSET && controls_store.pad_count == 2 &&
              controls_store.pads[1].player == 4 && controls_store.pads[1].settings.look_sensitivity == 9 &&
              controls_store.pads[0].player == N64C_CTL_UNSET,
          "the request callback writes the assignment and keeps each pad's other settings");

    /* The mailbox: a report each tick, an edit served on the window thread. */
    shim_assign.devices = 2;
    snprintf(shim_assign.device[0].id, sizeof shim_assign.device[0].id, "kbm");
    snprintf(shim_assign.device[0].name, sizeof shim_assign.device[0].name, "KEYBOARD AND MOUSE");
    shim_assign.device[0].player = 1;
    snprintf(shim_assign.device[1].id, sizeof shim_assign.device[1].id, "pad:aa:1");
    snprintf(shim_assign.device[1].name, sizeof shim_assign.device[1].name, "Pad A");
    shim_assign.device[1].player = 2;
    shim_assign.press = 7;
    shim_assign.context = MENU_MAIN;
    native_menu_take(NULL);
    In_NativeAssignNow(&view);
    check(view.count == 2 && !strcmp(view.row[1].id, "pad:aa:1") && !strcmp(view.row[1].name, "Pad A") &&
              view.row[1].player == 2 && view.automatic && !view.in_match && view.press == 7 &&
              !strcmp(view.focus, "pad:aa:1"),
          "the report lists the inputs, their players, the last pad pressed and that no match runs");
    check(In_NativeAssignAnswer(error, sizeof error) == ASK_NONE, "nothing asked, nothing answered");
    In_NativeAssignAsk(ASSIGN_ASK_SET, "pad:aa:1", 3);
    check(In_NativeAssignAnswer(error, sizeof error) == N64C_ASK_PENDING, "an edit waits for the window thread");
    native_menu_take(NULL);
    check(In_NativeAssignAnswer(error, sizeof error) == ASK_APPLIED && shim_assign.sets == 1 &&
              !strcmp(shim_assign.set_id, "pad:aa:1") && shim_assign.set_player == 3,
          "the window thread applies the edit once");
    shim_assign.refuse = true;
    In_NativeAssignAsk(ASSIGN_ASK_SET, "pad:aa:1", 3);
    native_menu_take(NULL);
    check(In_NativeAssignAnswer(error, sizeof error) == N64C_ASK_REFUSED && !strcmp(error, "no such input"),
          "a refusal carries the shim's reason");
    shim_assign.refuse = false;
    In_NativeAssignAsk(ASSIGN_ASK_AUTO, "", 0);
    native_menu_take(NULL);
    In_NativeAssignAsk(N64C_ASSIGN_ASK_IDENTIFY, "pad:aa:1", 0);
    native_menu_take(NULL);
    check(shim_assign.autos == 1 && shim_assign.buzzes == 1 && !strcmp(shim_assign.buzz_id, "pad:aa:1") &&
              In_NativeAssignAnswer(error, sizeof error) == ASK_APPLIED,
          "AUTO ASSIGN and a test of the pad reach the shim");
    In_NativeAssignAsk(ASSIGN_ASK_PLUG, "pad:aa:1", 1);
    native_menu_take(NULL);
    check(shim_assign.plugs == 1 && shim_assign.plug_on == 1 && !strcmp(shim_assign.plug_id, "pad:aa:1") &&
              In_NativeAssignAnswer(error, sizeof error) == ASK_APPLIED,
          "PLUGGED IN ON reaches the shim");
    In_NativeAssignAsk(ASSIGN_ASK_PLUG, "pad:aa:1", 0);
    native_menu_take(NULL);
    check(shim_assign.plugs == 2 && shim_assign.plug_on == 0, "PLUGGED IN OFF reaches the shim");
    In_NativeAssignAsk(N64C_ASSIGN_ASK_DEFAULTS, "pad:aa:1", 0);
    native_menu_take(NULL);
    check(shim_assign.defaults == 1 && !strcmp(shim_assign.defaults_id, "pad:aa:1"),
          "SET DEFAULT BINDINGS reaches the shim");
    In_NativeAssignAsk(ASSIGN_ASK_REFRESH, "", 0);
    native_menu_take(NULL);
    check(shim_assign.refreshes == 1 && In_NativeAssignAnswer(error, sizeof error) == ASK_APPLIED,
          "REFRESH INPUTS rescans devices through the shim");
    In_NativeAssignPulse("pad:aa:1", 3);
    native_menu_take(NULL);
    check(!strcmp(shim_assign.heartbeat_id, "pad:aa:1") && shim_heartbeat_player == 3,
          "Select Players forwards the pad and the player whose cadence it beats");
    In_NativeAssignPulse(NULL, 0);
    native_menu_take(NULL);
    check(!strcmp(shim_assign.heartbeat_id, ""), "Select Players cadence stops when cleared");

    /* The player first asks reach the shim at once, unstaged there: the Options session stages them as every Options
     * change, so Go Back keeps them with YES or puts them back with NO (APPLY CHANGES?). */
    In_NativeAssignAsk(N64C_ASSIGN_ASK_PLAYER_ON, "", 3);
    native_menu_take(NULL);
    check(shim_player_plugs == 1 && shim_player_plug_player == 3 && shim_player_plug_on && !shim_staged &&
              In_NativeAssignAnswer(error, sizeof error) == ASK_APPLIED,
          "PLUGGED IN ON of PLAYER 3 reaches the shim");
    In_NativeAssignAsk(ASSIGN_ASK_PLAYER_OFF, "", 3);
    native_menu_take(NULL);
    check(shim_player_plugs == 2 && shim_player_plug_player == 3 && !shim_player_plug_on && !shim_staged,
          "PLUGGED IN OFF of PLAYER 3 reaches the shim");
    In_NativeAssignAsk(N64C_ASSIGN_ASK_GIVE, "pad:aa:1", 2);
    native_menu_take(NULL);
    check(shim_gives == 1 && shim_give_player == 2 && !strcmp(shim_give_id, "pad:aa:1") && !shim_staged &&
              shim_stages == 0 && shim_saves == 0,
          "INPUT of PLAYER 2 reaches the shim with no staging of its own");

    /* The game says when a match is on, and the roster is fixed from that report to the one that ends it. The menu that
       is up decides nothing: a screen that leaves the main menu without a match (a quit, the Trials whoosh) changes
       nothing, and a match whose first report is already the pause menu is fixed all the same. */
    const int locks = shim_assign.locks;
    native_menu_take(NULL);
    check(shim_assign.locks == locks, "an open main menu changes nothing");
    shim_assign.context = 0;
    native_menu_take(NULL);
    In_NativeAssignNow(&view);
    check(shim_assign.lock_state == 0 && !view.in_match && shim_assign.locks == locks,
          "the main menu going away without a match leaves the roster free");
    shim_assign.match = 1;
    native_menu_take(NULL);
    In_NativeAssignNow(&view);
    check(shim_assign.lock_state == 1 && view.in_match && shim_assign.locks == locks + 1,
          "the game reporting a match fixes the roster");
    shim_assign.context = MENU_PAUSE;
    native_menu_take(NULL);
    check(shim_assign.lock_state == 1 && shim_assign.locks == locks + 1, "the pause menu is still the same match");
    shim_assign.context = MENU_MAIN;
    native_menu_take(NULL);
    check(shim_assign.lock_state == 1 && shim_assign.locks == locks + 1,
          "a menu in front of a running match does not end it");
    shim_assign.match = 0;
    native_menu_take(NULL);
    In_NativeAssignNow(&view);
    check(shim_assign.lock_state == 0 && !view.in_match && shim_assign.locks == locks + 2,
          "the game reporting the end frees the roster");

    /* Control settings mailbox and periodic pulse forwarding. */
    N64cControlSettings cfg;
    In_NativeControlSettingsNow(&cfg);
    cfg.gamepad_default.move_sensitivity = 24;
    cfg.gamepad_default.move_invert_x = 1;
    cfg.gamepad_default.look_invert_x = 1;
    In_NativeControlSettingsAsk(&cfg);
    check(In_NativeControlSettingsAnswer(error, sizeof error) == N64C_ASK_PENDING, "control settings edit waits for window thread");
    In_NativeControlPulse(2);
    native_menu_take(NULL);
    check(In_NativeControlSettingsAnswer(error, sizeof error) == ASK_APPLIED && shim_pulse_player == 2,
          "control settings edit applies and pulse player forwards to shim");
    N64cControlSettings after;
    In_NativeControlSettingsNow(&after);
    check(after.gamepad_default.move_sensitivity == 24 && after.gamepad_default.move_invert_x == 1 &&
              after.gamepad_default.look_invert_x == 1,
          "per stick settings survive through the controls store");
    In_NativeControlPulse(0);
    native_menu_take(NULL);
    check(shim_pulse_player == 0, "pulse stops when cleared");
}

static int native_request(ControlEdit edit, char error[96])
{
    native_controls_ask(&edit, DO_CONTROLS);
    native_menu_take(NULL);
    return In_NativeBindingMenuAnswer(error, 96);
}

int main(void)
{
    Com_Context common;
    In_Bindings host;
    In_BindingMenu menu;
    NativeBinds live, defaults, loaded;
    char game_field[COM_VALUE], error[96];
    native_binds_defaults(&defaults);
    live = defaults;
    check(Com_Init(&common, "user", "user") && In_BindingsInit(&host, &common, &live), "initialize existing game bindings");
    check(Com_WriteConfig(&common, COM_CONFIG), "persist a config written before menu bindings");
    Com_Shutdown(&common);
    check(Com_Init(&common, "user", "user") && In_BindingsInit(&host, &common, &live) &&
          In_BindingMenuInit(&menu, &host), "initialize menu bindings over an existing config");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    check(In_BindingMenuLoad(&menu, &live) && !memcmp(&live, &defaults, sizeof live), "existing config keeps new menu defaults");
    snprintf(game_field, sizeof game_field, "%s", Com_CvarFind(&common.cvars, "in_bind1_keyboard")->value);

    NativeBinds edited = live;
    const NativeBind key = {NATIVE_BIND_KEY, 0, SDL_SCANCODE_F7};
    const NativeBind pad = {NATIVE_BIND_PAD_AXIS, -1, SDL_GAMEPAD_AXIS_RIGHTY};
    const NativeBind mouse = {NATIVE_BIND_MOUSE_BUTTON, 0, SDL_BUTTON_MIDDLE};
    check(native_binds_set(&edited, 0, NATIVE_ACT_MENU_CONFIRM, 0, key) &&
          native_binds_set(&edited, 0, NATIVE_ACT_MENU_PAUSE, 2, pad) &&
          native_binds_set(&edited, 0, NATIVE_ACT_MENU_BACK, 4, mouse) &&
          native_binds_set(&edited, 0, NATIVE_ACT_MENU_UP, 1, (NativeBind){0}), "edit or clear each menu device");
    check(In_BindingMenuRequest(&menu, &edited, error, sizeof error), "save game and menu atomically");
    check(!strcmp(game_field, Com_CvarFind(&common.cvars, "in_bind1_keyboard")->value),
          "menu editing preserves the gameplay archive bytes");
    check(!Com_CvarSet(&common.cvars, "in_menuBind1", "corrupt"), "refuse a malformed menu field");
    fail_write = true;
    check(!In_BindingMenuRequest(&menu, &defaults, error, sizeof error) &&
          In_BindingMenuLoad(&menu, &loaded) && !memcmp(&loaded, &edited, sizeof loaded),
          "failed menu save leaves the live map and archive untouched");
    fail_write = false;
    Com_Shutdown(&common);

    live = defaults;
    check(Com_Init(&common, "user", "user") && In_BindingsInit(&host, &common, &live) &&
          In_BindingMenuInit(&menu, &host), "restart menu archive");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    check(In_BindingMenuLoad(&menu, &live) && !memcmp(&live, &edited, sizeof live), "reload rebinding for every menu device");
    window_menu = &menu;
    window_binds = live;
    In_NativeBindingMenuView(true);
    native_menu_take(NULL);
    check(window_filter != NULL, "binding editor installs its input filter");
    SDL_Event event = {.key = {.type = SDL_EVENT_KEY_DOWN, .scancode = SDL_SCANCODE_BACKSPACE}};
    check(!window_filter(window_filter_context, &event) && In_NativeBindingMenuTakeClear() &&
          !In_NativeBindingMenuTakeClear(), "Backspace clears once without routing Back");
    event.key.scancode = SDL_SCANCODE_DELETE;
    check(!window_filter(window_filter_context, &event) && In_NativeBindingMenuTakeClear(), "Delete clears");
    window_owner = 20013;
    check(window_filter(window_filter_context, &event) && !In_NativeBindingMenuTakeClear(),
          "confirmation keeps its own key handling");
    window_owner = NATIVE_EDIT_BINDINGS_PAGE;
    /* Pad X clears the focused cell as Delete does, once a press, and never reaches the menu. */
    event = (SDL_Event){.gbutton = {.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN, .button = SDL_GAMEPAD_BUTTON_WEST}};
    check(!window_filter(window_filter_context, &event) && In_NativeBindingMenuTakeClear() &&
          !In_NativeBindingMenuTakeClear(), "Pad X clears once without routing to the menu");
    event.gbutton.type = SDL_EVENT_GAMEPAD_BUTTON_UP;
    check(!window_filter(window_filter_context, &event) && !In_NativeBindingMenuTakeClear(), "releasing Pad X clears nothing");
    event = (SDL_Event){.gbutton = {.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN, .button = SDL_GAMEPAD_BUTTON_SOUTH}};
    check(window_filter(window_filter_context, &event) && !In_NativeBindingMenuTakeClear(),
          "the other pad buttons reach the menu");

    /* A capture counts four seconds on the monotonic clock and, with no input, expires so the page clears the cell. */
    capture_result = 0;
    window_ticks = 1000;
    check(!In_NativeBindingMenuCountdown(), "no countdown without a capture");
    check(In_NativeBindingMenuCapture(0, NATIVE_ACT_Z, 5), "editor requests mouse capture");
    native_menu_take(NULL);
    check(capture_kbm_starts > 0 && capture_kbm_motion == 0, "KBM capture disables motion for non-look actions");
    event = (SDL_Event){.gbutton = {.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN, .button = SDL_GAMEPAD_BUTTON_WEST}};
    check(window_filter(window_filter_context, &event) && !In_NativeBindingMenuTakeClear(),
          "Pad X is input, not a clear, while a capture runs");
    event = (SDL_Event){.button = {.type = SDL_EVENT_MOUSE_BUTTON_DOWN, .button = SDL_BUTTON_RIGHT}};
    window_mods = 0;
    check(window_filter(window_filter_context, &event), "a plain right click reaches the keyboard and mouse capture");
    native_menu_take(NULL);
    NativeBind replacement;
    check(In_NativeBindingMenuPoll(&replacement, error, sizeof error) == 0, "a right click no longer cancels the capture");
    static const struct { unsigned spent; int left; } counts[] = {
        {0, 4}, {999, 4}, {1000, 3}, {2000, 2}, {3000, 1}, {3999, 1},
    };
    for (size_t i = 0; i < sizeof counts / sizeof *counts; ++i) {
        window_ticks = 1000 + counts[i].spent;
        check(In_NativeBindingMenuCountdown() == counts[i].left &&
              In_NativeBindingMenuPoll(&replacement, error, sizeof error) == 0,
              "the countdown reads 4, 3, 2 and 1 whole seconds while the capture waits");
    }
    window_ticks = 1000 + BINDING_CAPTURE_MS;
    check(In_NativeBindingMenuPoll(&replacement, error, sizeof error) == BINDING_CAPTURE_EXPIRED &&
          !In_NativeBindingMenuCountdown(), "four seconds without input expire the capture");
    const unsigned cancelled = cancels;
    check(!In_NativeBindingMenuCapture(0, NATIVE_ACT_Z, 5), "no new capture before the window thread ends the expired one");
    native_menu_take(NULL);
    check(cancels == cancelled + 1 && In_NativeBindingMenuPoll(&replacement, error, sizeof error) == 0,
          "the window thread ends the expired capture once");
    check(In_NativeBindingMenuCapture(0, NATIVE_ACT_Z, 5), "editor requests a second capture");
    native_menu_take(NULL);
    check(In_NativeBindingMenuCountdown() == 4, "the second capture counts from four again");
    event = (SDL_Event){.button = {.type = SDL_EVENT_MOUSE_BUTTON_DOWN, .button = SDL_BUTTON_RIGHT}};
    check(window_filter(window_filter_context, &event), "a right click with no Shift binds the right mouse button");
    captured = (NativeBind){NATIVE_BIND_MOUSE_BUTTON, 0, SDL_BUTTON_RIGHT};
    capture_result = 1;
    native_menu_take(NULL);
    check(native_request((ControlEdit){.kind = CONTROL_CLEAR, .player = 0, .action = NATIVE_ACT_B, .slot = 4},
                         error) == ASK_APPLIED, "editor clears default right click before rebinding");
    check(In_NativeBindingMenuPoll(&replacement, error, sizeof error) == 1 &&
          native_request((ControlEdit){.kind = CONTROL_BIND, .player = 0, .action = NATIVE_ACT_Z, .slot = 5, .bind = replacement}, error) == ASK_APPLIED,
          "capture saves a gameplay mouse binding");
    /* Atomic cross-device KBM replacement clears the old keyboard slot while storing a mouse bind. */
    check(native_request((ControlEdit){.kind = CONTROL_BIND, .player = 0, .action = NATIVE_ACT_STICK_UP,
                                           .slot = 5, .has_replace = 1, .replace_slot = 0,
                                           .bind = {NATIVE_BIND_MOUSE_BUTTON, 0, 4}, .scheme = "kbm"},
                         error) == ASK_APPLIED &&
          window_binds.player[0].slot[NATIVE_ACT_STICK_UP][0].kind == NATIVE_BIND_NONE &&
          window_binds.player[0].slot[NATIVE_ACT_STICK_UP][5].kind == NATIVE_BIND_MOUSE_BUTTON &&
          window_binds.player[0].slot[NATIVE_ACT_STICK_UP][5].code == 4,
          "cross-device KBM replacement atomically clears old keyboard slot and writes mouse slot");
    check(native_request((ControlEdit){.kind = CONTROL_CLEAR, .player = 0, .action = NATIVE_ACT_MENU_CONFIRM},
                         error) == ASK_APPLIED, "editor clears a menu slot");
    check(native_request((ControlEdit){.kind = CONTROL_BIND, .player = 1, .action = NATIVE_ACT_Z, .slot = 3,
                                           .bind = {NATIVE_BIND_PAD_BUTTON, 0, SDL_GAMEPAD_BUTTON_TOUCHPAD}}, error) == ASK_APPLIED,
          "editor saves a second player's controller slot");
    NativeBinds before_reset = window_binds;
    check(native_request((ControlEdit){.kind = CONTROL_RESET, .player = 0}, error) == ASK_APPLIED &&
          !memcmp(&defaults.player[0], &window_binds.player[0], sizeof defaults.player[0]) &&
          !memcmp(&before_reset.player[1], &window_binds.player[1], sizeof before_reset.player[1]),
          "reset restores both contexts and preserves another player's slots");
    In_NativeBindingMenuView(false);
    native_menu_take(NULL);
    check(!window_filter, "closing removes the input filter");
    NativeBinds after_reset = window_binds;
    Com_Shutdown(&common);
    check(Com_Init(&common, "user", "user") && In_BindingsInit(&host, &common, &live) &&
          In_BindingMenuInit(&menu, &host), "restart after using the editor");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    check(In_BindingMenuLoad(&menu, &loaded) && !memcmp(&loaded, &after_reset, sizeof loaded),
          "editor changes and the player reset survive reload");
    /* A binding edited on one pad leaves the other pad, the keyboard and mouse and every player table unchanged, and the
     * scheme survives a restart through the controls store. */
    window_menu = &menu;
    window_binds = loaded;
    In_NativeBindingMenuView(true);
    const NativeBind home = {NATIVE_BIND_PAD_BUTTON, 0, SDL_GAMEPAD_BUTTON_MISC1};
    NativeBinds pre = window_binds;
    const unsigned staged_writes = writes;
    check(native_request((ControlEdit){.kind = CONTROL_BIND, .player = 0, .action = NATIVE_ACT_CUP, .slot = 3, .bind = home}, error) == ASK_APPLIED,
          "a pad slot edit on the first player is saved");
    check(writes == staged_writes && host.staging && host.unsaved,
          "an edit inside Game Bindings stays in memory and writes nothing to disk");
    const NativePadScheme *pad_a = native_binds_pad_find(&window_binds, "pad:aa:1");
    const NativePadScheme *pad_b = native_binds_pad_find(&window_binds, "pad:bb:1");
    check(pad_a && pad_a->map.slot[NATIVE_ACT_CUP][1].code == SDL_GAMEPAD_BUTTON_MISC1 &&
              pad_b && !memcmp(pad_b, native_binds_pad_find(&pre, "pad:bb:1"), sizeof *pad_b) &&
              !memcmp(window_binds.player, pre.player, sizeof pre.player),
          "the edit changes pad A only, not pad B, the keyboard and mouse or any player table");
    NativeBinds shown;
    In_NativeBindingMenuNow(&shown);
    check(shown.player[0].slot[NATIVE_ACT_CUP][3].code == SDL_GAMEPAD_BUTTON_MISC1 &&
              shown.player[1].slot[NATIVE_ACT_CUP][3].code != SDL_GAMEPAD_BUTTON_MISC1,
          "the page shows the scheme of the pad on each player");
    check(native_request((ControlEdit){.kind = CONTROL_BIND, .player = 2, .action = NATIVE_ACT_CUP, .slot = 3, .bind = home}, error) == N64C_ASK_REFUSED,
          "a player with no pad has no gamepad scheme to edit");
    check(native_request((ControlEdit){.kind = CONTROL_BIND, .player = 1, .action = NATIVE_ACT_CLEFT, .slot = 2,
                                           .bind = {NATIVE_BIND_PAD_BUTTON, 0, SDL_GAMEPAD_BUTTON_TOUCHPAD}}, error) == ASK_APPLIED &&
              native_binds_pad_find(&window_binds, "pad:bb:1")->map.slot[NATIVE_ACT_CLEFT][0].code == SDL_GAMEPAD_BUTTON_TOUCHPAD &&
              native_binds_pad_find(&window_binds, "pad:bb:1")->map.slot[NATIVE_ACT_Z][1].kind == NATIVE_BIND_NONE,
          "rebinding a held pad button inside one pad scheme auto-clears the old slot");
    NativeBinds after_edit = window_binds;
    check(writes == staged_writes, "refused and accepted edits alike leave the disk alone while the page is open");
    In_NativeBindingMenuView(false);
    native_menu_take(NULL);
    check(writes == staged_writes + 1 && !host.staging && !host.unsaved,
          "Go Back writes the staged edits to disk once");
    native_menu_take(NULL);
    check(writes == staged_writes + 1, "nothing is written again after the page closed");
    Com_Shutdown(&common);
    check(Com_Init(&common, "user", "user") && In_BindingsInit(&host, &common, &live) &&
          In_BindingMenuInit(&menu, &host), "restart after a pad edit");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    check(In_BindingMenuLoad(&menu, &loaded) && !memcmp(&loaded, &after_edit, sizeof loaded),
          "the pad scheme survives the restart");
    window_binds = loaded;
    In_NativeBindingMenuView(true);
    NativePadMap position;
    native_binds_pad_defaults(&position);
    check(native_request((ControlEdit){.kind = CONTROL_RESET, .player = 0}, error) == ASK_APPLIED, "reset of the first player is saved");
    const NativePadScheme *reset_a = native_binds_pad_find(&window_binds, "pad:aa:1");
    check(reset_a && !memcmp(&reset_a->map, &position, sizeof position) && native_binds_pad_find(&window_binds, "pad:bb:1"),
          "reset of the first player makes its pad's scheme the position defaults and leaves the other pad");
    In_NativeBindingMenuView(false);
    native_menu_take(NULL);
    N64cControlSettings kept;
    NativeControls_Get(&kept);
    N64cStoredPad *stored = N64cControls_FindPad(&kept, "pad:aa:1");
    check(stored && stored->bindings[0], "the store keeps the reset scheme");

    /* Scheme-targeted edits (GAME BINDINGS page): conflicts stay inside the focused scheme and reset touches only it. */
    In_NativeBindingMenuView(true);
    ControlEdit kbm_edit = {.kind = CONTROL_BIND, .player = 0, .action = NATIVE_ACT_A, .slot = 1,
                                .bind = {NATIVE_BIND_KEY, 0, SDL_SCANCODE_Y}, .scheme = "kbm"};
    check(native_request(kbm_edit, error) == ASK_APPLIED &&
              window_binds.player[0].slot[NATIVE_ACT_A][1].code == SDL_SCANCODE_Y,
          "scheme edit updates keyboard and mouse");
    ControlEdit kbm_dup = {.kind = CONTROL_BIND, .player = 0, .action = NATIVE_ACT_B, .slot = 1,
                               .bind = {NATIVE_BIND_KEY, 0, SDL_SCANCODE_Y}, .scheme = "kbm"};
    check(native_request(kbm_dup, error) == ASK_APPLIED &&
              window_binds.player[0].slot[NATIVE_ACT_B][1].code == SDL_SCANCODE_Y &&
              window_binds.player[0].slot[NATIVE_ACT_A][1].kind == NATIVE_BIND_NONE,
          "conflict inside keyboard and mouse scheme auto-clears the prior action");
    ControlEdit kbm_wrong = {.kind = CONTROL_BIND, .player = 0, .action = NATIVE_ACT_A, .slot = 2,
                                 .bind = home, .scheme = "kbm"};
    check(native_request(kbm_wrong, error) == N64C_ASK_REFUSED, "gamepad slot is refused on kbm scheme");
    ControlEdit pad_back_edit = {.kind = CONTROL_BIND, .player = 0, .action = NATIVE_ACT_B, .slot = 3,
                                     .bind = {NATIVE_BIND_PAD_BUTTON, 0, SDL_GAMEPAD_BUTTON_BACK}, .scheme = "pad:aa:1"};
    check(native_request(pad_back_edit, error) == ASK_APPLIED,
          "SDL_GAMEPAD_BUTTON_BACK binds and serializes cleanly without invalid pad control");
    ControlEdit pad_a_edit = {.kind = CONTROL_BIND, .player = 0, .action = NATIVE_ACT_Z, .slot = 3,
                                  .bind = home, .scheme = "pad:aa:1"};
    ControlEdit pad_b_edit = {.kind = CONTROL_BIND, .player = 1, .action = NATIVE_ACT_CDOWN, .slot = 3,
                                  .bind = home, .scheme = "pad:bb:1"};
    ControlEdit pad_off_edit = {.kind = CONTROL_BIND, .player = 0, .action = NATIVE_ACT_CLEFT, .slot = 3,
                                    .bind = home, .scheme = "pad:cc:1"};
    check(native_request(pad_a_edit, error) == ASK_APPLIED &&
              native_request(pad_b_edit, error) == ASK_APPLIED &&
              native_request(pad_off_edit, error) == ASK_APPLIED,
          "separate pad schemes including an unplugged pad accept the same button without cross scheme conflict");
    ControlEdit pad_a_dup = {.kind = CONTROL_BIND, .player = 0, .action = NATIVE_ACT_B, .slot = 3,
                                 .bind = home, .scheme = "pad:aa:1"};
    const NativePadScheme *pad_a_after_dup;
    check(native_request(pad_a_dup, error) == ASK_APPLIED &&
              (pad_a_after_dup = native_binds_pad_find(&window_binds, "pad:aa:1")) != NULL &&
              pad_a_after_dup->map.slot[NATIVE_ACT_B][1].code == SDL_GAMEPAD_BUTTON_MISC1 &&
              pad_a_after_dup->map.slot[NATIVE_ACT_Z][1].kind == NATIVE_BIND_NONE,
          "duplicate button inside one pad scheme auto-clears the prior action");
    ControlEdit pad_wrong = {.kind = CONTROL_BIND, .player = 0, .action = NATIVE_ACT_A, .slot = 0,
                                 .bind = {NATIVE_BIND_KEY, 0, SDL_SCANCODE_Y}, .scheme = "pad:aa:1"};
    check(native_request(pad_wrong, error) == N64C_ASK_REFUSED, "keyboard slot is refused on pad scheme");
    ControlEdit pad_a_reset = {.kind = CONTROL_RESET, .scheme = "pad:aa:1"};
    check(native_request(pad_a_reset, error) == ASK_APPLIED, "focused pad reset applies");
    const NativePadScheme *after_pad_reset_a = native_binds_pad_find(&window_binds, "pad:aa:1");
    const NativePadScheme *after_pad_reset_b = native_binds_pad_find(&window_binds, "pad:bb:1");
    check(after_pad_reset_a && !memcmp(&after_pad_reset_a->map, &position, sizeof position) &&
              after_pad_reset_b && after_pad_reset_b->map.slot[NATIVE_ACT_CDOWN][1].code == SDL_GAMEPAD_BUTTON_MISC1 &&
              window_binds.player[0].slot[NATIVE_ACT_B][1].code == SDL_SCANCODE_Y,
          "resetting pad A restores pad A only and leaves pad B and kbm untouched");
    ControlEdit kbm_reset = {.kind = CONTROL_RESET, .scheme = "kbm"};
    check(native_request(kbm_reset, error) == ASK_APPLIED, "focused kbm reset applies");
    after_pad_reset_b = native_binds_pad_find(&window_binds, "pad:bb:1");
    check(window_binds.player[0].slot[NATIVE_ACT_B][1].kind == NATIVE_BIND_NONE &&
              after_pad_reset_b && after_pad_reset_b->map.slot[NATIVE_ACT_CDOWN][1].code == SDL_GAMEPAD_BUTTON_MISC1,
          "resetting kbm restores kbm only and leaves pad schemes untouched");

    /* LOOK is a binding of its own: editing it changes the look slot and never reaches into the C button slots. */
    ControlEdit look_edit = {.kind = CONTROL_BIND, .player = 0, .action = NATIVE_ACT_LOOK_UP, .slot = 3,
                                 .bind = home, .scheme = "pad:aa:1"};
    check(native_request(look_edit, error) == ASK_APPLIED, "a LOOK edit applies");
    const NativePadScheme *looked = native_binds_pad_find(&window_binds, "pad:aa:1");
    check(looked && native_bind_equal(&looked->map.slot[NATIVE_ACT_LOOK_UP][1], &home) &&
              looked->map.slot[NATIVE_ACT_LOOK_UP][0].kind == NATIVE_BIND_PAD_AXIS &&
              looked->map.slot[NATIVE_ACT_CUP][0].kind == NATIVE_BIND_PAD_AXIS,
          "a LOOK edit leaves the right stick on its look slot and on the C button");

    /* The tuning the archive keeps comes from the store, each value checked and the refusal named. */
    N64cControlSettings tuning = {0};
    tuning.mouse.sensitivity = 80;
    tuning.gamepad_default.look_sensitivity = 16;
    NativeBinds *tuned = calloc(1, sizeof *tuned);
    check(tuned && In_BindingsTuningFromStore(tuned, &tuning, error, sizeof error) &&
              native_binds_tuning_get(tuned, NATIVE_TUNE_LOOK_SENSITIVITY) == 16 &&
              native_binds_tuning_get(tuned, NATIVE_TUNE_MOUSE_SENSITIVITY) == 8,
          "the archive takes the tuning of the store");
    tuning.mouse.sensitivity = 4;
    check(In_BindingsTuningFromStore(tuned, &tuning, error, sizeof error) &&
              native_binds_tuning_get(tuned, NATIVE_TUNE_MOUSE_SENSITIVITY) == 1,
          "fine sub integer mouse sensitivity clamps cleanly to archive minimum");
    tuning.mouse.sensitivity = 321;
    check(!In_BindingsTuningFromStore(tuned, &tuning, error, sizeof error) && strstr(error, "in_mouseSensitivity"),
          "a mouse sensitivity the archive refuses is named");
    tuning.mouse.sensitivity = 80;
    tuning.gamepad_default.move_dead_zone = 51;
    check(!In_BindingsTuningFromStore(tuned, &tuning, error, sizeof error) && strstr(error, "in_deadzone"),
          "a dead zone the archive refuses is named");
    free(tuned);
    In_NativeBindingMenuView(false);
    native_menu_take(NULL);

    /* A file with an edited gamepad template of an older build: a pad with no scheme of its own plays it. */
    NativeBinds old;
    native_binds_defaults(&old);
    check(native_binds_set(&old, 0, NATIVE_ACT_A, 2, (NativeBind){NATIVE_BIND_PAD_BUTTON, 0, SDL_GAMEPAD_BUTTON_WEST}), "an old edit");
    char field[COM_VALUE];
    In_BindingsFieldText(&old, 0, NATIVE_DEV_GAMEPAD, field);
    N64cControlSettings file;
    memset(&file, 0, sizeof file);
    snprintf(file.pad_template, sizeof file.pad_template, "%s", field);
    NativeControls_Set(&file, NULL, 0);
    NativeBinds from_file;
    check(In_BindingMenuLoad(&menu, &from_file) && from_file.has_template && !from_file.pad_count, "an edited template loads");
    NativePadMap played;
    native_binds_pad_map(&from_file, "pad:zz:1", 3, &played);
    check(played.slot[NATIVE_ACT_A][0].code == SDL_GAMEPAD_BUTTON_WEST && played.slot[NATIVE_ACT_B][0].code == SDL_GAMEPAD_BUTTON_EAST,
          "a pad with no scheme plays the edited template");
    /* A file with nothing edited gives the position default. */
    In_BindingsFieldText(&defaults, 0, NATIVE_DEV_GAMEPAD, field);
    snprintf(file.pad_template, sizeof file.pad_template, "%s", field);
    NativeControls_Set(&file, NULL, 0);
    check(In_BindingMenuLoad(&menu, &from_file) && !from_file.has_template, "a template that matches the factory is no edit");
    native_binds_pad_map(&from_file, "pad:zz:1", 3, &played);
    check(!memcmp(&played, &position, sizeof played), "a pad with nothing stored plays the position defaults");
    memset(&file, 0, sizeof file);
    NativeControls_Set(&file, NULL, 0);
    check(In_BindingMenuLoad(&menu, &from_file) && !from_file.has_template, "no template loads as none");

    /* A stored pad scheme matching the prior release's unedited factory defaults migrates to the current defaults,
     * while a stored scheme with a player edit is preserved verbatim. */
    NativePadMap prior = position;
    prior.slot[NATIVE_ACT_R][1] = (NativeBind){0};
    prior.slot[NATIVE_ACT_B][0] = (NativeBind){NATIVE_BIND_PAD_BUTTON, 0, SDL_GAMEPAD_BUTTON_EAST};
    prior.slot[NATIVE_ACT_B][1] = (NativeBind){NATIVE_BIND_PAD_AXIS, 1, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER};
    prior.slot[NATIVE_ACT_A][0] = (NativeBind){NATIVE_BIND_PAD_BUTTON, 0, SDL_GAMEPAD_BUTTON_SOUTH};
    prior.slot[NATIVE_ACT_CLEFT][1] = (NativeBind){NATIVE_BIND_PAD_BUTTON, 0, SDL_GAMEPAD_BUTTON_WEST};
    prior.slot[NATIVE_ACT_DLEFT][0] = (NativeBind){NATIVE_BIND_PAD_BUTTON, 0, SDL_GAMEPAD_BUTTON_DPAD_LEFT};
    prior.slot[NATIVE_ACT_DLEFT][1] = (NativeBind){0};
    prior.slot[NATIVE_ACT_DRIGHT][0] = (NativeBind){NATIVE_BIND_PAD_BUTTON, 0, SDL_GAMEPAD_BUTTON_DPAD_RIGHT};
    prior.slot[NATIVE_ACT_DRIGHT][1] = (NativeBind){0};
    NativePadMap custom = prior;
    custom.slot[NATIVE_ACT_Z][0] = home;
    memset(&file, 0, sizeof file);
    N64cStoredPad *old_pad = N64cControls_TouchPad(&file, "pad:old:1");
    N64cStoredPad *edited_pad = N64cControls_TouchPad(&file, "pad:edit:1");
    check(old_pad && edited_pad && In_BindingsPadText(&prior, old_pad->bindings, sizeof old_pad->bindings) &&
              In_BindingsPadText(&custom, edited_pad->bindings, sizeof edited_pad->bindings),
          "prior default and edited pad schemes serialize into the controls store");
    NativeControls_Set(&file, NULL, 0);
    check(In_BindingMenuLoad(&menu, &from_file) && !native_binds_pad_find(&from_file, "pad:old:1") &&
              native_binds_pad_find(&from_file, "pad:edit:1"),
          "unedited prior defaults migrate off the store while edited pad schemes stay");
    native_binds_pad_map(&from_file, "pad:old:1", 0, &played);
    check(!memcmp(&played, &position, sizeof played), "migrated pad plays the new defaults");
    native_binds_pad_map(&from_file, "pad:edit:1", 0, &played);
    check(played.slot[NATIVE_ACT_Z][0].code == SDL_GAMEPAD_BUTTON_MISC1, "edited pad keeps its custom binding");
    memset(&file, 0, sizeof file);
    NativeControls_Set(&file, NULL, 0);

    assign_bridge_test();
    Com_Shutdown(&common);
    printf("menu archive: %u checks\n", checks);
    return 0;
}
#else
static void replace(In_BindingMenu *menu, int player, int action, int slot, NativeBind bind) {
    check(In_BindingMenuCapture(menu, player, action, slot), "capture starts");
    check(capture_device == native_bind_slot_device(slot), "correct capture device");
    capture_result = 0;
    check(In_BindingMenuPoll(menu) == 0, "event reports waiting");
    capture_result = 1;
    captured = bind;
    check(In_BindingMenuPoll(menu) == 1 && menu->pending, "replacement pending");
}
static void *registered_context;
static NativeInputLoadFn registered_load;
static NativeInputRequestFn registered_request;
static bool refuse_registration;
static unsigned games, unbinds, watches;
static NativeBinds window_binds;
static In_BindingMenu *window_menu;
static N64cControlSettings controls_store = {.mouse = {.sensitivity = 8}, .gamepad_default = {.look_sensitivity = 16}};
NativeBinds *native_input_binds(void) { return &window_binds; }
int native_input_pad_label_swap(const char *pad_id) { (void)pad_id; return 0; }
const char *native_input_port_pad_id(int port) { (void)port; return ""; }
bool native_input_binds_commit(char *error, size_t capacity) {
    if (In_BindingMenuRequest(window_menu, &window_binds, error, capacity)) return true;
    window_binds = window_menu->bindings->accepted;
    return false;
}
void native_bind_label(const NativeBind *bind, char *out, size_t capacity) { (void)bind; (void)out; (void)capacity; }
int native_look_current_scheme(int player) { (void)player; return 2; }
unsigned menu_take(MwuiOptions *now) { (void)now; return 0; }
MenuPresentation menu_presentation(void) { return (MenuPresentation){0}; }
unsigned menu_current(void) { return 0; }
int menu_match_running(void) { return 0; }
bool mwui_console_is_open(void) { return false; }
bool native_input_assign_bind(void *context, NativeInputAssignLoadFn load, NativeInputAssignRequestFn request) {
    (void)context; (void)load; (void)request; return true;
}
void native_input_match_lock(int locked) { (void)locked; }
int native_input_devices(NativeInputDevice *out, int capacity) { (void)out; (void)capacity; return 0; }
int native_input_assign_is_auto(void) { return 1; }
unsigned native_input_last_pad_serial(void) { return 0; }
const char *native_input_last_pad(void) { return ""; }
bool native_input_assign_set(const char *id, int player, char *error, size_t capacity) {
    (void)id; (void)player; (void)error; (void)capacity; return true;
}
bool native_input_assign_auto(char *error, size_t capacity) { (void)error; (void)capacity; return true; }
int native_input_identify(const char *id) { (void)id; return 1; }
void native_input_configure_pulse_player(int player) { (void)player; }
void native_input_focus_heartbeat(const char *id, int player) { (void)id; (void)player; }
bool native_input_assign_player_plug(int player, bool on, char *error, size_t capacity) {
    (void)player; (void)on; (void)error; (void)capacity; return true;
}
bool native_input_assign_player_give(int player, const char *id, char *error, size_t capacity) {
    (void)player; (void)id; (void)error; (void)capacity; return true;
}
void native_input_assign_stage(bool staged) { (void)staged; }
bool native_input_assign_save(char *error, size_t capacity) { (void)error; (void)capacity; return true; }
bool native_input_refresh_devices(void) { return true; }
bool native_input_assign_plug(const char *id, int on, char *error, size_t capacity) {
    (void)id; (void)on; (void)error; (void)capacity; return true;
}
bool native_input_assign_defaults(const char *id, char *error, size_t capacity) {
    (void)id; (void)error; (void)capacity; return true;
}
void NativeControls_Get(N64cControlSettings *out) { *out = controls_store; }
bool NativeControls_Set(const N64cControlSettings *settings, char *why, size_t capacity) {
    (void)why; (void)capacity; controls_store = *settings; return true;
}
bool NativeControls_Write(NativeJson *document, const N64cControlSettings *settings) {
    (void)document; (void)settings; return false;
}
N64cStoredPad *N64cControls_FindPad(N64cControlSettings *settings, const char *id) {
    for (int i = 0; i < settings->pad_count; ++i)
        if (!strcmp(settings->pads[i].id, id)) return &settings->pads[i];
    return NULL;
}
N64cStoredPad *N64cControls_TouchPad(N64cControlSettings *settings, const char *id) {
    for (int i = 0; i < settings->pad_count; ++i)
        if (!strcmp(settings->pads[i].id, id)) return &settings->pads[i];
    N64cStoredPad *pad = &settings->pads[settings->pad_count++];
    snprintf(pad->id, sizeof pad->id, "%s", id);
    pad->player = N64C_CTL_UNSET;
    return pad;
}
NativeJson *NativeJson_Object(void) { return NULL; }
char *NativeJson_Dump(const NativeJson *value, int indent, size_t *length) {
    (void)value; (void)indent; (void)length; return NULL;
}
void NativeJson_Free(NativeJson *value) { (void)value; }
void Mods_Open(const char *user, const char *fs_game, ModSave save) { (void)user; (void)fs_game; (void)save; }
void Mods_Close(void) {}
void Mods_Follow(const char *fs_game) { (void)fs_game; }
bool NativeSettings_Load(Com_Context *common) { (void)common; return true; }
bool NativeSettings_Flush(void) { return true; }
void NativeSettings_Stage(void) {}
void NativeSettings_Keep(Com_Context *common) { (void)common; }
bool NativeSettings_Dirty(Com_Context *common) { (void)common; return false; }
bool NativeSettings_Restore(Com_Context *common) { (void)common; return false; }
bool NativeSettings_Commit(Com_Context *common) { (void)common; return true; }
void NativeSettings_Discard(Com_Context *common) { (void)common; }
bool options_reload(void) { return true; }
size_t language_count(void) { return 0; }
const char *language_code(int index) { (void)index; return NULL; }
int language_index(const char *code) { (void)code; return 0; }
size_t base_version_count(void) { return 0; }
const char *base_version_id(int index) { (void)index; return NULL; }
int base_version_index(const char *id) { (void)id; return 0; }
int advanced_video_clamp(AdvancedVideoField field, long value) {
    (void)field; return (int)value;
}
int advanced_video_parse(AdvancedVideoField field, const char *text) {
    (void)field; return text ? (int)strtol(text, NULL, 10) : 0;
}
bool n64c_advanced_video_validate(const AdvancedVideoSettings *requested, char *error, size_t capacity) {
    (void)requested; (void)error; (void)capacity; return true;
}
void n64c_advanced_video_commit(const AdvancedVideoSettings *settings) { (void)settings; }
void n64c_player_fov_commit(const int fov[MWUI_PLAYER_SLOTS]) { (void)fov; }
void n64c_brightness_commit(int brightness) { (void)brightness; }
void n64c_ui_filter_set(int mode) { (void)mode; }
bool n64c_output_apply(const OutputSettings *requested, OutputSettings *effective,
                       char *error, size_t capacity) {
    (void)error; (void)capacity; *effective = *requested; return true;
}
void n64c_boot_frame_output(const char *renderer, const char *adapter) { (void)renderer; (void)adapter; }
void n64c_boot_frame_audio(const char *device, const char *channels, const char *spatial) {
    (void)device; (void)channels; (void)spatial;
}
void control_scheme_set(int scheme) { (void)scheme; }
void settings_video_caps(unsigned available) { (void)available; }
bool SDL_GetEventFilter(SDL_EventFilter *filter, void **context) {
    *filter = NULL; *context = NULL; return false;
}
void SDL_SetEventFilter(SDL_EventFilter filter, void *context) { (void)filter; (void)context; }
SDL_Keymod SDL_GetModState(void) { return 0; }
Uint64 SDL_GetTicks(void) { return 0; }
bool SDL_RunOnMainThread(SDL_MainThreadCallback callback, void *userdata, bool wait_complete) {
    (void)callback; (void)userdata; (void)wait_complete; return true;
}
const InstGame inst_game = {.package = "test"};
bool Sys_CrashInstall(const Sys_CrashConfig *config) { (void)config; return true; }
bool Sys_CrashIsInstalled(void) { return false; }
int Sys_CrashHelperMain(int argc, char **argv, const Sys_CrashConfig *config) {
    (void)argc;
    (void)argv;
    (void)config;
    return -1;
}
void Sys_CrashUninstall(void) {}
bool Sys_CrashDetectHeadless(bool no_dialog, bool offscreen, bool capture) {
    (void)no_dialog;
    (void)offscreen;
    (void)capture;
    return true;
}
void Sys_CrashRecordCvars(const Com_Cvars *vars) { (void)vars; }
void Sys_CrashSetConfigExtra(const char *extra) { (void)extra; }
int Sys_ApplyCpuBudgetHints(ShimmyCpuBudget *out_budget) {
    (void)out_budget;
    return 0;
}
/* The Shimmy adapters game_entry.c calls: no install here, so the crash capture stays off. */
bool shimmy_uninstall_parse_args(int argc, char **argv, ShimmyUninstallArgs *args, char *err, size_t err_cap) {
    (void)argc;
    (void)argv;
    (void)err;
    (void)err_cap;
    *args = (ShimmyUninstallArgs){0};
    return true;
}
int shimmy_uninstall_main(const ShimmyGameDescriptor *desc, int argc, char **argv) {
    (void)desc;
    (void)argc;
    (void)argv;
    return -1;
}
const ShimmyGameDescriptor *inst_shimmy_game(void) {
    static const ShimmyGameDescriptor game = {.id = "test", .title = "Test"};
    return &game;
}
bool inst_shimmy_paths(const char *option, ShimmyPaths *paths, char *err, size_t err_size) {
    (void)option;
    (void)paths;
    snprintf(err, err_size, "no install in this test");
    return false;
}
int inst_shimmy_user_dir(const char *option, char *out, size_t capacity, char *err, size_t err_size) {
    (void)option;
    (void)err;
    (void)err_size;
    return snprintf(out, capacity, "user") >= (int)capacity ? -1 : 0;
}
int inst_user_prepare(const char *user) {
    (void)user;
    return 0;
}
const char *SDL_GetBasePath(void) { return "base"; }
int SDL_setenv_unsafe(const char *name, const char *value, int overwrite) {
    (void)name;
    (void)value;
    (void)overwrite;
    return 0;
}
char *SDL_GetPrefPath(const char *org, const char *app) {
    (void)org;
    (void)app;
    return NULL;
}
void SDL_free(void *memory) { free(memory); }
const char *SDL_GetError(void) { return "test error"; }
bool SDL_ShowSimpleMessageBox(SDL_MessageBoxFlags flags, const char *title, const char *message, SDL_Window *window) {
    (void)flags;
    (void)title;
    (void)message;
    (void)window;
    return true;
}
static unsigned events_subs;
bool SDL_InitSubSystem(SDL_InitFlags flags) {
    if (flags & SDL_INIT_EVENTS)
        ++events_subs;
    return true;
}
void SDL_QuitSubSystem(SDL_InitFlags flags) {
    if (flags & SDL_INIT_EVENTS)
        --events_subs;
}
bool SDL_IsMainThread(void) { return true; }
bool SDL_PushEvent(SDL_Event *event) { (void)event; return true; }
bool SDL_AddEventWatch(SDL_EventFilter filter, void *context) {
    (void)filter;
    (void)context;
    check(events_subs > 0, "event watch registered while SDL_INIT_EVENTS is held");
    ++watches;
    return true;
}
void SDL_RemoveEventWatch(SDL_EventFilter filter, void *context) {
    (void)filter;
    (void)context;
    --watches;
}
bool settings_bind(void *context, SettingsLoadFn load,
                       SettingsRequestFn request, SettingsObserveFn observe) {
    check(context && load && request && observe, "settings callbacks present");
    return true;
}
void settings_unbind(void) {}
/* The update check has its own tests (tests/update); the entry only registers and starts it. */
void notice_set(const char *line) { (void)line; }
bool Update_Register(Com_Cvars *vars) { return Com_CvarRegister(vars, UPDATE_ENABLE_CVAR, "0", COM_CVAR_ARCHIVE) != NULL; }
bool Update_Start(const Com_Cvars *vars, const char *local, UpdateFetchFn fetch, void *fetch_context,
                  UpdateNoticeFn notice, void *notice_context) {
    (void)vars;
    (void)local;
    (void)fetch;
    (void)fetch_context;
    (void)notice;
    (void)notice_context;
    return false;
}
bool n64c_display_apply(const DisplaySettings *requested, DisplaySettings *effective,
                        char *error, size_t capacity) {
    (void)error;
    (void)capacity;
    *effective = *requested;
    return true;
}
bool n64c_presentation_apply(const PresentationSettings *requested,
                             PresentationSettings *effective, char *error, size_t capacity) {
    (void)error;
    (void)capacity;
    *effective = *requested;
    return true;
}
bool native_input_host_bind(void *context, NativeInputLoadFn load, NativeInputRequestFn request) {
    check(context && load == In_BindingMenuLoad && request == In_BindingMenuRequest,
          "entry registers menu adapter callbacks");
    if (refuse_registration)
        return false;
    check(!registered_context, "single registered context");
    registered_context = context;
    window_menu = context;
    registered_load = load;
    registered_request = request;
    return true;
}
void native_input_host_unbind(void) {
    In_BindingMenu *menu = registered_context;
    check(menu && menu->bindings->common->files.root[0], "unbind precedes common teardown");
    registered_context = NULL;
    window_menu = NULL;
    registered_load = NULL;
    registered_request = NULL;
    ++unbinds;
}
/* The program runs in this process, as on Linux (os_posix_proc.c). */
int n64c_host_process_start(int argc, char **argv) {
    (void)argc;
    (void)argv;
    return -1;
}
/* game_entry.c sets the r_nativeWorld mode the game reads. The renderer owns it in the game, so this test stubs it. */
int R_WorldMode;
int R_GlyphMode; /* the r_nativeGlyph mode, set by game_entry.c in the game */
int native_game_main(int argc, char **argv) {
    (void)argc;
    (void)argv;
    ++games;
    In_BindingMenu *menu = registered_context;
    NativeBinds prior = {0}, requested;
    check(menu && registered_load(menu, &prior), "entry context alive inside game");
    requested = prior;
    requested.player[1].slot[NATIVE_ACT_A][0] = (NativeBind){NATIVE_BIND_KEY, 0, SDL_SCANCODE_Y};
    Com_Cvars vars = menu->bindings->common->cvars;
    char prior_disk[sizeof(disk)], error[COM_COMMAND_TEXT];
    strcpy(prior_disk, disk);
    fail_write = true;
    check(!registered_request(menu, &requested, error, sizeof(error)) && error[0] &&
          !strcmp(error, menu->error), "registered request reports persistence failure");
    check(!memcmp(&prior, menu->bindings->live, sizeof(prior)) &&
          !memcmp(&prior, &menu->bindings->accepted, sizeof(prior)) &&
          !memcmp(&vars, &menu->bindings->common->cvars, sizeof(vars)) &&
          !strcmp(disk, prior_disk), "registered refusal preserves accepted map, live map, cvars and file");
    fail_write = false;
    check(registered_request(menu, &requested, error, sizeof(error)) && !error[0] && !menu->error[0],
          "registered retry clears diagnostic");
    check(registered_load(menu, &prior) && !memcmp(&prior, &requested, sizeof(prior)),
          "registered load reads persisted replacement");
    fail_write = true;
    check(!In_BindingMenuUnbind(menu, 1, NATIVE_ACT_A, 0) && menu->error[0] &&
          !memcmp(&prior, menu->bindings->live, sizeof(prior)), "failed unbind preserves prior binding");
    fail_write = false;
    check(In_BindingMenuCapture(menu, 0, NATIVE_ACT_B, 0), "leave active capture for entry cleanup");
    return 0;
}

static void display_archive_round_trip(void) {
    for (int restarting = 0; restarting < 2; ++restarting) {
        Com_Context common;
        EntrySettings settings = {0};
        MwuiOptions options, effective;
        char error[COM_COMMAND_TEXT];
        check(Com_Init(&common, "user", "user") &&
              CL_ResolutionInit(&settings.resolution, &common, NULL, NULL) &&
              CL_FramerateInit(&settings.framerate, &common, 0, NULL, NULL, NULL, NULL) &&
              CL_FramerateInitDisplay(&common.cvars) &&
              register_native_settings(&common.cvars), "open display archive through the entry's adapters");
        Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
        check(load_settings(&settings, &options), "the entry loads the display archive");
        if (restarting) {
            check(options.display.aspect_ratio == ASPECT_4_3 && options.presentation.unlock == 1 &&
                  options.presentation.cap_policy == CAP_FIXED && options.presentation.cap_hz == 120 &&
                  options.presentation.vsync == 1, "fresh entry restores aspect ratio, cap and vsync");
        } else {
            check(options.display.aspect_ratio == ASPECT_AUTO && !Com_CvarSet(&common.cvars, CL_ASPECT_RATIO, "5"),
                  "aspect ratio defaults to AUTO and accepts only 0..4");
            observe_settings(&settings, &options);
            options.display.aspect_ratio = ASPECT_4_3;
            options.presentation = (PresentationSettings){.unlock = 1, .vsync = 1,
                .cap_policy = CAP_FIXED, .cap_hz = 120};
            fail_write = true;
            check(!request_settings(&settings, &options, &effective, error, sizeof error) &&
                  settings.effective.display.aspect_ratio == ASPECT_AUTO &&
                  !strcmp(Com_CvarFind(&common.cvars, CL_ASPECT_RATIO)->value, "0"),
                  "failed archive restores aspect ratio and its cvar");
            fail_write = false;
            check(request_settings(&settings, &options, &effective, error, sizeof error) &&
                  effective.display.aspect_ratio == ASPECT_4_3 && strstr(disk, "seta r_aspectRatio \"1\""),
                  "bound host saves effective aspect ratio 4:3 to config.cfg");
        }
        Com_Shutdown(&common);
    }
}

int main(void) {
    Com_Context common;
    In_Bindings host;
    In_BindingMenu menu;
    NativeBinds live, loaded;
    native_binds_defaults(&live);
    check(Com_Init(&common, "user", "user") && In_BindingsInit(&host, &common, &live), "host init");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    check(In_BindingMenuInit(&menu, &host), "adapter init");
    window_menu = &menu;
    check(!In_BindingMenuInit(NULL, &host) && !In_BindingMenuInit(&menu, NULL), "invalid init");
    check(In_BindingMenuLoad(&menu, &loaded) && !memcmp(&live, &loaded, sizeof(live)), "load callback");
    check(!In_BindingMenuApply(&menu) && menu.error[0], "apply needs replacement");
    check(!In_BindingMenuCapture(&menu, -1, 0, 0) && !In_BindingMenuCapture(&menu, 4, 0, 0) &&
          !In_BindingMenuCapture(&menu, 0, NATIVE_ALL_ACT_COUNT, 0), "target bounds");
    capture_available = false;
    check(!In_BindingMenuCapture(&menu, 0, 0, 0) && !menu.capturing, "unavailable capture");
    capture_available = true;
    NativeBinds before = live;
    replace(&menu, 0, NATIVE_ACT_A, 0, (NativeBind){NATIVE_BIND_KEY, 0, SDL_SCANCODE_Y});
    check(!memcmp(&before, &live, sizeof(live)) && writes == 0, "capture does not apply");
    check(!In_BindingMenuCapture(&menu, 0, 0, 0) && !In_BindingMenuUnbind(&menu, 0, 0, 0), "pending replacement guarded");
    check(Com_CommandAppend(&common.commands, "quit"), "queue unrelated command");
    Com_CommandBuffer queued = common.commands;
    check(In_BindingMenuApply(&menu) && !menu.pending && writes == 1, "keyboard apply saves once");
    check(!memcmp(&queued, &common.commands, sizeof(queued)) && common.running, "isolated command queue");
    check(live.player[0].slot[NATIVE_ACT_A][0].code == SDL_SCANCODE_Y &&
          !native_bind_equal(&before.player[0].slot[NATIVE_ACT_A][0], &live.player[0].slot[NATIVE_ACT_A][0]), "old slot replaced");
    Com_CommandClear(&common.commands);
    replace(&menu, 3, NATIVE_ACT_Z, 3, (NativeBind){NATIVE_BIND_PAD_AXIS, -1, SDL_GAMEPAD_AXIS_RIGHTX});
    check(In_BindingMenuApply(&menu) && writes == 2, "gamepad axis apply");
    before = live;
    Com_Cvars vars = common.cvars;
    char prior_disk[sizeof(disk)];
    strcpy(prior_disk, disk);
    replace(&menu, 0, NATIVE_ACT_B, 2, (NativeBind){NATIVE_BIND_PAD_BUTTON, 0, SDL_GAMEPAD_BUTTON_NORTH});
    fail_write = true;
    check(!In_BindingMenuApply(&menu) && menu.pending && menu.error[0], "save refusal visible and retryable");
    check(!memcmp(&before, &live, sizeof(live)) && !memcmp(&vars, &common.cvars, sizeof(vars)) &&
          !strcmp(prior_disk, disk), "save refusal preserves map cvars disk");
    fail_write = false;
    check(In_BindingMenuApply(&menu), "retry succeeds");
    before = live;
    unsigned prior_writes = writes;
    replace(&menu, 0, NATIVE_ACT_A, 0, (NativeBind){NATIVE_BIND_KEY, 0, SDL_SCANCODE_F10});
    check(!In_BindingMenuApply(&menu) && writes == prior_writes && !memcmp(&before, &live, sizeof(live)), "reserved key refused");
    In_BindingMenuCancel(&menu);
    replace(&menu, 0, NATIVE_ACT_A, 0, (NativeBind){NATIVE_BIND_PAD_BUTTON, 0, SDL_GAMEPAD_BUTTON_SOUTH});
    check(!In_BindingMenuApply(&menu) && writes == prior_writes, "wrong device refused");
    In_BindingMenuCancel(&menu);
    check(In_BindingMenuCapture(&menu, 0, 0, 0), "capture for cancellation");
    check(!In_BindingMenuCapture(&menu, 0, 0, 0), "busy capture refused");
    In_BindingMenuCancel(&menu);
    check(cancels == 1 && !menu.capturing && !menu.pending, "explicit cancel");
    check(In_BindingMenuCapture(&menu, 0, 0, 0), "capture for escape");
    capture_result = -1;
    check(In_BindingMenuPoll(&menu) == -1 && !menu.pending && menu.error[0], "escape cancels");
    check(In_BindingMenuUnbind(&menu, 0, NATIVE_ACT_A, 0) &&
          live.player[0].slot[NATIVE_ACT_A][0].kind == NATIVE_BIND_NONE, "unbind removes keyboard slot");
    check(In_BindingMenuUnbind(&menu, 3, NATIVE_ACT_Z, 3) &&
          live.player[3].slot[NATIVE_ACT_Z][3].kind == NATIVE_BIND_NONE, "unbind removes gamepad slot");
    replace(&menu, 0, NATIVE_ACT_A, 4, (NativeBind){NATIVE_BIND_MOUSE_BUTTON, 0, 1});
    check(In_BindingMenuApply(&menu) && live.player[0].slot[NATIVE_ACT_A][4].code == 1, "mouse capture applies");
    check(In_BindingMenuUnbind(&menu, 0, NATIVE_ACT_A, 4) &&
          live.player[0].slot[NATIVE_ACT_A][4].kind == NATIVE_BIND_NONE, "mouse unbind applies");
    NativeBind y_negative = {NATIVE_BIND_MOUSE_LOOK, -1, 1};
    replace(&menu, 0, NATIVE_ACT_LOOK_UP, 5, y_negative);
    check(In_BindingMenuApply(&menu) && native_bind_equal(&live.player[0].slot[NATIVE_ACT_LOOK_UP][5], &y_negative),
          "mouse Y negative axis capture applies to the second slot without losing its sign");
    before = live;
    NativeBinds invalid = live;
    ++invalid.deadzone;
    char error[64];
    check(!In_BindingMenuRequest(&menu, &invalid, error, sizeof(error)) && error[0] &&
          !memcmp(&before, &live, sizeof(live)), "callback refuses an unrepresentable deadzone without state change");
    check(!In_BindingMenuRequest(NULL, &live, error, sizeof(error)), "missing menu host");
    Com_Context restart;
    In_Bindings restarted;
    NativeBinds fresh;
    native_binds_defaults(&fresh);
    check(Com_Init(&restart, "user", "user") && In_BindingsInit(&restarted, &restart, &fresh), "fresh host init");
    Com_CommandExecute(&restart.commands, COM_COMMAND_QUEUE);
    check(In_BindingsApply(&restarted) && !memcmp(&live, &fresh, sizeof(live)), "restart reads same mapping from config.cfg");
    common.running = false;
    check(!In_BindingMenuApply(&menu) && !In_BindingMenuLoad(&menu, &loaded) &&
          !In_BindingMenuRequest(&menu, &live, error, sizeof(error)), "stopped host refuses");
    unsigned prior_cancels = cancels;
    char *argv[] = {"ragewars", "--pak", "on", NULL};
    check(binding_menu_game_entry(3, argv) == 0, "real entry completes successfully");
    check(games == 1 && unbinds == 1 && !registered_context && !watches && !events_subs &&
          cancels == prior_cancels + 1, "entry unbinds and cancels capture before return");
    refuse_registration = true;
    check(binding_menu_game_entry(3, argv) == 1 && games == 1 && unbinds == 1 && !watches && !events_subs,
          "registration refusal prevents game startup without unbinding another host");
    printf("binding_menu: %u checks passed; %u archive write attempts\n", checks, writes);
    display_archive_round_trip();
    return 0;
}
#endif
