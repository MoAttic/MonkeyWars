/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A real schema version 2 store kept from before the controls version existed (settings.json, bindings and tuning) must
 * play the controls it played before the store had a version, and so after a save and reload.
 *   test_controls_store_v2 <settings.json> [golden]       load, dump every resolved table, compare with golden when
 *                                                          given, then save, reload and require the same dump
 *   test_controls_store_v2 <settings.json> --write <file>  write the dump (run with the build whose behaviour is kept)
 * The dump is, for every player and layout, the keyboard and mouse slots the player plays and the gamepad slots composed
 * for a pad, with the dead zone and the button threshold in force. */
#include "client/in_bindings.h"
#include "sys/sys_public.h"
#include "../test_check.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char saved[COM_COMMAND_QUEUE];
static bool exists;
void Sys_Log(const char *text) { (void)text; }
void Sys_Free(void *memory) { free(memory); }
void *Sys_LoadFile(const char *path, size_t maximum, size_t *size) {
    *size = 0;
    if (!(exists && !strcmp(path, "user/" COM_CONFIG)))
        return NULL;
    *size = strlen(saved);
    Test_Check(*size <= maximum, "bounded archive read");
    char *copy = malloc(*size + 1);
    Test_Check(copy != NULL, "archive allocation");
    memcpy(copy, saved, *size + 1);
    return copy;
}
bool Sys_ReadFile(const char *path, void *buffer, size_t capacity, size_t *size) {
    (void)path; (void)buffer; (void)capacity;
    *size = 0;
    return false;
}
bool Sys_WriteFile(const char *path, const void *buffer, size_t size) {
    Test_Check(!strcmp(path, "user/" COM_CONFIG), "only the common config store is written");
    if (size >= sizeof saved)
        return false;
    memcpy(saved, buffer, size);
    saved[size] = '\0';
    exists = true;
    return true;
}
int native_input_pad_label_swap(const char *pad_id) { (void)pad_id; return 0; }

static char *slurp(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *text = malloc((size_t)n + 1);
    if (text && fread(text, 1, (size_t)n, f) != (size_t)n) { free(text); text = NULL; }
    if (text) text[n] = '\0';
    fclose(f);
    return text;
}
/* The string or number value of "key" in the JSON text, the first one: the files this reads hold flat members. */
static bool member(const char *json, const char *key, char *out, size_t capacity) {
    char pattern[96];
    snprintf(pattern, sizeof pattern, "\"%s\"", key);
    const char *at = strstr(json, pattern);
    if (!at) return false;
    at = strchr(at + strlen(pattern), ':');
    if (!at) return false;
    while (*++at == ' ' || *at == '\n') {}
    const char *end;
    if (*at == '"')
        end = strchr(++at, '"');
    else
        end = at + strcspn(at, ",}\n ");
    if (!end || (size_t)(end - at) >= capacity) return false;
    memcpy(out, at, (size_t)(end - at));
    out[end - at] = '\0';
    return true;
}
static void config_from_json(const char *json, char *config, size_t capacity) {
    static const char *const devices[] = {"gamepad", "keyboard", "mouse"};
    size_t used = 0;
    char value[COM_VALUE];
    config[0] = '\0';
    for (int player = 1; player <= NATIVE_PLAYERS; ++player)
        for (int d = 0; d < 3; ++d) {
            char key[32];
            snprintf(key, sizeof key, "%d_%s", player, devices[d]);
            if (member(json, key, value, sizeof value))
                used += (size_t)snprintf(config + used, capacity - used, "seta in_bind%d_%s \"%s\"\n", player, devices[d], value);
        }
    static const struct { const char *json, *cvar; } tuning[] = {
        {"deadzone", "in_deadzone"}, {"mouse_sensitivity", "in_mouseSensitivity"}, {"look_sensitivity", "in_lookSensitivity"},
    };
    for (size_t i = 0; i < sizeof tuning / sizeof *tuning; ++i)
        if (member(json, tuning[i].json, value, sizeof value))
            used += (size_t)snprintf(config + used, capacity - used, "seta %s \"%s\"\n", tuning[i].cvar, value);
}
static int dump_bind(char *out, size_t capacity, size_t *used, NativeBind b) {
    int n = snprintf(out + *used, capacity - *used, " %d:%d:%d", b.kind, b.dir, b.code);
    if (n < 0 || (size_t)n >= capacity - *used) return 0;
    *used += (size_t)n;
    return 1;
}
static void dump(const NativeBinds *binds, char *out, size_t capacity) {
    size_t used = 0;
    int n = snprintf(out, capacity, "deadzone %d threshold %d\n", binds->deadzone, binds->button_threshold);
    used = (size_t)n;
    for (int player = 0; player < NATIVE_PLAYERS; ++player)
        for (int layout = 0; layout < 3; ++layout) {
            NativePlayerBinds table, pad;
            native_binds_player_effective(binds, player, layout, &table);
            memset(&pad, 0, sizeof pad);
            native_binds_compose_pad(binds, "pad:store:1", player, layout, &pad);
            n = snprintf(out + used, capacity - used, "player %d layout %d\n", player + 1, layout);
            used += (size_t)n;
            for (int action = 0; action < NATIVE_ALL_ACT_COUNT; ++action) {
                n = snprintf(out + used, capacity - used, "%s", native_action_name(action));
                used += (size_t)n;
                for (int slot = 0; slot < NATIVE_SLOT_COUNT; ++slot) {
                    const NativeBind b = native_bind_slot_device(slot) == NATIVE_DEV_GAMEPAD ? pad.slot[action][slot]
                                                                                      : table.slot[action][slot];
                    Test_Check(dump_bind(out, capacity, &used, b), "dump fits");
                }
                out[used++] = '\n';
                out[used] = '\0';
            }
        }
}
static void load(const char *config, NativeBinds *live) {
    Com_Context common;
    In_Bindings host;
    native_binds_defaults(live);
    strcpy(saved, config);
    exists = true;
    Test_Check(Com_Init(&common, "user", "user") && In_BindingsInit(&host, &common, live), "init");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    Test_Check(In_BindingsApply(&host), "the store applies");
    Com_Shutdown(&common);
}
int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: test_controls_store_v2 settings.json [golden | --write file]\n"); return 2; }
    char *json = slurp(argv[1]);
    Test_Check(json != NULL, "read the settings file");
    static char config[COM_COMMAND_QUEUE], first[1 << 17], second[1 << 17];
    config_from_json(json, config, sizeof config);
    Test_Check(config[0], "the file holds controls");
    NativeBinds live;
    load(config, &live);
    dump(&live, first, sizeof first);
    if (argc >= 4 && !strcmp(argv[2], "--write")) {
        FILE *f = fopen(argv[3], "wb");
        Test_Check(f != NULL, "open the dump");
        fputs(first, f);
        fclose(f);
        printf("controls store v2: dump written (%zu bytes)\n", strlen(first));
        return 0;
    }
    if (argc >= 3) {
        char *golden = slurp(argv[2]);
        Test_Check(golden != NULL, "read the golden dump");
        Test_Check(!strcmp(golden, first), "every resolved table equals the one of the build before the versioned store");
        free(golden);
    }
    /* Save what the host holds and load it again: the same controls. */
    Com_Context common;
    In_Bindings host;
    char error[96];
    native_binds_defaults(&live);
    strcpy(saved, config);
    exists = true;
    Test_Check(Com_Init(&common, "user", "user") && In_BindingsInit(&host, &common, &live), "init to save");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    Test_Check(In_BindingsApply(&host), "apply to save");
    Test_Check(In_BindingsRequest(&host, &live, error, sizeof error), "save");
    Com_Shutdown(&common);
    NativeBinds again;
    native_binds_defaults(&again);
    Test_Check(Com_Init(&common, "user", "user") && In_BindingsInit(&host, &common, &again), "init to reload");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    Test_Check(In_BindingsApply(&host), "apply the saved store");
    dump(&again, second, sizeof second);
    Test_Check(!strcmp(first, second), "the saved and reloaded store plays the same controls");
    Com_Shutdown(&common);
    printf("controls store v2: tables identical before and after the migration, and after save and reload\n");
    free(json);
    return 0;
}
