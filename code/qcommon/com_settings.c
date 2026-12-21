/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "com_settings.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define SW(group, name, fallback) {group, name, COM_SETTING_SWITCH, 0, 1, fallback}
#define RANGE(group, name, lo, hi, fallback) {group, name, COM_SETTING_RANGE, lo, hi, fallback}
#define TEXT(group, name, fallback) {group, name, COM_SETTING_TEXT, 0, 0, fallback}
#define CHOSEN(group, name, hi) {group, name, COM_SETTING_CHOSEN, 0, hi, ""}

/* The ranges are the ones the options pages offer (code/ui/ui_menu.h and the shim's range header). A NULL default is one the
 * variable's own registration sets. */
static const Com_Setting settings[] = {
    RANGE("video", "r_fullscreen", 0, 2, NULL),
    RANGE("video", "r_renderScale", 0, 200, NULL),
    RANGE("video", "r_aspectRatio", 0, 4, NULL),
    SW("video", "r_fpsUnlock", NULL),
    TEXT("video", "r_fpsCap", NULL),
    SW("video", "r_vsync", NULL),
    SW("video", "r_vrr", NULL),
    RANGE("video", "r_brightness", 0, 100, "50"),
    TEXT("video", "r_renderer", "auto"),
    TEXT("video", "r_adapter", "auto"),
    RANGE("video", "r_display", 0, 15, "0"),
    RANGE("video", "r_textureFilter", 0, 2, "0"),
    RANGE("video", "r_msaa", 0, 8, "0"),
    RANGE("video", "r_fov", 0, 110, "0"),
    SW("video", "r_renderScaleSmooth", "0"),
    SW("video", "r_dynamicLighting", "1"),
    RANGE("video", "r_lightingMode", 0, 2, "1"),
    RANGE("video", "r_shadowQuality", 0, 3, "0"),
    SW("video", "r_showFps", "0"),
    SW("video", "r_hudCorners", "1"),
    SW("video", "r_menuRemasteredLook", "1"),
    SW("video", "ui_menuCursor", "1"),
    SW("video", "ui_smoothFilter", "1"),

    TEXT("sound", "volume", "0.15"),
    CHOSEN("sound", "s_musicVolume", 255),
    CHOSEN("sound", "s_soundVolume", 255),
    TEXT("sound", "s_device", "auto"),
    TEXT("sound", "s_channels", "auto"),
    TEXT("sound", "s_spatial", "off"),

    RANGE("player", "in_controlScheme", 0, 2, "2"),
    RANGE("player", "in_mouseSensitivity", 1, 32, "8"),
    SW("player", "in_mouseInvert", "0"),
    RANGE("player", "in_deadzone", 0, 50, "24"),
    RANGE("player", "in_lookSensitivity", 1, 32, "16"),
    SW("player", "in_walkToggle", "0"),
    SW("player", "in_rumble", "1"),
    RANGE("player", "r_fov1", 0, 110, "0"),
    RANGE("player", "r_fov2", 0, 110, "0"),
    RANGE("player", "r_fov3", 0, 110, "0"),
    RANGE("player", "r_fov4", 0, 110, "0"),
    SW("player", "r_hudCorners1", "1"),
    SW("player", "r_hudCorners2", "1"),
    SW("player", "r_hudCorners3", "1"),
    SW("player", "r_hudCorners4", "1"),

    SW("game", "g_fragTagBug", "0"),
    SW("game", "g_flyoverRun", "0"),
    SW("game", "g_skipIntro", "0"),
    TEXT("game", "g_language", "en"),
    SW("game", "g_censoredModels", "0"),
    TEXT("game", "g_baseVersion", ""),
    SW("game", "g_enableAllCheats", "0"),
    SW("game", "g_enableAllUnlocks", "0"),
    RANGE("game", "g_weaponModels", 0, 2, "0"),
    RANGE("game", "g_threePlayerLayout", 0, 1, "0"),
    CHOSEN("game", "g_bloodColor", 2),
    CHOSEN("game", "g_twoPlayerLayout", 1),
    SW("game", "ui_enhancedMenus", "1"),

    RANGE("match", "g_quickSkill", 0, 4, NULL),

    TEXT("system", "fs_game", ""),
    SW("system", "com_expansionPak", "1"),
    SW("system", "com_updateCheck", NULL),
    RANGE("system", "con_scrollback", 0, 1000000, "4096"),
    /* Registered by Com_ThreadingRegisterCvars (com_simloop.h) and read once at start. */
    RANGE("system", "com_workerThreads", -1, 16, NULL),
    SW("system", "r_smp", NULL),
    SW("system", "s_threaded", NULL),
};
#define SETTINGS (sizeof settings / sizeof settings[0])

static const char *const groups[COM_SETTING_GROUPS] = {"video", "sound", "player", "game", "match", "system"};
const char *Com_SettingGroupName(int group) {
    return group >= 0 && group < COM_SETTING_GROUPS ? groups[group] : NULL;
}
size_t Com_SettingCount(void) { return SETTINGS; }
const Com_Setting *Com_SettingAt(size_t index) { return index < SETTINGS ? &settings[index] : NULL; }
const Com_Setting *Com_SettingFind(const char *name) {
    for (size_t i = 0; name && i < SETTINGS; ++i)
        if (!strcmp(settings[i].name, name))
            return &settings[i];
    return NULL;
}
size_t Com_SettingGroupCount(const char *group) {
    size_t count = 0;
    for (size_t i = 0; group && i < SETTINGS; ++i)
        count += !strcmp(settings[i].group, group);
    return count;
}

#if defined(__GNUC__)
__attribute__((format(printf, 2, 3)))
#endif
static void say(Com_Context *common, const char *format, ...) {
    char line[COM_COMMAND_TEXT];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof line, format, args);
    va_end(args);
    Com_Print(common, line);
}

static void range_text(const Com_Setting *setting, char *out, size_t capacity) {
    switch (setting->kind) {
    case COM_SETTING_SWITCH: snprintf(out, capacity, "0 or 1"); break;
    case COM_SETTING_RANGE: snprintf(out, capacity, "%d to %d", setting->min, setting->max); break;
    case COM_SETTING_CHOSEN: snprintf(out, capacity, "%d to %d or empty", setting->min, setting->max); break;
    default: snprintf(out, capacity, "text"); break;
    }
}

static void settings_command(void *context, const Com_Command *command) {
    Com_Context *common = context;
    if (command->argc > 2) {
        say(common, "usage: settings [video|sound|player|game|match|system]");
        return;
    }
    if (command->argc == 1) {
        for (int g = 0; g < COM_SETTING_GROUPS; ++g)
            say(common, "%s: %zu settings", groups[g], Com_SettingGroupCount(groups[g]));
        say(common, "settings <group> lists one group");
        return;
    }
    const char *group = command->argv[1];
    if (!Com_SettingGroupCount(group)) {
        say(common, "settings: no such group \"%s\", use video, sound, player, game, match or system", group);
        return;
    }
    for (size_t i = 0; i < SETTINGS; ++i) {
        const Com_Setting *setting = &settings[i];
        char range[48];
        if (strcmp(setting->group, group))
            continue;
        range_text(setting, range, sizeof range);
        const Com_Cvar *var = Com_CvarFind(&common->cvars, setting->name);
        say(common, "%s \"%s\" (%s, default \"%s\")", setting->name, var ? var->value : "unset", range,
            setting->fallback ? setting->fallback : "set at start");
    }
    if (!strcmp(group, "match"))
        say(common, "map mode players bots weapons views skill timelimit fraglimit taglimit characters edit the pending match, matchspec shows it");
}

/* Puts one setting back. Returns 1 when it was reset, 0 when the variable refused the value, -1 when it is not registered.
 * A setting with no default of its own goes back to the value it registered with. */
static int reset_one(Com_Context *common, const Com_Setting *setting) {
    if (!Com_CvarFind(&common->cvars, setting->name))
        return -1;
    if (!setting->fallback)
        return Com_CvarReset(&common->cvars, setting->name) ? 1 : 0; /* the value it registered with */
    return Com_CvarSet(&common->cvars, setting->name, setting->fallback) ? 1 : 0;
}

static void reset_command(void *context, const Com_Command *command) {
    Com_Context *common = context;
    if (command->argc != 2) {
        say(common, "usage: settingreset <video|sound|player|game|match|system|all|variable>");
        return;
    }
    const char *target = command->argv[1];
    const Com_Setting *one = Com_SettingFind(target);
    const bool all = !strcmp(target, "all");
    if (!one && !all && !Com_SettingGroupCount(target)) {
        say(common, "settingreset: no such group or setting \"%s\"", target);
        return;
    }
    int done = 0, kept = 0, missing = 0;
    for (size_t i = 0; i < SETTINGS; ++i) {
        if (one ? &settings[i] != one : (!all && strcmp(settings[i].group, target)))
            continue;
        const int result = reset_one(common, &settings[i]);
        done += result > 0;
        kept += result == 0;
        missing += result < 0;
    }
    say(common, "settingreset %s: %d reset, %d refused, %d not registered", target, done, kept, missing);
}

static void toggle_command(void *context, const Com_Command *command) {
    Com_Context *common = context;
    if (command->argc < 2) {
        say(common, "usage: toggle <variable> [value ...]");
        return;
    }
    const Com_Cvar *var = Com_CvarFind(&common->cvars, command->argv[1]);
    if (!var) {
        say(common, "toggle: no such variable \"%s\"", command->argv[1]);
        return;
    }
    const char *next;
    if (command->argc == 2) {
        if (strcmp(var->value, "0") && strcmp(var->value, "1")) {
            say(common, "toggle: \"%s\" is \"%s\", give the values to step through", var->name, var->value);
            return;
        }
        next = var->value[0] == '0' ? "1" : "0";
    } else {
        /* The value after the one it holds, wrapping, and the first when it holds none of them. */
        next = command->argv[2];
        for (size_t i = 2; i < command->argc; ++i)
            if (!strcmp(var->value, command->argv[i])) {
                next = command->argv[i + 1 < command->argc ? i + 1 : 2];
                break;
            }
    }
    char name[COM_NAME];
    snprintf(name, sizeof name, "%s", var->name);
    if (!Com_CvarSet(&common->cvars, name, next))
        say(common, "toggle: \"%s\" refuses \"%s\"", name, next);
    else
        say(common, "\"%s\" is \"%s\"", name, next);
}

static const struct {
    const char *name, *help;
    Com_CommandFn function;
} commands[] = {
    {"settings", "settings [group] : list the video, sound, player, game, match or system settings", settings_command},
    {"settingreset", "settingreset <group|all|variable> : put settings back to their defaults", reset_command},
    {"toggle", "toggle <variable> [value ...] : flip a 0 or 1 variable, or step through the values", toggle_command},
};
#define COMMANDS (sizeof commands / sizeof commands[0])

bool Com_SettingsConsoleInit(Com_Context *common) {
    if (!common)
        return false;
    for (size_t i = 0; i < COMMANDS; ++i)
        if (Com_CommandFind(&common->commands, commands[i].name))
            return false;
    for (size_t i = 0; i < COMMANDS; ++i)
        if (!Com_CommandRegisterHelp(&common->commands, commands[i].name, commands[i].help, commands[i].function,
                                     common)) {
            while (i--)
                (void)Com_CommandUnregister(&common->commands, commands[i].name);
            return false;
        }
    return true;
}

void Com_SettingsConsoleShutdown(Com_Context *common) {
    if (!common)
        return;
    for (size_t i = 0; i < COMMANDS; ++i) {
        const Com_CommandEntry *entry = Com_CommandFind(&common->commands, commands[i].name);
        if (entry && entry->function == commands[i].function)
            (void)Com_CommandUnregister(&common->commands, commands[i].name);
    }
}
