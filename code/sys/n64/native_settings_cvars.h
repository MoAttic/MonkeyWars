/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef RWE_NATIVE_SETTINGS_CVARS_H
#define RWE_NATIVE_SETTINGS_CVARS_H

#include "ui/n64c_menu.h"
#include "core/n64c_ranges.h"
#include "qcommon/com_public.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static const char control_scheme_cvar[] = "in_controlScheme";

/* A whole number from 0 to the maximum the context carries (range_context), in digits alone with no leading zero. Each
 * cvar names its own maximum: two cvars that happen to share a range do not share a validator. */
static inline bool validate_range(void *context, const char *value) {
    const long maximum = (long)(intptr_t)context;
    long number = 0;
    size_t digits = 0;
    for (; value[digits]; ++digits) {
        if (value[digits] < '0' || value[digits] > '9' || digits >= 9)
            return false;
        number = number * 10 + (value[digits] - '0');
    }
    return digits && (digits == 1 || value[0] != '0') && number <= maximum;
}

static inline void *range_context(int maximum) {
    return (void *)(intptr_t)maximum;
}

static inline bool register_control_scheme(Com_Cvars *vars) {
    if (!Com_CvarRegister(vars, control_scheme_cvar, "2", COM_CVAR_ARCHIVE))
        return false;
    return Com_CvarSetValidator(vars, control_scheme_cvar, validate_range, range_context(N64C_CONTROL_SCHEME_MAX));
}

static const char show_fps_cvar[] = "r_showFps";
static const char hud_cvar[] = "r_hudCorners";
static const char frag_tag_bug_cvar[] = "g_fragTagBug";
static const char flyover_run_cvar[] = "g_flyoverRun";
static const char skip_intro_cvar[] = "g_skipIntro";
static const char language_cvar[] = "g_language";
static const char censored_models_cvar[] = "g_censoredModels";
static const char base_version_cvar[] = "g_baseVersion";
static const char enhanced_menus_cvar[] = "ui_enhancedMenus";
static const char remastered_look_cvar[] = "r_menuRemasteredLook";
static const char menu_cursor_cvar[] = "ui_menuCursor";
static const char ui_smooth_cvar[] = "ui_smoothFilter";
static const char enable_all_cheats_cvar[] = "g_enableAllCheats";
static const char enable_all_unlocks_cvar[] = "g_enableAllUnlocks";
static const char brightness_cvar[] = "r_brightness";
static const char weapon_models_cvar[] = "g_weaponModels";
static const char three_player_layout_cvar[] = "g_threePlayerLayout";

/* One of a fixed list of words, each exactly as written. The context is the list, ended by NULL. */
static inline bool validate_choice(void *context, const char *value) {
    for (const char *const *choice = context; *choice; ++choice)
        if (!strcmp(*choice, value))
            return true;
    return false;
}

/* A device or adapter name: the word auto or what the machine called it, printable, at most one cvar value long. */
static inline bool validate_hardware_name(void *context, const char *value) {
    (void)context;
    size_t length = 0;
    for (; value[length]; ++length)
        if ((unsigned char)value[length] < ' ' || value[length] == 127 || length >= COM_VALUE - 1)
            return false;
    return length > 0;
}

static const char *const renderer_choices[] = {"auto", "opengl", "vulkan", "software", NULL};
static const char *const audio_channel_choices[] = {"auto", "mono", "stereo", "5.1", "7.1", NULL};
static const char *const audio_spatial_choices[] = {"off", "hrtf", "surround", NULL};

/* r_renderer, r_adapter and r_display: where the picture is drawn and which monitor Fullscreen and Borderless Window cover. */
static inline bool register_video_output(Com_Cvars *vars) {
    return Com_CvarRegister(vars, COM_CVAR_RENDERER, "auto", COM_CVAR_ARCHIVE) &&
           Com_CvarSetValidator(vars, COM_CVAR_RENDERER, validate_choice, (void *)(uintptr_t)renderer_choices) &&
           Com_CvarRegister(vars, COM_CVAR_ADAPTER, "auto", COM_CVAR_ARCHIVE) &&
           Com_CvarSetValidator(vars, COM_CVAR_ADAPTER, validate_hardware_name, NULL) &&
           Com_CvarRegister(vars, COM_CVAR_DISPLAY, "0", COM_CVAR_ARCHIVE) &&
           Com_CvarSetValidator(vars, COM_CVAR_DISPLAY, validate_range, range_context(N64C_TOPOLOGY_MAX - 1));
}

/* s_device, s_channels and s_spatial: playback device, speaker layout and spatial processing mode. */
static inline bool register_audio_output(Com_Cvars *vars) {
    return Com_CvarRegister(vars, COM_CVAR_AUDIO_DEVICE, "auto", COM_CVAR_ARCHIVE) &&
           Com_CvarSetValidator(vars, COM_CVAR_AUDIO_DEVICE, validate_hardware_name, NULL) &&
           Com_CvarRegister(vars, COM_CVAR_AUDIO_CHANNELS, "auto", COM_CVAR_ARCHIVE) &&
           Com_CvarSetValidator(vars, COM_CVAR_AUDIO_CHANNELS, validate_choice, (void *)(uintptr_t)audio_channel_choices) &&
           Com_CvarRegister(vars, COM_CVAR_AUDIO_SPATIAL, "off", COM_CVAR_ARCHIVE) &&
           Com_CvarSetValidator(vars, COM_CVAR_AUDIO_SPATIAL, validate_choice, (void *)(uintptr_t)audio_spatial_choices);
}

/* register_native_settings runs before the settings load, so a missing cvar is a startup defect: named, never defaulted. */
static inline const char *native_cvar_text(const Com_Cvars *vars, const char *name) {
    const Com_Cvar *var = Com_CvarFind(vars, name);
    if (!var)
        fprintf(stderr, "boot-config: cvar %s is not registered\n", name);
    return var ? var->value : NULL;
}

static inline bool validate_toggle(void *context, const char *value) {
    (void)context;
    return !strcmp(value, "0") || !strcmp(value, "1");
}

/* A cart id such as "us-rev1" or "eu-x", or empty for the automatic base version. */
static inline bool validate_base_version(void *context, const char *value) {
    (void)context;
    size_t length = 0;
    for (; value[length]; ++length)
        if (length >= 15 || !((value[length] >= 'a' && value[length] <= 'z') ||
                              (value[length] >= '0' && value[length] <= '9') || value[length] == '-'))
            return false;
    return true;
}

/**
 * Cvar validator for g_language.
 * A BCP-47 language tag such as "en", "fr" or "pt-BR": groups of 1 to 8 letters or digits joined by "-", under 16
 * characters in all. The menu's languages are the i18n/<tag>.json files, so no list of tags is held here.
 * "auto" is no tag: the language is always a tag the player chose or the default en.
 *
 * @param context Unused.
 * @param value The text offered to the cvar.
 * @return True when the text is a tag.
 */
static inline bool validate_language(void *context, const char *value) {
    (void)context;
    if (value[0] && (value[0] | 0x20) == 'a' && (value[1] | 0x20) == 'u' && value[1] && (value[2] | 0x20) == 't' &&
        value[2] && (value[3] | 0x20) == 'o' && value[3] && !value[4])
        return false;
    if ((value[0] | 0x20) < 'a' || (value[0] | 0x20) > 'z') /* the language subtag is letters: no number is a language */
        return false;
    size_t length = 0, group = 0;
    for (; value[length]; ++length) {
        const char c = value[length];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) {
            if (++group > 8) return false;
        } else if (c == '-' && group) {
            group = 0;
        } else {
            return false;
        }
    }
    return length > 0 && length < 16 && group > 0;
}

/* The cartridge's own settings (N64cGameSettings): empty while the player has not chosen one, so the game keeps the
 * cartridge's value, else a whole number from 0 to the setting's maximum (n64c_game_setting_max). */
static const char *const game_setting_names[N64C_GAME_SETTINGS] = {
    [N64C_GAME_MUSIC_VOLUME] = "s_musicVolume",
    [N64C_GAME_SOUND_VOLUME] = "s_soundVolume",
    [N64C_GAME_BLOOD_COLOR] = "g_bloodColor",
    [N64C_GAME_TWO_PLAYER_LAYOUT] = "g_twoPlayerLayout"
};

static inline bool validate_game_setting(void *context, const char *value)
{
    return !value[0] || validate_range(context, value);
}

static inline bool register_game_settings(Com_Cvars *vars)
{
    for (int i = 0; i < N64C_GAME_SETTINGS; ++i)
        if (!Com_CvarRegister(vars, game_setting_names[i], "", COM_CVAR_ARCHIVE) ||
            !Com_CvarSetValidator(vars, game_setting_names[i], validate_game_setting,
                                  range_context(n64c_game_setting_max(i))))
            return false;
    return true;
}

/* The cvar text of a game setting: empty when the player has not chosen it. */
static inline void game_setting_text(const N64cGameSettings *game, int setting, char *text, size_t capacity)
{
    if (game->chosen & (1u << setting))
        snprintf(text, capacity, "%d", game->value[setting]);
    else if (capacity)
        text[0] = '\0';
}

static const char *const advanced_names[N64C_VIDEO_ADVANCED_FIELDS] = {
    [N64C_TEXTURE_FILTER] = "r_textureFilter",
    [N64C_MSAA] = "r_msaa",
    [N64C_FOV] = "r_fov",
    [N64C_WORLD_SMOOTH] = "r_renderScaleSmooth",
    [N64C_DYNAMIC_LIGHTING] = "r_dynamicLighting",
    [N64C_LIGHTING_MODE] = "r_lightingMode",
    [N64C_SHADOW_QUALITY] = "r_shadowQuality"
};
/* The text a field reads when settings.json does not name it. */
static const char *const advanced_defaults[N64C_VIDEO_ADVANCED_FIELDS] = {
    [N64C_TEXTURE_FILTER] = "0", [N64C_MSAA] = "0", [N64C_FOV] = "0", [N64C_WORLD_SMOOTH] = "0",
    [N64C_DYNAMIC_LIGHTING] = "1", [N64C_LIGHTING_MODE] = "1", [N64C_SHADOW_QUALITY] = "0"
};

static const char *const player_fov_cvars[N64C_PLAYER_SLOTS] = {"r_fov1", "r_fov2", "r_fov3", "r_fov4"};
static const char *const player_hud_cvars[N64C_PLAYER_SLOTS] = {
    "r_hudCorners1", "r_hudCorners2", "r_hudCorners3", "r_hudCorners4"
};

static inline bool register_native_settings(Com_Cvars *vars) {
    for (int i = 0; i < N64C_VIDEO_ADVANCED_FIELDS; ++i)
        if (!Com_CvarRegister(vars, advanced_names[i], advanced_defaults[i], COM_CVAR_ARCHIVE))
            return false;
    for (int p = 0; p < N64C_PLAYER_SLOTS; ++p)
        if (!Com_CvarRegister(vars, player_fov_cvars[p], "0", COM_CVAR_ARCHIVE) ||
            !Com_CvarRegister(vars, player_hud_cvars[p], "1", COM_CVAR_ARCHIVE) ||
            !Com_CvarSetValidator(vars, player_hud_cvars[p], validate_toggle, NULL))
            return false;
    if (!Com_CvarRegister(vars, hud_cvar, "1", COM_CVAR_ARCHIVE) ||
        !Com_CvarSetValidator(vars, hud_cvar, validate_toggle, NULL) ||
        !Com_CvarRegister(vars, show_fps_cvar, "0", COM_CVAR_ARCHIVE) ||
        !Com_CvarSetValidator(vars, show_fps_cvar, validate_toggle, NULL) ||
        !Com_CvarRegister(vars, frag_tag_bug_cvar, "0", COM_CVAR_ARCHIVE) ||
        !Com_CvarSetValidator(vars, frag_tag_bug_cvar, validate_toggle, NULL) ||
        !Com_CvarRegister(vars, flyover_run_cvar, "0", COM_CVAR_ARCHIVE) ||
        !Com_CvarSetValidator(vars, flyover_run_cvar, validate_toggle, NULL) ||
        !Com_CvarRegister(vars, skip_intro_cvar, "0", COM_CVAR_ARCHIVE) ||
        !Com_CvarSetValidator(vars, skip_intro_cvar, validate_toggle, NULL) ||
        !Com_CvarRegister(vars, language_cvar, "en", COM_CVAR_ARCHIVE) ||
        !Com_CvarSetValidator(vars, language_cvar, validate_language, NULL) ||
        !Com_CvarRegister(vars, censored_models_cvar, "0", COM_CVAR_ARCHIVE) ||
        !Com_CvarSetValidator(vars, censored_models_cvar, validate_toggle, NULL) ||
        !Com_CvarRegister(vars, base_version_cvar, "", COM_CVAR_ARCHIVE) ||
        !Com_CvarSetValidator(vars, base_version_cvar, validate_base_version, NULL) ||
        !Com_CvarRegister(vars, enable_all_cheats_cvar, "0", COM_CVAR_ARCHIVE) ||
        !Com_CvarSetValidator(vars, enable_all_cheats_cvar, validate_toggle, NULL) ||
        !Com_CvarRegister(vars, enable_all_unlocks_cvar, "0", COM_CVAR_ARCHIVE) ||
        !Com_CvarSetValidator(vars, enable_all_unlocks_cvar, validate_toggle, NULL) ||
        !Com_CvarRegister(vars, brightness_cvar, "50", COM_CVAR_ARCHIVE) ||
        !Com_CvarSetValidator(vars, brightness_cvar, validate_range, range_context(N64C_RANGE_PERCENT_MAX)) ||
        !Com_CvarRegister(vars, weapon_models_cvar, "0", COM_CVAR_ARCHIVE) ||
        !Com_CvarSetValidator(vars, weapon_models_cvar, validate_range, range_context(N64C_WEAPON_MODELS_MAX)) ||
        !Com_CvarRegister(vars, three_player_layout_cvar, "0", COM_CVAR_ARCHIVE) ||
        !Com_CvarSetValidator(vars, three_player_layout_cvar, validate_range, range_context(N64C_THREE_PLAYER_MAX)))
        return false;
    const char *const default_on_toggles[] = {
        enhanced_menus_cvar, remastered_look_cvar, menu_cursor_cvar, ui_smooth_cvar
    };
    for (size_t i = 0; i < sizeof default_on_toggles / sizeof *default_on_toggles; ++i)
        if (!Com_CvarRegister(vars, default_on_toggles[i], "1", COM_CVAR_ARCHIVE) ||
            !Com_CvarSetValidator(vars, default_on_toggles[i], validate_toggle, NULL))
            return false;
    return register_control_scheme(vars) && register_video_output(vars) && register_audio_output(vars) &&
           register_game_settings(vars);
}

#endif
