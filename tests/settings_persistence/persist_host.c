/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The settings host of the persistence test: code/sys/n64/game_entry.c itself (entry_main, the bound settings host,
 * the Controller Pak and mod saves), with binding_menu.c, in_bindings.c, the resolution and frame rate adapters, the
 * native settings store and the real seam (ui_menu.c) linked as the game links them. What is stubbed is what needs
 * a window or devices: the display and audio apply calls, the input adapter's device table (kept by the shim's own
 * assignment rules, native_assign.c) and capture, the crash reporter and the installer. */
#define main persist_game_entry_main
#include "../../code/sys/n64/game_entry.c"
#define CONSOLE_HOST_STUBS_REAL_MODEL
#include "../console_host_stubs.h"
#undef main
#include "input/native_assign.h"
#include "os/n64c_host.h"
#include "persist.h"
#include <time.h>

int Persist_GameEntryMain(int argc, char **argv) { return persist_game_entry_main(argc, argv); }

/* ---- the platform game_entry.c starts on ---- */
const InstGame inst_game = {.package = "monkeywars", .game = "monkeywars", .version = "0.0.0"};
bool Sys_CrashInstall(const Sys_CrashConfig *config)
{
    (void)config;
    return true;
}
bool Sys_CrashIsInstalled(void) { return true; }
int Sys_CrashHelperMain(int argc, char **argv, const Sys_CrashConfig *config)
{
    (void)argc;
    (void)argv;
    (void)config;
    return -1;
}
void Sys_CrashUninstall(void) {}
bool Sys_CrashDetectHeadless(bool no_dialog, bool offscreen, bool capture)
{
    (void)no_dialog;
    (void)offscreen;
    (void)capture;
    return true;
}
void Sys_CrashRecordCvars(const Com_Cvars *vars) { (void)vars; }
void Sys_CrashSetConfigExtra(const char *extra) { (void)extra; }
bool shimmy_uninstall_parse_args(int argc, char **argv, ShimmyUninstallArgs *args, char *err, size_t err_cap)
{
    (void)argc;
    (void)argv;
    (void)err;
    (void)err_cap;
    *args = (ShimmyUninstallArgs){0};
    return true;
}
int shimmy_uninstall_main(const ShimmyGameDescriptor *desc, int argc, char **argv)
{
    (void)desc;
    (void)argc;
    (void)argv;
    return -1;
}
const ShimmyGameDescriptor *inst_shimmy_game(void)
{
    static const ShimmyGameDescriptor game = {.id = "monkeywars", .title = "MonkeyWars"};
    return &game;
}
bool inst_shimmy_paths(const char *option, ShimmyPaths *paths, char *err, size_t err_size)
{
    (void)option;
    (void)paths;
    snprintf(err, err_size, "no install in this test");
    return false;
}
/* The user folder is the one --user-dir names, as a portable start takes it. */
int inst_shimmy_user_dir(const char *option, char *out, size_t capacity, char *err, size_t err_size)
{
    if (!option || !option[0]) {
        snprintf(err, err_size, "the test names its user folder");
        return -1;
    }
    return snprintf(out, capacity, "%s", option) >= (int)capacity ? -1 : 0;
}

/* ---- the window and audio device: what the host asks is what they realize ---- */
static int __attribute__((unused)) display_applies, output_applies, brightness_commits;
bool n64c_display_apply(const DisplaySettings *requested, DisplaySettings *effective, char *error,
                        size_t capacity)
{
    (void)error;
    (void)capacity;
    display_applies++;
    *effective = *requested;
    return true;
}
bool n64c_presentation_apply(const PresentationSettings *requested, PresentationSettings *effective,
                             char *error, size_t capacity)
{
    (void)error;
    (void)capacity;
    *effective = *requested;
    if (effective->cap_policy != CAP_FIXED) effective->cap_hz = 0;
    return true;
}
bool n64c_output_apply(const OutputSettings *requested, OutputSettings *effective, char *error,
                       size_t capacity)
{
    (void)error;
    (void)capacity;
    output_applies++;
    *effective = *requested;
    return true;
}
bool n64c_advanced_video_validate(const AdvancedVideoSettings *requested, char *error, size_t capacity)
{
    for (int i = 0; i < N64C_VIDEO_ADVANCED_FIELDS; ++i)
        if (advanced_video_clamp(i, requested->value[i]) != requested->value[i]) {
            snprintf(error, capacity, "settings: invalid %s", advanced_names[i]);
            return false;
        }
    return true;
}
void n64c_advanced_video_commit(const AdvancedVideoSettings *settings) { (void)settings; }
void n64c_player_fov_commit(const int fov[MWUI_PLAYER_SLOTS]) { (void)fov; }
void n64c_ui_filter_set(int mode) { (void)mode; }
void n64c_brightness_commit(int brightness)
{
    (void)brightness;
    brightness_commits++;
}
void n64c_boot_frame_output(const char *renderer, const char *adapter)
{
    (void)renderer;
    (void)adapter;
}
void n64c_boot_frame_audio(const char *device, const char *channels, const char *spatial)
{
    (void)device;
    (void)channels;
    (void)spatial;
}

/* ---- the mods: the list of two, and a choice saved through the host's own save (save_mod) on the main thread ---- */
static ModSave mod_save;
static int mod_selected, mod_pending = -1;
static const char *const mod_ids[] = {"", "arcade"};
static const char *const mod_names[] = {"Vanilla", "Arcade"};
void Mods_Open(const char *user, const char *fs_game, ModSave save)
{
    (void)user;
    mod_save = save;
    mod_selected = fs_game && !strcmp(fs_game, "arcade");
}
void Mods_Close(void) { mod_save = NULL; }
int Mods_Count(void) { return 2; }
const char *Mods_Name(int index) { return index >= 0 && index < 2 ? mod_names[index] : ""; }
int Mods_Current(void) { return mod_selected; }
void Mods_Select(int index)
{
    if (index >= 0 && index < 2 && index != mod_selected && mod_pending < 0) mod_pending = index;
}
bool Mods_Saving(void) { return mod_pending >= 0; }
void Mods_Follow(const char *fs_game) { mod_selected = fs_game && !strcmp(fs_game, mod_ids[1]); }

/* ---- the input adapter: the shim's own assignment rules over the devices the test plugs in ---- */
static NativeAssign assign;
static NativeBinds window_binds;
static void *assign_context;
static NativeInputAssignLoadFn __attribute__((unused)) assign_load_fn;
static NativeInputAssignRequestFn assign_request_fn;
static const char *device_names[NATIVE_ASSIGN_DEVICES];
static NativeBind next_capture;
static int capture_state; /* 0 idle, 1 waiting: the next poll reads next_capture */

/* The live table and the controls host bound to it, as code/input/native_input.c keeps them: a commit asks the host
 * (In_BindingMenuRequest, which saves) and a refusal puts the last accepted table back. */
static NativeBinds window_committed;
static void *controls_context;
static NativeInputLoadFn controls_load;
static NativeInputRequestFn controls_request;
NativeBinds *native_input_binds(void) { return &window_binds; }
bool native_input_host_bind(void *context, NativeInputLoadFn load, NativeInputRequestFn request)
{
    if (!context || !load || !request) return false;
    controls_context = context;
    controls_load = load;
    controls_request = request;
    native_binds_defaults(&window_binds);
    window_committed = window_binds;
    return true;
}
void native_input_host_unbind(void) { controls_context = NULL, controls_load = NULL, controls_request = NULL; }
/* The input start reads the host's table (load_config of the shim). */
static void controls_start(void)
{
    NativeBinds work = window_binds;
    if (controls_load && controls_load(controls_context, &work)) window_binds = window_committed = work;
}
bool native_input_binds_commit(char *error, size_t capacity)
{
    const NativeBinds requested = window_binds;
    if (controls_request && controls_request(controls_context, &requested, error, capacity)) {
        window_committed = requested;
        return true;
    }
    window_binds = window_committed;
    return false;
}
bool native_input_assign_bind(void *context, NativeInputAssignLoadFn load, NativeInputAssignRequestFn request)
{
    assign_context = context;
    assign_load_fn = load;
    assign_request_fn = request;
    NativeAssignStore store;
    native_assign_init(&assign);
    if (load && load(context, &store)) native_assign_import(&assign, &store);
    return true;
}
void Persist_AddDevice(const char *id, const char *name, int player)
{
    if (!strcmp(id, NATIVE_ASSIGN_KBM)) native_assign_set_kbm_present(&assign, 1);
    else native_assign_connect(&assign, id);
    const int at = native_assign_find(&assign, id);
    if (at >= 0) device_names[at] = name;
    if (player > 0) native_assign_set(&assign, id, player);
}
static bool assign_staged;
/* An edit the host refuses puts the table back, as the shim's assign_commit does. */
static bool assign_commit(const NativeAssign *before, char *error, size_t capacity)
{
    if (assign_staged) return true;
    NativeAssignStore store;
    native_assign_export(&assign, &store);
    if (!assign_request_fn || assign_request_fn(assign_context, &store, error, capacity)) return true;
    assign = *before;
    return false;
}
void native_input_assign_stage(bool staged) { assign_staged = staged; }
bool native_input_assign_save(char *error, size_t capacity)
{
    const NativeAssign before = assign;
    assign_staged = false;
    return assign_commit(&before, error, capacity);
}
bool native_input_assign_player_plug(int player, bool on, char *error, size_t capacity)
{
    const NativeAssign before = assign;
    if (!native_assign_player_plug(&assign, player, on)) {
        snprintf(error, capacity, "cannot change player %d plug state", player);
        return false;
    }
    return assign_commit(&before, error, capacity);
}
bool native_input_assign_player_give(int player, const char *id, char *error, size_t capacity)
{
    const NativeAssign before = assign;
    if (!native_assign_player_give(&assign, player, id)) {
        snprintf(error, capacity, "cannot assign input to player %d", player);
        return false;
    }
    return assign_commit(&before, error, capacity);
}
bool native_input_assign_set(const char *id, int player, char *error, size_t capacity)
{
    const NativeAssign before = assign;
    if (!native_assign_set(&assign, id, player)) {
        snprintf(error, capacity, "no such input");
        return false;
    }
    return assign_commit(&before, error, capacity);
}
bool native_input_assign_auto(char *error, size_t capacity)
{
    const NativeAssign before = assign;
    native_assign_auto(&assign);
    return assign_commit(&before, error, capacity);
}
bool native_input_assign_plug(const char *id, int on, char *error, size_t capacity)
{
    const NativeAssign before = assign;
    if (!native_assign_plug(&assign, id, on)) {
        snprintf(error, capacity, "no such input");
        return false;
    }
    return assign_commit(&before, error, capacity);
}
bool native_input_assign_defaults(const char *id, char *error, size_t capacity)
{
    (void)id;
    (void)error;
    (void)capacity;
    return true;
}
int native_input_devices(NativeInputDevice *out, int capacity)
{
    int count = 0;
    for (int i = 0; i < NATIVE_ASSIGN_DEVICES && count < capacity; ++i) {
        const NativeAssignDevice *dev = &assign.dev[i];
        if (!dev->id[0] || !dev->connected) continue;
        int choices[NATIVE_ASSIGN_PLAYERS];
        const int offered = native_assign_choices(&assign, dev->id, choices);
        out[count] = (NativeInputDevice){.player = dev->owner};
        snprintf(out[count].id, sizeof out[count].id, "%s", dev->id);
        snprintf(out[count].name, sizeof out[count].name, "%s", device_names[i] ? device_names[i] : dev->id);
        for (int c = 0; c < offered; ++c) out[count].choices |= 1u << (choices[c] - 1);
        count++;
    }
    return count;
}
int native_input_assign_is_auto(void) { return assign.auto_mode; }
const char *native_input_port_pad_id(int port)
{
    const int at = native_assign_pad_for_port(&assign, port);
    return at >= 0 ? assign.dev[at].id : "";
}
int native_input_pad_label_swap(const char *pad_id)
{
    (void)pad_id;
    return 0;
}
void native_input_match_lock(int locked) { native_assign_lock(&assign, locked); }
unsigned native_input_last_pad_serial(void) { return 0; }
const char *native_input_last_pad(void) { return ""; }
int native_input_identify(const char *id)
{
    (void)id;
    return 1;
}
bool native_input_refresh_devices(void) { return true; }
void native_input_configure_pulse_player(int player) { (void)player; }
void native_input_focus_heartbeat(const char *id, int player)
{
    (void)id;
    (void)player;
}
int native_input_capture_begin(int device)
{
    (void)device;
    capture_state = 1;
    return 1;
}
int native_input_capture_begin_kbm(int allow_motion)
{
    (void)allow_motion;
    capture_state = 1;
    return 1;
}
int native_input_capture_poll(NativeBind *out)
{
    if (capture_state != 1) return 0;
    *out = next_capture;
    capture_state = 0;
    return 1;
}
void native_input_capture_cancel(void) { capture_state = 0; }
void Persist_NextCapture(NativeBind bind) { next_capture = bind; }
void native_bind_label(const NativeBind *bind, char *out, size_t capacity)
{
    snprintf(out, capacity, "%d:%d", bind->kind, bind->code);
}

/* ---- the disk: fsync slowed while the test says so ---- */
static atomic_int slow_disk;
int __real_fsync(int fd);
int __wrap_fsync(int fd)
{
    if (atomic_load(&slow_disk)) {
        const struct timespec pause = {0, 40 * 1000 * 1000};
        nanosleep(&pause, NULL);
    }
    return __real_fsync(fd);
}
void Persist_SlowDisk(bool slow) { atomic_store(&slow_disk, slow ? 1 : 0); }

/* ---- the window thread ---- */
void Persist_WindowTick(void)
{
    MwuiOptions now;
    (void)UI_BindingTake(&now);
    if (mod_pending >= 0) { /* the mod choice the main thread saves (mods.c save_pending) */
        const int index = mod_pending;
        if (mod_save && mod_save(mod_ids[index])) mod_selected = index;
        mod_pending = -1;
    }
}

/* What the frame module does as the window opens (n64c_boot_frame_options): the bound host's options, observed as
 * realized and configured on the menu. */
void Persist_OpenWindow(MwuiOptions *options)
{
    controls_start();
    options_default(options);
    if (!settings_load(options)) Persist_Check(false, "the bound host loads the options a window opens with");
    settings_observe(options);
    UI_MenuConfigure(options, 0, &(PresentationCaps){.unlock_available = 1, .vsync_available = 1,
                                                           .refresh_hz = 60});
}

/* The adapters of the fresh start, as entry_main's EntrySettings holds them. */
static EntrySettings fresh_settings;
static NativeBinds fresh_live;

bool Persist_FreshLoad(Com_Context *fresh, const char *user)
{
    fresh_settings = (EntrySettings){0};
    native_binds_defaults(&fresh_live);
    bool ready = Com_InitWithDefaults(fresh, user, user, NULL, false) &&
                 CL_ResolutionInit(&fresh_settings.resolution, fresh, NULL, NULL) &&
                 In_BindingsInit(&fresh_settings.bindings, fresh, &fresh_live) &&
                 CL_FramerateInit(&fresh_settings.framerate, fresh, 0, NULL, NULL, NULL, NULL) &&
                 CL_FramerateInitDisplay(&fresh->cvars) && Com_ConfigRegister(&fresh->cvars) &&
                 Com_ConfigControlsInit(fresh) &&
                 register_quick_match(&fresh->cvars) &&
                 Com_CvarRegister(&fresh->cvars, COM_CONTROLLER_PAK, "default", COM_CVAR_ARCHIVE) &&
                 Update_Register(&fresh->cvars);
    if (ready) {
        Com_CommandExecute(&fresh->commands, COM_COMMAND_QUEUE);
        ready = Com_ConfigLoad(fresh);
    }
    return ready;
}

bool Persist_ReadOptions(Com_Context *common, MwuiOptions *options)
{
    options_default(options);
    return fresh_settings.resolution.common == common && load_settings(&fresh_settings, options);
}

/* The game's main (shim/boot/game_main.c, built as native_game_main) starts with the process start: a program that ran in
 * another process returns that status at once. */
int native_game_main(int argc, char **argv)
{
    const int elsewhere = n64c_host_process_start(argc, argv);
    if (elsewhere >= 0) return elsewhere;
    return Persist_RunGame(boot_pak_common);
}
