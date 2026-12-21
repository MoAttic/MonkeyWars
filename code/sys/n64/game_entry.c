/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "memory_config.h"
#include "../../client/cl_resolution.h"
#include "../../client/cl_framerate.h"
#include "ui/binding_menu.h"
#include "input/in_input.h"
#include "ui/ui_menu.h"
#include "render/ui_filter.h"
#include "ui/notice.h"
#include "../../client/cl_update_check.h"
#include "sys/sys_cpu_budget.h"
#include "sys/sys_crash.h"
#include "ui/options.h"
#include "../../qcommon/com_config_cvars.h"
#include "../../qcommon/com_config_controls.h"
#include "../../qcommon/com_config.h"
#include "../../input/in_controls_json.h"
#include "../../client/cl_quick_match_cvars.h"
#include "../../qcommon/pack_mods.h"
#include "../../debug/dbg_host_boot.h"
#include "runner/runner.h"
#include "ui/console.h"
#include "../../client/cl_match_bridge.h"
#include "client/in_bindcmd.h"
#include "qcommon/com_award.h"
#include "qcommon/com_cvarcmd.h"
#include "qcommon/com_cheatcmd.h"
#include "qcommon/com_settings.h"
#include "qcommon/com_threads.h"
#include "../../game/include/PORT/AWARDS.H"
#include "../../game/include/PORT/CHEATS.H"
#include "../../client/cl_console_input.h"
#include <stdatomic.h>
#include <stddef.h>
#include <stdio.h>
static Com_Context *mod_context;

static void record_crash_settings(const Com_Context *common);
extern int R_WorldMode; /* code/renderer/r_sky_data.h: the r_nativeWorld setting */
extern int R_GlyphMode; /* code/renderer/r_glyph.h: the r_nativeGlyph setting */

/* Makes a cvar the player's choice and writes the config. A failed write puts the cvar back as it was. */
static bool save_archived(Com_Context *common, const char *name, const char *value) {
    const Com_Cvar *var = Com_CvarFind(&common->cvars, name);
    if (!var) {
        Com_Print(common, "Cannot save a setting that does not exist.");
        return false;
    }
    const char *kept = Com_CvarArchivedValue(&common->cvars, name);
    char live_before[COM_VALUE], kept_before[COM_VALUE];
    snprintf(live_before, sizeof live_before, "%s", var->value);
    if (kept) snprintf(kept_before, sizeof kept_before, "%s", kept);
    if (!Com_CvarSetArchived(&common->cvars, name, value)) return false;
    if (Com_WriteConfig(common, COM_CONFIG)) {
        record_crash_settings(common);
        return true;
    }
    if (!Com_CvarRestore(&common->cvars, name, live_before, kept ? kept_before : NULL))
        Com_Print(common, "Cannot put a setting back after a failed save.");
    return false;
}

static bool save_mod(const char *name) {
    if (save_archived(mod_context, "fs_game", name)) return true;
    fprintf(stderr, "Cannot save mod settings to " COM_CONFIG ".\n");
    return false;
}

static void open_mods(Com_Context *common, const char *user) {
    mod_context = common;
    const char *mod = native_cvar_text(&common->cvars, "fs_game");
    Mods_Open(user, mod ? mod : "", save_mod);
}
#include "frame.h"
#include "os/n64c_host.h"
#include "packaging/native/inst.h"
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_messagebox.h>
#include <SDL3/SDL_stdinc.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int Sys_GameMain(int argc, char **argv);
#include "packaging/native/inst_shimmy.h"
#if !defined(__ANDROID__)
#include "shimmy/uninstall.h"
#endif

typedef struct {
    CL_ResolutionSettings resolution;
    CL_FramerateSettings framerate;
    In_Bindings bindings;
    In_BindingMenu binding_menu;
    NativeBinds live;
    MwuiOptions effective;
    bool observed;
} EntrySettings;

static Com_Context *boot_pak_common;
static atomic_uint boot_paks;
static atomic_int boot_pak_reply;

static void boot_pak_read(const Com_Cvars *vars) {
    const Com_Cvar *card = Com_CvarFind(vars, COM_CONTROLLER_PAK);
    const unsigned controller = (unsigned)(card && strcmp(card->value, "off") != 0) << PAK_CONTROLLER;
    const unsigned expansion = (unsigned)(N64_RdramBytes(vars) == UINT32_C(0x800000)) << PAK_EXPANSION;
    atomic_store(&boot_paks, controller | expansion);
}

static void SDLCALL boot_pak_save(void *request) {
    const uintptr_t change = (uintptr_t)request;
    const bool enabled = (change & 1u) != 0;
    const bool controller = (change >> 1) == PAK_CONTROLLER;
    Com_Context *common = boot_pak_common;
    if (!common) return;
    const char *name = controller ? COM_CONTROLLER_PAK : "com_expansionPak";
    const char *value = controller ? (enabled ? "default" : "off") : (enabled ? "1" : "0");
    /* Preserve an explicit card path if the saved setting is already on. */
    if (boot_pak_enabled((MwuiPak)(change >> 1)) == enabled) {
        atomic_store(&boot_pak_reply, ASK_APPLIED);
        return;
    }
    if (save_archived(common, name, value)) {
        boot_pak_read(&common->cvars);
        atomic_store(&boot_pak_reply, ASK_APPLIED);
        return;
    }
    Com_Print(common, "Cannot save Controller Pak setting to " COM_CONFIG ".");
    atomic_store(&boot_pak_reply, N64C_ASK_REFUSED);
}

int boot_pak_enabled(MwuiPak pak) {
    return (atomic_load(&boot_paks) & (1u << pak)) != 0;
}

void boot_pak_ask(MwuiPak pak, int enabled) {
    if (atomic_exchange(&boot_pak_reply, N64C_ASK_PENDING) == N64C_ASK_PENDING) return;
    const uintptr_t change = ((uintptr_t)pak << 1) | (enabled != 0);
    if (!SDL_RunOnMainThread(boot_pak_save, (void *)change, false))
        atomic_store(&boot_pak_reply, N64C_ASK_REFUSED);
}

int boot_pak_answer(void) {
    return atomic_load(&boot_pak_reply);
}

static void update_notice(void *context, const char *line) {
    (void)context;
    notice_set(line);
}

static void record_crash_settings(const Com_Context *common) {
    if (!common)
        return;
    Sys_CrashRecordCvars(&common->cvars);
    N64cControlSettings ctl;
    IN_ControlsGet(&ctl);
    /* Reuse the settings writer so per-pad overrides and bindings stay complete. */
    Com_Json *document = Com_JsonObject();
    char *extra = document && IN_ControlsWrite(document, &ctl)
                      ? Com_JsonDump(document, 2, NULL)
                      : NULL;
    Sys_CrashSetConfigExtra(extra ? extra : "(controls snapshot unavailable)");
    free(extra);
    Com_JsonFree(document);
}

static void on_binding_settings_changed(void *context) {
    record_crash_settings((const Com_Context *)context);
}

static bool save_settings(void *context, Com_Context *common, char *error, size_t capacity) {
    (void)context;
    if (Com_WriteConfig(common, COM_CONFIG)) {
        record_crash_settings(common);
        return true;
    }
    snprintf(error, capacity, "Cannot save " COM_CONFIG ".");
    return false;
}

static bool apply_framerate(void *context, int requested, int *effective, char *error, size_t capacity) {
    EntrySettings *settings = context;
    if (!settings->observed) {
        snprintf(error, capacity, "settings: window not ready");
        return false;
    }
    PresentationSettings next = settings->effective.presentation, actual;
    next.unlock = requested;
    if (!n64c_presentation_apply(&next, &actual, error, capacity))
        return false;
    settings->effective.presentation = actual;
    *effective = actual.unlock;
    return true;
}

static bool apply_resolution(void *context, const CL_Resolution *requested,
                             CL_Resolution *effective, char *error, size_t capacity) {
    EntrySettings *settings = context;
    if (!CL_ResolutionNativeApply(NULL, requested, effective, error, capacity))
        return false;
    settings->effective.display = (DisplaySettings){.width = (u32)effective->width,
        .height = (u32)effective->height, .fullscreen = effective->fullscreen,
        .render_scale = effective->render_scale, .aspect_ratio = effective->aspect_ratio};
    return true;
}

/* Reads every native cvar the menu shows. They are all registered before the load, so one that is missing stops the load by name. */
static bool read_native_options(const Com_Cvars *vars, MwuiOptions *options) {
    static const struct { const char *name; size_t offset; } flags[] = {
        {hud_cvar, offsetof(MwuiOptions, hud_corners)},
        {frag_tag_bug_cvar, offsetof(MwuiOptions, frag_tag_bug)},
        {flyover_run_cvar, offsetof(MwuiOptions, flyover_run)},
        {skip_intro_cvar, offsetof(MwuiOptions, skip_intro)},
        {censored_models_cvar, offsetof(MwuiOptions, censored_models)},
        {enhanced_menus_cvar, offsetof(MwuiOptions, enhanced_menus)},
        {remastered_look_cvar, offsetof(MwuiOptions, remastered_look)},
        {show_fps_cvar, offsetof(MwuiOptions, show_fps)},
        {menu_cursor_cvar, offsetof(MwuiOptions, menu_cursor)},
        {ui_smooth_cvar, offsetof(MwuiOptions, ui_smooth)},
        {enable_all_cheats_cvar, offsetof(MwuiOptions, enable_all_cheats)},
        {enable_all_unlocks_cvar, offsetof(MwuiOptions, enable_all_unlocks)},
    };
    for (size_t i = 0; i < sizeof flags / sizeof *flags; ++i) {
        const char *text = native_cvar_text(vars, flags[i].name);
        if (!text) return false;
        *(int *)((char *)options + flags[i].offset) = text[0] == '1';
    }
    options->enhanced_menus = 1;
    const char *language = native_cvar_text(vars, language_cvar);
    const char *base_version = native_cvar_text(vars, base_version_cvar);
    const char *brightness = native_cvar_text(vars, brightness_cvar);
    const char *weapon_models = native_cvar_text(vars, weapon_models_cvar);
    const char *three_player_layout = native_cvar_text(vars, three_player_layout_cvar);
    const char *renderer = native_cvar_text(vars, COM_CVAR_RENDERER);
    const char *adapter = native_cvar_text(vars, COM_CVAR_ADAPTER);
    const char *display = native_cvar_text(vars, COM_CVAR_DISPLAY);
    const char *audio_device = native_cvar_text(vars, COM_CVAR_AUDIO_DEVICE);
    const char *audio_channels = native_cvar_text(vars, COM_CVAR_AUDIO_CHANNELS);
    const char *audio_spatial = native_cvar_text(vars, COM_CVAR_AUDIO_SPATIAL);
    if (!renderer || !adapter || !display || !audio_device || !audio_channels || !audio_spatial) return false;
    if (!language || !base_version || !brightness || !weapon_models || !three_player_layout) return false;
    options->language = language_index(language);
    options->base_version = base_version_index(base_version);
    const long brightness_val = strtol(brightness, NULL, 10);
    options->brightness = brightness_val < 0 ? 0
                        : brightness_val > N64C_RANGE_PERCENT_MAX ? N64C_RANGE_PERCENT_MAX
                        : (int)brightness_val;
    const long weapon_models_val = strtol(weapon_models, NULL, 10);
    options->weapon_models = weapon_models_val < 0 ? WEAPON_MODELS_HIGH
                           : weapon_models_val > WEAPON_MODELS_MAX ? WEAPON_MODELS_MAX
                           : (int)weapon_models_val;
    /* The validator keeps the cvar in range: 0 is CENTRE, 1 is CLASSIC. */
    options->three_player_layout = three_player_layout[0] == '1' ? THREE_PLAYER_CLASSIC : THREE_PLAYER_CENTRE;
    for (int i = 0; i < N64C_VIDEO_ADVANCED_FIELDS; ++i) {
        const char *text = native_cvar_text(vars, advanced_names[i]);
        if (!text) return false;
        options->advanced_video.value[i] = advanced_video_parse(i, text);
    }
    for (int p = 0; p < MWUI_PLAYER_SLOTS; ++p) {
        const char *fov_text = native_cvar_text(vars, player_fov_cvars[p]);
        const char *hud_text = native_cvar_text(vars, player_hud_cvars[p]);
        if (!fov_text || !hud_text) return false;
        options->player_fov[p] = advanced_video_parse(MWUI_FOV, fov_text);
        options->player_hud_corners[p] = hud_text[0] == '1';
    }
    options->advanced_video.value[MWUI_FOV] = options->player_fov[0];
    options->hud_corners = options->player_hud_corners[0];
    options->output.renderer = RENDERER_AUTO;
    for (int i = 0; renderer_choices[i]; ++i)
        if (!strcmp(renderer_choices[i], renderer))
            options->output.renderer = i;
    memset(options->output.adapter, 0, sizeof options->output.adapter);
    if (strcmp(adapter, "auto"))
        snprintf(options->output.adapter, sizeof options->output.adapter, "%.*s",
                 (int)(sizeof options->output.adapter - 1), adapter);
    options->output.monitor = (int)strtol(display, NULL, 10);
    memset(options->output.audio_device, 0, sizeof options->output.audio_device);
    if (strcmp(audio_device, "auto"))
        snprintf(options->output.audio_device, sizeof options->output.audio_device, "%.*s",
                 (int)(sizeof options->output.audio_device - 1), audio_device);
    options->output.speaker_layout = LAYOUT_AUTO;
    for (int i = 0; audio_channel_choices[i]; ++i)
        if (!strcmp(audio_channel_choices[i], audio_channels))
            options->output.speaker_layout = i;
    options->output.spatial = SPATIAL_OFF;
    for (int i = 0; audio_spatial_choices[i]; ++i)
        if (!strcmp(audio_spatial_choices[i], audio_spatial))
            options->output.spatial = i;
    /* The validator keeps each game setting empty or in its range: empty is a setting the player never chose. */
    options->game = (GameSettings){0};
    for (int i = 0; i < GAME_SETTINGS; ++i) {
        const char *text = native_cvar_text(vars, game_setting_names[i]);
        if (!text) return false;
        if (!text[0]) continue;
        options->game.value[i] = (int)strtol(text, NULL, 10);
        options->game.chosen |= 1u << i;
    }
    return true;
}

/* The game settings of a request as their cvars hold them, refused when a chosen one is out of its range. */
static bool game_values(const GameSettings *game, char values[GAME_SETTINGS][COM_VALUE], char *error,
                        size_t capacity) {
    for (int i = 0; i < GAME_SETTINGS; ++i) {
        if ((game->chosen & (1u << i)) && (game->value[i] < 0 || game->value[i] > game_setting_max(i))) {
            snprintf(error, capacity, "settings: invalid %s", game_setting_names[i]);
            return false;
        }
        game_setting_text(game, i, values[i], COM_VALUE);
    }
    return true;
}

static bool load_settings(void *context, MwuiOptions *options) {
    EntrySettings *settings = context;
    CL_Resolution display;
    if (!CL_ResolutionRead(&settings->resolution, &display) ||
        !CL_FramerateReadDisplay(&settings->resolution.common->cvars, &options->presentation))
        return false;
    options->display = (DisplaySettings){.width = (u32)display.width,
        .height = (u32)display.height, .fullscreen = display.fullscreen,
        .render_scale = display.render_scale, .aspect_ratio = display.aspect_ratio};
    /* The Pak and mod choices the Game Options rows show are read from the same cvars (an Options NO puts them back). */
    boot_pak_read(&settings->resolution.common->cvars);
    Mods_Follow(native_cvar_text(&settings->resolution.common->cvars, "fs_game"));
    return read_native_options(&settings->resolution.common->cvars, options);
}

static void observe_settings(void *context, const MwuiOptions *realized) {
    EntrySettings *settings = context;
    CL_Resolution display = {(int)realized->display.width, (int)realized->display.height,
        realized->display.fullscreen, realized->display.render_scale, realized->display.aspect_ratio};
    settings->observed = CL_ResolutionConfirm(&settings->resolution, &display);
    settings->effective = *realized;
    settings->framerate.effective = realized->presentation.unlock;
    settings->framerate.effective_known = settings->observed;
    record_crash_settings(settings->resolution.common);
}

/* Puts a cvar back after a refused change. A refusal is said once and the caller reports the failed restoration. */
static bool put_back(Com_Context *common, const char *name, const char *value) {
    if (Com_CvarSet(&common->cvars, name, value))
        return true;
    char line[COM_COMMAND_TEXT];
    snprintf(line, sizeof line, "settings: cannot put %s back to \"%.64s\"", name, value);
    Com_Print(common, line);
    return false;
}

static bool request_standard(void *context, const MwuiOptions *requested,
                             MwuiOptions *effective, char *error, size_t capacity) {
    EntrySettings *settings = context;
    Com_Context *common = settings->resolution.common;
    const MwuiOptions prior = settings->effective;
    if (!settings->observed || !settings->resolution.working_valid) {
        snprintf(error, capacity, "settings: no confirmed display");
        return false;
    }
    enum { WIDTH, HEIGHT, FULLSCREEN, SCALE, ASPECT_RATIO, UNLOCK, CAP, VSYNC, VRR,
        HUD, HUD_P1, HUD_P2, HUD_P3, HUD_P4,
        FRAG_TAG_BUG, LANGUAGE_CHOICE, CENSORED_MODELS, BASE_VERSION, ENHANCED_MENUS, REMASTERED_LOOK,
        MENU_CURSOR, UI_SMOOTH, SHOW_FPS, SKIP_INTRO, ENABLE_ALL_CHEATS, ENABLE_ALL_UNLOCKS, BRIGHTNESS, WEAPON_MODELS,
        THREE_PLAYER_LAYOUT, FLYOVER_RUN,
        FIELDS };
    static const char *const names[FIELDS] = {
        "r_windowWidth", "r_windowHeight", "r_fullscreen", "r_renderScale", CL_ASPECT_RATIO,
        CL_FPS_UNLOCK, CL_FPS_CAP, CL_VSYNC, CL_VRR,
        hud_cvar, "r_hudCorners1", "r_hudCorners2", "r_hudCorners3", "r_hudCorners4",
        frag_tag_bug_cvar, language_cvar, censored_models_cvar, base_version_cvar,
        enhanced_menus_cvar,
        remastered_look_cvar, menu_cursor_cvar, ui_smooth_cvar, show_fps_cvar, skip_intro_cvar,
        enable_all_cheats_cvar, enable_all_unlocks_cvar, brightness_cvar, weapon_models_cvar,
        three_player_layout_cvar, flyover_run_cvar,
    };
    char values[FIELDS][COM_VALUE], old[FIELDS][COM_VALUE];
    snprintf(values[WIDTH], COM_VALUE, "%u", requested->display.width);
    snprintf(values[HEIGHT], COM_VALUE, "%u", requested->display.height);
    snprintf(values[FULLSCREEN], COM_VALUE, "%d", requested->display.fullscreen);
    snprintf(values[SCALE], COM_VALUE, "%d", requested->display.render_scale);
    snprintf(values[ASPECT_RATIO], COM_VALUE, "%d", requested->display.aspect_ratio);
    if (requested->presentation.unlock != 0 && requested->presentation.unlock != 1) {
        snprintf(error, capacity, "settings: invalid %s", CL_FPS_UNLOCK);
        return false;
    }
    const struct { int wanted, current; } native[] = {
        [HUD - HUD] = {requested->player_hud_corners[0], prior.player_hud_corners[0]},
        [HUD_P1 - HUD] = {requested->player_hud_corners[0], prior.player_hud_corners[0]},
        [HUD_P2 - HUD] = {requested->player_hud_corners[1], prior.player_hud_corners[1]},
        [HUD_P3 - HUD] = {requested->player_hud_corners[2], prior.player_hud_corners[2]},
        [HUD_P4 - HUD] = {requested->player_hud_corners[3], prior.player_hud_corners[3]},
        [FRAG_TAG_BUG - HUD] = {requested->frag_tag_bug, prior.frag_tag_bug},
        [LANGUAGE_CHOICE - HUD] = {requested->language, prior.language},
        [CENSORED_MODELS - HUD] = {requested->censored_models, prior.censored_models},
        [BASE_VERSION - HUD] = {requested->base_version, prior.base_version},
        [ENHANCED_MENUS - HUD] = {1, 1},
        [REMASTERED_LOOK - HUD] = {requested->remastered_look, prior.remastered_look},
        [SHOW_FPS - HUD] = {requested->show_fps, prior.show_fps},
        [MENU_CURSOR - HUD] = {requested->menu_cursor, prior.menu_cursor},
        [UI_SMOOTH - HUD] = {requested->ui_smooth, prior.ui_smooth},
        [SKIP_INTRO - HUD] = {requested->skip_intro, prior.skip_intro},
        [ENABLE_ALL_CHEATS - HUD] = {requested->enable_all_cheats, prior.enable_all_cheats},
        [ENABLE_ALL_UNLOCKS - HUD] = {requested->enable_all_unlocks, prior.enable_all_unlocks},
        [BRIGHTNESS - HUD] = {requested->brightness, prior.brightness},
        [WEAPON_MODELS - HUD] = {requested->weapon_models, prior.weapon_models},
        [THREE_PLAYER_LAYOUT - HUD] = {requested->three_player_layout, prior.three_player_layout},
        [FLYOVER_RUN - HUD] = {requested->flyover_run, prior.flyover_run},
    };
    bool native_changed = false;
    for (size_t i = HUD; i < FIELDS; ++i) {
        const int wanted = native[i - HUD].wanted;
        const int maximum = i == BRIGHTNESS ? N64C_RANGE_PERCENT_MAX
                          : i == WEAPON_MODELS ? WEAPON_MODELS_MAX
                          : i == THREE_PLAYER_LAYOUT ? THREE_PLAYER_MAX
                          : N64C_RANGE_SWITCH_MAX;
        if (i == BASE_VERSION || i == LANGUAGE_CHOICE) {
            /* The cvar holds the cart id, or the language tag. A change of base is saved now and read by the next start.
             * A language is live: the menu reads the committed choice. */
            const char *id = i == BASE_VERSION ? base_version_id(wanted) : language_code(wanted);
            if (wanted == native[i - HUD].current || !(i == BASE_VERSION ? base_version_count() : language_count())) {
                /* No change: keep the saved text, which may name a cart that is not installed now. */
                const char *saved = native_cvar_text(&common->cvars, names[i]);
                if (!saved) {
                    snprintf(error, capacity, "settings: %s is not registered", names[i]);
                    return false;
                }
                snprintf(values[i], COM_VALUE, "%s", saved);
                continue;
            }
            if (!id) {
                snprintf(error, capacity, "settings: invalid %s", names[i]);
                return false;
            }
            snprintf(values[i], COM_VALUE, "%s", id);
            native_changed = true;
            continue;
        }
        if (wanted < 0 || wanted > maximum) {
            snprintf(error, capacity, "settings: invalid %s", names[i]);
            return false;
        }
        snprintf(values[i], COM_VALUE, "%d", wanted);
        native_changed |= wanted != native[i - HUD].current;
    }
    for (size_t i = 0; i < FIELDS; ++i) {
        const Com_Cvar *var = Com_CvarFind(&common->cvars, names[i]);
        if (!var) {
            snprintf(error, capacity, "settings: %s is not registered", names[i]);
            return false;
        }
        snprintf(old[i], COM_VALUE, "%s", var->value);
        if (i <= ASPECT_RATIO && !CL_ResolutionValidate(names[i], values[i])) {
            snprintf(error, capacity, "settings: invalid %s", names[i]);
            return false;
        }
    }
    bool apply_standard = true;
    char old_advanced[N64C_VIDEO_ADVANCED_FIELDS][COM_VALUE];
    char old_player_fov[MWUI_PLAYER_SLOTS][COM_VALUE];
    const bool advanced_changed = memcmp(&prior.advanced_video, &requested->advanced_video,
                                         sizeof prior.advanced_video) != 0;
    const bool player_fov_changed = memcmp(prior.player_fov, requested->player_fov, sizeof prior.player_fov) != 0;
    const bool output_changed = prior.output.renderer != requested->output.renderer ||
                                prior.output.monitor != requested->output.monitor ||
                                strcmp(prior.output.adapter, requested->output.adapter) != 0 ||
                                prior.output.speaker_layout != requested->output.speaker_layout ||
                                prior.output.spatial != requested->output.spatial ||
                                strcmp(prior.output.audio_device, requested->output.audio_device) != 0;
    char game_new[GAME_SETTINGS][COM_VALUE], game_old[GAME_SETTINGS][COM_VALUE];
    if (!game_values(&requested->game, game_new, error, capacity))
        return false;
    bool game_changed = false;
    for (int i = 0; i < GAME_SETTINGS; ++i) {
        const char *saved = native_cvar_text(&common->cvars, game_setting_names[i]);
        if (!saved) {
            snprintf(error, capacity, "settings: %s is not registered", game_setting_names[i]);
            return false;
        }
        snprintf(game_old[i], COM_VALUE, "%s", saved);
        game_changed |= strcmp(game_old[i], game_new[i]) != 0;
    }
    if (advanced_changed || player_fov_changed || native_changed || output_changed || game_changed)
        apply_standard = memcmp(&prior.display, &requested->display, sizeof prior.display) ||
                         memcmp(&prior.presentation, &requested->presentation, sizeof prior.presentation);
    if (player_fov_changed) {
        for (int p = 0; p < MWUI_PLAYER_SLOTS; ++p) {
            if (requested->player_fov[p] != advanced_video_clamp(MWUI_FOV, requested->player_fov[p])) {
                snprintf(error, capacity, "settings: invalid %s", player_fov_cvars[p]);
                return false;
            }
            const char *saved = native_cvar_text(&common->cvars, player_fov_cvars[p]);
            if (!saved) {
                snprintf(error, capacity, "settings: %s is not registered", player_fov_cvars[p]);
                return false;
            }
            snprintf(old_player_fov[p], COM_VALUE, "%s", saved);
        }
    }
    if (advanced_changed) {
        if (!n64c_advanced_video_validate(&requested->advanced_video, error, capacity))
            return false;
        for (int i = 0; i < N64C_VIDEO_ADVANCED_FIELDS; ++i) {
            const char *saved = native_cvar_text(&common->cvars, advanced_names[i]);
            if (!saved) {
                snprintf(error, capacity, "settings: %s is not registered", advanced_names[i]);
                return false;
            }
            snprintf(old_advanced[i], COM_VALUE, "%s", saved);
        }
    }
    MwuiOptions actual = *requested;
    actual.enhanced_menus = 1;
    if (apply_standard && !n64c_display_apply(&requested->display, &actual.display, error, capacity))
        return false;
    bool presented = !apply_standard ||
                     n64c_presentation_apply(&requested->presentation, &actual.presentation, error, capacity);
    if (presented) {
        snprintf(values[WIDTH], COM_VALUE, "%u", actual.display.width);
        snprintf(values[HEIGHT], COM_VALUE, "%u", actual.display.height);
        snprintf(values[FULLSCREEN], COM_VALUE, "%d", actual.display.fullscreen);
        snprintf(values[SCALE], COM_VALUE, "%d", actual.display.render_scale);
        snprintf(values[UNLOCK], COM_VALUE, "%d", actual.presentation.unlock);
        snprintf(values[ASPECT_RATIO], COM_VALUE, "%d", actual.display.aspect_ratio);
        CL_FramerateFormatCap(&actual.presentation, values[CAP], COM_VALUE);
        snprintf(values[VSYNC], COM_VALUE, "%d", actual.presentation.vsync);
        snprintf(values[VRR], COM_VALUE, "%d", actual.presentation.vrr);
        bool staged = true;
        if (apply_standard)
            for (size_t i = 0; i < FIELDS; ++i)
                if (!Com_CvarSet(&common->cvars, names[i], values[i]))
                    staged = false;
        if (!apply_standard)
            for (size_t i = HUD; i < FIELDS; ++i)
                if (native[i - HUD].wanted != native[i - HUD].current &&
                    !Com_CvarSet(&common->cvars, names[i], values[i]))
                    staged = false;
        if (advanced_changed) {
            for (int i = 0; i < N64C_VIDEO_ADVANCED_FIELDS; ++i) {
                if (actual.advanced_video.value[i] == prior.advanced_video.value[i]) continue;
                char value[COM_VALUE];
                snprintf(value, sizeof value, "%d", actual.advanced_video.value[i]);
                if (!Com_CvarSet(&common->cvars, advanced_names[i], value))
                    staged = false;
            }
        }
        if (player_fov_changed) {
            for (int p = 0; p < MWUI_PLAYER_SLOTS; ++p) {
                if (actual.player_fov[p] == prior.player_fov[p]) continue;
                char value[COM_VALUE];
                snprintf(value, sizeof value, "%d", actual.player_fov[p]);
                if (!Com_CvarSet(&common->cvars, player_fov_cvars[p], value))
                    staged = false;
            }
            if (actual.player_fov[0] != prior.player_fov[0]) {
                char value[COM_VALUE];
                snprintf(value, sizeof value, "%d", actual.player_fov[0]);
                if (!Com_CvarSet(&common->cvars, advanced_names[MWUI_FOV], value))
                    staged = false;
            }
        }
        if (game_changed)
            for (int i = 0; i < GAME_SETTINGS; ++i)
                if (strcmp(game_old[i], game_new[i]) && !Com_CvarSet(&common->cvars, game_setting_names[i], game_new[i]))
                    staged = false;
        if (staged && save_settings(settings, common, error, capacity)) {
            if (advanced_changed) n64c_advanced_video_commit(&actual.advanced_video);
            if (player_fov_changed) n64c_player_fov_commit(actual.player_fov);
            if (actual.brightness != prior.brightness) n64c_brightness_commit(actual.brightness);
            if (actual.ui_smooth != prior.ui_smooth) UI_FilterSet(actual.ui_smooth);
            observe_settings(settings, &actual);
            snprintf(settings->framerate.committed, sizeof settings->framerate.committed, "%s", values[UNLOCK]);
            *effective = actual;
            return true;
        }
    }
    bool cvars_restored = true;
    if (advanced_changed)
        for (int i = 0; i < N64C_VIDEO_ADVANCED_FIELDS; ++i)
            cvars_restored &= put_back(common, advanced_names[i], old_advanced[i]);
    if (player_fov_changed) {
        for (int p = 0; p < MWUI_PLAYER_SLOTS; ++p)
            cvars_restored &= put_back(common, player_fov_cvars[p], old_player_fov[p]);
        if (!advanced_changed && requested->player_fov[0] != prior.player_fov[0])
            cvars_restored &= put_back(common, advanced_names[MWUI_FOV], old_player_fov[0]);
    }
    if (game_changed)
        for (int i = 0; i < GAME_SETTINGS; ++i)
            cvars_restored &= put_back(common, game_setting_names[i], game_old[i]);
    if (!apply_standard) {
        for (size_t i = HUD; i < FIELDS; ++i)
            if (native[i - HUD].wanted != native[i - HUD].current)
                cvars_restored &= put_back(common, names[i], old[i]);
        if (!cvars_restored)
            snprintf(error, capacity, "settings: restoring the settings failed");
        return false;
    }
    for (size_t i = 0; i < FIELDS; ++i)
        cvars_restored &= put_back(common, names[i], old[i]);
    MwuiOptions restored = prior;
    char restore_error[COM_COMMAND_TEXT];
    bool display_restored = n64c_display_apply(&prior.display, &restored.display, restore_error, sizeof restore_error);
    bool presentation_restored = !presented || n64c_presentation_apply(&prior.presentation,
        &restored.presentation, restore_error, sizeof restore_error);
    if (!display_restored || !presentation_restored || !cvars_restored) {
        settings->observed = settings->resolution.working_valid = false;
        settings->framerate.effective_known = false;
        snprintf(error, capacity, !cvars_restored ? "settings: restoring the settings failed"
                                                  : "settings: native restoration failed");
    } else {
        observe_settings(settings, &restored);
    }
    return false;
}

/* r_renderer, r_adapter, r_display, s_device, s_channels and s_spatial as the cvars hold them for a request. */
static bool output_values(const OutputSettings *output, char values[6][COM_VALUE], char *error, size_t capacity) {
    if (output->renderer < 0 || output->renderer >= RENDERERS || output->monitor < 0 ||
        output->monitor >= TOPOLOGY_MAX || output->speaker_layout < 0 ||
        output->speaker_layout >= N64C_LAYOUTS || output->spatial < 0 || output->spatial >= N64C_SPATIALS) {
        snprintf(error, capacity, "settings: invalid output choice");
        return false;
    }
    snprintf(values[0], COM_VALUE, "%s", renderer_choices[output->renderer]);
    snprintf(values[1], COM_VALUE, "%s", output->adapter[0] ? output->adapter : "auto");
    snprintf(values[2], COM_VALUE, "%d", output->monitor);
    snprintf(values[3], COM_VALUE, "%s", output->audio_device[0] ? output->audio_device : "auto");
    snprintf(values[4], COM_VALUE, "%s", audio_channel_choices[output->speaker_layout]);
    snprintf(values[5], COM_VALUE, "%s", audio_spatial_choices[output->spatial]);
    return true;
}

/* A change of video or audio output: monitor and audio reopen take at once, cvars are staged and the standard request
 * saves them with the rest. A refusal puts the cvars, monitor and audio output back. */
static bool request_settings(void *context, const MwuiOptions *requested,
                             MwuiOptions *effective, char *error, size_t capacity) {
    EntrySettings *settings = context;
    Com_Context *common = settings->resolution.common;
    const OutputSettings prior = settings->effective.output;
    if (prior.renderer == requested->output.renderer && prior.monitor == requested->output.monitor &&
        !strcmp(prior.adapter, requested->output.adapter) &&
        prior.speaker_layout == requested->output.speaker_layout &&
        prior.spatial == requested->output.spatial &&
        !strcmp(prior.audio_device, requested->output.audio_device))
        return request_standard(context, requested, effective, error, capacity);
    static const char *const names[6] = {COM_CVAR_RENDERER, COM_CVAR_ADAPTER, COM_CVAR_DISPLAY,
                                         COM_CVAR_AUDIO_DEVICE, COM_CVAR_AUDIO_CHANNELS, COM_CVAR_AUDIO_SPATIAL};
    char values[6][COM_VALUE], old[6][COM_VALUE];
    if (!output_values(&requested->output, values, error, capacity) ||
        !output_values(&prior, old, error, capacity))
        return false;
    OutputSettings actual;
    if (!n64c_output_apply(&requested->output, &actual, error, capacity))
        return false;
    bool staged = true;
    for (int i = 0; i < 6; ++i)
        staged = staged && Com_CvarSet(&common->cvars, names[i], values[i]);
    MwuiOptions merged = *requested;
    merged.output = actual;
    if (staged && request_standard(context, &merged, effective, error, capacity))
        return true;
    for (int i = 0; i < 6; ++i)
        put_back(common, names[i], old[i]);
    char restore_error[COM_COMMAND_TEXT];
    OutputSettings restored;
    n64c_output_apply(&prior, &restored, restore_error, sizeof restore_error);
    if (!staged)
        snprintf(error, capacity, "settings: cannot stage the output choice");
    return false;
}

/* Hands video and audio output cvars to the host before the window and audio stream open. */
static void boot_output(const Com_Cvars *vars) {
    const char *renderer = native_cvar_text(vars, COM_CVAR_RENDERER);
    const char *adapter = native_cvar_text(vars, COM_CVAR_ADAPTER);
    const char *audio_device = native_cvar_text(vars, COM_CVAR_AUDIO_DEVICE);
    const char *audio_channels = native_cvar_text(vars, COM_CVAR_AUDIO_CHANNELS);
    const char *audio_spatial = native_cvar_text(vars, COM_CVAR_AUDIO_SPATIAL);
    n64c_boot_frame_output(renderer, adapter);
    n64c_boot_frame_audio(audio_device, audio_channels, audio_spatial);
}

static void execute_commands(Com_Context *common) {
    Com_CommandExecute(&common->commands, SIZE_MAX);
    /* Native builds default every player cleanly to Modern (scheme 2, BIND_PC) so Game Bindings and Input Devices own controls. */
    control_scheme_set(N64C_CONTROL_SCHEME_MAX);
}

/* Event watches may also run on producer threads. Only the window thread owns
 * common commands and the host settings adapters that register before startup. */
static bool SDLCALL dispatch_commands(void *context, SDL_Event *event) {
    (void)event;
    Com_Context *common = context;
    if (!SDL_IsMainThread() || !common->running || !common->commands.length)
        return true;
    execute_commands(common);
    if (!common->running) {
        SDL_Event quit = {.type = SDL_EVENT_QUIT};
        if (!SDL_PushEvent(&quit)) {
            fprintf(stderr, "quit: cannot queue runtime shutdown: %s\n", SDL_GetError());
            common->quit_saved = false;
        }
    }
    return true;
}

/* The in game console (code/ui/console.h) and its match commands. A command line the console queues runs through the
 * same dispatch the event watch uses, on the window thread. */
static Com_MatchConsole match_console;
static void console_execute(void *context) {
    Com_Context *common = context;
    if (!SDL_IsMainThread() || !common->running || !common->commands.length)
        return;
    /* Not execute_commands: its startup pass puts every player back on the Modern scheme, which a typed command must not. */
    Com_CommandExecute(&common->commands, SIZE_MAX);
    if (!common->running) {
        SDL_Event quit = {.type = SDL_EVENT_QUIT};
        if (!SDL_PushEvent(&quit))
            fprintf(stderr, "quit: cannot queue runtime shutdown: %s\n", SDL_GetError());
    }
}
/* map and demo hand their validated spec here: the game's loader takes it from the main menu (match_bridge.h). */
static bool console_start_match(void *context, const Com_MatchSpec *spec, char *error, size_t capacity) {
    if (!CL_Console_RequestMatch(spec, error, capacity))
        return false;
    char line[COM_COMMAND_TEXT];
    char seed[COM_COMMAND_TEXT];
    if (!Com_MatchSpecFormat(spec, seed, sizeof seed))
        seed[0] = '\0';
    snprintf(line, sizeof line, "%s queued: %.200s", spec->players ? "match" : "demo", seed);
    Com_Print(context, line);
    Com_Print(context, spec->players ? "It starts when the game is on the main menu."
                                     : "It starts when the game is on the main menu or Press Any Button.");
    return true;
}
static int console_is_open(void) { return mwui_console_is_open(); }

/* badge, medal, icon and unlock edit the four profiles, and cheat is the Cheats screen's own calls (PORT/AWARDS.H and
 * PORT/CHEATS.H), each over the game's state. */
static In_BindCommands bind_commands;
static Com_AwardConsole award_console;
static Com_CheatConsole cheat_console;
static bool award_present(void *context, int profile) { (void)context; return Award_Present(profile) != 0; }
static bool award_get(void *context, int profile, Com_AwardBank bank, int index) {
    (void)context;
    return Award_Get(profile, (int)bank, index) != 0;
}
static void award_set(void *context, int profile, Com_AwardBank bank, int index, bool on) {
    (void)context;
    Award_Set(profile, (int)bank, index, on);
}
static const Com_AwardStore award_store = {award_present, award_get, award_set};
static const Com_CheatOps cheat_ops = {CHEAT_COUNT, Cheat_IsOn, Cheat_Set, Cheat_Need, Cheat_Total, Cheat_Locked,
                                       Cheat_UnlockAll};
static void console_install(Com_Context *common) {
    if (!console_attach(common, console_execute, common)) {
        fprintf(stderr, "console: cannot attach\n");
        return;
    }
    if (!Com_MatchConsoleInit(&match_console, common, console_start_match, common))
        fprintf(stderr, "console: cannot register the match commands\n");
    if (!Com_AwardConsoleInit(&award_console, common, &award_store, NULL))
        fprintf(stderr, "console: cannot register the award commands\n");
    if (!Com_CheatConsoleInit(&cheat_console, common, &cheat_ops))
        fprintf(stderr, "console: cannot register the cheat command\n");
    if (!Com_SettingsConsoleInit(common))
        fprintf(stderr, "console: cannot register the settings commands\n");
    if (!Com_CvarCommandsInit(common))
        fprintf(stderr, "console: cannot register the variable commands\n");
    IN_SetConsoleOffer(ConsoleInput_Offer);
    IN_SetConsoleOpen(console_is_open);
    n64c_boot_frame_set_console_text(mwui_console_text);
    n64c_boot_frame_set_console_view(console_set_view);
}
static void console_remove(void) {
    n64c_boot_frame_set_console_view(NULL);
    n64c_boot_frame_set_console_text(NULL);
    IN_SetConsoleOpen(NULL);
    IN_SetConsoleOffer(NULL);
    Com_CvarCommandsShutdown(match_console.common);
    Com_SettingsConsoleShutdown(match_console.common);
    Com_CheatConsoleShutdown(&cheat_console);
    Com_AwardConsoleShutdown(&award_console);
    Com_MatchConsoleShutdown(&match_console);
    console_detach();
}

static int entry_main(int argc, char **argv, const Com_RunLine *runline);

#if !defined(__ANDROID__)
/* The crash reporter's folders for this run: the install mode's crash folder, and the session log in the user folder
 * (--user-dir when given). Android installs its own (android_game.c). */
typedef struct {
    ShimmyPaths paths;
    char log_path[INST_PATH];
    Sys_CrashConfig config;
} EntryCrash;

static bool crash_config(const char *user_option, bool headless, EntryCrash *crash, char *err, size_t err_size) {
    if (!inst_shimmy_paths(user_option, &crash->paths, err, err_size))
        return false;
    if (snprintf(crash->log_path, sizeof crash->log_path, "%s/logs/%s.log", crash->paths.user_dir, inst_game.game) >=
        (int)sizeof crash->log_path) {
        snprintf(err, err_size, "crash: session log path too long: %.400s", crash->paths.user_dir);
        return false;
    }
    crash->config = (Sys_CrashConfig){
        .game = inst_shimmy_game(),
        .build_commit = inst_game.version,
        .crash_dir = crash->paths.crash_dir,
        .log_path = crash->log_path,
        .headless = headless,
        .show_pending = true,
        .helper = !(user_option && user_option[0]),
    };
    return true;
}

/* Shows the last run's report and captures this one. A second call while installed does nothing. */
static void install_crash_reporter(const char *user_option, bool headless) {
    static EntryCrash crash;
    char err[512];
    if (Sys_CrashIsInstalled())
        return;
    if (!crash_config(user_option, headless, &crash, err, sizeof err)) {
        fprintf(stderr, "crash: the capture is off: %s\n", err);
        return;
    }
    (void)Sys_CrashInstall(&crash.config);
}
#endif

#if !defined(__ANDROID__)
/* Shimmy's uninstaller, except for the deb's folder (/usr/lib/games/monkeywars), which apt owns. */
static int uninstall_main(int argc, char **argv) {
    ShimmyUninstallArgs args;
    char err[256];
    if (!shimmy_uninstall_parse_args(argc, argv, &args, err, sizeof err) || !args.uninstall)
        return shimmy_uninstall_main(inst_shimmy_game(), argc, argv);
#ifndef _WIN32
    const char *dir = args.install_dir[0] ? args.install_dir : SDL_GetBasePath();
    static const char *const roots[] = {"/usr/", "/bin/", "/sbin/", "/lib/"};
    for (size_t i = 0; dir && i < sizeof roots / sizeof roots[0]; ++i) {
        if (!strncmp(dir, roots[i], strlen(roots[i]))) {
            fprintf(stderr, "uninstall: %s belongs to the system package: run apt remove monkeywars\n", dir);
            return 1;
        }
    }
#endif
    return shimmy_uninstall_main(inst_shimmy_game(), argc, argv);
}
#endif

/* `+set` and `+exec` belong to the engine, so the game's own parser never sees them. */
int main(int argc, char **argv) {
#if !defined(__ANDROID__)
    /* Shimmy's start order: the uninstaller, then the crash helper copy. The last run's report and this run's capture
     * follow in entry_main, once the run's flags are read. */
    const int uninstall = uninstall_main(argc, argv);
    if (uninstall >= 0)
        return uninstall;
    if (argc > 1 && !strcmp(argv[1], SHIMMY_CRASH_HELPER_FLAG)) {
        EntryCrash crash;
        char err[512];
        if (!crash_config(NULL, false, &crash, err, sizeof err)) {
            fprintf(stderr, "crash: helper refused: %s\n", err);
            return 1;
        }
        return Sys_CrashHelperMain(argc, argv, &crash.config);
    }
#endif
    /* Windows runs the program in a second process it starts (os_win32.c). That process reads, changes and saves the
     * settings, so this one returns its status before it reads any and has nothing to save over them. */
    const int elsewhere = n64c_host_process_start(argc, argv);
    if (elsewhere >= 0)
        return elsewhere;
    /* Apply portable low-end CPU/worker thread hints via Shimmy before GL, Mesa or SDL init. */
    (void)Sys_ApplyCpuBudgetHints(NULL);
    Com_RunLine runline;
    char error[COM_COMMAND_TEXT];
    RageDebug_Boot();
    /* The runner variant reads its scenario options here and adds its settings to the run line (runner/runner.h). */
    const int runner = RageRunner_Boot(&argc, &argv);
    if (runner >= 0)
        return runner;
    char **rest = calloc((size_t)argc + 1, sizeof *rest);
    int rest_argc = 0;
    if (!rest)
        return 1;
    if (!Com_RunLineParse(&runline, argc, argv, rest, &rest_argc, error, sizeof error)) {
        fprintf(stderr, "%s\n", error);
        free(rest);
        return 2;
    }
    int result = entry_main(rest_argc, rest, &runline);
    free(rest);
    result = RageRunner_Exit(result);
    return result;
}

static void show_startup_error(bool headless, const char *detail, const char *user) {
    if (headless)
        return;
    char msg[INST_PATH + 256];
    if (user && user[0])
        snprintf(msg, sizeof msg,
                 "MonkeyWars could not start (%s).\n\nUser folder: %s\n\nCheck your shortcut arguments or re-run MonkeyWars Setup.",
                 detail, user);
    else
        snprintf(msg, sizeof msg,
                 "MonkeyWars could not start (%s).\n\nCheck your shortcut arguments or re-run MonkeyWars Setup.",
                 detail);
    (void)SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "MonkeyWars Startup Error", msg, NULL);
}

static int entry_main(int argc, char **argv, const Com_RunLine *runline) {
    const char *override = NULL;
    bool explicit_pak = false, explicit_cpak = false;
    bool refused = false;
    bool extract_only = false;
    bool no_dialog = false, offscreen = false, retrace = false;
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--help") || !strcmp(argv[i], "--version"))
            return Sys_GameMain(argc, argv);
        if (!strcmp(argv[i], "--extract-only")) {
            extract_only = true;
            continue;
        }
        if ((!strcmp(argv[i], "--remove-cart") || !strcmp(argv[i], "--rom")) && i + 1 < argc) {
            ++i;
            continue;
        }
        if (!strncmp(argv[i], "--remove-cart=", 14) || !strncmp(argv[i], "--rom=", 6))
            continue;
        if (!strcmp(argv[i], "--no-dialog"))
            no_dialog = true;
        if (!strcmp(argv[i], "--offscreen"))
            offscreen = true;
        if (!strcmp(argv[i], "--retrace"))
            retrace = true;
        if (!strcmp(argv[i], "--pak") || !strncmp(argv[i], "--pak=", 6))
            explicit_pak = true;
        /* The command line wins, and a retrace run takes no card from a setting. The last word given decides. */
        if (!strcmp(argv[i], "--retrace") || !strcmp(argv[i], "--cpak") || !strncmp(argv[i], "--cpak=", 7))
            explicit_cpak = true;
        if (!strcmp(argv[i], "--user-dir") && i + 1 < argc)
            override = argv[++i];
        else if (!strncmp(argv[i], "--user-dir=", 11) && argv[i][11])
            override = argv[i] + 11;
    }
    const bool crash_headless = Sys_CrashDetectHeadless(no_dialog, offscreen, retrace);
    const char *base = SDL_GetBasePath();
    char user[INST_PATH] = "", user_error[512] = "";
    /* Resolve exactly the user root the shim uses: --user-dir, RECOMPLAUNCHER_DATA, else Standard or Portable. */
    if (!base) {
        show_startup_error(crash_headless, "cannot locate program folder", NULL);
        return 4;
    }
    if (inst_shimmy_user_dir(override, user, sizeof user, user_error, sizeof user_error)) {
        show_startup_error(crash_headless, user_error, override);
        Sys_CrashUninstall();
        return 1;
    }
    if (inst_user_prepare(user)) {
        char prepare_error[512];
        snprintf(prepare_error, sizeof prepare_error, "cannot create user folder: %s", strerror(errno));
        show_startup_error(crash_headless, prepare_error, user);
        Sys_CrashUninstall();
        return 1;
    }
    if ((!override || !override[0]) && getenv("RECOMPLAUNCHER_DATA") && getenv("RECOMPLAUNCHER_DATA")[0]) {
        char cache_dir[INST_PATH];
        if (snprintf(cache_dir, sizeof cache_dir, "%s/cache", user) < (int)sizeof cache_dir) {
            (void)SDL_setenv_unsafe("MESA_SHADER_CACHE_DIR", cache_dir, 0);
#if defined(__linux__)
            (void)SDL_setenv_unsafe("XDG_CACHE_HOME", cache_dir, 0);
#endif
        }
    }
#if !defined(__ANDROID__)
    install_crash_reporter(override, crash_headless);
#endif
    if (extract_only) {
        int rc = Sys_GameMain(argc, argv);
        Sys_CrashUninstall();
        return rc;
    }
    Com_Context *common = malloc(sizeof *common);
    if (!common)
        return 1;
    bool ready = Com_InitWithDefaults(common, user, base, NULL, runline->count != 0);
    EntrySettings settings = {0};
    bool settings_bound = false, bindings_bound = false;
    IN_BindsDefaults(&settings.live);
    if (ready)
        ready = CL_ResolutionInit(&settings.resolution, common, apply_resolution, &settings) &&
            In_BindingsInit(&settings.bindings, common, &settings.live) &&
            In_BindingMenuInit(&settings.binding_menu, &settings.bindings) &&
            CL_FramerateInit(&settings.framerate, common, 1, NULL,
                apply_framerate, save_settings, &settings) &&
            CL_FramerateInitDisplay(&common->cvars);
    if (ready)
        ready = Com_ConfigRegister(&common->cvars) && Com_ConfigControlsInit(common) && register_quick_match(&common->cvars) &&
                Com_CvarRegister(&common->cvars, COM_CONTROLLER_PAK, "default", COM_CVAR_ARCHIVE) &&
                Com_ThreadingRegisterCvars(&common->cvars);
    if (ready)
        ready = Update_Register(&common->cvars);
    if (ready) {
        settings_bound = settings_bind(&settings, load_settings, request_settings, observe_settings);
        if (settings_bound)
            settings_video_caps(VIDEO_FRAME_RATE | MWUI_VIDEO_VSYNC | VIDEO_ASPECT_RATIO |
                                     VIDEO_ADVANCED);
        bindings_bound = IN_HostBind(&settings.binding_menu, In_BindingMenuLoad, In_BindingMenuRequest);
        ready = settings_bound && bindings_bound;
    }
    if (ready) {
        execute_commands(common);
        ready = !common->commands.length;
    }
    if (ready && runline->count) {
        /* After the startup configs (default.cfg, config.cfg, autoexec.cfg): for this run only, never archived. */
        char line_error[COM_COMMAND_TEXT];
        if (!Com_RunLineApply(common, runline, line_error, sizeof line_error)) {
            fprintf(stderr, "%s\n", line_error);
            refused = true;
            goto failed;
        }
        execute_commands(common);
        ready = !common->commands.length;
    }
    Com_FlushConsole(common);
    if (ready) {
        ready = In_BindingMenuLoad(&settings.binding_menu, &settings.live);
        const Com_Cvar *fps = Com_CvarFind(&common->cvars, CL_FPS_UNLOCK);
        if (fps) {
            snprintf(settings.framerate.committed, sizeof settings.framerate.committed, "%s", fps->value);
        } else {
            fprintf(stderr, "boot-config: cvar %s is not registered\n", CL_FPS_UNLOCK);
            ready = false;
        }
        QuickMatchChoices quick;
        load_quick_match(&common->cvars, &quick);
        QuickMatch_Remember(&quick);
    }
    uint32_t bytes = ready ? N64_RdramBytes(&common->cvars) : 0;
    if (!ready) {
        fprintf(stderr, "boot-config: common config startup failed\n");
        show_startup_error(crash_headless, "common config startup failed", user);
        goto failed;
    }
    int result = common->quit_saved ? 0 : 1;
    record_crash_settings(common);
    In_BindingMenuSetChangeHook(on_binding_settings_changed, common);
    /* Opt in and off by default: reads the two cvars once, then works on its own thread. Never blocks the start. */
    (void)Update_Start(&common->cvars, inst_game.version, NULL, NULL, update_notice, NULL);
    if (common->running) {
        open_mods(common, user);
        boot_pak_common = common;
        boot_pak_read(&common->cvars);
        boot_output(&common->cvars);
        /* The thread layout (com_workerThreads, r_smp, s_threaded) is read once here, before the game's loaders,
         * audio and frame loop start; a pool that cannot start leaves the loaders decoding on their own thread. */
        const Com_ThreadingSettings threading = Com_ThreadingSettingsRead(&common->cvars);
        (void)Com_ThreadsStart(&threading);
        /* Hold SDL_INIT_EVENTS while dispatch_commands is watched so a video subsystem restart during software OpenGL
         * fallback does not tear down the event loop and drop the watch. */
        if (!SDL_InitSubSystem(SDL_INIT_EVENTS)) {
            fprintf(stderr, "boot-config: cannot start SDL events: %s\n", SDL_GetError());
            goto failed;
        }
        if (!SDL_AddEventWatch(dispatch_commands, common)) {
            fprintf(stderr, "boot-config: cannot register command dispatch: %s\n", SDL_GetError());
            SDL_QuitSubSystem(SDL_INIT_EVENTS);
            goto failed;
        }
        /* The explicit command-line card takes precedence over the archived choice. */
        const Com_Cvar *card = explicit_cpak ? NULL : Com_CvarFind(&common->cvars, COM_CONTROLLER_PAK);
        const char *card_value = NULL;
        if (!explicit_cpak && card)
            card_value = card->value[0] ? card->value : "default";
        size_t args_capacity = (size_t)argc + 8;
        char **args = calloc(args_capacity, sizeof *args);
        if (!args) {
            SDL_RemoveEventWatch(dispatch_commands, common);
            SDL_QuitSubSystem(SDL_INIT_EVENTS);
            goto failed;
        }
        int args_count = argc;
        memcpy(args, argv, (size_t)argc * sizeof *args);
        if (!explicit_pak) {
            args[args_count++] = "--pak";
            args[args_count++] = bytes == UINT32_C(0x800000) ? "on" : "off";
            fprintf(stderr, "boot-config: com_expansionPak=%d rdram_bytes=0x%08x\n",
                    bytes == UINT32_C(0x800000), bytes);
        }
        if (card_value) {
            args[args_count++] = "--cpak";
            args[args_count++] = (char *)card_value;
            fprintf(stderr, "boot-config: %s=%s\n", COM_CONTROLLER_PAK, card_value);
        }
        {
            /* The native world and glyph modes default to 2, also when upgrading an older saved config. */
            const float native_world = Com_CvarNumber(&common->cvars, "r_nativeWorld");
            R_WorldMode = native_world >= 1.0f && native_world < 2.0f ? 1 : 2;
            if (R_WorldMode)
                fprintf(stderr, "boot-config: r_nativeWorld=%d\n", R_WorldMode);
        }
        {
            const float r_glyph = Com_CvarNumber(&common->cvars, "r_nativeGlyph");
            R_GlyphMode = r_glyph >= 1.0f && r_glyph < 2.0f ? 1 : 2;
            if (R_GlyphMode)
                fprintf(stderr, "boot-config: r_nativeGlyph=%d\n", R_GlyphMode);
        }
        console_install(common);
        if (!In_BindCommandsInit(&bind_commands, common, &settings.bindings))
            fprintf(stderr, "console: cannot register the binding commands\n");
        result = Sys_GameMain(args_count, args);
        In_BindCommandsShutdown(&bind_commands);
        console_remove();
        free(args);
        SDL_RemoveEventWatch(dispatch_commands, common);
        SDL_QuitSubSystem(SDL_INIT_EVENTS);
        /* An Options menu the game left without Go Back still holds staged changes: the quit save writes them. */
        (void)Com_ConfigCommit(common);
        /* Menu Quit and window close unwind through the shim's public game entry. */
        if (!result && !Com_Quit(common))
            result = 1;
    }
    goto cleanup;
failed:
    result = refused ? 2 : 1;
cleanup:
    Com_ThreadsShutdown(); /* the game and its loaders ended: the queued jobs finish and the workers join */
    boot_pak_common = NULL;
    Mods_Close();
    mod_context = NULL;
    if (bindings_bound)
        IN_HostUnbind();
    In_BindingMenuSetChangeHook(NULL, NULL);
    In_BindingMenuCancel(&settings.binding_menu);
    if (settings_bound)
        settings_unbind();
    Com_Shutdown(common);
    free(common);
    Sys_CrashUninstall();
    return result;
}
