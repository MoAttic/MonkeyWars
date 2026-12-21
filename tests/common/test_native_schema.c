/* SPDX-License-Identifier: GPL-3.0-or-later */
#define _XOPEN_SOURCE 700 /* nftw */
#include "native_json.h"
#include "native_controls.h"
#include "com_config.h"
#include "native_afile.h"
#include "core/n64c_ranges.h"
#include "../test_check.h"
#include <errno.h>
#include <ftw.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static bool refuse_sync;
static int refuse_next_syncs;
static atomic_uint syncs;
/* The writer thread is held in its next file sync until the test opens the gate. */
static pthread_mutex_t gate_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t gate_changed = PTHREAD_COND_INITIALIZER;
static bool hold_next_sync, held_in_sync;
int __real_fsync(int);
int __wrap_fsync(int descriptor);
int __wrap_fsync(int descriptor)
{
    atomic_fetch_add(&syncs, 1);
    pthread_mutex_lock(&gate_lock);
    if (hold_next_sync) {
        hold_next_sync = false;
        held_in_sync = true;
        pthread_cond_broadcast(&gate_changed);
        while (held_in_sync)
            pthread_cond_wait(&gate_changed, &gate_lock);
    }
    bool fail_this = false;
    if (refuse_next_syncs > 0) {
        --refuse_next_syncs;
        fail_this = true;
    }
    pthread_mutex_unlock(&gate_lock);
    if (fail_this || refuse_sync) {
        errno = EIO;
        return -1;
    }
    return __real_fsync(descriptor);
}

/* Everything the test allocates is held here and freed at the end, so a check reads like the expression it tests. */
static void **held;
static size_t held_count, held_capacity;

static void *Hold(void *memory)
{
    if (held_count == held_capacity) {
        held_capacity = held_capacity ? held_capacity * 2 : 256;
        held = realloc(held, held_capacity * sizeof *held);
        Test_Check(held != NULL, "hold test memory");
    }
    held[held_count++] = memory;
    return memory;
}

static NativeJson *Keep(NativeJson *value)
{
    static NativeJson **values;
    static size_t count, capacity;
    if (!value) { /* the end: free every value kept */
        for (size_t i = 0; i < count; ++i)
            NativeJson_Free(values[i]);
        free(values);
        values = NULL;
        count = capacity = 0;
        return NULL;
    }
    if (count == capacity) {
        capacity = capacity ? capacity * 2 : 64;
        values = realloc(values, capacity * sizeof *values);
        Test_Check(values != NULL, "keep test values");
    }
    values[count++] = value;
    return value;
}

static char *Text(const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    const int length = vsnprintf(NULL, 0, format, arguments);
    va_end(arguments);
    char *text = Hold(malloc((size_t)length + 1));
    Test_Check(text != NULL, "format test text");
    va_start(arguments, format);
    vsnprintf(text, (size_t)length + 1, format, arguments);
    va_end(arguments);
    return text;
}

static char *Path(const char *directory, const char *leaf) { return Text("%s/%s", directory, leaf); }

static bool Exists(const char *path)
{
    struct stat status;
    return stat(path, &status) == 0;
}

static void put(const char *path, const char *text)
{
    (void)NativeJson_Flush(); /* a save still queued must not land over the fixture */
    FILE *file = fopen(path, "wb");
    const size_t length = strlen(text);
    const bool good = file && fwrite(text, 1, length, file) == length;
    Test_Check(file && fclose(file) == 0 && good, "write schema fixture");
}

/* The file as it is on the disk, with no flush first. */
static char *raw(const char *path)
{
    FILE *file = fopen(path, "rb");
    Test_Check(file != NULL, "open schema file");
    char *text = NULL;
    size_t length = 0, capacity = 0;
    for (int c; (c = fgetc(file)) != EOF;) {
        if (length + 1 >= capacity) {
            capacity = capacity ? capacity * 2 : 1024;
            text = realloc(text, capacity);
            Test_Check(text != NULL, "read schema file");
        }
        text[length++] = (char)c;
    }
    fclose(file);
    if (!text)
        text = calloc(1, 1);
    text[length] = '\0';
    return Hold(text);
}

static char *get(const char *path)
{
    (void)NativeJson_Flush(); /* the file as the writer thread leaves it */
    return raw(path);
}

static NativeJson *Parse(const char *text) { return Keep(NativeJson_Parse(text, strlen(text))); }

/* A value written as JSON text, for a Set to take. */
static NativeJson *Literal(const char *text) { return NativeJson_Parse(text, strlen(text)); }

static char *Dump(const NativeJson *value)
{
    char *text = NativeJson_Dump(value, -1, NULL);
    Test_Check(text != NULL, "dump a test document");
    return Hold(text);
}

/* The member at a path of keys ending in NULL, NULL when one is missing. */
static NativeJson *At(const NativeJson *value, ...)
{
    va_list keys;
    va_start(keys, value);
    NativeJson *found = (NativeJson *)value;
    for (const char *key = va_arg(keys, const char *); key; key = va_arg(keys, const char *))
        found = NativeJson_Member(found, key);
    va_end(keys);
    return found;
}

/* Sets value at a path of keys ending in NULL, making the objects on the way. */
static void Set(NativeJson *document, NativeJson *value, ...)
{
    va_list keys;
    va_start(keys, value);
    NativeJson *object = document;
    const char *key = va_arg(keys, const char *);
    for (const char *next; (next = va_arg(keys, const char *)) != NULL; key = next)
        object = NativeJson_Section(object, key);
    va_end(keys);
    Test_Check(NativeJson_Set(object, key, value), "edit a test document");
}

static bool IsInt(const NativeJson *value, long long number)
{
    NativeJson *expected = Keep(NativeJson_Integer(number));
    return NativeJson_Equal(value, expected);
}

static bool IsNumber(const NativeJson *value, double number)
{
    NativeJson *expected = Keep(NativeJson_Float(number));
    return NativeJson_Equal(value, expected);
}

static bool IsBool(const NativeJson *value, bool flag) { return NativeJson_IsBool(value) && NativeJson_GetBool(value) == flag; }

static bool IsText(const NativeJson *value, const char *text)
{
    size_t length;
    const char *string = NativeJson_GetString(value, &length);
    return string && length == strlen(text) && !memcmp(string, text, length);
}

static bool Same(const NativeJson *a, const NativeJson *b) { return NativeJson_Equal(a, b); }

static void start(Com_Context *common, const char *user)
{
    Test_Check(Com_InitWithDefaults(common, user, user,
                                    "seta r_showFps 0;seta in_deadzone 24;seta r_renderScale 100", true),
               "initialize Enhanced startup");
    Test_Check(Com_CvarRegister(&common->cvars, "g_skipIntro", "0", COM_CVAR_ARCHIVE) != NULL,
               "register an option before loading");
    Test_Check(Com_CvarRegister(&common->cvars, "g_flyoverRun", "0", COM_CVAR_ARCHIVE) != NULL,
               "register the flyover option before loading");
    Test_Check(Com_CvarRegister(&common->cvars, "g_language", "en", COM_CVAR_ARCHIVE) != NULL,
               "register the language before loading");
    Test_Check(Com_CvarRegister(&common->cvars, "g_enableAllCheats", "0", COM_CVAR_ARCHIVE) != NULL &&
                   Com_CvarRegister(&common->cvars, "g_enableAllUnlocks", "0", COM_CVAR_ARCHIVE) != NULL &&
                   Com_CvarRegister(&common->cvars, "g_weaponModels", "0", COM_CVAR_ARCHIVE) != NULL &&
                   Com_CvarRegister(&common->cvars, "g_threePlayerLayout", "0", COM_CVAR_ARCHIVE) != NULL &&
                   Com_CvarRegister(&common->cvars, "r_fov", "0", COM_CVAR_ARCHIVE) != NULL &&
                   Com_CvarRegister(&common->cvars, "r_hudCorners", "1", COM_CVAR_ARCHIVE) != NULL &&
                   Com_CvarRegister(&common->cvars, "r_fov1", "0", COM_CVAR_ARCHIVE) != NULL &&
                   Com_CvarRegister(&common->cvars, "r_fov2", "0", COM_CVAR_ARCHIVE) != NULL &&
                   Com_CvarRegister(&common->cvars, "r_fov3", "0", COM_CVAR_ARCHIVE) != NULL &&
                   Com_CvarRegister(&common->cvars, "r_fov4", "0", COM_CVAR_ARCHIVE) != NULL &&
                   Com_CvarRegister(&common->cvars, "r_hudCorners1", "1", COM_CVAR_ARCHIVE) != NULL &&
                   Com_CvarRegister(&common->cvars, "r_hudCorners2", "1", COM_CVAR_ARCHIVE) != NULL &&
                   Com_CvarRegister(&common->cvars, "r_hudCorners3", "1", COM_CVAR_ARCHIVE) != NULL &&
                   Com_CvarRegister(&common->cvars, "r_hudCorners4", "1", COM_CVAR_ARCHIVE) != NULL,
               "register enable-all, weapon-models, 3 player layout, and per-player options before loading");
    Test_Check(Com_CvarRegister(&common->cvars, COM_CONTROLLER_PAK, "default", COM_CVAR_ARCHIVE) != NULL,
               "register canonical controller pak default");
    Test_Check(Com_CvarRegister(&common->cvars, "in_bind1_keyboard", "keys", COM_CVAR_ARCHIVE) != NULL,
               "register a binding before loading");
    Com_CommandExecute(&common->commands, COM_COMMAND_QUEUE);
}

static void expect(const Com_Context *common, const char *name, const char *value)
{
    const Com_Cvar *var = Com_CvarFind(&common->cvars, name);
    Test_Check(var && !strcmp(var->value, value), name);
}

static void settings(const char *user)
{
    const char *current = Path(user, "settings.json");
    const char *temporary = Path(user, "settings.json.tmp");
    const char *legacy = Path(user, "config.cfg");
    const char *legacy_text =
        "// config generated by the former engine\nseta volume \"0.27\"\n"
        "seta escaped \"one\\\\two\\\"quoted; // text\nline\"\n"
        "seta r_renderScale 25;seta in_bind1_keyboard \"legacy binding\"\n"
        "seta r_showFps 1;exec stray.cfg\n";
    put(legacy, legacy_text);
    put(Path(user, "stray.cfg"), "setq unused 9;seta unwanted yes\n");
    put(Path(user, "autoexec.cfg"), "seta volume 0.76\n");
    put(temporary, "partial stale write");
    Com_Context common;
    start(&common, user);
    expect(&common, "volume", "0.15");
    Test_Check(Com_ConfigLoad(&common) && !Exists(current), "a first startup keeps every default and writes nothing");
    expect(&common, "volume", "0.15");
    expect(&common, "r_showFps", "0");
    Test_Check(!strcmp(get(legacy), legacy_text), "config.cfg is never read");
    Test_Check(Com_CvarSet(&common.cvars, "volume", "0.27") && Com_CvarSet(&common.cvars, "r_showFps", "1") &&
                   Com_CvarSet(&common.cvars, "in_bind1_keyboard", "typed binding") &&
                   Com_CvarRegister(&common.cvars, "escaped", "", COM_CVAR_ARCHIVE) != NULL &&
                   Com_CvarSet(&common.cvars, "escaped", "one\\two\"quoted; // text\nline"),
               "change settings");
    const unsigned before_save = atomic_load(&syncs);
    Test_Check(Com_WriteConfig(&common, RAGE_SETTINGS_FILE) && NativeJson_Flush(), "save settings.json");
    Test_Check(atomic_load(&syncs) == before_save + 2, "sync data and directory on save");
    expect(&common, "escaped", "one\\two\"quoted; // text\nline");
    Test_Check(!Exists(temporary), "the stale temporary file is gone");
    NativeJson *data = Parse(get(current));
    Test_Check(IsInt(At(data, "schema_version", NULL), 2) && IsNumber(At(data, "audio", "volume", NULL), 0.27) &&
                   IsBool(At(data, "hud", "show_fps", NULL), true) &&
                   IsText(At(data, "bindings", "1_keyboard", NULL), "typed binding") &&
                   IsText(At(data, "game", "language", NULL), "en") &&
                   IsText(At(data, "n64", "controller_pak", NULL), "default"),
               "settings.json holds typed members, the BCP 47 language and the canonical controller pak default");
    Test_Check(NativeJson_IsNull(At(data, "game", "frontend_language", NULL)), "no integer language member");
    Test_Check(strstr(get(current), "\n  \"n64\": {\n") != NULL,
               "settings.json is formatted human-readable with indentation");
    static const char *const keys[] = {"video", "audio", "controls", "bindings", "game", "hud", "menu", "n64",
                                       "graphics", "players"};
    for (size_t i = 0; i < sizeof keys / sizeof *keys; ++i)
        Test_Check(NativeJson_IsObject(At(data, keys[i], NULL)), keys[i]);

    Set(data, NativeJson_Integer(5), "audio", "volume", NULL);
    Set(data, NativeJson_Integer(-10), "controls", "deadzone", NULL);
    Set(data, NativeJson_Integer(999), "video", "render_scale", NULL);
    Set(data, NativeJson_String("true"), "game", "skip_intro", NULL);
    Set(data, NativeJson_Bool(true), "game", "enable_all_cheats", NULL);
    Set(data, NativeJson_Bool(true), "game", "enable_all_unlocks", NULL);
    Set(data, NativeJson_Integer(1), "game", "weapon_models", NULL);
    Set(data, NativeJson_Integer(5), "game", "three_player_layout", NULL); /* above CLASSIC: clamped to it */
    Set(data, NativeJson_Bool(true), "game", "flyover_run", NULL);
    Set(data, Literal("[42,null,{\"mode\":\"new\"}]"), "graphics", "future", NULL);
    Set(data, Literal("{\"curve\":17}"), "bindings", "5_new_device", NULL);
    Set(data, Literal("{\"nested\":[true,\"abc\"]}"), "future_root", NULL);
    put(current, Dump(data));
    Com_Shutdown(&common);
    start(&common, user);
    Test_Check(Com_ConfigLoad(&common), "load native schema on restart");
    expect(&common, "volume", "1.0");
    expect(&common, "in_deadzone", "0");
    expect(&common, "r_renderScale", "200");
    expect(&common, "r_showFps", "1");
    expect(&common, "g_skipIntro", "0");
    expect(&common, "g_enableAllCheats", "1");
    expect(&common, "g_enableAllUnlocks", "1");
    expect(&common, "g_flyoverRun", "1");
    expect(&common, "g_weaponModels", "1");
    expect(&common, "g_threePlayerLayout", "1");
    expect(&common, "escaped", "one\\two\"quoted; // text\nline");

    Com_RunLine runline = {0};
    runline.items[runline.count++] = (Com_RunItem){false, "volume", "0.23"};
    char error[COM_COMMAND_TEXT];
    Test_Check(Com_RunLineApply(&common, &runline, error, sizeof error), "apply one-run value");
    expect(&common, "volume", "0.23");

    const char *before = get(current);
    refuse_sync = true;
    /* The save is queued and the writer thread meets the failure: the flush reports it. */
    Test_Check(Com_WriteConfig(&common, COM_CONFIG) && !NativeJson_Flush() && !strcmp(get(current), before) &&
                   !Exists(temporary),
               "file sync failure leaves complete settings intact");
    refuse_sync = false;
    mkdir(temporary, 0777);
    Test_Check(Com_WriteConfig(&common, COM_CONFIG) && !NativeJson_Flush() && !strcmp(get(current), before),
               "temporary path refusal leaves complete settings intact");
    remove(temporary);
    Test_Check(Com_Quit(&common), "quit writes native settings");
    const NativeJson *fresh = Parse(get(current));
    Test_Check(IsNumber(At(fresh, "audio", "volume", NULL), 1.0) && IsInt(At(fresh, "controls", "deadzone", NULL), 0) &&
                   IsInt(At(fresh, "video", "render_scale", NULL), 200) &&
                   IsBool(At(fresh, "game", "skip_intro", NULL), false) &&
                   IsBool(At(fresh, "game", "flyover_run", NULL), true) &&
                   IsBool(At(fresh, "game", "enable_all_cheats", NULL), true) &&
                   IsBool(At(fresh, "game", "enable_all_unlocks", NULL), true),
               "update preserves archive across one-run override and validates ranges");
    Test_Check(Same(At(fresh, "future_root", NULL), At(data, "future_root", NULL)) &&
                   Same(At(fresh, "graphics", "future", NULL), At(data, "graphics", "future", NULL)) &&
                   Same(At(fresh, "bindings", "5_new_device", NULL), At(data, "bindings", "5_new_device", NULL)),
               "round trip keeps unknown values across sections");
    {
        /* quit writes config.cfg: the archived variables as seta lines, the text the common layer archives. */
        char expected[1 << 16];
        const size_t size = Com_CvarWriteArchive(&common.cvars, expected, sizeof expected);
        Test_Check(size && !strncmp(get(legacy), expected, size) && strstr(get(legacy) + size, "ctl assign auto_assign "),
                   "quit writes the archived variables and the controls store to config.cfg");
    }
    Com_Shutdown(&common);

    NativeJson *stale = NULL;
    NativeJsonText previous = {0};
    Test_Check(NativeJson_Read(current, &stale, &previous, NATIVE_JSON_SETTINGS_SCHEMA_VERSION) == NATIVE_JSON_READY,
               "read an editable snapshot");
    Keep(stale);
    const char *through_other_writer = "{\"schema_version\":1,\"future_root\":\"new\"}";
    put(current, through_other_writer);
    Test_Check(!NativeJson_Write(current, stale, &previous) && !strcmp(get(current), through_other_writer),
               "a stale writer preserves an intervening update");
    NativeJson_TextFree(&previous);

    /* The scalar graphics.fov and hud.corners seed no player: only the per-player members set them. */
    {
        put(current, "{\"schema_version\":2,\"graphics\":{\"fov\":95},\"hud\":{\"corners\":false}}");
        start(&common, user);
        Test_Check(Com_ConfigLoad(&common), "load scalar fov and hud corners");
        expect(&common, "r_fov1", "0");
        expect(&common, "r_fov4", "0");
        expect(&common, "r_hudCorners1", "1");
        expect(&common, "r_hudCorners4", "1");
        Com_Shutdown(&common);
        put(current,
            "{\"schema_version\":2,\"graphics\":{\"fov\":95},\"hud\":{\"corners\":false},"
            "\"players\":{\"p1_fov\":80,\"p2_fov\":105,\"p3_fov\":0,\"p4_fov\":70,"
            "\"p1_hud_corners\":true,\"p2_hud_corners\":false,\"p3_hud_corners\":true,\"p4_hud_corners\":false}}");
        start(&common, user);
        Test_Check(Com_ConfigLoad(&common), "load explicit per-player fov and hud_corners");
        expect(&common, "r_fov1", "80");
        expect(&common, "r_fov2", "105");
        expect(&common, "r_fov3", "0");
        expect(&common, "r_fov4", "70");
        expect(&common, "r_hudCorners1", "1");
        expect(&common, "r_hudCorners2", "0");
        expect(&common, "r_hudCorners3", "1");
        expect(&common, "r_hudCorners4", "0");
        Com_Shutdown(&common);
    }

    static const char *const invalids[] = {"{}", "{\"schema_version\":3}", "{\"schema_version\":1}",
                                           "{\"schema_version\":0}",
                                           "{\"schema_version\":2,\"game\":{\"language\":\"auto\"}}x",
                                           "{\"schema_version\":1.0}", "{\"schema_version\":\"1\"}", "{"};
    for (size_t i = 0; i < sizeof invalids / sizeof *invalids; ++i) {
        put(current, invalids[i]);
        start(&common, user);
        Test_Check(!Com_ConfigLoad(&common) && !Com_WriteConfig(&common, RAGE_SETTINGS_FILE) &&
                       !strcmp(get(current), invalids[i]),
                   "refuse unsupported or malformed settings without replacement");
        Com_Shutdown(&common);
    }
}

static const char *last_line(const Com_Context *common)
{
    return common->console[(common->console_line - 1) % COM_CONSOLE_LINES];
}

/* A setting that will not encode and a bad file are named and refused, never skipped. */
static void failures(const char *root)
{
    const char *user = Path(root, "failures");
    mkdir(user, 0777);
    const char *current = Path(user, "settings.json");
    Com_Context common;

    start(&common, user);
    Test_Check(Com_ConfigLoad(&common) && Com_WriteConfig(&common, RAGE_SETTINGS_FILE), "save a good state");
    const char *baseline = get(current);
    Test_Check(Com_CvarSet(&common.cvars, "g_skipIntro", "maybe"), "hold a value that is not a switch");
    Test_Check(!Com_WriteConfig(&common, RAGE_SETTINGS_FILE) && !strcmp(get(current), baseline) &&
                   strstr(last_line(&common), "g_skipIntro") != NULL,
               "a save with a value that will not encode is refused and names the setting");
    Test_Check(Com_CvarSet(&common.cvars, "g_skipIntro", "1") && Com_WriteConfig(&common, RAGE_SETTINGS_FILE) &&
                   IsBool(At(Parse(get(current)), "game", "skip_intro", NULL), true),
               "the same setting saves once it holds a valid value");
    Com_Shutdown(&common);

    /* a config.cfg is never read: its values are not imported and nothing is written */
    remove(current);
    put(Path(user, "config.cfg"), "seta g_skipIntro maybe\n");
    start(&common, user);
    Test_Check(Com_ConfigLoad(&common) && !Exists(current), "a stray config.cfg is ignored");
    expect(&common, "g_skipIntro", "0");
    Com_Shutdown(&common);
    remove(Path(user, "config.cfg"));

    /* the language is a BCP 47 string: an integer member is no language and is named at load */
    {
        NativeJson *tagged = Parse(baseline);
        Set(tagged, NativeJson_Integer(1), "game", "language", NULL);
        put(current, Dump(tagged));
        start(&common, user);
        Test_Check(Com_ConfigLoad(&common), "a settings file with an integer language loads");
        expect(&common, "g_language", "en");
        Test_Check(strstr(last_line(&common), "g_language") != NULL, "the integer language is named");
        Com_Shutdown(&common);
        Set(tagged, NativeJson_String("pt-BR"), "game", "language", NULL);
        put(current, Dump(tagged));
        start(&common, user);
        Test_Check(Com_ConfigLoad(&common), "a BCP 47 language loads");
        expect(&common, "g_language", "pt-BR");
        Com_Shutdown(&common);
    }
    put(current, baseline);

    /* a file whose controls are bad is not saved over, and the message says why */
    NativeJson *bad = Parse(baseline);
    Set(bad, NativeJson_String("bad text"), "bindings", "pads", "pad:030000005e040000:1", NULL);
    put(current, Dump(bad));
    start(&common, user);
    Test_Check(!Com_WriteConfig(&common, RAGE_SETTINGS_FILE) && !strcmp(get(current), Dump(bad)) &&
                   strstr(last_line(&common), "controls are invalid") != NULL,
               "a save over bad controls is refused with the reason");
    Com_Shutdown(&common);

    /* a stored value the cvar refuses is named at load */
    NativeJson *refused = Parse(baseline);
    Set(refused, NativeJson_String("yes"), "game", "skip_intro", NULL);
    put(current, Dump(refused));
    start(&common, user);
    Test_Check(Com_ConfigLoad(&common) && strstr(last_line(&common), "g_skipIntro") != NULL,
               "a stored value of the wrong type is named and ignored");
    Com_Shutdown(&common);
}

/* Host settings hold configuration only: canonical game saves live in the raw 32 KiB N64 Controller Pak (.mpk)
 * completely separate from settings.json across all five cartridge regions, and no legacy JSON profiles folder is
 * created even when com_controllerPak is off. */
static void save_config_separation(const char *root)
{
    static const char *const regions[] = {"us-rev1", "us", "eu", "eu-x", "de"};
    static const char *const allowed[] = {"schema_version", "video", "audio", "controls", "bindings", "game",
                                          "hud", "menu", "n64", "graphics", "players", "archived_cvars"};
    static const char *const pak_modes[] = {"default", "off"};
    const char *user = Path(root, "separation");
    mkdir(user, 0777);
    const char *pak_path = Path(user, "controller-pak.mpk");
    unsigned char pak_seed[0x8000], pak_check[0x8000];
    for (size_t i = 0; i < sizeof pak_seed; ++i)
        pak_seed[i] = (unsigned char)((i * 37u + 13u) & 0xFFu);
    FILE *pf = fopen(pak_path, "wb");
    Test_Check(pf && fwrite(pak_seed, 1, sizeof pak_seed, pf) == sizeof pak_seed && fclose(pf) == 0,
               "seed canonical 32 KiB controller-pak.mpk beside settings.json");

    for (size_t r = 0; r < sizeof regions / sizeof *regions; ++r) {
        const char *mode = pak_modes[r % 2];
        Com_Context common;
        start(&common, user);
        Test_Check(Com_CvarRegister(&common.cvars, "g_baseVersion", "", COM_CVAR_ARCHIVE) != NULL,
                   "register base version for region separation check");
        Test_Check(Com_ConfigLoad(&common), "load host defaults for cartridge region");
        Test_Check(Com_CvarSet(&common.cvars, "g_baseVersion", regions[r]) &&
                       Com_CvarSet(&common.cvars, "r_renderScale", r % 2 ? "125" : "150") &&
                       Com_CvarSet(&common.cvars, "volume", r % 2 ? "0.6" : "0.4") &&
                       Com_CvarSet(&common.cvars, COM_CONTROLLER_PAK, mode),
                   "change host video, audio, base version, and controller pak mode");
        N64cControlSettings ctl;
        NativeControls_Get(&ctl);
        ctl.mouse.sensitivity = (int)(100 + r * 10);
        ctl.gamepad_default.move_dead_zone = (int)(15 + r * 3);
        char why[128];
        Test_Check(NativeControls_Set(&ctl, why, sizeof why), "update host controls store");
        Test_Check(Com_Quit(&common) && Com_ConfigFlush(), "quit writes and flushes settings.json");

        const NativeJson *saved = Parse(get(Path(user, "settings.json")));
        for (size_t i = 0; i < NativeJson_Size(saved); ++i) {
            size_t length;
            const char *key = NativeJson_KeyAt(saved, i, &length);
            bool known = false;
            for (size_t j = 0; j < sizeof allowed / sizeof *allowed; ++j)
                known = known || (length == strlen(allowed[j]) && !memcmp(key, allowed[j], length));
            Test_Check(known, "settings.json contains host config sections only, never canonical save state");
        }
        Test_Check(IsText(At(saved, "game", "base_version", NULL), regions[r]) &&
                       IsText(At(saved, "n64", "controller_pak", NULL), mode),
                   "settings.json records host region choice and controller pak mode");
        Test_Check(!NativeJson_Contains(saved, "profiles") && !NativeJson_Contains(saved, "saves") &&
                       !NativeJson_Contains(saved, "player_records") && !Exists(Path(user, "profiles")) &&
                       Exists(Path(user, "config.cfg")),
                   "no legacy JSON profiles directory or save section is written, and config.cfg holds the archive");

        FILE *check = fopen(pak_path, "rb");
        Test_Check(check && fread(pak_check, 1, sizeof pak_check, check) == sizeof pak_check && fgetc(check) == EOF &&
                       fclose(check) == 0 && !memcmp(pak_seed, pak_check, sizeof pak_seed),
                   "host config saves leave 32 KiB controller-pak.mpk untouched across all five cartridge regions");
        Com_Shutdown(&common);
    }

    /* Migrating a legacy config.cfg with com_controllerPak off imports host config only and never touches .mpk. */
    const char *mig = Path(root, "separation-migrate");
    mkdir(mig, 0777);
    const char *mig_pak = Path(mig, "controller-pak.mpk");
    FILE *mpf = fopen(mig_pak, "wb");
    Test_Check(mpf && fwrite(pak_seed, 1, sizeof pak_seed, mpf) == sizeof pak_seed && fclose(mpf) == 0,
               "seed controller-pak.mpk beside legacy config.cfg");
    put(Path(mig, "config.cfg"), "seta volume \"0.55\"\nseta com_controllerPak \"off\"\n");
    Com_Context common;
    start(&common, mig);
    Test_Check(Com_ConfigLoad(&common) && !Exists(Path(mig, "settings.json")),
               "a config.cfg beside the controller pak is not imported");
    expect(&common, "volume", "0.15");
    expect(&common, COM_CONTROLLER_PAK, "default");
    Test_Check(!Exists(Path(mig, "profiles")), "no profiles folder is written");
    FILE *mcheck = fopen(mig_pak, "rb");
    Test_Check(mcheck && fread(pak_check, 1, sizeof pak_check, mcheck) == sizeof pak_check && fgetc(mcheck) == EOF &&
                   fclose(mcheck) == 0 && !memcmp(pak_seed, pak_check, sizeof pak_seed),
               "loading leaves the canonical controller-pak.mpk untouched");
    Com_Shutdown(&common);
}

/* The display choices are the game's own settings: a changed render scale and window choice read back the same after a restart. */
static void display_restart(const char *root)
{
    const char *user = Path(root, "display");
    mkdir(user, 0777);
    static const char *const defaults =
        "seta r_windowWidth 640;seta r_windowHeight 480;seta r_fullscreen 2;seta r_renderScale 100;seta r_aspectRatio 0;"
        "seta r_brightness 50;seta r_renderer auto;seta r_adapter auto;seta r_display 0;"
        "seta s_device auto;seta s_channels auto;seta s_spatial off";
    Com_Context common;
    Test_Check(Com_InitWithDefaults(&common, user, user, defaults, true), "first start");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    Test_Check(Com_ConfigLoad(&common), "first start loads settings");
    expect(&common, "r_fullscreen", "2");
    expect(&common, "r_renderScale", "100");
    expect(&common, "r_brightness", "50");
    expect(&common, "r_renderer", "auto");
    expect(&common, "r_adapter", "auto");
    expect(&common, "r_display", "0");
    expect(&common, "s_device", "auto");
    expect(&common, "s_channels", "auto");
    expect(&common, "s_spatial", "off");
    Test_Check(Com_CvarSet(&common.cvars, "r_renderScale", "75") && Com_CvarSet(&common.cvars, "r_fullscreen", "0") &&
                   Com_CvarSet(&common.cvars, "r_windowWidth", "1280") && Com_CvarSet(&common.cvars, "r_windowHeight", "720") &&
                   Com_CvarSet(&common.cvars, "r_brightness", "72") && Com_CvarSet(&common.cvars, "r_renderer", "vulkan") &&
                   Com_CvarSet(&common.cvars, "r_adapter", "Discrete GPU 9000") && Com_CvarSet(&common.cvars, "r_display", "1") &&
                   Com_CvarSet(&common.cvars, "s_device", "USB Studio Headset") &&
                   Com_CvarSet(&common.cvars, "s_channels", "5.1") && Com_CvarSet(&common.cvars, "s_spatial", "hrtf"),
               "change the render scale, window choice, brightness, video output, and audio output");
    Test_Check(Com_Quit(&common), "quit saves the display and audio choices");
    Com_Shutdown(&common);
    const NativeJson *saved = Parse(get(Path(user, "settings.json")));
    Test_Check(IsInt(At(saved, "video", "render_scale", NULL), 75) && IsInt(At(saved, "video", "fullscreen", NULL), 0) &&
                   IsInt(At(saved, "video", "window_width", NULL), 1280) &&
                   IsInt(At(saved, "video", "window_height", NULL), 720) &&
                   IsInt(At(saved, "video", "brightness", NULL), 72) &&
                   IsText(At(saved, "video", "renderer", NULL), "vulkan") &&
                   IsText(At(saved, "video", "adapter", NULL), "Discrete GPU 9000") &&
                   IsInt(At(saved, "video", "display", NULL), 1) &&
                   IsText(At(saved, "audio", "device", NULL), "USB Studio Headset") &&
                   IsText(At(saved, "audio", "channels", NULL), "5.1") &&
                   IsText(At(saved, "audio", "spatial", NULL), "hrtf"),
               "settings.json holds the display and audio output choices");
    Test_Check(Com_InitWithDefaults(&common, user, user, defaults, true), "second start");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    Test_Check(Com_ConfigLoad(&common), "second start loads settings");
    expect(&common, "r_renderScale", "75");
    expect(&common, "r_fullscreen", "0");
    expect(&common, "r_windowWidth", "1280");
    expect(&common, "r_windowHeight", "720");
    expect(&common, "r_brightness", "72");
    expect(&common, "r_renderer", "vulkan");
    expect(&common, "r_adapter", "Discrete GPU 9000");
    expect(&common, "r_display", "1");
    expect(&common, "s_device", "USB Studio Headset");
    expect(&common, "s_channels", "5.1");
    expect(&common, "s_spatial", "hrtf");
    Com_Shutdown(&common);
    /* The old video.widescreen member is not read: the aspect ratio member alone sets it. */
    const char *mig_dir = Path(root, "aspect_mig");
    mkdir(mig_dir, 0777);
    put(Path(mig_dir, "settings.json"),
        "{\"schema_version\":2,\"video\":{\"widescreen\":false},\"menu\":{\"enhanced\":false}}\n");
    Test_Check(Com_InitWithDefaults(&common, mig_dir, mig_dir, defaults, true), "legacy widescreen=false init");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    Test_Check(Com_ConfigLoad(&common), "legacy widescreen=false load");
    expect(&common, "r_aspectRatio", "0");
    Com_Shutdown(&common);
    put(Path(mig_dir, "settings.json"),
        "{\"schema_version\":2,\"video\":{\"widescreen\":true}}\n");
    Test_Check(Com_InitWithDefaults(&common, mig_dir, mig_dir, defaults, true), "legacy widescreen=true init");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    Test_Check(Com_ConfigLoad(&common), "legacy widescreen=true load");
    expect(&common, "r_aspectRatio", "0");
    Com_Shutdown(&common);

    /* Out-of-range brightness values clamp to 0..100 and invalid types keep default 50. */
    NativeJson *clamped = Keep(NativeJson_Copy(saved));
    Set(clamped, NativeJson_Integer(180), "video", "brightness", NULL);
    put(Path(user, "settings.json"), Dump(clamped));
    Test_Check(Com_InitWithDefaults(&common, user, user, defaults, true), "clamped high start");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    Test_Check(Com_ConfigLoad(&common), "load clamped high brightness");
    expect(&common, "r_brightness", "100");
    Com_Shutdown(&common);

    Set(clamped, NativeJson_Integer(-20), "video", "brightness", NULL);
    put(Path(user, "settings.json"), Dump(clamped));
    Test_Check(Com_InitWithDefaults(&common, user, user, defaults, true), "clamped low start");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    Test_Check(Com_ConfigLoad(&common), "load clamped low brightness");
    expect(&common, "r_brightness", "0");
    Com_Shutdown(&common);

    Set(clamped, NativeJson_String("bright"), "video", "brightness", NULL);
    put(Path(user, "settings.json"), Dump(clamped));
    Test_Check(Com_InitWithDefaults(&common, user, user, defaults, true), "invalid type brightness start");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    Test_Check(Com_ConfigLoad(&common), "ignore invalid brightness type and keep default");
    expect(&common, "r_brightness", "50");
    Com_Shutdown(&common);
}

static N64cControlSettings stored(void)
{
    N64cControlSettings now;
    NativeControls_Get(&now);
    return now;
}

/* The struct is ints and char arrays only, so a byte compare is a value compare. */
static bool same(const N64cControlSettings *a, const N64cControlSettings *b) { return !memcmp(a, b, sizeof *a); }

typedef struct {
    const char *name;
    const char *file;
} Case;

static void controls(const char *root)
{
    const char *user = Path(root, "controls");
    mkdir(user, 0777);
    const char *current = Path(user, "settings.json");
    Com_Context common;

    /* A schema 1 file is not read, not migrated and not replaced. */
    const char *schema_one = "{\"schema_version\":1,\"controls\":{\"scheme\":1,\"mouse_sensitivity\":12,"
                             "\"deadzone\":30},\"bindings\":{\"1_keyboard\":\"vAAkb-_\"},\"future_root\":[1,2]}\n";
    put(current, schema_one);
    start(&common, user);
    Test_Check(!Com_ConfigLoad(&common) && !strcmp(get(current), schema_one),
               "a schema 1 settings file is refused and left as it is");
    Com_Shutdown(&common);
    remove(current);

    /* The store set through the seam is what the file holds. */
    start(&common, user);
    Test_Check(Com_ConfigLoad(&common), "load with no settings file");
    N64cControlSettings now = stored();
    now.mouse.sensitivity = 120;
    now.mouse.invert_y = 1;
    now.keyboard.walk_mode = 1;
    now.gamepad_default.look_sensitivity = 20;
    now.gamepad_default.move_dead_zone = 30;
    now.gamepad_default.look_dead_zone = 30;
    now.gamepad_default.vibration = 0;
    snprintf(now.kbm_keyboard, sizeof now.kbm_keyboard, "vAAkb-_");
    snprintf(now.kbm_mouse, sizeof now.kbm_mouse, "vAAms");
    snprintf(now.pad_template, sizeof now.pad_template, "vAApad");
    char set_why[256];
    Test_Check(NativeControls_Set(&now, set_why, sizeof set_why), set_why);
    now = stored();
    Test_Check(now.mouse.vertical_ratio == 100 && now.mouse.raw_input == 1 && now.mouse.acceleration == 0 &&
                   now.keyboard.walk_speed == 50 && now.keyboard.number_keys == 1 &&
                   now.gamepad_default.trigger_threshold == 50 && now.gamepad_default.vibration_strength == 100 &&
                   now.auto_assign == 1 && now.kbm_player == N64C_CTL_UNSET && now.pad_count == 0,
               "the other rows keep their design defaults");
    Test_Check(now.keyboard.wheel_key == 0 && now.keyboard.wheel_pick == 0 && now.keyboard.wheel_cursor_speed == 8 &&
                   now.keyboard.wheel_select == 0,
               "the Tab wheel holds on hold by default");
    Test_Check(Com_Quit(&common), "save the settings");
    Com_Shutdown(&common);
    const NativeJson *saved = Parse(get(current));
    Test_Check(IsInt(At(saved, "schema_version", NULL), 2) && IsInt(At(saved, "controls", "mouse", "sensitivity", NULL), 12) &&
                   IsBool(At(saved, "controls", "mouse", "invert_y", NULL), true) &&
                   IsInt(At(saved, "controls", "gamepad_default", "move_dead_zone", NULL), 30) &&
                   IsInt(At(saved, "controls", "keyboard", "walk_mode", NULL), 1) &&
                   IsText(At(saved, "bindings", "kbm", "keyboard", NULL), "vAAkb-_") &&
                   IsText(At(saved, "bindings", "pad_template", NULL), "vAApad"),
               "the file holds the controls store");

    /* The new file round trips byte for byte. */
    const char *first = get(current);
    start(&common, user);
    Test_Check(Com_ConfigLoad(&common), "load the schema 2 file");
    N64cControlSettings reloaded = stored();
    Test_Check(same(&now, &reloaded), "a reload gives the same store");
    Test_Check(Com_Quit(&common) && !strcmp(get(current), first), "save after load rewrites the same file");
    Com_Shutdown(&common);

    /* Edits through the seam persist, with an assignment, per pad changes and a pad binding. */
    start(&common, user);
    Test_Check(Com_ConfigLoad(&common), "load before an edit");
    now = stored();
    now.auto_assign = 0;
    now.kbm_player = 2;
    now.mouse.sensitivity = 15; /* 1.5 tenths: decimal JSON serialization */
    now.mouse.accel_strength = 55;
    now.gamepad_default.look_curve = 2;
    N64cStoredPad *pad = N64cControls_TouchPad(&now, "pad:030000005e040000:1");
    Test_Check(pad != NULL, "touch a pad");
    pad->player = 1;
    pad->settings.look_sensitivity = 5;
    pad->settings.look_curve = 1;
    pad->settings.look_invert_x = 1;
    pad->settings.move_sensitivity = 22;
    pad->settings.move_invert_x = 1;
    pad->settings.move_invert_y = 1;
    snprintf(pad->bindings, sizeof pad->bindings, "%s", "vPad1");
    const int pad_seen = pad->seen;
    char why[128];
    Test_Check(NativeControls_Set(&now, why, sizeof why), "set a valid store");
    Test_Check(Com_Quit(&common), "save the edit");
    Com_Shutdown(&common);
    saved = Parse(get(current));
    const NativeJson *entry = At(saved, "controls", "gamepads", "pad:030000005e040000:1", NULL);
    Test_Check(IsInt(At(saved, "controls", "assign", "kbm", NULL), 2) &&
                   IsNumber(At(saved, "controls", "mouse", "sensitivity", NULL), 1.5) &&
                   IsInt(At(saved, "controls", "assign", "pad:030000005e040000:1", NULL), 1) &&
                   IsBool(At(saved, "controls", "auto_assign", NULL), false) &&
                   IsInt(At(entry, "look_sensitivity", NULL), 5) && IsInt(At(entry, "look_curve", NULL), 1) &&
                   IsBool(At(entry, "look_invert_x", NULL), true) && IsInt(At(entry, "move_sensitivity", NULL), 22) &&
                   IsBool(At(entry, "move_invert_x", NULL), true) && IsBool(At(entry, "move_invert_y", NULL), true) &&
                   !NativeJson_Contains(entry, "move_dead_zone") &&
                   IsText(At(saved, "bindings", "pads", "pad:030000005e040000:1", NULL), "vPad1"),
               "a pad stores its assignment and only its changed keys");
    start(&common, user);
    Test_Check(Com_ConfigLoad(&common), "load the edited file");
    N64cControlSettings again = stored();
    Test_Check(again.kbm_player == 2 && again.auto_assign == 0 && again.mouse.sensitivity == 15 &&
                   again.mouse.accel_strength == 55 &&
                   again.pad_count == 1 && again.pads[0].player == 1 && again.pads[0].settings.look_sensitivity == 5 &&
                   again.pads[0].settings.look_curve == 1 && again.pads[0].settings.look_invert_x == 1 &&
                   again.pads[0].settings.move_sensitivity == 22 && again.pads[0].settings.move_invert_x == 1 &&
                   again.pads[0].settings.move_invert_y == 1 && again.pads[0].settings.move_dead_zone == 30 &&
                   !strcmp(again.pads[0].bindings, "vPad1") && again.pads[0].seen == pad_seen,
               "the edit comes back with the pad inheriting the default");

    /* The seam refuses a bad value and changes nothing. */
    N64cControlSettings bad = again;
    bad.mouse.sensitivity = 0;
    N64cControlSettings kept;
    Test_Check(!NativeControls_Set(&bad, why, sizeof why) && strstr(why, "mouse.sensitivity") &&
                   (kept = stored(), same(&again, &kept)),
               "Set refuses a value out of range and keeps the store");
    bad = again;
    snprintf(bad.pads[0].id, sizeof bad.pads[0].id, "%s", "not a pad");
    Test_Check(!NativeControls_Set(&bad, why, sizeof why), "Set refuses a bad pad id");
    bad = again;
    bad.kbm_player = 5;
    Test_Check(!NativeControls_Set(&bad, why, sizeof why), "Set refuses a bad player");
    Com_Shutdown(&common);

    /* A bad value in the file refuses the whole file, and a save leaves it alone. */
    const NativeJson *good = Parse(get(current));
    Case cases[16];
    size_t case_count = 0;
#define VARIANT(label, edit)                                                                                          \
    do {                                                                                                              \
        NativeJson *f = Keep(NativeJson_Copy(good));                                                                  \
        edit;                                                                                                         \
        cases[case_count++] = (Case){label, Dump(f)};                                                                 \
    } while (0)
    VARIANT("range", Set(f, NativeJson_Integer(99), "controls", "mouse", "sensitivity", NULL));
    VARIANT("sub tenth", Set(f, NativeJson_Float(1.25), "controls", "mouse", "sensitivity", NULL));
    VARIANT("over max tenth", Set(f, NativeJson_Float(32.1), "controls", "mouse", "sensitivity", NULL));
    VARIANT("type", Set(f, NativeJson_Integer(1), "controls", "keyboard", "number_keys", NULL));
    VARIANT("float", Set(f, NativeJson_Float(5.5), "controls", "mouse", "smoothing", NULL));
    VARIANT("pad range",
            Set(f, NativeJson_Integer(2), "controls", "gamepads", "pad:030000005e040000:1", "trigger_threshold", NULL));
    VARIANT("move sensitivity range",
            Set(f, NativeJson_Integer(99), "controls", "gamepads", "pad:030000005e040000:1", "move_sensitivity", NULL));
    VARIANT("pad id", Set(f, NativeJson_Integer(1), "controls", "assign", "pad:", NULL));
    VARIANT("player", Set(f, NativeJson_Integer(5), "controls", "assign", "kbm", NULL));
    VARIANT("binding", Set(f, NativeJson_String("bad text"), "bindings", "pads", "pad:030000005e040000:1", NULL));
    VARIANT("group", Set(f, NativeJson_String("x"), "controls", "mouse", NULL));
    VARIANT("seen", Set(f, NativeJson_Integer(-1), "controls", "gamepads", "pad:030000005e040000:1", "seen", NULL));
    VARIANT("17 pads", for (int i = 0; i < 17; ++i)
                           Set(f, NativeJson_Integer(1), "controls", "assign", Text("pad:aa:%d", i), NULL));
#undef VARIANT
    for (size_t i = 0; i < case_count; ++i) {
        put(current, cases[i].file);
        start(&common, user);
        Test_Check(!Com_ConfigLoad(&common) && !Com_WriteConfig(&common, RAGE_SETTINGS_FILE) &&
                       !strcmp(get(current), cases[i].file),
                   cases[i].name);
        N64cControlSettings defaults;
        N64cControls_Defaults(&defaults);
        N64cControlSettings left = stored();
        Test_Check(same(&defaults, &left), "a refused file leaves the factory controls");
        Com_Shutdown(&common);
    }

    /* A pad this machine never sees again, and fields from a newer game, are kept. */
    NativeJson *future = Keep(NativeJson_Copy(good));
    Set(future, NativeJson_Integer(4), "controls", "assign", "pad:future:3", NULL);
    Set(future, Literal("{\"look_sensitivity\":9,\"seen\":40,\"future_key\":\"keep\"}"), "controls", "gamepads",
        "pad:future:3", NULL);
    Set(future, Literal("{\"a\":1}"), "controls", "future_group", NULL);
    put(current, Dump(future));
    start(&common, user);
    Test_Check(Com_ConfigLoad(&common), "load a file with an unseen pad");
    now = stored();
    Test_Check(now.pad_count == 2 && N64cControls_FindPad(&now, "pad:future:3") != NULL &&
                   N64cControls_FindPad(&now, "pad:future:3")->player == 4 && now.seen_next == 41,
               "the unseen pad is stored");
    Test_Check(Com_Quit(&common), "save with an unseen pad");
    Com_Shutdown(&common);
    saved = Parse(get(current));
    Test_Check(IsInt(At(saved, "controls", "assign", "pad:future:3", NULL), 4) &&
                   IsInt(At(saved, "controls", "gamepads", "pad:future:3", "look_sensitivity", NULL), 9) &&
                   IsText(At(saved, "controls", "gamepads", "pad:future:3", "future_key", NULL), "keep") &&
                   Same(At(saved, "controls", "future_group", NULL), Parse("{\"a\":1}")),
               "the unseen pad and the unknown fields survive a save");

    /* A 17th pad drops the oldest unseen one, in memory and in the file. */
    start(&common, user);
    Test_Check(Com_ConfigLoad(&common), "load before 17 pads");
    now = stored();
    for (int i = 0; i < 16; ++i)
        Test_Check(N64cControls_TouchPad(&now, Text("pad:g%d:1", i)) != NULL, "touch a pad id");
    Test_Check(now.pad_count == N64C_CTL_PADS_MAX, "the store holds at most 16 pads");
    Test_Check(N64cControls_FindPad(&now, "pad:future:3") == NULL &&
                   N64cControls_FindPad(&now, "pad:030000005e040000:1") == NULL &&
                   N64cControls_FindPad(&now, "pad:g0:1") != NULL && N64cControls_FindPad(&now, "pad:g15:1") != NULL,
               "the pads touched first were dropped first");
    N64cControls_TouchPad(&now, "pad:g0:1");
    Test_Check(N64cControls_TouchPad(&now, "pad:g16:1") != NULL && now.pad_count == N64C_CTL_PADS_MAX &&
                   N64cControls_FindPad(&now, "pad:g0:1") != NULL && N64cControls_FindPad(&now, "pad:g1:1") == NULL,
               "the 17th pad drops the oldest unseen, not one touched again");
    Test_Check(N64cControls_TouchPad(&now, "not a pad") == NULL, "a bad id is not stored");
    Test_Check(NativeControls_Set(&now, why, sizeof why) && Com_Quit(&common), "save 16 pads");
    Com_Shutdown(&common);
    saved = Parse(get(current));
    Test_Check(NativeJson_Size(At(saved, "controls", "gamepads", NULL)) == 16 &&
                   !NativeJson_Contains(At(saved, "controls", "gamepads", NULL), "pad:g1:1") &&
                   !NativeJson_Contains(At(saved, "controls", "assign", NULL), "pad:future:3") &&
                   NativeJson_Contains(At(saved, "controls", "gamepads", NULL), "pad:g16:1"),
               "the dropped pads leave the file");
    start(&common, user);
    Test_Check(Com_ConfigLoad(&common) && stored().pad_count == 16, "16 pads load back");
    Com_Shutdown(&common);
}

/* The base version the options screen saves is read back by the next start, before the game opens its packs. */
static void base_version(const char *user)
{
    const char *current = Path(user, "settings.json");
    char id[16];
    remove(current);
    Test_Check(!Com_ConfigBaseVersion(user, id, sizeof id) && !id[0], "no settings file chooses no base version");
    put(current, "{\"schema_version\":2,\"game\":{\"base_version\":\"de\"}}");
    Test_Check(Com_ConfigBaseVersion(user, id, sizeof id) && !strcmp(id, "de"), "the saved base version is read");
    put(current, "{\"schema_version\":2,\"game\":{\"base_version\":\"much-too-long-to-be-a-cart-id\"}}");
    Test_Check(!Com_ConfigBaseVersion(user, id, sizeof id) && !id[0], "a value that does not fit is refused");
    put(current, "{\"schema_version\":2,\"game\":{\"base_version\":7}}");
    Test_Check(!Com_ConfigBaseVersion(user, id, sizeof id) && !id[0], "a value that is not text is refused");
    put(current, "{\"schema_version\":3,\"game\":{\"base_version\":\"de\"}}");
    Test_Check(!Com_ConfigBaseVersion(user, id, sizeof id), "a settings file of a newer schema chooses nothing");

    put(current, "{\"schema_version\":2,\"game\":{\"base_version\":\"eu-x\"},\"future_root\":1}");
    Com_Context common;
    start(&common, user);
    Test_Check(Com_CvarRegister(&common.cvars, "g_baseVersion", "", COM_CVAR_ARCHIVE) != NULL,
               "register the base version before loading");
    Test_Check(Com_ConfigLoad(&common), "load the saved base version");
    expect(&common, "g_baseVersion", "eu-x");
    Test_Check(Com_CvarSet(&common.cvars, "g_baseVersion", "us"), "the options screen changes the base version");
    Test_Check(Com_Quit(&common), "quit saves the base version");
    const NativeJson *saved = Parse(get(current));
    Test_Check(IsText(At(saved, "game", "base_version", NULL), "us") && IsInt(At(saved, "future_root", NULL), 1),
               "the changed base version is saved with the rest of the file");
    Test_Check(Com_ConfigBaseVersion(user, id, sizeof id) && !strcmp(id, "us"),
               "the next start reads the changed base version");
    Com_Shutdown(&common);
}

/* A burst of host settings saves while the writer thread is held in a file sync: every save returns at once, the file on
 * disk stays the last whole one, a reader sees the newest queued save, and the burst is one more write. */
static void burst(const char *root)
{
    const char *user = Path(root, "burst");
    mkdir(user, 0777);
    const char *path = Path(user, "settings.json");
    const char *staging = Path(user, "settings.json.tmp");
    Com_Context common;
    start(&common, user);
    Test_Check(Com_ConfigLoad(&common), "load initial burst settings");
    Test_Check(Com_CvarRegister(&common.cvars, "r_windowWidth", "640", COM_CVAR_ARCHIVE) != NULL,
               "register r_windowWidth for burst test");
    Test_Check(Com_CvarSet(&common.cvars, "r_windowWidth", "640") && Com_ConfigSave(&common) && NativeJson_Flush(),
               "save the first settings file");

    NativeAFileStats before;
    native_afile_stats(&before);
    pthread_mutex_lock(&gate_lock);
    hold_next_sync = true;
    pthread_mutex_unlock(&gate_lock);
    Test_Check(Com_CvarSet(&common.cvars, "r_windowWidth", "642") && Com_ConfigSave(&common),
               "queue the save the writer will hold");
    pthread_mutex_lock(&gate_lock);
    while (!held_in_sync)
        pthread_cond_wait(&gate_changed, &gate_lock);
    pthread_mutex_unlock(&gate_lock);
    for (int width = 643; width <= 662; ++width) {
        char buf[16];
        snprintf(buf, sizeof buf, "%d", width);
        Test_Check(Com_CvarSet(&common.cvars, "r_windowWidth", buf) && Com_ConfigSave(&common),
                   "a save returns while the writer is held");
    }
    const NativeJson *onfile = Parse(raw(path));
    Test_Check(IsInt(At(onfile, "video", "window_width", NULL), 640) && Exists(staging),
               "the file on the disk is the last whole save while the next one is written");
    pthread_mutex_lock(&gate_lock);
    held_in_sync = false;
    pthread_mutex_unlock(&gate_lock);
    pthread_cond_broadcast(&gate_changed);
    Test_Check(NativeJson_Flush(), "the writer finishes the held save and the burst");
    NativeAFileStats after;
    native_afile_stats(&after);
    Test_Check(after.submitted - before.submitted == 21 && after.coalesced - before.coalesced == 19 &&
                   after.committed - before.committed == 2,
               "twenty one saves are two writes");
    Test_Check(IsInt(At(Parse(get(path)), "video", "window_width", NULL), 662) && !Exists(staging),
               "the file holds the last save and no staging file");

    /* the shutdown flushes a save made just before it */
    Test_Check(Com_CvarSet(&common.cvars, "r_windowWidth", "663") && Com_ConfigSave(&common), "queue a last save");
    NativeJson_Shutdown();
    Test_Check(IsInt(At(Parse(raw(path)), "video", "window_width", NULL), 663),
               "the shutdown leaves the last save on the disk");
    Com_Shutdown(&common);
}

/* The limits of a stored control value are one table: the accessor the menu rows and the settings file read says what the
 * store checks itself by, at both edges of every range named in n64c_ranges.h. */
static void ranges(void)
{
    static const struct {
        N64cControlGroup group;
        size_t offset;
        int minimum, maximum;
    } values[] = {
        {N64C_CONTROL_MOUSE, offsetof(N64cMouseSettings, sensitivity), N64C_RANGE_MOUSE_SENSITIVITY_MIN,
         N64C_RANGE_MOUSE_SENSITIVITY_MAX},
        {N64C_CONTROL_MOUSE, offsetof(N64cMouseSettings, vertical_ratio), N64C_RANGE_RATIO_MIN, N64C_RANGE_RATIO_MAX},
        {N64C_CONTROL_MOUSE, offsetof(N64cMouseSettings, accel_strength), 0, N64C_RANGE_PERCENT_MAX},
        {N64C_CONTROL_MOUSE, offsetof(N64cMouseSettings, invert_y), 0, N64C_RANGE_SWITCH_MAX},
        {N64C_CONTROL_KEYBOARD, offsetof(NativeKeyboardSettings, walk_speed), N64C_RANGE_WALK_SPEED_MIN, N64C_RANGE_WALK_SPEED_MAX},
        {N64C_CONTROL_KEYBOARD, offsetof(NativeKeyboardSettings, wheel_key), 0, N64C_WHEEL_KEY_MAX},
        {N64C_CONTROL_KEYBOARD, offsetof(NativeKeyboardSettings, wheel_cursor_speed), N64C_RANGE_SENSITIVITY_MIN, N64C_RANGE_SENSITIVITY_MAX},
        {N64C_CONTROL_GAMEPAD, offsetof(N64cGamepadSettings, look_curve), 0, N64C_LOOK_CURVE_MAX},
        {N64C_CONTROL_GAMEPAD, offsetof(N64cGamepadSettings, move_dead_zone), 0, N64C_RANGE_DEAD_ZONE_MAX},
        {N64C_CONTROL_GAMEPAD, offsetof(N64cGamepadSettings, outer_dead_zone), 0, N64C_RANGE_OUTER_DEAD_ZONE_MAX},
        {N64C_CONTROL_GAMEPAD, offsetof(N64cGamepadSettings, trigger_threshold), N64C_RANGE_TRIGGER_MIN, N64C_RANGE_TRIGGER_MAX},
        {N64C_CONTROL_GAMEPAD, offsetof(N64cGamepadSettings, vibration_strength), 0, N64C_RANGE_PERCENT_MAX},
    };
    for (size_t i = 0; i < sizeof values / sizeof *values; ++i) {
        N64cControlSettings store;
        N64cControls_Defaults(&store);
        char *group = values[i].group == N64C_CONTROL_MOUSE      ? (char *)&store.mouse
                      : values[i].group == N64C_CONTROL_KEYBOARD ? (char *)&store.keyboard
                                                                 : (char *)&store.gamepad_default;
        int *field = (int *)(group + values[i].offset);
        int minimum = -1, maximum = -1;
        Test_Check(N64cControls_Range(values[i].group, values[i].offset, &minimum, &maximum) &&
                       minimum == values[i].minimum && maximum == values[i].maximum,
                   "the controls range accessor names the range of n64c_ranges.h");
        *field = maximum;
        Test_Check(N64cControls_Check(&store, NULL, 0), "the store takes the top of the range it names");
        *field = minimum;
        Test_Check(N64cControls_Check(&store, NULL, 0), "the store takes the bottom of the range it names");
        *field = maximum + 1;
        Test_Check(!N64cControls_Check(&store, NULL, 0), "the store refuses one above the range it names");
        *field = minimum - 1;
        Test_Check(!N64cControls_Check(&store, NULL, 0), "the store refuses one below the range it names");
    }
    int minimum, maximum;
    Test_Check(!N64cControls_Range(N64C_CONTROL_GAMEPAD, 1, &minimum, &maximum), "an offset that is no value has no range");
}

static void recovery(const char *root)
{
    /* 1. Missing user directory: saving before any directory exists creates parents and writes settings.json. */
    {
        const char *user = Path(root, "uncreated/nested/user");
        const char *path = Path(user, "settings.json");
        Com_Context common;
        start(&common, user);
        Test_Check(Com_ConfigLoad(&common), "load with missing user directory succeeds");
        Test_Check(Com_CvarRegister(&common.cvars, "r_windowWidth", "640", COM_CVAR_ARCHIVE) != NULL,
                   "register r_windowWidth for missing directory test");
        Test_Check(Com_CvarSet(&common.cvars, "r_windowWidth", "800") && Com_Quit(&common) && Com_ConfigFlush(),
                   "quit save creates missing parent directories and flushes settings.json");
        Test_Check(Exists(path) && IsInt(At(Parse(raw(path)), "video", "window_width", NULL), 800),
                   "settings.json exists in newly created user directory with saved value");
        Com_Shutdown(&common);
    }

    /* 2. Queued second save behind a failing first save on missing settings.json: second save must not fail ENOENT. */
    {
        const char *user = Path(root, "failed-first");
        mkdir(user, 0777);
        const char *path = Path(user, "settings.json");
        Com_Context common;
        start(&common, user);
        Test_Check(Com_ConfigLoad(&common), "load initial state for failed-first test");
        Test_Check(Com_CvarRegister(&common.cvars, "r_windowWidth", "640", COM_CVAR_ARCHIVE) != NULL,
                   "register r_windowWidth for failed-first test");

        pthread_mutex_lock(&gate_lock);
        hold_next_sync = true;
        refuse_next_syncs = 1;
        pthread_mutex_unlock(&gate_lock);
        Test_Check(Com_CvarSet(&common.cvars, "r_windowWidth", "640") && Com_ConfigSave(&common),
                   "queue first save that will fail in fsync");
        pthread_mutex_lock(&gate_lock);
        while (!held_in_sync)
            pthread_cond_wait(&gate_changed, &gate_lock);
        pthread_mutex_unlock(&gate_lock);

        /* Second save peeks the running first save (previous.present=true) and queues behind it. */
        Test_Check(Com_CvarSet(&common.cvars, "r_windowWidth", "720") && Com_ConfigSave(&common),
                   "queue second save while first save is held");
        pthread_mutex_lock(&gate_lock);
        held_in_sync = false;
        pthread_mutex_unlock(&gate_lock);
        pthread_cond_broadcast(&gate_changed);

        Test_Check(!NativeJson_Flush(), "flush reports the failed first save");
        Test_Check(Exists(path) && IsInt(At(Parse(raw(path)), "video", "window_width", NULL), 720),
                   "second save succeeds after first save fails on missing settings.json");
        Com_Shutdown(&common);
    }

    /* 3. TOCTOU race: caller peeks running first save before it fails, then submits after it has already failed. */
    {
        const char *user = Path(root, "peek-race");
        mkdir(user, 0777);
        const char *path = Path(user, "settings.json");
        Com_Context common;
        start(&common, user);
        Test_Check(Com_ConfigLoad(&common), "load initial state for peek-race test");
        Test_Check(Com_CvarRegister(&common.cvars, "r_windowWidth", "640", COM_CVAR_ARCHIVE) != NULL,
                   "register r_windowWidth for peek-race test");

        pthread_mutex_lock(&gate_lock);
        hold_next_sync = true;
        refuse_next_syncs = 1;
        pthread_mutex_unlock(&gate_lock);
        Test_Check(Com_CvarSet(&common.cvars, "r_windowWidth", "640") && Com_ConfigSave(&common),
                   "queue first save for peek-race test");
        pthread_mutex_lock(&gate_lock);
        while (!held_in_sync)
            pthread_cond_wait(&gate_changed, &gate_lock);
        pthread_mutex_unlock(&gate_lock);

        NativeJson *doc = NULL;
        NativeJsonText previous = {0};
        Test_Check(NativeJson_Read(path, &doc, &previous, NATIVE_JSON_SETTINGS_SCHEMA_VERSION) == NATIVE_JSON_READY &&
                       previous.present,
                   "second caller peeks running first save before it fails");
        Set(doc, NativeJson_Integer(777), "video", "window_width", NULL);

        pthread_mutex_lock(&gate_lock);
        held_in_sync = false;
        pthread_mutex_unlock(&gate_lock);
        pthread_cond_broadcast(&gate_changed);

        Test_Check(!NativeJson_Flush() && !Exists(path), "first save failed leaving no file on disk");
        Test_Check(NativeJson_Write(path, doc, &previous),
                   "submit after peeked first save failed succeeds against real missing base");
        Test_Check(Exists(path) && IsInt(At(Parse(raw(path)), "video", "window_width", NULL), 777),
                   "settings.json holds second caller value after peek-race recovery");
        NativeJson_Free(doc);
        NativeJson_TextFree(&previous);
        Com_Shutdown(&common);
    }

    /* 4. External writer protection: if an external writer creates settings.json after first save fails, second refuses. */
    {
        const char *user = Path(root, "external-after-fail");
        mkdir(user, 0777);
        const char *path = Path(user, "settings.json");
        Com_Context common;
        start(&common, user);
        Test_Check(Com_ConfigLoad(&common), "load initial state for external-after-fail test");
        Test_Check(Com_CvarRegister(&common.cvars, "r_windowWidth", "640", COM_CVAR_ARCHIVE) != NULL,
                   "register r_windowWidth for external-after-fail test");

        pthread_mutex_lock(&gate_lock);
        hold_next_sync = true;
        refuse_next_syncs = 1;
        pthread_mutex_unlock(&gate_lock);
        Test_Check(Com_CvarSet(&common.cvars, "r_windowWidth", "640") && Com_ConfigSave(&common),
                   "queue first save for external-after-fail test");
        pthread_mutex_lock(&gate_lock);
        while (!held_in_sync)
            pthread_cond_wait(&gate_changed, &gate_lock);
        pthread_mutex_unlock(&gate_lock);

        NativeJson *doc = NULL;
        NativeJsonText previous = {0};
        Test_Check(NativeJson_Read(path, &doc, &previous, NATIVE_JSON_SETTINGS_SCHEMA_VERSION) == NATIVE_JSON_READY &&
                       previous.present,
                   "second caller peeks running first save before external write");

        pthread_mutex_lock(&gate_lock);
        held_in_sync = false;
        pthread_mutex_unlock(&gate_lock);
        pthread_cond_broadcast(&gate_changed);

        Test_Check(!NativeJson_Flush() && !Exists(path), "first save failed before external write");
        const char *external = "{\"schema_version\":2,\"future_root\":\"external\"}";
        put(path, external);
        Test_Check(!NativeJson_Write(path, doc, &previous) && !strcmp(raw(path), external),
                   "second save still refuses when an external writer created settings.json");
        NativeJson_Free(doc);
        NativeJson_TextFree(&previous);
        Com_Shutdown(&common);
    }
}

static int RemoveEntry(const char *path, const struct stat *status, int kind, struct FTW *walk)
{
    (void)status;
    (void)kind;
    (void)walk;
    return remove(path);
}

int main(int argc, char **argv)
{
    Test_Check(argc == 2, "provide build sandbox for schema tests");
    const char *root = argv[1];
    (void)nftw(root, RemoveEntry, 16, FTW_DEPTH | FTW_PHYS);
    mkdir(root, 0777);
    settings(root);
    base_version(root);
    save_config_separation(root);
    burst(root);
    recovery(root);
    display_restart(root);
    controls(root);
    ranges();
    failures(root);
    Keep(NULL);
    for (size_t i = 0; i < held_count; ++i)
        free(held[i]);
    free(held);
    puts("Native settings and save separation passed.");
}
