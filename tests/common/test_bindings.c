/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "client/in_bindings.h"
#include "sys/sys_public.h"
#include "../test_check.h"
#include "ui/n64c_menu.h"
#include "sys/n64/framerate_settings.h"
#include "sys/n64/native_settings_cvars.h"
#include "sys/n64/resolution_settings.h"
#include "sys/n64/update_check.h"
#include <SDL3/SDL_scancode.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_mouse.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>

/* Real common commands/cvars/archive and native factory map; only filesystem/log seams mocked. */
static char saved[COM_COMMAND_QUEUE];
static bool exists, refuse_write;
static unsigned writes;
static unsigned checks;
static const char *default_config, *autoexec_config;
void Sys_Log(const char *text) {
    (void)text;
}
void Sys_Free(void *memory) {
    free(memory);
}
void *Sys_LoadFile(const char *path, size_t maximum, size_t *size) {
    *size = 0;
    const char *text = !strcmp(path, "system/default.cfg") ? default_config
                     : !strcmp(path, "user/autoexec.cfg") ? autoexec_config
                     : exists && !strcmp(path, "user/" COM_CONFIG) ? saved : NULL;
    if (!text)
        return NULL;
    *size = strlen(text);
    Test_Check(*size <= maximum, "bounded archive read");
    char *copy = malloc(*size + 1);
    Test_Check(copy != NULL, "archive allocation");
    memcpy(copy, text, *size + 1);
    return copy;
}
bool Sys_ReadFile(const char *path, void *buffer, size_t capacity, size_t *size) {
    (void)path;
    (void)buffer;
    (void)capacity;
    *size = 0;
    return false;
}
bool Sys_WriteFile(const char *path, const void *buffer, size_t size) {
    ++writes;
    Test_Check(!strcmp(path, "user/" COM_CONFIG), "only the common config store is written");
    if (refuse_write || size >= sizeof(saved))
        return false;
    memcpy(saved, buffer, size);
    saved[size] = '\0';
    exists = true;
    return true;
}
static int label_swapped_pad;
int n64c_input_pad_label_swap(const char *pad_id) { return label_swapped_pad && !strcmp(pad_id, "pad:N:1"); }
static void check(bool passed, const char *message) {
    ++checks;
    Test_Check(passed, message);
}
static void execute(Com_Context *common, const char *text) {
    check(Com_CommandAppend(&common->commands, text), "queue binding command");
    check(Com_CommandExecute(&common->commands, COM_COMMAND_QUEUE) > 0 &&
              !common->commands.length, "execute nonzero commands");
}
static void archive(Com_Context *common, char out[COM_COMMAND_QUEUE]) {
    check(Com_CvarWriteArchive(&common->cvars, out, COM_COMMAND_QUEUE) > 0,
          "nonempty real archive");
}
static void persistence(void) {
    Com_Context common;
    In_Bindings host;
    N64cBinds live, requested, loaded;
    char error[64], disk[COM_COMMAND_QUEUE];
    exists = false;
    n64c_binds_defaults(&live);
    check(Com_Init(&common, "user", "user") && In_BindingsInit(&host, &common, &live),
          "persistence host init");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    check(Com_CvarRegister(&common.cvars, "other_setting", "retained", COM_CVAR_ARCHIVE) != NULL,
          "unrelated archived setting");
    requested = live;
    check(n64c_binds_set(&requested, 0, N64C_ACT_A, 0, (N64cBind){N64C_BIND_KEY, 0, 28}) &&
          n64c_binds_set(&requested, 3, N64C_ACT_Z, 3, (N64cBind){0}),
          "native complete request edits keyboard and unbinds pad");
    check(n64c_binds_set(&requested, 0, N64C_ACT_Z, 4, (N64cBind){N64C_BIND_MOUSE_BUTTON, 0, 1}) &&
          n64c_binds_set(&requested, 0, N64C_ACT_LOOK_UP, 4, (N64cBind){N64C_BIND_MOUSE_LOOK, -1, 1}) &&
          n64c_binds_tuning_set(&requested, N64C_TUNE_DEADZONE, 37) &&
          n64c_binds_tuning_set(&requested, N64C_TUNE_MOUSE_INVERT, 1),
          "mouse button, look axis and tuning can be staged together");
    check(In_BindingsRequest(&host, &requested, error, sizeof(error)) && !error[0] &&
          !memcmp(&live, &requested, sizeof(live)), "request saves before publishing complete table");
    const Com_Cvar *mouse = Com_CvarFind(&common.cvars, "in_bind1_mouse");
    check(mouse && In_BindingsValidate(N64C_DEV_MOUSE, mouse->value),
          "the archived mouse validator accepts button and look binds");
    check(!Com_CvarSet(&common.cvars, "in_deadzone", "51") &&
          !Com_CvarSet(&common.cvars, "in_mouseSensitivity", "0"),
          "tuning cvars reject out-of-range values");
    check(strstr(saved, "other_setting") && strstr(saved, "retained"),
          "controls save retains unrelated settings");
    strcpy(disk, saved);
    Com_Cvars original = common.cvars;
    unsigned initial_writes = writes;
    N64cBinds invalid = requested;
    invalid.player[3].slot[N64C_ACT_Z][3] = (N64cBind){N64C_BIND_PAD_AXIS, 0, 0};
    check(!In_BindingsRequest(&host, &invalid, error, sizeof(error)) && error[0] &&
          writes == initial_writes, "invalid late axis refuses before IO");
    invalid = requested;
    invalid.player[0].slot[N64C_ACT_A][0] = (N64cBind){N64C_BIND_KEY, 0, SDL_SCANCODE_F10};
    check(!In_BindingsRequest(&host, &invalid, error, sizeof(error)), "reserved key refused");
    invalid = requested;
    invalid.player[0].slot[N64C_ACT_A][4] = (N64cBind){N64C_BIND_MOUSE_BUTTON, 1, 3};
    check(!In_BindingsRequest(&host, &invalid, error, sizeof(error)), "invalid mouse button direction refused");
    invalid = requested;
    ++invalid.deadzone;
    check(!In_BindingsRequest(&host, &invalid, NULL, 0), "unrepresentable deadzone refused without error buffer");
    check(!In_BindingsRequest(NULL, &requested, error, sizeof(error)) &&
          !In_BindingsRequest(&host, NULL, error, sizeof(error)), "missing host or request refused");
    invalid = requested;
    check(n64c_binds_set(&invalid, 1, N64C_ACT_B, 2, (N64cBind){N64C_BIND_PAD_BUTTON, 0, 2}),
          "valid second edit");
    refuse_write = true;
    char tiny[1] = {'x'};
    check(!In_BindingsRequest(&host, &invalid, tiny, sizeof(tiny)) && tiny[0] == '\0',
          "write failure returns bounded reason");
    check(!memcmp(&live, &requested, sizeof(live)) &&
          !memcmp(&host.accepted, &requested, sizeof(requested)) &&
          !memcmp(&original, &common.cvars, sizeof(original)) && !strcmp(saved, disk),
          "failed save preserves live map accepted map cvars and disk");
    refuse_write = false;
    Com_Cvar *last = &common.cvars.entries[common.cvars.count - 2];
    unsigned flags = last->flags;
    last->flags |= COM_CVAR_READONLY;
    check(!In_BindingsRequest(&host, &invalid, error, sizeof(error)),
          "late archive refusal does not publish earlier staged fields");
    last->flags = flags;
    check(!memcmp(&original, &common.cvars, sizeof(original)) && !strcmp(saved, disk),
          "archive refusal keeps all original settings");
    loaded = invalid;
    check(In_BindingsLoad(&host, &loaded) && !memcmp(&loaded, &requested, sizeof(loaded)),
          "load callback restores accepted archive without tentative edit");
    strcpy(last->value, "corrupt");
    loaded = invalid;
    check(!In_BindingsLoad(&host, &loaded) && !memcmp(&loaded, &invalid, sizeof(loaded)),
          "load failure preserves caller table");
    common.cvars = original;
    check(!In_BindingsLoad(NULL, &loaded) && !In_BindingsLoad(&host, NULL), "load nulls refused");
    Com_Shutdown(&common);
    check(!In_BindingsRequest(&host, &invalid, error, sizeof(error)), "stopped host refuses writes");
    n64c_binds_defaults(&live);
    check(Com_Init(&common, "user", "user") && In_BindingsInit(&host, &common, &live), "fresh restart init");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    check(In_BindingsApply(&host) && In_BindingsLoad(&host, &loaded) &&
          !memcmp(&live, &requested, sizeof(live)) && !memcmp(&loaded, &requested, sizeof(loaded)),
          "native request round trips through real archive startup and load callback");
    Com_Shutdown(&common);
}
bool n64c_display_apply(const N64cDisplaySettings *requested, N64cDisplaySettings *effective,
                        char *error, size_t capacity) {
    (void)requested;
    (void)effective;
    (void)error;
    (void)capacity;
    Test_Check(false, "startup registration must not open a display");
    return false;
}

static void enhanced_defaults(void) {
    static const struct { const char *key, *value; } expected[] = {
        {"com_expansionPak", "1"}, {"r_fullscreen", "2"}, {"r_renderScale", "100"}, {"r_aspectRatio", "0"},
        {"in_walkToggle", "0"}, {"in_rumble", "1"}, {"r_fpsUnlock", "1"}, {"r_fpsCap", "auto"},
        {"r_vsync", "1"}, {"r_hudCorners", "1"}, {"r_showFps", "0"}, {"r_textureFilter", "1"}, {"r_msaa", "0"},
        {"r_fov", "0"}, {"in_controlScheme", "2"}, {"com_updateCheck", "0"}
    };
    char config[COM_COMMAND_QUEUE];
    FILE *file = fopen(RAGE_ENHANCED_DEFAULTS, "rb");
    Test_Check(file != NULL, "open Debian default.cfg source");
    size_t size = fread(config, 1, sizeof config - 1, file);
    Test_Check(feof(file) && !ferror(file), "read complete defaults");
    fclose(file);
    config[size] = 0;
    const char *next = config;
    for (size_t i = 0; i < sizeof expected / sizeof *expected; ++i) {
        Com_Command command;
        Test_Check(Com_ParseCommand(next, &command, &next) && command.argc == 3, "parse a defaults assignment");
        Test_Check(!strcmp(command.argv[0], "seta") && !strcmp(command.argv[1], expected[i].key) &&
                   !strcmp(command.argv[2], expected[i].value), "exact defaults assignment");
        Com_CommandRelease(&command);
    }
    Test_Check(!*next, "defaults contain only the decided assignments");

    default_config = config;
    for (int user_override = 0; user_override < 2; ++user_override) {
        exists = user_override;
        strcpy(saved, "seta r_fov 90\nseta in_controlScheme 1\nseta r_menuRemasteredLook 0\nseta r_showFps 1\n");
        Com_Context common;
        CL_ResolutionSettings resolution;
        CL_FramerateSettings framerate;
        In_Bindings bindings;
        N64cBinds live;
        n64c_binds_defaults(&live);
        Test_Check(Com_Init(&common, "user", "system/"), "initialize separate startup roots");
        Test_Check(CL_ResolutionInit(&resolution, &common, NULL, NULL), "register display");
        Test_Check(CL_FramerateInit(&framerate, &common, 0, NULL, NULL, NULL, NULL), "register frame unlock");
        Test_Check(CL_FramerateInitDisplay(&common.cvars), "register presentation");
        Test_Check(In_BindingsInit(&bindings, &common, &live), "register input");
        Test_Check(register_native_settings(&common.cvars), "register native options");
        Test_Check(Update_Register(&common.cvars), "register the update check");
        const Com_Cvar *enhanced = Com_CvarFind(&common.cvars, "ui_enhancedMenus");
        Test_Check(enhanced && (enhanced->flags & COM_CVAR_ARCHIVE) && !strcmp(enhanced->value, "1"),
                   "Enhanced Menus is archived and On by default");
        Test_Check(!Com_CvarSet(&common.cvars, "ui_enhancedMenus", "2"), "Enhanced Menus takes only 0 or 1");
        const Com_Cvar *remastered = Com_CvarFind(&common.cvars, "r_menuRemasteredLook");
        Test_Check(remastered && (remastered->flags & COM_CVAR_ARCHIVE) && !strcmp(remastered->value, "1"),
                   "Remastered Look is archived and on by default");
        Test_Check(!Com_CvarSet(&common.cvars, "r_menuRemasteredLook", "2"), "Remastered Look takes only 0 or 1");
        const Com_Cvar *bright = Com_CvarFind(&common.cvars, "r_brightness");
        Test_Check(bright && (bright->flags & COM_CVAR_ARCHIVE) && !strcmp(bright->value, "50"),
                   "Brightness is archived and defaults to 50 percent");
        Test_Check(Com_CvarSet(&common.cvars, "r_brightness", "0") &&
                       Com_CvarSet(&common.cvars, "r_brightness", "100") &&
                       !Com_CvarSet(&common.cvars, "r_brightness", "101") &&
                       !Com_CvarSet(&common.cvars, "r_brightness", "-1") &&
                       !Com_CvarSet(&common.cvars, "r_brightness", "050") &&
                       Com_CvarSet(&common.cvars, "r_brightness", "50"),
                   "Brightness validator accepts 0 to 100 and rejects out of range values");
        for (size_t i = 0; i < sizeof expected / sizeof *expected; ++i) {
            const Com_Cvar *var = Com_CvarFind(&common.cvars, expected[i].key);
            Test_Check(var && (var->flags & COM_CVAR_ARCHIVE), "option is archived before seta");
        }
        Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
        Test_Check(!common.commands.length, "startup drains both config layers");
        Test_Check(!strcmp(remastered->value, user_override ? "0" : "1"), "stored Remastered Look overrides the default");
        for (size_t i = 0; i < sizeof expected / sizeof *expected; ++i) {
            const Com_Cvar *var = Com_CvarFind(&common.cvars, expected[i].key);
            const char *value = expected[i].value;
            if (user_override && !strcmp(var->name, "r_fov"))
                value = "90";
            if (user_override && !strcmp(var->name, "in_controlScheme"))
                value = "1";
            if (user_override && !strcmp(var->name, "r_showFps"))
                value = "1";
            Test_Check(!strcmp(var->value, value), expected[i].key);
        }
        Test_Check(!Com_CvarSet(&common.cvars, "in_controlScheme", "3"), "unsupported scheme is refused");
        /* The language is a BCP-47 tag, English by default, with no list of languages held in the settings. */
        Test_Check(!strcmp(Com_CvarFind(&common.cvars, "g_language")->value, "en"), "the language is English by default");
        Test_Check(Com_CvarSet(&common.cvars, "g_language", "fr") && Com_CvarSet(&common.cvars, "g_language", "pt-BR") &&
                       Com_CvarSet(&common.cvars, "g_language", "zh-Hant-TW") &&
                       !Com_CvarSet(&common.cvars, "g_language", "") &&
                       !Com_CvarSet(&common.cvars, "g_language", "-fr") && !Com_CvarSet(&common.cvars, "g_language", "fr-") &&
                       !Com_CvarSet(&common.cvars, "g_language", "fr_FR") &&
                       !Com_CvarSet(&common.cvars, "g_language", "abcdefghi") &&
                       !Com_CvarSet(&common.cvars, "g_language", "en-abcdefg-abcdefg"),
                   "the language takes a BCP-47 tag and nothing else");
        Test_Check(!Com_CvarSet(&common.cvars, "g_language", "auto") && !Com_CvarSet(&common.cvars, "g_language", "Auto") &&
                       !Com_CvarSet(&common.cvars, "g_language", "2") && !Com_CvarSet(&common.cvars, "g_language", "0") &&
                       Com_CvarSet(&common.cvars, "g_language", "en"),
                   "the language has no auto and no integer form");
        Test_Check(validate_range(range_context(2), "2") &&
                       !validate_range(range_context(1), "2") && !validate_range(range_context(2), "-1") &&
                       !validate_range(range_context(2), "") && !validate_range(range_context(2), "1x"),
                   "a range validator takes the maximum it is given and digits alone");
        /* Render scale runs 50 to 200. Older profiles saved 25 and 0 (Original) and still load. */
        CL_Resolution read = {0};
        Test_Check(Com_CvarSet(&common.cvars, "r_renderScale", "25") && CL_ResolutionRead(&resolution, &read) &&
                   read.render_scale == 50, "a saved render scale of 25 loads as 50");
        Test_Check(Com_CvarSet(&common.cvars, "r_renderScale", "0") && CL_ResolutionRead(&resolution, &read) &&
                   read.render_scale == 100, "a saved Original render scale loads as 100");
        Test_Check(Com_CvarSet(&common.cvars, "r_renderScale", "150") && CL_ResolutionRead(&resolution, &read) &&
                   read.render_scale == 150, "a current render scale loads unchanged");
        Test_Check(!Com_CvarSet(&common.cvars, "r_renderScale", "60"), "a render scale between the choices is refused");
        Com_Shutdown(&common);
    }
    default_config = NULL;
}

static void menu_preferences_persist(void)
{
    static const struct { const char *name; const char *initial; const char *saved; } prefs[] = {
        {"ui_enhancedMenus", "1", "0"}, {"r_menuRemasteredLook", "1", "0"},
        {"ui_menuCursor", "1", "0"}, {"r_showFps", "0", "1"},
        {"g_skipIntro", "0", "1"},
        {"g_flyoverRun", "0", "1"},
        {"g_enableAllCheats", "0", "1"},
        {"g_enableAllUnlocks", "0", "1"},
    };
    Com_Context common;
    exists = false;
    Test_Check(Com_Init(&common, "user", "system") && register_native_settings(&common.cvars),
               "register menu preferences before startup");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    for (size_t i = 0; i < sizeof prefs / sizeof *prefs; ++i) {
        const Com_Cvar *var = Com_CvarFind(&common.cvars, prefs[i].name);
        Test_Check(var && !strcmp(var->value, prefs[i].initial) && (var->flags & COM_CVAR_ARCHIVE),
                   "menu preference has its default value and is archived");
        Test_Check(!Com_CvarSet(&common.cvars, prefs[i].name, "2") &&
                   Com_CvarSet(&common.cvars, prefs[i].name, prefs[i].saved),
                   "menu preference accepts only a binary value");
    }
    Test_Check(Com_WriteConfig(&common, COM_CONFIG), "write menu preferences to the common config");
    Com_Shutdown(&common);
    Test_Check(Com_Init(&common, "user", "system") && register_native_settings(&common.cvars),
               "reopen the written config with registered menu preferences");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    for (size_t i = 0; i < sizeof prefs / sizeof *prefs; ++i)
        Test_Check(!strcmp(Com_CvarFind(&common.cvars, prefs[i].name)->value, prefs[i].saved),
                   "reloaded menu preference keeps the saved value");
    Test_Check(Com_CvarSet(&common.cvars, "r_showFps", "0") && Com_WriteConfig(&common, COM_CONFIG),
               "toggling r_showFps back off persists");
    Com_Shutdown(&common);
    Test_Check(Com_Init(&common, "user", "system") && register_native_settings(&common.cvars),
               "reopen config after toggling r_showFps back off");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    Test_Check(!strcmp(Com_CvarFind(&common.cvars, "r_showFps")->value, "0"),
               "reloaded r_showFps stays off after toggling back");
    {
        const Com_Cvar *wm = Com_CvarFind(&common.cvars, "g_weaponModels");
        Test_Check(wm && !strcmp(wm->value, "0") && (wm->flags & COM_CVAR_ARCHIVE),
                   "g_weaponModels defaults to 0 (HIGH) and is archived");
        Test_Check(!Com_CvarSet(&common.cvars, "g_weaponModels", "3") &&
                   Com_CvarSet(&common.cvars, "g_weaponModels", "2") &&
                   Com_WriteConfig(&common, COM_CONFIG),
                   "g_weaponModels rejects out of range and persists LOW");
        Com_Shutdown(&common);
        Test_Check(Com_Init(&common, "user", "system") && register_native_settings(&common.cvars),
                   "reopen config after saving g_weaponModels");
        Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
        Test_Check(!strcmp(Com_CvarFind(&common.cvars, "g_weaponModels")->value, "2"),
                   "reloaded g_weaponModels keeps saved value");
    }
    {
        const Com_Cvar *layout = Com_CvarFind(&common.cvars, "g_threePlayerLayout");
        Test_Check(layout && !strcmp(layout->value, "0") && (layout->flags & COM_CVAR_ARCHIVE),
                   "g_threePlayerLayout defaults to 0 (CENTRE) and is archived");
        Test_Check(!Com_CvarSet(&common.cvars, "g_threePlayerLayout", "2") &&
                   Com_CvarSet(&common.cvars, "g_threePlayerLayout", "1") &&
                   Com_WriteConfig(&common, COM_CONFIG),
                   "g_threePlayerLayout rejects out of range and persists CLASSIC");
        Com_Shutdown(&common);
        Test_Check(Com_Init(&common, "user", "system") && register_native_settings(&common.cvars),
                   "reopen config after saving g_threePlayerLayout");
        Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
        Test_Check(!strcmp(Com_CvarFind(&common.cvars, "g_threePlayerLayout")->value, "1"),
                   "reloaded g_threePlayerLayout keeps CLASSIC");
    }
    Com_Shutdown(&common);
    exists = false;
}

/* The bindings pages come from the label table: every labelled action sits on exactly one page, no page lists more than
 * the rows the screen has, the screen has no row more than the largest page needs, and jump closes the Movement page. */
static void binding_pages(void) {
    int most = 0;
    for (int layout = BIND_NORMAL; layout <= BIND_PC; ++layout) {
        int listed = 0, labelled = 0, page[N64C_ALL_ACT_COUNT];
        for (int action = 0; action < N64C_ALL_ACT_COUNT; ++action) labelled += n64c_binding_action_label(layout, action) != NULL;
        for (int category = 0; category < BIND_CATEGORY_COUNT; ++category) {
            const int count = n64c_binding_page(layout, category, page, N64C_ALL_ACT_COUNT);
            check(count >= 0, "a page of a category lists");
            listed += count;
            if (count > most) most = count;
            if (category == BIND_MOVEMENT)
                check(count > 0 && page[count - 1] == N64C_ACT_R, "jump closes the Movement page");
            if (count > 0)
                check(n64c_binding_page(layout, category, page, count - 1) == -1, "a page too small for its category refuses");
        }
        check(listed == labelled, "every labelled action is on a page");
    }
    check(most == N64C_BINDING_PAGE_ROWS, "the screen has the rows of the largest page");
}
static void binding_contexts(void) {
    Com_Context common;
    In_Bindings host;
    N64cBinds map, defaults;
    char error[128];
    n64c_binds_defaults(&defaults);
    map = defaults;
    check(Com_Init(&common, "user", "user") && In_BindingsInit(&host, &common, &map), "binding contexts init");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    check(In_BindingsApply(&host), "binding contexts load");

    N64cBinds edited = defaults;
    const N64cBind key = {N64C_BIND_KEY, 0, SDL_SCANCODE_SPACE};
    const N64cBind mouse = {N64C_BIND_MOUSE_BUTTON, 0, SDL_BUTTON_MIDDLE};
    const N64cBind pad = {N64C_BIND_PAD_BUTTON, 0, SDL_GAMEPAD_BUTTON_LEFT_STICK};
    const int game_actions[] = {N64C_ACT_Z, N64C_ACT_Z, N64C_ACT_R};
    const int menu_actions[] = {N64C_ACT_MENU_CONFIRM, N64C_ACT_MENU_BACK, N64C_ACT_MENU_UP};
    const int slots[] = {1, 5, 3};
    const N64cBind controls[] = {key, mouse, pad};
    for (int i = 0; i < 3; ++i) {
        check(n64c_binds_set(&edited, 0, game_actions[i], slots[i], controls[i]), "edit game binding");
        check(n64c_binds_set(&edited, 0, menu_actions[i], slots[i], controls[i]), "edit menu binding");
        check(!n64c_binds_conflict(&edited, 0, game_actions[i], slots[i], NULL, NULL) &&
              !n64c_binds_conflict(&edited, 0, menu_actions[i], slots[i], NULL, NULL), "contexts may share a control");
    }
    check(n64c_binds_set(&edited, 0, N64C_ACT_MENU_DOWN, 1, key) &&
          n64c_binds_conflict(&edited, 0, N64C_ACT_MENU_DOWN, 1, NULL, NULL), "menu conflicts stay in the menu");
    check(n64c_binds_set(&edited, 0, N64C_ACT_MENU_DOWN, 1, (N64cBind){0}), "clear a menu binding");
    check(In_BindingsRequest(&host, &edited, error, sizeof(error)), "archive gameplay bindings");
    Com_Shutdown(&common);

    map = defaults;
    check(Com_Init(&common, "user", "user") && In_BindingsInit(&host, &common, &map), "binding contexts restart");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    check(In_BindingsApply(&host), "gameplay bindings reload");
    for (int i = 0; i < 3; ++i)
        check(n64c_bind_equal(&map.player[0].slot[game_actions[i]][slots[i]], &controls[i]),
              "each device reloads its game binding");
    check(In_BindingsRequest(&host, &defaults, error, sizeof(error)), "archive gameplay factory reset");
    Com_Shutdown(&common);

    check(Com_Init(&common, "user", "user") && In_BindingsInit(&host, &common, &map), "factory contexts restart");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    check(In_BindingsApply(&host) && !memcmp(&defaults, &map, sizeof map), "factory settings return after restart");
    Com_Shutdown(&common);
}

/* Per input scheme bindings: one scheme for each pad, the keyboard and mouse slots of player 1 for the keyboard and mouse. */
/* LOOK is a binding of its own: the pad holds the right stick on the look actions beside the C buttons, the PC layout
 * plays the look actions only, and an edit of one never reaches into the other. */
static void pad_look(void) {
    const N64cBind stick_y = {N64C_BIND_PAD_AXIS, -1, SDL_GAMEPAD_AXIS_RIGHTY};
    const N64cBind stick_x = {N64C_BIND_PAD_AXIS, 1, SDL_GAMEPAD_AXIS_RIGHTX};
    const N64cBind south = {N64C_BIND_PAD_BUTTON, 0, SDL_GAMEPAD_BUTTON_SOUTH};
    N64cPadMap map;
    n64c_binds_pad_defaults(&map);
    check(n64c_bind_equal(&map.slot[N64C_ACT_LOOK_UP][0], &stick_y) && n64c_bind_equal(&map.slot[N64C_ACT_CUP][0], &stick_y) &&
              n64c_bind_equal(&map.slot[N64C_ACT_LOOK_RIGHT][0], &stick_x) && n64c_bind_equal(&map.slot[N64C_ACT_CRIGHT][0], &stick_x),
          "the pad default holds the right stick as look and as the C buttons");

    N64cBinds *binds = calloc(1, sizeof *binds);
    N64cPlayerBinds *port = calloc(1, sizeof *port);
    check(binds && port && n64c_binds_pad_set(binds, "pad:A:1", 0, N64C_ACT_LOOK_UP, 0, south), "LOOK takes its own bind");
    n64c_binds_compose_pad(binds, "pad:A:1", 0, 2, port);
    check(n64c_bind_equal(&port->slot[N64C_ACT_LOOK_UP][2], &south) && !port->slot[N64C_ACT_LOOK_UP][3].kind &&
              !port->slot[N64C_ACT_CUP][2].kind,
          "the PC layout plays the look bind as set and does not move the C stick into the look slot left free");
    n64c_binds_compose_pad(binds, "pad:A:1", 0, 0, port);
    check(n64c_bind_equal(&port->slot[N64C_ACT_CUP][2], &stick_y) && n64c_bind_equal(&port->slot[N64C_ACT_CRIGHT][2], &stick_x),
          "the other layouts play the C stick");
    free(port);
    free(binds);
}
static void pad_schemes(void) {
    const N64cBind none = {0};
    const N64cBind south = {N64C_BIND_PAD_BUTTON, 0, SDL_GAMEPAD_BUTTON_SOUTH};
    const N64cBind north = {N64C_BIND_PAD_BUTTON, 0, SDL_GAMEPAD_BUTTON_NORTH};
    N64cPadMap map;
    n64c_binds_pad_defaults(&map);
    /* The position defaults: L1+South jump (R), R1 fire (Z), R2 alt fire (B), L2 weapon wheel (A),
     * West+D-Pad Left prev weapon (D-Left), East+D-Pad Right next weapon (D-Right). */
    check(map.slot[N64C_ACT_R][0].kind == N64C_BIND_PAD_BUTTON && map.slot[N64C_ACT_R][0].code == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER &&
              map.slot[N64C_ACT_R][1].kind == N64C_BIND_PAD_BUTTON && map.slot[N64C_ACT_R][1].code == SDL_GAMEPAD_BUTTON_SOUTH,
          "L1 and South are jump");
    check(map.slot[N64C_ACT_Z][0].code == SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER && !map.slot[N64C_ACT_Z][1].kind &&
              map.slot[N64C_ACT_Z][0].kind == N64C_BIND_PAD_BUTTON, "R1 is fire");
    check(map.slot[N64C_ACT_B][0].kind == N64C_BIND_PAD_AXIS && map.slot[N64C_ACT_B][0].code == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER &&
              map.slot[N64C_ACT_B][0].dir == 1 && !map.slot[N64C_ACT_B][1].kind, "R2 is alt fire");
    check(map.slot[N64C_ACT_A][0].kind == N64C_BIND_PAD_AXIS && map.slot[N64C_ACT_A][0].code == SDL_GAMEPAD_AXIS_LEFT_TRIGGER &&
              map.slot[N64C_ACT_A][0].dir == 1 && !map.slot[N64C_ACT_A][1].kind, "L2 is weapon wheel / A");
    check(map.slot[N64C_ACT_DLEFT][0].kind == N64C_BIND_PAD_BUTTON && map.slot[N64C_ACT_DLEFT][0].code == SDL_GAMEPAD_BUTTON_WEST &&
              map.slot[N64C_ACT_DLEFT][1].kind == N64C_BIND_PAD_BUTTON && map.slot[N64C_ACT_DLEFT][1].code == SDL_GAMEPAD_BUTTON_DPAD_LEFT,
          "West and D-Pad Left are previous weapon");
    check(map.slot[N64C_ACT_DRIGHT][0].kind == N64C_BIND_PAD_BUTTON && map.slot[N64C_ACT_DRIGHT][0].code == SDL_GAMEPAD_BUTTON_EAST &&
              map.slot[N64C_ACT_DRIGHT][1].kind == N64C_BIND_PAD_BUTTON && map.slot[N64C_ACT_DRIGHT][1].code == SDL_GAMEPAD_BUTTON_DPAD_RIGHT,
          "East and D-Pad Right are next weapon");
    check(map.slot[N64C_ACT_CUP][1].kind == N64C_BIND_PAD_BUTTON &&
              map.slot[N64C_ACT_CUP][1].code == SDL_GAMEPAD_BUTTON_NORTH,
          "C-Up secondary slot keeps North in shared pad base for Classic/Arcade");
    {
        N64cBinds defs;
        N64cPlayerBinds modern_pad, classic_pad;
        n64c_binds_defaults(&defs);
        memset(&modern_pad, 0, sizeof modern_pad);
        memset(&classic_pad, 0, sizeof classic_pad);
        n64c_binds_compose_pad(&defs, "pad:a:1", 0, 2, &modern_pad);
        n64c_binds_compose_pad(&defs, "pad:a:1", 0, 0, &classic_pad);
        check(!modern_pad.slot[N64C_ACT_CUP][3].kind &&
                  classic_pad.slot[N64C_ACT_CUP][3].code == SDL_GAMEPAD_BUTTON_NORTH,
              "Modern Dual-Stick leaves Y unbound on C-Up while Classic keeps it");
    }
    check(!map.slot[N64C_ACT_CLEFT][1].kind, "C-Left secondary slot is clear for West");
    check(!map.slot[N64C_ACT_L][0].kind && !map.slot[N64C_ACT_L][1].kind, "no default collides on L");
    check(map.slot[N64C_ACT_START][0].code == SDL_GAMEPAD_BUTTON_START &&
              map.slot[N64C_ACT_DUP][0].code == SDL_GAMEPAD_BUTTON_DPAD_UP &&
              map.slot[N64C_ACT_STICK_LEFT][0].kind == N64C_BIND_PAD_AXIS &&
              map.slot[N64C_ACT_CUP][0].code == SDL_GAMEPAD_AXIS_RIGHTY, "sticks, d-pad and start as before");
    check(!n64c_binds_pad_is_previous_defaults(&map), "current defaults are not detected as previous defaults");
    N64cPadMap prev = map;
    prev.slot[N64C_ACT_R][1] = none;
    prev.slot[N64C_ACT_B][0] = (N64cBind){N64C_BIND_PAD_BUTTON, 0, SDL_GAMEPAD_BUTTON_EAST};
    prev.slot[N64C_ACT_B][1] = (N64cBind){N64C_BIND_PAD_AXIS, 1, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER};
    prev.slot[N64C_ACT_A][0] = south;
    prev.slot[N64C_ACT_CLEFT][1] = (N64cBind){N64C_BIND_PAD_BUTTON, 0, SDL_GAMEPAD_BUTTON_WEST};
    prev.slot[N64C_ACT_DLEFT][0] = (N64cBind){N64C_BIND_PAD_BUTTON, 0, SDL_GAMEPAD_BUTTON_DPAD_LEFT};
    prev.slot[N64C_ACT_DLEFT][1] = none;
    prev.slot[N64C_ACT_DRIGHT][0] = (N64cBind){N64C_BIND_PAD_BUTTON, 0, SDL_GAMEPAD_BUTTON_DPAD_RIGHT};
    prev.slot[N64C_ACT_DRIGHT][1] = none;
    check(n64c_binds_pad_is_previous_defaults(&prev), "previous factory defaults are detected for migration");
    N64cPadMap prev_edited = prev;
    prev_edited.slot[N64C_ACT_Z][0] = north;
    check(!n64c_binds_pad_is_previous_defaults(&prev_edited), "an edited previous scheme is preserved");
    int clashes = 0;
    for (int action = 0; action < N64C_ALL_ACT_COUNT; ++action)
        for (int slot = 0; slot < N64C_SLOTS_PER_DEVICE; ++slot)
            check(n64c_bind_fits(N64C_DEV_GAMEPAD, &map.slot[action][slot]), "every default fits a pad slot");
    /* The map holds the right stick twice, as look and as the C buttons, and each layout plays one of them. */
    N64cBinds *plain = calloc(1, sizeof *plain);
    N64cPlayerBinds *composed = calloc(1, sizeof *composed);
    for (int layout = 0; plain && composed && layout <= 2; ++layout) {
        n64c_binds_compose_pad(plain, "pad:A:1", 0, layout, composed);
        N64cPadMap played;
        for (int action = 0; action < N64C_ALL_ACT_COUNT; ++action)
            for (int slot = 0; slot < N64C_SLOTS_PER_DEVICE; ++slot)
                played.slot[action][slot] = composed->slot[action][N64C_DEV_GAMEPAD * N64C_SLOTS_PER_DEVICE + slot];
        for (int action = 0; action < N64C_ALL_ACT_COUNT; ++action)
            for (int slot = 0; slot < N64C_SLOTS_PER_DEVICE; ++slot)
                clashes += n64c_binds_pad_conflict(&played, action, slot, NULL);
    }
    free(composed);
    free(plain);
    check(!clashes, "the defaults hold no conflict in any layout");

    N64cBinds binds;
    n64c_binds_defaults(&binds);
    check(!binds.pad_count && !n64c_binds_pad_find(&binds, "pad:A:1"), "no scheme until an edit");
    const N64cBinds before = binds;
    N64cPadMap a, b;
    n64c_binds_pad_map(&binds, "pad:A:1", 0, &a);
    check(!memcmp(&a, &map, sizeof a), "a pad with no scheme and nothing stored plays the defaults");
    check(n64c_binds_pad_set(&binds, "pad:B:1", 1, N64C_ACT_Z, 1, north) && binds.pad_count == 1 &&
              !strcmp(binds.pad[0].id, "pad:B:1"), "an edit adds the scheme of pad B");
    n64c_binds_pad_map(&binds, "pad:A:1", 0, &a);
    n64c_binds_pad_map(&binds, "pad:B:1", 1, &b);
    check(!memcmp(&a, &map, sizeof a), "pad A is unchanged");
    check(n64c_bind_equal(&b.slot[N64C_ACT_Z][1], &north), "pad B holds the edit");
    b.slot[N64C_ACT_Z][1] = none;
    check(!memcmp(&b, &map, sizeof b), "pad B changed that one slot only");
    check(!memcmp(binds.player, before.player, sizeof binds.player) &&
              !memcmp(binds.device_override, before.device_override, sizeof binds.device_override),
          "the keyboard and mouse and every player table are unchanged");
    check(!n64c_binds_pad_set(&binds, "pad:B:1", 1, N64C_ACT_Z, 2, north) &&
              !n64c_binds_pad_set(&binds, "pad:B:1", 1, N64C_ACT_COUNT + 50, 0, north) &&
              !n64c_binds_pad_set(&binds, "pad:B:1", 1, N64C_ACT_Z, 0, (N64cBind){N64C_BIND_KEY, 0, 4}) &&
              !n64c_binds_pad_set(&binds, "", 1, N64C_ACT_Z, 0, north) && binds.pad_count == 1,
          "a bad slot, action, key or id changes nothing");
    int other = -1;
    check(n64c_binds_pad_set(&binds, "pad:B:1", 1, N64C_ACT_CUP, 1, south), "pad B takes south for a second action");
    n64c_binds_pad_map(&binds, "pad:B:1", 1, &b);
    check(n64c_binds_pad_conflict(&b, N64C_ACT_CUP, 1, &other) && other == N64C_ACT_R,
          "a conflict is found inside the scheme and names the holder");
    n64c_binds_pad_map(&binds, "pad:A:1", 0, &a);
    check(!n64c_binds_pad_conflict(&a, N64C_ACT_R, 1, NULL), "pad A sees no conflict from pad B");

    /* The scheme travels through the store text and back. */
    char text[160], again[160];
    check(In_BindingsPadTextSize() <= sizeof text, "the test buffers hold a field");
    N64cPadMap parsed = map;
    check(In_BindingsPadText(&b, text, sizeof text) && strlen(text) == In_BindingsPadTextSize() - 1 && text[0] == 'v',
          "a scheme writes one field");
    check(strlen(text) < 128, "the field fits the store");
    check(In_BindingsPadParse(&parsed, text) && !memcmp(&parsed, &b, sizeof b), "the field reads back the scheme");
    check(In_BindingsPadText(&parsed, again, sizeof again) && !strcmp(text, again), "the text is stable");
    for (const char *c = text; *c; ++c)
        check((*c >= '0' && *c <= '9') || (*c >= 'A' && *c <= 'Z') || (*c >= 'a' && *c <= 'z') || *c == '-' || *c == '_',
              "the field keeps the store alphabet");
    parsed = map;
    char bad[160];
    strcpy(bad, text);
    bad[1] = '!';
    check(!In_BindingsPadParse(&parsed, bad) && !In_BindingsPadParse(&parsed, "") && !In_BindingsPadParse(&parsed, "v0") &&
              !memcmp(&parsed, &map, sizeof map), "a bad field is refused and changes nothing");
    strcpy(bad, text);
    bad[0] = 'x';
    check(!In_BindingsPadParse(&parsed, bad), "a field without its version is refused");
    N64cPadMap broken = b;
    broken.slot[N64C_ACT_A][0] = (N64cBind){N64C_BIND_KEY, 0, 4};
    check(!In_BindingsPadText(&broken, text, sizeof text), "a keyboard bind in a pad scheme is refused");

    /* Composing the port table. */
    N64cPlayerBinds port;
    memset(&port, 0, sizeof port);
    n64c_binds_compose_pad(&binds, "pad:B:1", 0, 0, &port);
    check(n64c_bind_equal(&port.slot[N64C_ACT_CUP][2 + 1], &south) && port.slot[N64C_ACT_R][2].code == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,
          "the port plays the scheme of its pad");
    n64c_binds_compose_pad(&binds, "pad:A:1", 0, 0, &port);
    check(!n64c_bind_equal(&port.slot[N64C_ACT_CUP][2 + 1], &south), "another pad on that port plays its own scheme");
    n64c_binds_compose_pad(&binds, "", 0, 0, &port);
    bool empty = true;
    for (int action = 0; action < N64C_ALL_ACT_COUNT; ++action)
        for (int slot = 2; slot < 4; ++slot) empty = empty && !port.slot[action][slot].kind;
    check(empty, "a port with no pad has no gamepad bind");
    n64c_binds_compose_pad(&binds, "pad:A:1", 0, 2, &port);
    check(!port.slot[N64C_ACT_CUP][2].kind && port.slot[N64C_ACT_LOOK_UP][2].kind == N64C_BIND_PAD_AXIS &&
              port.slot[N64C_ACT_LOOK_UP][2].code == SDL_GAMEPAD_AXIS_RIGHTY && port.slot[N64C_ACT_LOOK_UP][2].dir == -1 &&
              port.slot[N64C_ACT_LOOK_RIGHT][2].code == SDL_GAMEPAD_AXIS_RIGHTX &&
              port.slot[N64C_ACT_STICK_LEFT][2].kind == N64C_BIND_PAD_AXIS && port.slot[N64C_ACT_R][2].kind == N64C_BIND_PAD_BUTTON,
          "the PC layout looks with the right stick and moves with the left");

    /* Reset makes one scheme the position defaults. */
    check(n64c_binds_pad_set(&binds, "pad:A:1", 0, N64C_ACT_B, 0, south) && binds.pad_count == 2, "pad A gets a scheme");
    check(n64c_binds_pad_reset(&binds, "pad:B:1") && binds.pad_count == 2 && n64c_binds_pad_find(&binds, "pad:B:1") &&
              n64c_binds_pad_find(&binds, "pad:A:1") && !n64c_binds_pad_reset(&binds, ""),
          "reset keeps both schemes");
    n64c_binds_pad_map(&binds, "pad:B:1", 1, &b);
    check(!memcmp(&b, &map, sizeof b), "pad B is back on the defaults");
    n64c_binds_pad_map(&binds, "pad:A:1", 0, &a);
    check(a.slot[N64C_ACT_B][0].code == SDL_GAMEPAD_BUTTON_SOUTH, "pad A keeps its edit");

    /* A file that holds edited gamepad bindings of an older build: a pad with no scheme of its own keeps them. */
    N64cBinds legacy;
    n64c_binds_defaults(&legacy);
    check(!n64c_binds_legacy_pad(&legacy, 0, NULL) && !n64c_binds_legacy_pad(&legacy, 3, NULL),
          "factory per player gamepad bindings count as nothing edited");
    check(n64c_binds_set(&legacy, 1, N64C_ACT_Z, 2, (N64cBind){N64C_BIND_PAD_BUTTON, 0, SDL_GAMEPAD_BUTTON_NORTH}) &&
              !n64c_binds_legacy_pad(&legacy, 1, NULL), "a slot that differs from the factory but is not flagged is no edit");
    legacy.device_override[1] |= 1u << N64C_DEV_GAMEPAD;
    check(n64c_binds_legacy_pad(&legacy, 1, &a) && !n64c_binds_legacy_pad(&legacy, 0, NULL),
          "an edit of the second player is found for that player only");
    n64c_binds_pad_map(&legacy, "pad:C:1", 1, &a);
    check(a.slot[N64C_ACT_Z][0].code == SDL_GAMEPAD_BUTTON_NORTH, "a pad with no scheme on that port keeps the edit");
    n64c_binds_pad_map(&legacy, "pad:C:1", 0, &a);
    check(!memcmp(&a, &map, sizeof a), "on another port it plays the defaults");
    check(n64c_binds_pad_set(&legacy, "pad:C:1", 1, N64C_ACT_B, 0, south), "an edit starts from the old bindings");
    n64c_binds_pad_map(&legacy, "pad:C:1", 1, &a);
    check(a.slot[N64C_ACT_Z][0].code == SDL_GAMEPAD_BUTTON_NORTH && a.slot[N64C_ACT_B][0].code == SDL_GAMEPAD_BUTTON_SOUTH,
          "the new scheme holds the old bindings and the edit");
    n64c_binds_defaults(&legacy);
    legacy.has_template = 1;
    n64c_binds_pad_defaults(&legacy.pad_template);
    legacy.pad_template.slot[N64C_ACT_Z][0] = north;
    n64c_binds_pad_map(&legacy, "pad:D:1", 2, &a);
    check(n64c_bind_equal(&a.slot[N64C_ACT_Z][0], &north), "an edited template is the start of a pad with no scheme");
    n64c_binds_pad_map(&legacy, "pad:E:1", -1, &a);
    check(n64c_bind_equal(&a.slot[N64C_ACT_Z][0], &north), "and on a port not known");

    /* The 17th scheme drops the oldest. */
    n64c_binds_defaults(&binds);
    char said[256] = "";
    for (int i = 0; i < N64C_BIND_PADS + 1; ++i) {
        char id[N64C_BIND_ID_MAX];
        snprintf(id, sizeof id, "pad:P%d:1", i);
        /* the 17th is the one that evicts, and it has to say whose scheme it dropped */
        const int log = i == N64C_BIND_PADS ? open("n64c_binds_evict.log", O_CREAT | O_RDWR | O_TRUNC, 0600) : -1;
        const int saved_err = log >= 0 ? dup(2) : -1;
        if (log >= 0) {
            fflush(stderr);
            dup2(log, 2);
        }
        check(n64c_binds_pad_set(&binds, id, 0, N64C_ACT_A, 0, north), "a scheme is added");
        if (log >= 0) {
            fflush(stderr);
            dup2(saved_err, 2);
            close(saved_err);
            lseek(log, 0, SEEK_SET);
            const ssize_t got = read(log, said, sizeof said - 1);
            said[got > 0 ? got : 0] = 0;
            close(log);
            remove("n64c_binds_evict.log");
        }
    }
    check(strstr(said, "pad:P0:1") && strstr(said, "pad:P16:1"), "the log names the dropped scheme and the one that took its place");
    check(binds.pad_count == N64C_BIND_PADS && !n64c_binds_pad_find(&binds, "pad:P0:1") &&
              n64c_binds_pad_find(&binds, "pad:P16:1") && n64c_binds_pad_find(&binds, "pad:P1:1"),
          "at most 16 schemes, the oldest is dropped");
}

/* A store written before the controls store had a version marked no device as edited (only the w prefix did), so what a
 * player changed was told by comparing it to the factory. Loading it migrates it once: the flags are set and archived, the
 * version is stamped, and a second load of what that wrote changes nothing. */
static void store_migration(void) {
    static const char *const device_names[] = {"keyboard", "gamepad", "mouse"};
    N64cBinds old, live, once, out_live;
    N64cPlayerBinds effective;
    char config[COM_COMMAND_QUEUE], field[COM_VALUE];
    n64c_binds_defaults(&old);
    /* Player 1's keyboard (a legacy hex field: no look or walk bind), player 2's pad (hex too), player 3's keyboard with
     * a walk key (a v field). Player 4 is the factory. */
    check(n64c_binds_set(&old, 0, N64C_ACT_A, 0, (N64cBind){N64C_BIND_KEY, 0, 28}) &&
          n64c_binds_set(&old, 1, N64C_ACT_Z, 2, (N64cBind){N64C_BIND_PAD_BUTTON, 0, SDL_GAMEPAD_BUTTON_NORTH}) &&
          n64c_binds_set(&old, 2, N64C_ACT_A, 0, (N64cBind){N64C_BIND_KEY, 0, 29}) &&
          n64c_binds_set(&old, 2, N64C_ACT_WALK, 0, (N64cBind){N64C_BIND_KEY, 0, SDL_SCANCODE_LSHIFT}),
          "an old store holds three edits");
    size_t used = 0;
    config[0] = '\0';
    for (int player = 0; player < N64C_PLAYERS; ++player)
        for (int device = 0; device < N64C_DEV_COUNT; ++device) {
            In_BindingsFieldText(&old, player, device, field);
            used += (size_t)snprintf(config + used, sizeof config - used, "seta in_bind%d_%s \"%s\"\n", player + 1,
                                     device_names[device], field);
        }
    check(old.device_override[0] == 0 && field[0] != 'w', "the old text carries no edit flag");
    Com_Context common;
    In_Bindings host;
    exists = true;
    strcpy(saved, config);
    n64c_binds_defaults(&live);
    n64c_binds_defaults(&out_live);
    check(Com_Init(&common, "user", "user") && In_BindingsInit(&host, &common, &live), "old store init");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    check(In_BindingsApply(&host), "old store applies");
    check(live.device_override[0] == (1u << N64C_DEV_KEYBOARD) && live.device_override[1] == (1u << N64C_DEV_GAMEPAD) &&
              live.device_override[2] == (1u << N64C_DEV_KEYBOARD) && live.device_override[3] == 0,
          "exactly the devices the player changed are flagged");
    n64c_binds_player_effective(&live, 0, 0, &effective);
    check(effective.slot[N64C_ACT_A][0].code == 28, "a migrated edit is played");
    n64c_binds_player_effective(&live, 3, 0, &effective);
    check(effective.slot[N64C_ACT_A][2].code == SDL_GAMEPAD_BUTTON_SOUTH, "the factory player follows the factory");
    const Com_Cvar *version = Com_CvarFind(&common.cvars, "in_controlsVersion");
    const Com_Cvar *keyboard = Com_CvarFind(&common.cvars, "in_bind1_keyboard");
    check(version && !strcmp(version->value, "1") && keyboard && keyboard->value[0] == 'w',
          "the archive is rewritten with the flag and the version");
    once = live;
    execute(&common, "writeconfig " COM_CONFIG);
    Com_Shutdown(&common);
    check(Com_Init(&common, "user", "user") && In_BindingsInit(&host, &common, &out_live), "migrated store init");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    check(In_BindingsApply(&host) && !memcmp(&out_live, &once, sizeof once), "the migrated store loads as it was");
    /* A deliberate edit equal to what the factory was is the player's from here on. */
    check(n64c_binds_set(&out_live, 3, N64C_ACT_A, 0, (N64cBind){N64C_BIND_KEY, 0, SDL_SCANCODE_X}), "player 4 sets the factory key");
    out_live.device_override[3] |= 1u << N64C_DEV_KEYBOARD;
    char error[64];
    check(In_BindingsRequest(&host, &out_live, error, sizeof error), "and keeps it");
    Com_Shutdown(&common);
    n64c_binds_defaults(&live);
    check(Com_Init(&common, "user", "user") && In_BindingsInit(&host, &common, &live), "kept store init");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    check(In_BindingsApply(&host) && live.device_override[3] == (1u << N64C_DEV_KEYBOARD),
          "the flag, not a comparison, keeps it across a load");
    /* The console bind is an edit of its device. */
    execute(&common, "bind 4 gamepad B 1 button:3");
    check(live.device_override[3] & (1u << N64C_DEV_GAMEPAD), "a console bind flags its device");
    Com_Shutdown(&common);
    exists = false;
}
int main(void) {
    Com_Context common;
    In_Bindings bindings;
    N64cBinds live, factory;
    n64c_binds_defaults(&live);
    factory = live;
    check(Com_Init(&common, "user", "user"), "common init");
    check(In_BindingsInit(&bindings, &common, &live), "binding init");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    check(In_BindingsApply(&bindings), "startup apply");
    check(!memcmp(&factory, &live, sizeof(live)), "every native default preserved");
    check(live.player[0].slot[N64C_ACT_A][0].code == SDL_SCANCODE_X &&
              live.player[3].slot[N64C_ACT_Z][3].kind == N64C_BIND_PAD_AXIS,
          "real keyboard and secondary gamepad defaults");
    execute(&common, "bind 1 keyboard A 1 key:28");
    check(live.player[0].slot[N64C_ACT_A][0].code == SDL_SCANCODE_Y,
          "new key replaces old X in sampled table");
    execute(&common, "bind 1 gamepad A 1 button:4");
    check(live.player[0].slot[N64C_ACT_A][2].code == SDL_GAMEPAD_BUTTON_BACK,
          "Back/View/Select button is a supported pad control");
    execute(&common, "bind 1 gamepad A 1 button:2");
    check(live.player[0].slot[N64C_ACT_A][2].code == SDL_GAMEPAD_BUTTON_WEST,
          "new pad button replaces south");
    execute(&common, "bind 2 gamepad STICK-UP 2 axis:5+");
    check(live.player[1].slot[N64C_ACT_STICK_UP][3].code == 5 &&
              live.player[1].slot[N64C_ACT_STICK_UP][3].dir == 1,
          "axis side and secondary slot supported on another port");
    char before[COM_COMMAND_QUEUE], after[COM_COMMAND_QUEUE];
    archive(&common, before);
    N64cBinds rebound = live;
    static const char *const invalid[] = {
        "bind 0 keyboard A 1 key:4", "bind 5 keyboard A 1 key:4",
        "bind 1 mouse A 1 key:4", "bind 1 keyboard UNKNOWN 1 key:4",
        "bind 1 keyboard A 0 key:4", "bind 1 keyboard A 3 key:4",
        "bind 1 keyboard A 1 key:0", "bind 1 keyboard A 1 key:512",
        "bind 1 keyboard A 1 key:-1", "bind 1 keyboard A 1 key:4junk",
        "bind 1 keyboard A 1 key:67", "bind 1 keyboard A 1 button:0",
        "bind 1 gamepad A 1 button:-1", "bind 1 gamepad A 1 button:999",
        "bind 1 gamepad A 1 axis:6+", "bind 1 gamepad A 1 axis:0",
        "bind 1 gamepad A 1 axis:0+junk", "bind 1 keyboard A 1 key:4 extra",
        "unbind 1 gamepad UNKNOWN 1", "unbind 1 keyboard A 1 extra",
        "bind", "unbind", "bind 999999999999999999 keyboard A 1 key:4"};
    for (size_t i = 0; i < sizeof(invalid) / sizeof(*invalid); ++i) {
        execute(&common, invalid[i]);
        archive(&common, after);
        check(!memcmp(&live, &rebound, sizeof(live)) && !strcmp(before, after),
              "refusal preserves whole effective map and archive");
        check(strstr(common.console[(common.console_line - 1) % COM_CONSOLE_LINES], "refused"),
              "explicit refusal diagnostic");
    }
    execute(&common, "writeconfig " COM_CONFIG);
    check(exists && !strcmp(saved, before), "writeconfig uses only monkeywars.cfg");
    Com_Shutdown(&common);
    n64c_binds_defaults(&live);
    check(Com_Init(&common, "user", "user") && In_BindingsInit(&bindings, &common, &live), "restart init");
    check(Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE) > 0 &&
              In_BindingsApply(&bindings), "exec archive on restart");
    check(!memcmp(&live, &rebound, sizeof(live)), "every rebound native slot survives restart");
    archive(&common, after);
    check(!strcmp(before, after), "identical bindings have identical archive bytes");
    execute(&common, "unbind 1 keyboard A 1;unbind 1 gamepad A 1");
    check(live.player[0].slot[N64C_ACT_A][0].kind == N64C_BIND_NONE &&
              live.player[0].slot[N64C_ACT_A][2].kind == N64C_BIND_NONE,
          "unbind removes both device contributions");
    check(live.player[1].slot[N64C_ACT_STICK_UP][3].code == 5,
          "unbind preserves unrelated ports and slots");
    N64cBinds unbound = live;
    execute(&common, "writeconfig " COM_CONFIG);
    Com_Shutdown(&common);
    n64c_binds_defaults(&live);
    check(Com_Init(&common, "user", "user") && In_BindingsInit(&bindings, &common, &live), "unbind restart");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    check(In_BindingsApply(&bindings) && !memcmp(&live, &unbound, sizeof(live)),
          "unbound slots survive restart");
    check(!Com_CvarSet(&common.cvars, "in_bind4_gamepad", "not-a-map"),
          "startup validator refuses corrupt manual config");
    check(In_BindingsApply(&bindings) && !memcmp(&live, &unbound, sizeof(live)),
          "refused cvar write preserves live archive");
    /* Fault injection bypasses the public guard to exercise whole-map Apply. */
    strcpy(common.cvars.entries[common.cvars.count - 1].value, "not-a-map");
    check(!In_BindingsApply(&bindings) && !memcmp(&live, &unbound, sizeof(live)),
          "whole-map application refuses malformed late field atomically");
    check(!In_BindingsValidate(-1, before) && !In_BindingsValidate(2, before) &&
              !In_BindingsValidate(0, NULL), "unsupported device/null value refused");
    Com_Shutdown(&common);

    /* Exercise the EXIT-WIRE registration boundary with real queued configs. */
    default_config = "bind 1 keyboard A 1 key:27";
    autoexec_config = "bind 1 keyboard B 1 key:29";
    memcpy(saved, before, strlen(before) + 1);
    check(Com_Init(&common, "user", "system"), "ordered startup init queues configs");
    check(In_BindingsInit(&bindings, &common, &live), "register before startup drain");
    unsigned archived = 0;
    for (size_t i = 0; i < common.cvars.count; ++i) {
        const Com_Cvar *var = &common.cvars.entries[i];
        if (!strncmp(var->name, "in_bind", 7)) {
            check((var->flags & COM_CVAR_ARCHIVE) && var->validate,
                  "each binding cvar guarded and archived before configs");
            ++archived;
        }
    }
    check(archived == 12, "all twelve archived fields registered");
    check(Com_CommandAppend(&common.commands, "bind 2 gamepad A 1 button:3;unbind 4 gamepad Z 2"),
          "queue startup commands after configs");
    check(Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE) > 0 && !common.commands.length &&
              In_BindingsApply(&bindings), "drain configs and startup commands then apply");
    N64cBinds expected = rebound;
    check(n64c_binds_set(&expected, 0, N64C_ACT_B, 0,
                        (N64cBind){N64C_BIND_KEY, 0, 29}) &&
              n64c_binds_set(&expected, 1, N64C_ACT_A, 2,
                             (N64cBind){N64C_BIND_PAD_BUTTON, 0, 3}) &&
              n64c_binds_set(&expected, 3, N64C_ACT_Z, 3, (N64cBind){0}),
          "expected ordered bindings");
    /* A bound or unbound control flags the device it edits. */
    expected.device_override[0] |= 1u << N64C_DEV_KEYBOARD;
    expected.device_override[1] |= 1u << N64C_DEV_GAMEPAD;
    expected.device_override[3] |= 1u << N64C_DEV_GAMEPAD;
    check(!memcmp(&live, &expected, sizeof(live)),
          "archive overrides default; autoexec and startup edits preserve all other slots");
    Com_Shutdown(&common);
    default_config = autoexec_config = NULL;
    exists = false;
    check(Com_Init(&common, "user", "user"), "capacity init");
    common.cvars.count = COM_CVARS;
    Com_Cvars full = common.cvars;
    Com_CommandBuffer original = common.commands;
    check(!In_BindingsInit(&bindings, &common, &live) &&
              !memcmp(&full, &common.cvars, sizeof(full)) &&
              !memcmp(&original, &common.commands, sizeof(original)), "capacity failure atomic");
    Com_Shutdown(&common);
    persistence();
    store_migration();
    pad_schemes();
    pad_look();
    enhanced_defaults();
    binding_contexts();
    binding_pages();
    menu_preferences_persist();
    printf("bindings: %u checks; 23 invalid commands; real archive and restart; mock file/log only\n", checks);
    return 0;
}
