/* SPDX-License-Identifier: GPL-3.0-or-later */
/* config.cfg over the real cvar table of code/sys and the MoTech console and config: what is
 * written, what reads back, what a hand edited file may hold and what each value check refuses. */
#include "suite.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../test_text.h"
#include "motech/audio.h"
#include "motech/config.h"
#include "motech/status.h"
#include "sys/sys_cvars.h"

typedef struct Store {
    MoTechCvarRegistry *cvars;
    MoTechConsole *console;
    MoTechConfig *config;
} Store;

static Store open_store(void) {
    Store store = {.cvars = motech_cvar_registry_create()};
    store.console = motech_console_create(store.cvars);
    Test_Check(store.cvars && store.console, "registry and console");
    store.config = motech_config_create(store.console, store.cvars, nullptr);
    Test_Check(store.config != nullptr, "config");
    Test_Check(Sys_CvarsRegister(store.cvars) == MOTECH_OK, "cvars register");
    return store;
}

static void close_store(Store *store) {
    motech_config_destroy(store->config);
    motech_console_destroy(store->console);
    motech_cvar_registry_destroy(store->cvars);
}

static char *render(const Store *store) {
    char *text = nullptr;
    Test_Check(motech_config_render(store->config, &text) == MOTECH_OK && text,
               "the config renders");
    Suite_Note(text);
    return text;
}

static const char *value_of(const Store *store, const char *name) {
    const char *value = Sys_CvarText(store->cvars, name);
    Test_Check(value != nullptr, name);
    return value;
}

static void set(Store *store, const char *name, const char *value) {
    Test_Check(motech_cvar_set(store->cvars, name, value) == MOTECH_OK, name);
}

/* The values a player can hold that a line based script could mangle. */
static const struct {
    const char *name, *value;
} special[] = {
    {SYS_CVAR_CONTROLLER_PAK, "C:\\paks\\a b\\ends with\\"},
    {"in_pak1", "a;quit // not a comment"},
    {"in_pak2", "tab\there \x01\x1b\x7f"},
    {"in_pak3", "caf\xc3\xa9 \xff\x80"},
    {"in_pak4", "  padded  "},
    {SYS_CVAR_NET_NAME, "A\\B;//'$%s"},
    {SYS_CVAR_ADAPTER, "GPU (rev 2) \\0; //x"},
};

static void check_round_trip(void) {
    Store first = open_store();
    for (size_t i = 0; i < sizeof special / sizeof *special; ++i)
        set(&first, special[i].name, special[i].value);
    static char huge[100001];
    memset(huge, 'h', sizeof huge - 1);
    set(&first, MOTECH_CVAR_S_VOLUME, huge);
    static const char *const binds[][2] = {{"space", "jump"},
                                           {"semicolon", "say a;b // c"},
                                           {"quote", "echo \\"},
                                           {"\\", "echo back"}};
    for (size_t i = 0; i < sizeof binds / sizeof *binds; ++i)
        Test_Check(motech_config_bind(first.config, binds[i][0], binds[i][1]) == MOTECH_OK, "bind");
    Test_Check(motech_config_bind(first.config, "a", "say \"x\"") == MOTECH_ERR_INVALID &&
                   motech_config_bind(first.config, "a", "x\ny") == MOTECH_ERR_INVALID &&
                   motech_config_bind(first.config, "a", "") == MOTECH_ERR_INVALID,
               "a command that cannot be written is not bound");
    char *written = render(&first);

    Store second = open_store();
    Test_Check(motech_config_load_text(second.config, written) == MOTECH_OK,
               "the written text runs");
    for (size_t i = 0; i < sizeof special / sizeof *special; ++i)
        Test_Check(!strcmp(value_of(&second, special[i].name), special[i].value), special[i].name);
    Test_Check(!strcmp(value_of(&second, MOTECH_CVAR_S_VOLUME), huge), "a huge line reads whole");
    for (size_t i = 0; i < sizeof binds / sizeof *binds; ++i) {
        const char *command = motech_config_binding(second.config, binds[i][0]);
        Test_Check(command && !strcmp(command, binds[i][1]), "a bind reads back");
    }
    char *again = render(&second);
    Test_Check(!strcmp(written, again), "load then save writes the same bytes");
    free(again);
    free(written);
    close_store(&second);
    close_store(&first);
}

/* A value holding a quote or a line break has no spelling in the script, so its line is left out
 * whole. */
static void check_unwritable_values(void) {
    static const char *const values[] = {"a\"b", "a\nseta r_vsync 0", "a\rb", "\""};
    for (size_t i = 0; i < sizeof values / sizeof *values; ++i) {
        Store store = open_store();
        set(&store, SYS_CVAR_CONTROLLER_PAK, values[i]);
        char *text = render(&store);
        Test_Check(!strstr(text, SYS_CVAR_CONTROLLER_PAK) && strstr(text, "seta r_vsync \"1\"\n") &&
                       !strstr(text, "seta r_vsync \"0\""),
                   "the value cannot inject a line");
        free(text);
        close_store(&store);
    }
}

static void check_hand_edits(void) {
    Store store = open_store();
    static const char script[] = "// seta r_vsync 0\r\n"
                                 "seta r_vrr 1 // trailing\r\n"
                                 "seta r_fov 90;seta r_fov1 80\n"
                                 "seta g_language fr//cut\n"
                                 "seta r_fog\n"
                                 "seta r_fog 1 2\n"
                                 "seta\n"
                                 "\n;;;\n"
                                 "seta bad-name 1\n"
                                 "seta r_fullscreen 9\n"
                                 "seta R_BRIGHTNESS 10\n"
                                 "seta r_brightness 20\n"
                                 "seta future_setting \"kept value\"\n"
                                 "seta net_name \"unterminated\n";
    Test_Check(motech_config_load_text(store.config, script) == MOTECH_OK,
               "seta lines report on the console");
    for (size_t i = 0; i < motech_console_log_count(store.console); ++i)
        Suite_Note(motech_console_log_line(store.console, i));
    Test_Check(!strcmp(value_of(&store, "r_vsync"), "1"), "a commented line does nothing");
    Test_Check(!strcmp(value_of(&store, "r_vrr"), "1") &&
                   !strcmp(value_of(&store, "r_fov"), "90") &&
                   !strcmp(value_of(&store, "r_fov1"), "80") &&
                   !strcmp(value_of(&store, "g_language"), "fr"),
               "comments, semicolons and CRLF");
    Test_Check(!strcmp(value_of(&store, "r_fog"), "0"), "a wrong word count changes nothing");
    Test_Check(!strcmp(value_of(&store, "r_fullscreen"), "1"), "a refused value keeps the old one");
    Test_Check(!strcmp(value_of(&store, "r_brightness"), "20"),
               "the last duplicate wins, names ignore case");
    Test_Check(!motech_cvar_find(store.cvars, "bad-name"), "a bad name makes no cvar");
    /* The open quote runs to the end of the file, the newline included, which the name check
     * refuses. */
    Test_Check(!strcmp(value_of(&store, SYS_CVAR_NET_NAME), "Player"), "an unterminated quote");
    char *text = render(&store);
    Test_Check(strstr(text, "seta future_setting \"kept value\"\n"),
               "an unknown setting survives a save");
    free(text);

    Test_Check(motech_config_load_text(store.config, "nonsense 1\nseta r_vrr 0\n") ==
                       MOTECH_ERR_NOT_FOUND &&
                   !strcmp(value_of(&store, "r_vrr"), "0"),
               "an unknown command is reported and the next line runs");

    static char words[1024];
    size_t used = 0;
    for (int i = 0; i < 100; ++i)
        used += (size_t)snprintf(words + used, sizeof words - used, "w%d ", i);
    static char line[1100];
    Test_Text(line, sizeof line, "seta r_vrr 1 %s\nseta r_vrr 1\n", words);
    Test_Check(motech_config_load_text(store.config, line) == MOTECH_ERR_INVALID &&
                   !strcmp(value_of(&store, "r_vrr"), "1"),
               "a line with too many words is refused and the next line runs");
    close_store(&store);
}

static void expect(Store *store, const char *name, const char *value, bool accepted) {
    const int status = motech_cvar_set(store->cvars, name, value);
    Test_Check((status == MOTECH_OK) == accepted, name);
    Suite_Number(status);
    Suite_Note(value_of(store, name));
}

static void expect_length(Store *store, const char *name, size_t length, bool accepted) {
    static char value[256];
    Test_Check(length < sizeof value, "the value fits");
    memset(value, 'a', length);
    value[length] = '\0';
    expect(store, name, value, accepted);
}

static void check_value_bounds(void) {
    Store store = open_store();
    expect_length(&store, SYS_CVAR_NET_NAME, SYS_NET_NAME_MAX, true);
    expect_length(&store, SYS_CVAR_NET_NAME, SYS_NET_NAME_MAX + 1, false);
    expect(&store, SYS_CVAR_NET_NAME, "", false);
    expect(&store, SYS_CVAR_NET_NAME, "a\"b", false);
    expect(&store, SYS_CVAR_NET_NAME, "a\nb", false);
    expect(&store, SYS_CVAR_NET_NAME, "a\x7f", false);
    expect_length(&store, SYS_CVAR_ADAPTER, 127, true);
    expect_length(&store, SYS_CVAR_ADAPTER, 128, false);
    expect(&store, SYS_CVAR_ADAPTER, "", false);
    expect(&store, SYS_CVAR_ADAPTER, "a\tb", false);
    expect_length(&store, SYS_CVAR_FS_GAME, 63, true);
    expect_length(&store, SYS_CVAR_FS_GAME, 64, false);
    static const char *const escapes[] = {".",    "..",  ".hidden", "a/b",
                                          "a\\b", "a b", "a\"b",    "caf\xc3\xa9"};
    for (size_t i = 0; i < sizeof escapes / sizeof *escapes; ++i)
        expect(&store, SYS_CVAR_FS_GAME, escapes[i], false);
    expect(&store, SYS_CVAR_FS_GAME, "", true);

    expect_length(&store, "g_baseVersion", 15, true);
    expect_length(&store, "g_baseVersion", 16, false);
    expect(&store, "g_baseVersion", "us-rev1", true);
    expect(&store, "g_baseVersion", "US", false);
    expect(&store, "g_baseVersion", "1.1", false);
    expect(&store, "g_baseVersion", "", true);

    static const char *const tags[] = {"en", "pt-BR", "abcdefgh-abcdef"};
    static const char *const not_tags[] = {
        "", "AUTO", "1en", "-en", "en-", "e--n", "en_US", "abcdefghi", "abcdefgh-abcdefg"};
    for (size_t i = 0; i < sizeof tags / sizeof *tags; ++i)
        expect(&store, "g_language", tags[i], true);
    for (size_t i = 0; i < sizeof not_tags / sizeof *not_tags; ++i)
        expect(&store, "g_language", not_tags[i], false);

    static const char *const not_numbers[] = {"",   "01",  "+1", " 1",
                                              "1 ", "1.0", "-",  "12345678901"};
    for (size_t i = 0; i < sizeof not_numbers / sizeof *not_numbers; ++i)
        expect(&store, SYS_CVAR_WINDOW_WIDTH, not_numbers[i], false);
    expect(&store, SYS_CVAR_BADGE_SEED, "2147483647", true);
    expect(&store, SYS_CVAR_BADGE_SEED, "2147483648", false);
    expect(&store, SYS_CVAR_BADGE_SEED, "9999999999", false);
    expect(&store, SYS_CVAR_WORKER_THREADS, "-1", true);
    expect(&store, SYS_CVAR_WORKER_THREADS, "-2", false);
    close_store(&store);

    static const struct {
        const char *text;
        bool ok;
        unsigned hz;
    } caps[] = {
        {"auto", true, 0}, {"max", true, 0},         {"0", true, 0},
        {"2", true, 2},    {"100000", true, 100000}, {"0060", true, 60},
        {"1", false, 0},   {"00", false, 0},         {"100001", false, 0},
        {"-60", false, 0}, {"60 ", false, 0},        {"AUTO", false, 0},
        {"", false, 0},    {nullptr, false, 0},      {"99999999999999999999999999", false, 0}};
    for (size_t i = 0; i < sizeof caps / sizeof *caps; ++i) {
        unsigned hz;
        Suite_Poison(&hz, sizeof hz);
        Test_Check(Sys_FpsCapParse(caps[i].text, &hz) == caps[i].ok && hz == caps[i].hz,
                   "frame cap text");
    }
}

void Suite_Config(void) {
    check_round_trip();
    check_unwritable_values();
    check_hand_edits();
    check_value_bounds();
}
