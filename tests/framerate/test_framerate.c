/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys/n64/framerate_settings.h"
#include "../test_check.h"
#include <stdlib.h>
#include <string.h>

/* Real common/cvar/parser/command/archive code; only file and native seams mocked. */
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

typedef struct {
    int native;
    unsigned calls, fail_at, invalid_at;
    int forced_effective;
    unsigned presentation_event, applied_event;
    uint64_t guest_ticks;
} Native;

static bool apply(void *context, int requested, int *effective, char *error, size_t capacity) {
    Native *native = context;
    ++native->calls;
    native->applied_event = native->presentation_event;
    if (native->calls == native->fail_at) {
        snprintf(error, capacity, "native refused configured frame event");
        return false;
    }
    native->native = native->forced_effective >= 0 ? native->forced_effective : requested;
    *effective = native->calls == native->invalid_at ? 2 : native->native;
    return true;
}
static bool save(void *context, Com_Context *common, char *error, size_t capacity) {
    (void)context;
    if (Com_WriteConfig(common, COM_CONFIG))
        return true;
    snprintf(error, capacity, "atomic archive refused");
    return false;
}
static void command(Com_Context *common, const char *text) {
    Test_Check(Com_CommandAppend(&common->commands, text), "append public command");
    Com_CommandExecute(&common->commands, COM_COMMAND_QUEUE);
    Test_Check(!common->commands.length, "all selected commands executed");
}
static void init(Com_Context *common, CL_FramerateSettings *settings, Native *native,
                 const char *config) {
    snprintf(disk, sizeof(disk), "%s", config);
    writes = 0;
    fail_write = false;
    *native = (Native){.forced_effective = -1, .presentation_event = 41, .guest_ticks = 9001};
    Test_Check(Com_Init(common, "user", "user"), "common init");
    Com_CommandExecute(&common->commands, COM_COMMAND_QUEUE);
    Test_Check(CL_FramerateInit(settings, common, native->native, NULL, apply, save, native), "feature init");
}
static const char *value(const Com_Context *common) {
    return Com_CvarFind(&common->cvars, CL_FPS_UNLOCK)->value;
}

static bool existing_validator(void *context, const char *text) {
    (void)context;
    return !strcmp(text, "1");
}
static void unused_command(void *context, const Com_Command *command) {
    (void)context;
    (void)command;
}
static void refused_init(Com_Context *common) {
    Com_Context before = *common;
    CL_FramerateSettings settings;
    memset(&settings, 0xa5, sizeof(settings));
    CL_FramerateSettings unchanged = settings;
    Test_Check(!CL_FramerateInit(&settings, common, 0, NULL, NULL, NULL, NULL),
               "conflicting initialization refuses");
    Test_Check(!memcmp(common, &before, sizeof(before)) &&
                   !memcmp(&settings, &unchanged, sizeof(settings)),
               "refused initialization leaves all state unchanged");
}
static void registration_policy(void) {
    Com_Context common = {0};
    Com_Cvar *var = Com_CvarRegister(&common.cvars, CL_FPS_UNLOCK, "2", COM_CVAR_NONE);
    Test_Check(var != NULL, "invalid preexisting config fixture");
    refused_init(&common);
    Test_Check(Com_CvarSet(&common.cvars, CL_FPS_UNLOCK, "1"), "repair fixture");
    var->flags = COM_CVAR_READONLY;
    refused_init(&common);
    var->flags = COM_CVAR_NONE;
    Test_Check(Com_CvarSetValidator(&common.cvars, CL_FPS_UNLOCK, existing_validator, NULL),
               "another owner installs validator");
    refused_init(&common);
    common = (Com_Context){0};
    Test_Check(Com_CommandRegister(&common.commands, "fps_apply", unused_command, NULL),
               "another owner installs command");
    refused_init(&common);
    Com_CommandBufferFree(&common.commands);
    common = (Com_Context){0};
    /* The command registry has no count limit: a crowded one still takes the feature's two commands. */
    for (int i = 0; i < 100; ++i) {
        char name[16];
        snprintf(name, sizeof name, "crowd%d", i);
        Test_Check(Com_CommandRegister(&common.commands, name, unused_command, NULL), "crowd the registry");
    }
    CL_FramerateSettings crowded;
    Test_Check(CL_FramerateInit(&crowded, &common, 0, NULL, NULL, NULL, NULL) &&
                   common.commands.count == 102 && Com_CommandFind(&common.commands, "fps_apply") &&
                   Com_CommandFind(&common.commands, "fps_settings"),
               "a crowded registry still takes the feature");
    Com_CommandBufferFree(&common.commands);
    common = (Com_Context){0};
    common.cvars.count = COM_CVARS;
    refused_init(&common);
    common = (Com_Context){0};
    CL_FramerateSettings settings;
    Test_Check(!CL_FramerateInit(NULL, &common, 0, NULL, NULL, NULL, NULL) &&
                   !CL_FramerateInit(&settings, NULL, 0, NULL, NULL, NULL, NULL) &&
                   !CL_FramerateInit(&settings, &common, -1, NULL, NULL, NULL, NULL) &&
                   !CL_FramerateInit(&settings, &common, 2, NULL, NULL, NULL, NULL),
               "invalid init arguments refuse");
}

static void startup_precedence(void) {
    /* Real conflicting startup data from the archived/native policy boundary. */
    for (int archived = -1; archived <= 1; ++archived) {
        for (int override = -1; override <= 1; ++override) {
            for (int observed = 0; observed <= 1; ++observed) {
                Com_Context common = {0};
                CL_FramerateSettings settings;
                if (archived >= 0)
                    Test_Check(Com_CvarRegister(&common.cvars, CL_FPS_UNLOCK,
                                               archived ? "1" : "0", COM_CVAR_ARCHIVE) != NULL,
                               "startup archive registration");
                Test_Check(CL_FramerateInit(&settings, &common, observed,
                                           override < 0 ? NULL : &override, NULL, NULL, NULL),
                           "startup source selection");
                int expected = override >= 0 ? override : archived >= 0 ? archived : observed;
                int selected = -1;
                Test_Check(CL_FramerateRead(&common.cvars, &selected) && selected == expected &&
                               settings.effective == observed && settings.effective_known,
                           "explicit native zero/one wins; absent override retains archive or observed default");
                Com_CommandBufferFree(&common.commands);
            }
        }
    }
    Com_Context common = {0};
    CL_FramerateSettings settings;
    int invalid = 2;
    Test_Check(!CL_FramerateInit(&settings, &common, 0, &invalid, NULL, NULL, NULL) &&
                   !common.cvars.count && !common.commands.count,
               "invalid resolved native option refuses before registration");
}

static void menu_transaction(void) {
    Com_Context common;
    CL_FramerateSettings settings;
    Native native;
    init(&common, &settings, &native, "seta r_fpsUnlock 0\n");
    int candidate = 1;
    Test_Check(CL_FramerateApply(&settings, &candidate) == CL_FPS_OK && native.calls == 1 &&
                   writes == 1 && native.native == 1 && !strcmp(value(&common), "1") &&
                   strstr(disk, "seta r_fpsUnlock \"1\""),
               "menu applies and atomically saves once through the public transaction");
    char saved[sizeof(disk)];
    memcpy(saved, disk, sizeof saved);
    candidate = 2;
    Test_Check(CL_FramerateApply(&settings, &candidate) == CL_FPS_INVALID &&
                   native.calls == 1 && writes == 1 && !memcmp(saved, disk, sizeof saved),
               "invalid menu candidate changes neither native nor disk");
    candidate = 0;
    fail_write = true;
    Test_Check(CL_FramerateApply(&settings, &candidate) == CL_FPS_SAVE_FAILED &&
                   native.calls == 3 && writes == 2 && native.native == 1 &&
                   !strcmp(value(&common), "1") && !memcmp(saved, disk, sizeof saved),
               "failed menu save restores accepted non-default native/cvar and preserves disk");
    native.fail_at = native.calls + 1;
    fail_write = false;
    Test_Check(CL_FramerateApply(&settings, &candidate) == CL_FPS_APPLY_FAILED &&
                   writes == 2 && native.native == 1 && !memcmp(saved, disk, sizeof saved),
               "menu apply refusal never saves");
    Test_Check(CL_FramerateApply(&settings, &candidate) == CL_FPS_OK && native.native == 0 &&
                   writes == 3 && !strcmp(value(&common), "0"), "menu explicit zero commits");
    Com_Shutdown(&common);
}

static void display_archive(void) {
    Com_Context common;
    CL_FramerateSettings settings;
    Native native;
    init(&common, &settings, &native, "seta r_fpsUnlock 1\n");
    Test_Check(CL_FramerateInitDisplay(&common.cvars), "cap and vsync archive registration");
    N64cPresentationSettings presentation;
    const int initial_vsync = 1;
    Test_Check(CL_FramerateReadDisplay(&common.cvars, &presentation) && presentation.unlock == 1 &&
                   presentation.cap_policy == N64C_CAP_AUTO && presentation.vsync == initial_vsync,
               "old config keeps automatic cap and vsync off");
    const char *limits[] = {"60", "120", "max"};
    const u32 rates[] = {60, 120, 0};
    for (size_t i = 0; i < sizeof limits / sizeof limits[0]; ++i) {
        Test_Check(Com_CvarSet(&common.cvars, CL_FPS_CAP, limits[i]) &&
                       Com_CvarSet(&common.cvars, CL_VSYNC, "1") &&
                       CL_FramerateReadDisplay(&common.cvars, &presentation) &&
                       presentation.cap_policy == (rates[i] ? N64C_CAP_FIXED : N64C_CAP_MAX) &&
                       presentation.cap_hz == rates[i] && presentation.vsync == 1,
                   "60, 120 and unlimited parse with vsync");
        char formatted[16];
        CL_FramerateFormatCap(&presentation, formatted, sizeof formatted);
        Test_Check(!strcmp(formatted, limits[i]), "effective cap writes the same policy");
    }
    Test_Check(presentation.vrr == 0 && Com_CvarSet(&common.cvars, CL_VRR, "1") &&
                   CL_FramerateReadDisplay(&common.cvars, &presentation) && presentation.vrr == 1 &&
                   !Com_CvarSet(&common.cvars, CL_VRR, "2") && !Com_CvarSet(&common.cvars, CL_VRR, "adaptive") &&
                   CL_FramerateReadDisplay(&common.cvars, &presentation) && presentation.vrr == 1 &&
                   Com_CvarSet(&common.cvars, CL_VRR, "0") &&
                   CL_FramerateReadDisplay(&common.cvars, &presentation) && presentation.vrr == 0,
               "vrr archives 0 or 1, defaults to 0 and refuses anything else");
    Test_Check(!Com_CvarSet(&common.cvars, CL_FPS_CAP, "100001") &&
                   !Com_CvarSet(&common.cvars, CL_FPS_CAP, "60hz") &&
                   !Com_CvarSet(&common.cvars, CL_VSYNC, "2") &&
                   CL_FramerateReadDisplay(&common.cvars, &presentation) &&
                   presentation.cap_policy == N64C_CAP_MAX && presentation.vsync == 1,
               "invalid cap and vsync leave the accepted values");
    Com_Shutdown(&common);
}

int main(void) {
    registration_policy();
    startup_precedence();
    menu_transaction();
    display_archive();
    Com_Context common;
    CL_FramerateSettings settings;
    Native native;
    init(&common, &settings, &native, "");
    Test_Check(!strcmp(value(&common), "0") && settings.effective == 0, "native default preserved");
    Test_Check(Com_CvarFind(&common.cvars, CL_FPS_UNLOCK)->flags & COM_CVAR_ARCHIVE, "archived registration");
    size_t count = common.cvars.count;
    Test_Check(!CL_FramerateInit(&settings, &common, 1, NULL, apply, save, &native) &&
                   common.cvars.count == count && settings.effective == 0, "duplicate ownership refused unchanged");
    command(&common, "seta r_fpsUnlock 1;fps_settings");
    Test_Check(strstr(common.console[(common.console_line - 1) % COM_CONSOLE_LINES],
                      "requested unlock=1 effective unlock=0"), "requested distinct from actual effective");
    command(&common, "fps_apply");
    Test_Check(settings.result == CL_FPS_OK && native.native == 1 && settings.effective == 1 &&
                   native.applied_event == 41 && native.guest_ticks == 9001 && writes == 1 &&
                   strstr(disk, "seta r_fpsUnlock \"1\""), "configured frame apply and archive");
    command(&common, "writeconfig monkeywars.cfg");
    Test_Check(writes == 2, "real writeconfig command uses owned store");
    char saved[sizeof(disk)];
    memcpy(saved, disk, sizeof(saved));
    Com_Shutdown(&common);
    init(&common, &settings, &native, saved);
    Test_Check(!strcmp(value(&common), "1") && common.cvars.count == 6, "exec relaunch preserves sole unlock cvar");
    command(&common, "fps_apply");
    Test_Check(settings.result == CL_FPS_OK && settings.effective == 1, "loaded request applied explicitly");

    const char *bad[] = {"", "-1", "2", "01", "+1", "1.0", "true", "1x", " 1", "1 ", "1\n"};
    unsigned prior_calls = native.calls;
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i) {
        Test_Check(!Com_CvarSet(&common.cvars, CL_FPS_UNLOCK, bad[i]),
                   "malformed and out of range refuse at common write boundary");
        int observed = -1;
        Test_Check(CL_FramerateRead(&common.cvars, &observed) && observed == 1 &&
                       native.calls == prior_calls && !strcmp(value(&common), "1"),
                   "refusal preserves staged request without native side effects");
    }
    Test_Check(!Com_CvarSet(&common.cvars, CL_FPS_UNLOCK, NULL), "null input refused");
    unsigned prior_writes = writes;
    command(&common, "set r_fpsUnlock 2");
    Test_Check(strstr(common.console[(common.console_line - 1) % COM_CONSOLE_LINES], "expected a writable variable and value"),
               "public set reports invalid value");
    command(&common, "seta r_fpsUnlock 01");
    snprintf(disk, sizeof(disk), "seta r_fpsUnlock 2\n");
    command(&common, "exec monkeywars.cfg");
    Test_Check(!strcmp(value(&common), "1") && native.calls == prior_calls && writes == prior_writes,
               "set/seta/exec invalid values cannot stage or persist");
    command(&common, "writeconfig monkeywars.cfg");
    Test_Check(strstr(disk, "seta r_fpsUnlock \"1\"") && !strstr(disk, "r_fpsUnlock \"2\""),
               "writeconfig serializes only the accepted value after rejected exec");
    command(&common, "set r_fpsUnlock 0;seta r_fpsUnlock 1");
    Test_Check(!strcmp(value(&common), "1") && native.calls == prior_calls && writes == prior_writes + 1,
               "valid public writes stage without applying or saving");
    command(&common, "fps_apply cap 60");
    Test_Check(settings.result == CL_FPS_UNSUPPORTED, "absent cap API refuses");
    command(&common, "fps_apply vsync 1");
    Test_Check(settings.result == CL_FPS_UNSUPPORTED, "absent vsync API refuses");
    command(&common, "fps_apply cap");
    Test_Check(settings.result == CL_FPS_UNSUPPORTED, "cap without a guessed default refuses Unsupported");
    command(&common, "fps_apply vsync 1 extra");
    Test_Check(settings.result == CL_FPS_UNSUPPORTED, "vsync never pretends to serve an absent API");
    command(&common, "fps_apply unexpected");
    Test_Check(settings.result == CL_FPS_INVALID, "malformed command refuses");
    command(&common, "fps_settings unexpected");
    Test_Check(settings.result == CL_FPS_INVALID, "malformed read refuses");
    Test_Check(native.calls == prior_calls, "unsupported and malformed commands never apply");

    init(&common, &settings, &native, "");
    settings.apply = NULL;
    command(&common, "seta r_fpsUnlock 1;fps_apply");
    Test_Check(settings.result == CL_FPS_UNSUPPORTED && !writes && !native.calls &&
                   !strcmp(value(&common), "0"), "missing native hook refuses without persistence");
    settings.apply = apply;
    settings.save = NULL;
    command(&common, "seta r_fpsUnlock 1;fps_apply");
    Test_Check(settings.result == CL_FPS_UNSUPPORTED && !native.calls, "missing atomic save hook refuses first");

    init(&common, &settings, &native, "");
    native.fail_at = 1;
    command(&common, "seta r_fpsUnlock 1;fps_apply");
    Test_Check(settings.result == CL_FPS_APPLY_FAILED && !writes && native.native == 0 &&
                   !strcmp(value(&common), "0"), "native failure preserves native and archived request");
    init(&common, &settings, &native, "");
    native.forced_effective = 0;
    command(&common, "seta r_fpsUnlock 1;fps_apply");
    Test_Check(settings.result == CL_FPS_OK && !strcmp(value(&common), "0") &&
                   strstr(disk, "seta r_fpsUnlock \"0\""), "effective result is archived instead of requested");
    init(&common, &settings, &native, "");
    native.invalid_at = 1;
    command(&common, "seta r_fpsUnlock 1;fps_apply");
    Test_Check(settings.result == CL_FPS_APPLY_FAILED && native.calls == 2 && native.native == 0 &&
                   !writes && settings.effective_known, "invalid effective readback restores native");
    init(&common, &settings, &native, "");
    fail_write = true;
    command(&common, "seta r_fpsUnlock 1;fps_apply");
    Test_Check(settings.result == CL_FPS_SAVE_FAILED && native.calls == 2 && native.native == 0 &&
                   !strcmp(value(&common), "0") && !disk[0], "save failure preserves prior archive and native");
    native.fail_at = native.calls + 2;
    command(&common, "seta r_fpsUnlock 1;fps_apply");
    Test_Check(settings.result == CL_FPS_ROLLBACK_FAILED && !settings.effective_known &&
                   !strcmp(value(&common), "0") && !disk[0], "rollback failure explicitly unrecoverable");
    prior_calls = native.calls;
    command(&common, "fps_apply;fps_settings");
    Test_Check(settings.result == CL_FPS_ROLLBACK_FAILED && native.calls == prior_calls &&
                   strstr(common.console[(common.console_line - 1) % COM_CONSOLE_LINES], "effective unlock=unknown"),
               "unknown effective state blocks further commits and remains observable");

    init(&common, &settings, &native, "");
    Test_Check(Com_CvarSet(&common.cvars, CL_FPS_UNLOCK, "1"), "existing native unlock value");
    /* A preexisting writable entry need not already carry ARCHIVE. */
    Com_Cvars vars = {0};
    Test_Check(Com_CvarRegister(&vars, CL_FPS_UNLOCK, "1", COM_CVAR_NONE) != NULL, "preexisting registration");
    Com_Context other = {.cvars = vars};
    CL_FramerateSettings transferred;
    Test_Check(CL_FramerateInit(&transferred, &other, 1, NULL, apply, save, &native) && other.cvars.count == 1 &&
                   !strcmp(value(&other), "1") && (other.cvars.entries[0].flags & COM_CVAR_ARCHIVE),
               "transfer retains existing unlock without duplicate registration");
    puts("framerate: public command/cvar units passed; native/platform acceptance not claimed");
    return 0;
}
