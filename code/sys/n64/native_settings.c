/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "native_settings.h"
#include "native_json.h"
#include "native_controls_json.h"
#include "quick_match.h"
#include "gfx/n64c_world_scale.h"
#include "ui/n64c_menu.h"
#include "core/n64c_ranges.h"

#include <limits.h>
#include <math.h>
#include <stdatomic.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* TYPE_CHOSEN is a whole number the player may not have chosen yet: an empty cvar is no member, so the file keeps no
 * value for it and a load leaves the cvar empty. */
typedef enum { TYPE_TEXT, TYPE_SWITCH, TYPE_INTEGER, TYPE_NUMBER, TYPE_FPS_CAP, TYPE_SCALE, TYPE_SAMPLES, TYPE_FIELD_OF_VIEW,
               TYPE_CHOSEN } Type;
typedef struct {
    const char *cvar;
    const char *section;
    const char *key;
    Type type;
    int min;
    int max;
} Field;
static const Field fields[] = {
    {"r_windowWidth", "video", "window_width", TYPE_INTEGER, 1, INT_MAX},
    {"r_windowHeight", "video", "window_height", TYPE_INTEGER, 1, INT_MAX},
    {"r_fullscreen", "video", "fullscreen", TYPE_INTEGER, N64C_WIN_WINDOWED, N64C_WIN_FULLSCREEN},
    {"r_renderScale", "video", "render_scale", TYPE_SCALE, 0, N64C_RANGE_RENDER_SCALE_MAX},
    {"r_aspectRatio", "video", "aspect_ratio", TYPE_INTEGER, N64C_ASPECT_AUTO, N64C_ASPECT_MAX},
    {"r_fpsUnlock", "video", "unlock_fps", TYPE_SWITCH, 0, 0},
    {"r_fpsCap", "video", "fps_cap", TYPE_FPS_CAP, N64C_CAP_HZ_MIN, N64C_CAP_HZ_MAX},
    {"r_vsync", "video", "vsync", TYPE_SWITCH, 0, 0},
    {"r_brightness", "video", "brightness", TYPE_INTEGER, 0, N64C_RANGE_PERCENT_MAX},
    {COM_CVAR_RENDERER, "video", "renderer", TYPE_TEXT, 0, 0},
    {COM_CVAR_ADAPTER, "video", "adapter", TYPE_TEXT, 0, 0},
    {COM_CVAR_DISPLAY, "video", "display", TYPE_INTEGER, 0, N64C_TOPOLOGY_MAX - 1},
    {"volume", "audio", "volume", TYPE_NUMBER, 0, 1},
    {"s_musicSource", "audio", "music_source", TYPE_TEXT, 0, 0},
    {"s_reverb", "audio", "reverb", TYPE_TEXT, 0, 0},
    {COM_CVAR_AUDIO_DEVICE, "audio", "device", TYPE_TEXT, 0, 0},
    {COM_CVAR_AUDIO_CHANNELS, "audio", "channels", TYPE_TEXT, 0, 0},
    {COM_CVAR_AUDIO_SPATIAL, "audio", "spatial", TYPE_TEXT, 0, 0},
    {"s_musicVolume", "audio", "music_volume", TYPE_CHOSEN, 0, N64C_GAME_VOLUME_MAX},
    {"s_soundVolume", "audio", "sound_volume", TYPE_CHOSEN, 0, N64C_GAME_VOLUME_MAX},
    {"in_controlScheme", "controls", "scheme", TYPE_INTEGER, 0, N64C_CONTROL_SCHEME_MAX},
    {"in_mouseSensitivity", "controls", "mouse_sensitivity", TYPE_INTEGER, N64C_RANGE_SENSITIVITY_MIN,
     N64C_RANGE_SENSITIVITY_MAX},
    {"in_mouseInvert", "controls", "mouse_invert", TYPE_SWITCH, 0, 0},
    {"in_deadzone", "controls", "deadzone", TYPE_INTEGER, 0, N64C_RANGE_DEAD_ZONE_MAX},
    {"in_lookSensitivity", "controls", "look_sensitivity", TYPE_INTEGER, N64C_RANGE_SENSITIVITY_MIN,
     N64C_RANGE_SENSITIVITY_MAX},
    {"in_walkToggle", "controls", "walk_toggle", TYPE_SWITCH, 0, 0},
    {"in_rumble", "controls", "rumble", TYPE_SWITCH, 0, 0},
    {"g_fragTagBug", "game", "frag_tag_bug", TYPE_SWITCH, 0, 0},
    {"g_skipIntro", "game", "skip_intro", TYPE_SWITCH, 0, 0},
    {"g_language", "game", "language", TYPE_TEXT, 0, 0},
    {"g_censoredModels", "game", "censored_models", TYPE_SWITCH, 0, 0},
    {"g_baseVersion", "game", "base_version", TYPE_TEXT, 0, 0},
    {"g_enableAllCheats", "game", "enable_all_cheats", TYPE_SWITCH, 0, 0},
    {"g_enableAllUnlocks", "game", "enable_all_unlocks", TYPE_SWITCH, 0, 0},
    {"g_weaponModels", "game", "weapon_models", TYPE_INTEGER, 0, N64C_WEAPON_MODELS_MAX},
    {"g_threePlayerLayout", "game", "three_player_layout", TYPE_INTEGER, 0, N64C_THREE_PLAYER_MAX},
    {"g_bloodColor", "game", "blood_color", TYPE_CHOSEN, 0, N64C_BLOOD_COLOR_MAX},
    {"g_twoPlayerLayout", "game", "two_player_layout", TYPE_CHOSEN, 0, N64C_TWO_PLAYER_LAYOUT_MAX},
    {"g_quickSkill", "game", "quick_skill", TYPE_INTEGER, QUICK_MATCH_SKILL_MIN, QUICK_MATCH_SKILL_MAX},
    {"fs_game", "game", "mod", TYPE_TEXT, 0, 0},
    {"fs_basepath", "game", "base_path", TYPE_TEXT, 0, 0},
    {"fs_homepath", "game", "home_path", TYPE_TEXT, 0, 0},
    {"fs_modpath", "game", "mod_path", TYPE_TEXT, 0, 0},
    {"com_updateCheck", "game", "update_check", TYPE_SWITCH, 0, 0},
    {"com_updateUrl", "game", "update_url", TYPE_TEXT, 0, 0},
    {"r_hudCorners", "hud", "corners", TYPE_SWITCH, 0, 0},
    {"r_showFps", "hud", "show_fps", TYPE_SWITCH, 0, 0},
    {"r_menuRemasteredLook", "menu", "remastered", TYPE_SWITCH, 0, 0},
    {"ui_menuCursor", "menu", "cursor", TYPE_SWITCH, 0, 0},
    {"com_expansionPak", "n64", "expansion_pak", TYPE_SWITCH, 0, 0},
    {COM_CONTROLLER_PAK, "n64", "controller_pak", TYPE_TEXT, 0, 0},
    {"r_textureFilter", "graphics", "texture_filter", TYPE_INTEGER, 0, 2},
    {"r_msaa", "graphics", "msaa", TYPE_SAMPLES, 0, 8},
    {"r_fov", "graphics", "fov", TYPE_FIELD_OF_VIEW, N64C_FOV_ORIGINAL, N64C_FOV_MAX},
    {"r_renderScaleSmooth", "graphics", "render_scale_smooth", TYPE_SWITCH, 0, 0},
    {"r_dynamicLighting", "graphics", "dynamic_lighting", TYPE_SWITCH, 0, 0},
    {"r_screenFilter", "graphics", "screen_filter", TYPE_TEXT, 0, 0},
    {"r_fov1", "players", "p1_fov", TYPE_FIELD_OF_VIEW, N64C_FOV_ORIGINAL, N64C_FOV_MAX},
    {"r_fov2", "players", "p2_fov", TYPE_FIELD_OF_VIEW, N64C_FOV_ORIGINAL, N64C_FOV_MAX},
    {"r_fov3", "players", "p3_fov", TYPE_FIELD_OF_VIEW, N64C_FOV_ORIGINAL, N64C_FOV_MAX},
    {"r_fov4", "players", "p4_fov", TYPE_FIELD_OF_VIEW, N64C_FOV_ORIGINAL, N64C_FOV_MAX},
    {"r_hudCorners1", "players", "p1_hud_corners", TYPE_SWITCH, 0, 0},
    {"r_hudCorners2", "players", "p2_hud_corners", TYPE_SWITCH, 0, 0},
    {"r_hudCorners3", "players", "p3_hud_corners", TYPE_SWITCH, 0, 0},
    {"r_hudCorners4", "players", "p4_hud_corners", TYPE_SWITCH, 0, 0},
};
static const char *const sections[] = {"video", "audio", "controls", "bindings", "game", "hud", "menu", "n64",
                                       "graphics", "players", "archived_cvars"};
#define COUNT(items) (sizeof(items) / sizeof *(items))
enum { WHY = 1024 };

/* A console line built like printf. */
static void Say(Com_Context *common, const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    const int length = vsnprintf(NULL, 0, format, arguments);
    va_end(arguments);
    char *message = length >= 0 ? malloc((size_t)length + 1) : NULL;
    if (!message)
        return;
    va_start(arguments, format);
    vsnprintf(message, (size_t)length + 1, format, arguments);
    va_end(arguments);
    Com_Print(common, message);
    free(message);
}

static bool Binding(const char *name)
{
    const size_t length = strlen(name);
    if (length < 10 || strncmp(name, "in_bind", 7) || name[7] < '1' || name[7] > '4' || name[8] != '_')
        return false;
    const char *device = name + 9;
    return !strcmp(device, "keyboard") || !strcmp(device, "mouse") || !strcmp(device, "gamepad");
}

static const Field *FindField(const char *name)
{
    for (size_t i = 0; i < COUNT(fields); ++i)
        if (!strcmp(name, fields[i].cvar))
            return &fields[i];
    return NULL;
}

static bool SafeValue(const char *value, size_t length)
{
    return length < COM_VALUE && !memchr(value, '\0', length);
}

static double Clamp(double value, double low, double high) { return value < low ? low : high < value ? high : value; }

static double Bounded(const Field *field, double value)
{
    const double bounded = Clamp(value, field->min, field->max);
    switch (field->type) {
    case TYPE_SCALE: return n64c_world_scale_migrate((int)bounded);
    case TYPE_SAMPLES: {
        static const int samples[] = {8, 4, 2, 0};
        for (size_t i = 0; i < COUNT(samples); ++i)
            if (bounded >= samples[i])
                return samples[i];
        return 0;
    }
    case TYPE_FIELD_OF_VIEW: {
        const double original = N64C_FOV_ORIGINAL, step = N64C_FOV_STEP;
        return bounded == original ? original : Clamp(round(bounded / step) * step, N64C_FOV_MIN, N64C_FOV_MAX);
    }
    default: return bounded;
    }
}

/* A setting the player has not chosen: it has no member in the file. */
static bool Unchosen(const Field *field, const char *value) { return field->type == TYPE_CHOSEN && !value[0]; }

/* The typed member for a cvar value, NULL when the value will not encode. */
static NativeJson *Encode(const Field *field, const char *value)
{
    if (field->type == TYPE_TEXT || (field->type == TYPE_FPS_CAP && (!strcmp(value, "auto") || !strcmp(value, "max"))))
        return NativeJson_String(value);
    if (field->type == TYPE_SWITCH) {
        if (!strcmp(value, "0") || !strcmp(value, "1"))
            return NativeJson_Bool(!strcmp(value, "1"));
        return NULL;
    }
    char *end = NULL;
    const double number = strtod(value, &end);
    if (end == value || *end || !isfinite(number) || (field->type != TYPE_NUMBER && trunc(number) != number))
        return NULL;
    const double bounded = Bounded(field, number);
    if (field->type == TYPE_NUMBER)
        return NativeJson_Float(bounded);
    return NativeJson_Integer((int)bounded);
}

/* The cvar text of a member into text (COM_VALUE bytes), false when the member is not a valid value. */
static bool Decode(const Field *field, const NativeJson *value, char *text)
{
    if (field->type == TYPE_TEXT || (field->type == TYPE_FPS_CAP && NativeJson_IsString(value))) {
        size_t length;
        const char *string = NativeJson_GetString(value, &length);
        if (!string || !SafeValue(string, length))
            return false;
        memcpy(text, string, length + 1);
        return field->type != TYPE_FPS_CAP || !strcmp(text, "auto") || !strcmp(text, "max");
    }
    if (field->type == TYPE_SWITCH) {
        if (!NativeJson_IsBool(value))
            return false;
        snprintf(text, COM_VALUE, "%s", NativeJson_GetBool(value) ? "1" : "0");
        return true;
    }
    if (field->type == TYPE_NUMBER && NativeJson_IsNumber(value)) {
        NativeJson_FormatNumber(Bounded(field, NativeJson_GetNumber(value)), text, COM_VALUE);
        return true;
    }
    if (!NativeJson_IsInteger(value) || field->type == TYPE_NUMBER)
        return false;
    snprintf(text, COM_VALUE, "%d", (int)Bounded(field, NativeJson_GetNumber(value)));
    return true;
}

/* The line names the setting up to a NUL it holds, as the console shows any text. */
static void Ignored(Com_Context *common, const char *name, size_t length)
{
    if (memchr(name, '\0', length))
        Say(common, "settings.json: ignored %s", name);
    else
        Say(common, "settings.json: ignored %s, its value is not valid.", name);
}

/* A setting the file leaves out keeps its default. A setting it holds that is not valid is named and ignored. */
static void Apply(Com_Context *common, const NativeJson *document)
{
    Com_Cvars *vars = &common->cvars;
    char value[COM_VALUE];
    for (size_t i = 0; i < COUNT(fields); ++i) {
        const Field *field = &fields[i];
        const NativeJson *member = NativeJson_Member(NativeJson_Member(document, field->section), field->key);
        if (NativeJson_IsNull(member) || !Com_CvarFind(vars, field->cvar))
            continue; /* a setting this build does not have */
        if (!Decode(field, member, value) || !Com_CvarSet(vars, field->cvar, value))
            Ignored(common, field->cvar, strlen(field->cvar));
    }
    const NativeJson *video = NativeJson_Member(document, "video");
    if (NativeJson_IsNull(NativeJson_Member(video, "aspect_ratio")) && Com_CvarFind(vars, "r_aspectRatio")) {
        const NativeJson *legacy_wide = NativeJson_Member(video, "widescreen");
        if (NativeJson_IsBool(legacy_wide))
            (void)Com_CvarSet(vars, "r_aspectRatio", NativeJson_GetBool(legacy_wide) ? "0" : "1");
    }
    const NativeJson *players = NativeJson_Member(document, "players");
    {
        static const char *const fov_keys[4] = {"p1_fov", "p2_fov", "p3_fov", "p4_fov"};
        static const char *const fov_cvars[4] = {"r_fov1", "r_fov2", "r_fov3", "r_fov4"};
        bool has_player_fov = false;
        for (int p = 0; p < 4; ++p)
            has_player_fov |= !NativeJson_IsNull(NativeJson_Member(players, fov_keys[p]));
        if (!has_player_fov) {
            const Com_Cvar *legacy_fov = Com_CvarFind(vars, "r_fov");
            if (legacy_fov)
                for (int p = 0; p < 4; ++p)
                    if (Com_CvarFind(vars, fov_cvars[p])) (void)Com_CvarSet(vars, fov_cvars[p], legacy_fov->value);
        }
        static const char *const hud_keys[4] = {"p1_hud_corners", "p2_hud_corners", "p3_hud_corners", "p4_hud_corners"};
        static const char *const hud_cvars[4] = {"r_hudCorners1", "r_hudCorners2", "r_hudCorners3", "r_hudCorners4"};
        bool has_player_hud = false;
        for (int p = 0; p < 4; ++p)
            has_player_hud |= !NativeJson_IsNull(NativeJson_Member(players, hud_keys[p]));
        if (!has_player_hud) {
            const Com_Cvar *legacy_hud = Com_CvarFind(vars, "r_hudCorners");
            if (legacy_hud)
                for (int p = 0; p < 4; ++p)
                    if (Com_CvarFind(vars, hud_cvars[p])) (void)Com_CvarSet(vars, hud_cvars[p], legacy_hud->value);
        }
    }
    for (size_t i = 0; i < vars->count; ++i) {
        const char *name = vars->entries[i].name;
        if (!Binding(name))
            continue;
        const NativeJson *member = NativeJson_Member(NativeJson_Member(document, "bindings"), name + 7);
        if (NativeJson_IsNull(member))
            continue;
        size_t length;
        const char *text = NativeJson_GetString(member, &length);
        if (!text || !SafeValue(text, length) || !Com_CvarSet(vars, name, text))
            Ignored(common, name, strlen(name));
    }
    const NativeJson *archived = NativeJson_Member(document, "archived_cvars");
    for (size_t i = 0; i < NativeJson_Size(archived); ++i) {
        size_t name_length, length;
        const char *name = NativeJson_KeyAt(archived, i, &name_length);
        if (FindField(name) || Binding(name) || !strcmp(name, "ui_enhancedMenus") || !strcmp(name, "r_widescreen"))
            continue;
        const char *text = NativeJson_GetString(NativeJson_At(archived, i), &length);
        if (memchr(name, '\0', name_length) || !text || !SafeValue(text, length)) {
            Ignored(common, name, name_length);
            continue;
        }
        Com_Cvar *var = Com_CvarRegister(vars, name, text, COM_CVAR_ARCHIVE);
        if (!var || !Com_CvarSet(vars, var->name, text))
            Ignored(common, name, name_length);
        else
            var->flags |= COM_CVAR_ARCHIVE;
    }
}

typedef enum { CAPTURED, REFUSED, NO_MEMORY } Captured;

/* REFUSED with the setting named in why when a value cannot be written: the save is refused, never thinned. */
static Captured Capture(const Com_Cvars *vars, NativeJson *document, char *why, size_t capacity)
{
    if (!NativeJson_Set(document, "schema_version", NativeJson_Integer(NATIVE_JSON_SETTINGS_SCHEMA_VERSION)))
        return NO_MEMORY;
    N64cControlSettings controls;
    NativeControls_Get(&controls);
    if (!NativeControls_Write(document, &controls))
        return NO_MEMORY;
    for (size_t i = 0; i < COUNT(sections); ++i)
        if (!NativeJson_Section(document, sections[i]))
            return NO_MEMORY;
    for (size_t i = 0; i < vars->count; ++i) {
        const Com_Cvar *var = &vars->entries[i];
        if (!(var->flags & COM_CVAR_ARCHIVE) || !strcmp(var->name, "ui_enhancedMenus"))
            continue;
        const char *value = Com_CvarArchivedValue(vars, var->name);
        if (!value)
            continue;
        bool set;
        const Field *field = FindField(var->name);
        if (field && Unchosen(field, value)) {
            NativeJson_Erase(NativeJson_Member(document, field->section), field->key);
            continue;
        }
        if (field) {
            NativeJson *encoded = Encode(field, value);
            if (!encoded) {
                snprintf(why, capacity, "%s holds \"%s\", which is not a valid value", var->name, value);
                return REFUSED;
            }
            set = NativeJson_Set(NativeJson_Member(document, field->section), field->key, encoded);
        } else if (Binding(var->name)) {
            set = NativeJson_Set(NativeJson_Member(document, "bindings"), var->name + 7, NativeJson_String(value));
        } else {
            set = NativeJson_Set(NativeJson_Member(document, "archived_cvars"), var->name, NativeJson_String(value));
        }
        if (!set)
            return NO_MEMORY;
    }
    return CAPTURED;
}

/* One command of the legacy config into the document. False, with the reason printed, stops the migration. */
static bool MigrateCommand(Com_Context *common, NativeJson *document, const Com_Command *command) {
    if (!command->argc || strcmp(command->argv[0], "seta"))
        return true;
    if (command->argc != 3 || !SafeValue(command->argv[2], strlen(command->argv[2]))) {
        Com_Print(common, "Settings migration found an invalid archived value in monkeywars.cfg.");
        return false;
    }
    const char *name = command->argv[1];
    const char *value = command->argv[2];
    const Field *field = FindField(name);
    if (field && Unchosen(field, value))
        return true;
    bool ok;
    if (field) {
        NativeJson *encoded = Encode(field, value);
        if (!encoded) {
            Say(common, "Settings migration found an invalid value for %s in monkeywars.cfg.", name);
            return false;
        }
        ok = NativeJson_Set(NativeJson_Section(document, field->section), field->key, encoded);
    } else if (Binding(name)) {
        ok = NativeJson_Set(NativeJson_Section(document, "bindings"), name + 7, NativeJson_String(value));
    } else {
        ok = NativeJson_Set(NativeJson_Section(document, "archived_cvars"), name, NativeJson_String(value));
    }
    if (!ok)
        Com_Print(common, "Cannot load native settings.");
    return ok;
}
static bool ImportLegacy(Com_Context *common, const char *source, const char *destination)
{
    NativeJsonText text;
    const NativeJsonRead result = NativeJson_ReadText(source, &text);
    if (result == NATIVE_JSON_MISSING) {
        NativeJson_TextFree(&text);
        return true;
    }
    if (result != NATIVE_JSON_READY || memchr(text.bytes, '\0', text.length)) {
        NativeJson_TextFree(&text);
        Com_Print(common, "Settings migration could not read monkeywars.cfg.");
        return false;
    }
    NativeJson *document = NativeJson_Object();
    bool ok = document != NULL;
    if (!ok)
        Com_Print(common, "Cannot load native settings.");
    for (const char *cursor = text.bytes; ok && *cursor;) {
        Com_Command command;
        if (!Com_ParseCommand(cursor, &command, &cursor)) {
            Com_Print(common, "Settings migration found an invalid command in monkeywars.cfg.");
            ok = false;
            break;
        }
        ok = MigrateCommand(common, document, &command);
        Com_CommandRelease(&command);
    }
    NativeJson_TextFree(&text);
    if (ok) {
        N64cControlSettings controls;
        char why[WHY];
        if (!NativeControls_Read(document, &controls, why, sizeof why)) {
            Say(common, "Settings migration found invalid controls in monkeywars.cfg: %s", why);
            ok = false;
        } else {
            NativeControls_Replace(&controls);
            Apply(common, document);
            switch (Capture(&common->cvars, document, why, sizeof why)) {
            case CAPTURED: break;
            case REFUSED: Say(common, "Settings migration cannot write %s.", why); ok = false; break;
            case NO_MEMORY: Com_Print(common, "Cannot load native settings."); ok = false; break;
            }
            if (ok && !NativeJson_Write(destination, document, NULL)) {
                Com_Print(common, "Settings migration could not write settings.json.");
                ok = false;
            }
        }
    }
    NativeJson_Free(document);
    return ok;
}

bool NativeSettings_Load(Com_Context *common)
{
    if (!common->files.root[0])
        return false;
    char *path = NativeJson_Join(common->files.root, RAGE_SETTINGS_FILE);
    char *legacy = NativeJson_Join(common->files.root, COM_CONFIG);
    if (!path || !legacy) {
        free(path);
        free(legacy);
        Com_Print(common, "Cannot load native settings.");
        return false;
    }
    NativeJson *document = NULL;
    NativeControls_Reset();
    bool loaded = false;
    switch (NativeJson_Read(path, &document, NULL, NATIVE_JSON_SETTINGS_SCHEMA_VERSION)) {
    case NATIVE_JSON_MISSING: loaded = ImportLegacy(common, legacy, path); break;
    case NATIVE_JSON_READY: {
        N64cControlSettings controls;
        char why[WHY];
        if (!NativeControls_Read(document, &controls, why, sizeof why)) {
            Say(common, "settings.json refused: %s", why);
            break;
        }
        NativeControls_Replace(&controls);
        Apply(common, document);
        loaded = true;
        break;
    }
    case NATIVE_JSON_UNSUPPORTED: Com_Print(common, "Unsupported settings.json schema version."); break;
    case NATIVE_JSON_INVALID: Com_Print(common, "Cannot read settings.json."); break;
    }
    NativeJson_Free(document);
    free(path);
    free(legacy);
    return loaded;
}

static bool GameText(const char *user, const char *member, char *id, size_t capacity)
{
    if (!user || !id || !capacity)
        return false;
    id[0] = '\0';
    char *path = NativeJson_Join(user, RAGE_SETTINGS_FILE);
    if (!path)
        return false;
    NativeJson *document = NULL;
    bool found = false;
    if (NativeJson_Read(path, &document, NULL, NATIVE_JSON_SETTINGS_SCHEMA_VERSION) == NATIVE_JSON_READY) {
        size_t length;
        const char *text = NativeJson_GetString(NativeJson_Member(NativeJson_Member(document, "game"), member), &length);
        if (text && length < capacity && SafeValue(text, length)) {
            memcpy(id, text, length + 1);
            found = true;
        }
    }
    NativeJson_Free(document);
    free(path);
    return found;
}

bool NativeSettings_BaseVersion(const char *user, char *id, size_t capacity)
{
    return GameText(user, "base_version", id, capacity);
}

bool NativeSettings_Mod(const char *user, char *id, size_t capacity)
{
    return GameText(user, "mod", id, capacity);
}

/* The Options session (NativeSettings_Stage): while staging is on a save only notes that it is owed. The window thread
 * keeps the settings as saved when the session starts: the archived cvars as they are, the controls store, and the
 * capture a save would write of them. */
static atomic_bool staging, owed;
static struct {
    Com_Cvars *cvars;
    N64cControlSettings controls;
    NativeJson *captured;
} kept;

void NativeSettings_Stage(void) { atomic_store(&staging, true); }

/* The capture a save would write of the settings in memory. NULL when one will not encode. */
static NativeJson *Captures(const Com_Cvars *vars)
{
    char why[WHY];
    NativeJson *document = NativeJson_Object();
    if (document && Capture(vars, document, why, sizeof why) != CAPTURED) {
        NativeJson_Free(document);
        return NULL;
    }
    return document;
}

static void Forget(void)
{
    NativeJson_Free(kept.captured);
    free(kept.cvars);
    memset(&kept, 0, sizeof kept);
}

void NativeSettings_Keep(Com_Context *common)
{
    if (kept.cvars || !atomic_load(&staging))
        return;
    kept.cvars = malloc(sizeof *kept.cvars);
    kept.captured = Captures(&common->cvars);
    if (!kept.cvars || !kept.captured) {
        Com_Print(common, "Cannot keep the saved settings for the Options menu.");
        Forget();
        return;
    }
    *kept.cvars = common->cvars;
    NativeControls_Get(&kept.controls);
}

bool NativeSettings_Dirty(Com_Context *common)
{
    NativeSettings_Keep(common);
    if (!kept.captured)
        return false;
    NativeJson *now = Captures(&common->cvars);
    const bool dirty = !now || !NativeJson_Equal(now, kept.captured);
    NativeJson_Free(now);
    return dirty;
}

bool NativeSettings_Restore(Com_Context *common)
{
    if (!kept.cvars)
        return false;
    Com_Cvars *vars = &common->cvars;
    for (size_t i = 0; i < kept.cvars->count; ++i) {
        const Com_Cvar *was = &kept.cvars->entries[i];
        if (!(was->flags & COM_CVAR_ARCHIVE))
            continue;
        for (size_t j = 0; j < vars->count; ++j)
            if (!strcmp(vars->entries[j].name, was->name)) {
                vars->entries[j] = *was;
                break;
            }
    }
    NativeControls_Replace(&kept.controls);
    return true;
}

bool NativeSettings_Commit(Com_Context *common)
{
    /* A session that could not keep the saved settings saves what it owes. */
    const bool dirty = NativeSettings_Dirty(common) || !kept.captured;
    atomic_store(&staging, false);
    const bool was_owed = atomic_exchange(&owed, false);
    Forget();
    return !(was_owed && dirty) || NativeSettings_Save(common);
}

void NativeSettings_Discard(Com_Context *common)
{
    (void)NativeSettings_Restore(common);
    atomic_store(&staging, false);
    atomic_store(&owed, false);
    Forget();
}

/* The save is queued for the writer thread and returns at once. NativeSettings_Flush waits for the file. */
bool NativeSettings_Save(Com_Context *common)
{
    if (atomic_load(&staging)) {
        atomic_store(&owed, true);
        return true;
    }
    if (!common->files.root[0]) {
        Com_Print(common, "Cannot save settings.json, there is no user folder.");
        return false;
    }
    char *path = NativeJson_Join(common->files.root, RAGE_SETTINGS_FILE);
    if (!path) {
        Com_Print(common, "Cannot save settings.json.");
        return false;
    }
    NativeJson *document = NULL;
    NativeJsonText previous = {0};
    bool saved = false;
    const NativeJsonRead result =
        NativeJson_Read(path, &document, &previous, NATIVE_JSON_SETTINGS_SCHEMA_VERSION);
    N64cControlSettings stored;
    char why[WHY];
    if (result != NATIVE_JSON_READY && result != NATIVE_JSON_MISSING) {
        Com_Print(common, "Cannot save settings.json, the file on disk is unreadable or from another version.");
    } else if (!NativeControls_Read(document, &stored, why, sizeof why)) {
        Say(common, "Cannot save settings.json, its controls are invalid: %s", why);
    } else {
        switch (Capture(&common->cvars, document, why, sizeof why)) {
        case CAPTURED: saved = NativeJson_WriteAsync(path, document, &previous); break;
        case REFUSED: Say(common, "Cannot save settings.json, %s.", why); break;
        case NO_MEMORY: Com_Print(common, "Cannot save settings.json."); break;
        }
    }
    NativeJson_Free(document);
    NativeJson_TextFree(&previous);
    free(path);
    return saved;
}

bool NativeSettings_Flush(void)
{
    return NativeJson_Flush();
}
