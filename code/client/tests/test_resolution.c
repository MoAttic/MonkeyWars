/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The display transaction over the real cvar registry, console and config, with a fake window owner and a fake config
 * writer: odd and very large window sizes, refused input, and the rollback of every failure. */
#include "client/cl_resolution.h"
#include "test_check.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>

/* The fake window owner and disk. */
typedef struct {
    CL_Resolution display;
    unsigned applies, fail_at;
    bool silent, change_mode, fail_write;
    unsigned writes;
    char saved[8192];
    char last[CL_RESOLUTION_MESSAGE];
} Host;

typedef struct {
    MoTechEngine *engine;
    CL_ResolutionSettings settings;
    Host host;
} Rig;

static bool apply(void *context, const CL_Resolution *requested, CL_Resolution *effective, char *error,
                  size_t capacity) {
    Host *host = context;
    if (++host->applies == host->fail_at) {
        if (!host->silent)
            (void)snprintf(error, capacity, "window refused");
        return false;
    }
    host->display = *requested;
    *effective = host->display;
    if (host->change_mode && host->applies == 1)
        effective->fullscreen = (requested->fullscreen + 1) % 3;
    return true;
}

static int write_config(void *user, const char *path, const char *text, size_t size) {
    Host *host = user;
    Test_Check(strcmp(path, "config.cfg") == 0, "the save goes to config.cfg");
    if (host->fail_write)
        return -1;
    Test_Check(size < sizeof host->saved, "the config fits the fake disk");
    memcpy(host->saved, text, size);
    host->saved[size] = '\0';
    ++host->writes;
    return 0;
}

static void capture(void *user, const char *text) {
    Host *host = user;
    (void)snprintf(host->last, sizeof host->last, "%s", text);
}

static const CL_Resolution start = {640, 480, CL_WIN_WINDOWED, 100, CL_ASPECT_AUTO};

static void open_rig(Rig *rig) {
    *rig = (Rig){.engine = motech_engine_create(nullptr)};
    Test_Check(rig->engine != nullptr, "engine");
    motech_console_set_output(motech_engine_console(rig->engine), capture, &rig->host);
    motech_config_set_writer(motech_engine_config(rig->engine), write_config, &rig->host);
    Test_Check(CL_ResolutionInit(&rig->settings, rig->engine, apply, &rig->host), "init");
    Test_Check(CL_ResolutionConfirm(&rig->settings, &start), "confirm the startup display");
}

static void close_rig(Rig *rig) { motech_engine_destroy(rig->engine); }

static const char *value(const Rig *rig, const char *name) {
    const MoTechCvar *var = motech_cvar_find(motech_engine_cvars(rig->engine), name);
    Test_Check(var != nullptr, "a display cvar");
    return var->string;
}

static void set(const Rig *rig, const char *name, const char *text) {
    Test_Check(motech_cvar_set(motech_engine_cvars(rig->engine), name, text) == MOTECH_OK, "set a display cvar");
}

static bool same(const CL_Resolution *a, const CL_Resolution *b) {
    return a->width == b->width && a->height == b->height && a->fullscreen == b->fullscreen &&
           a->render_scale == b->render_scale && a->aspect_ratio == b->aspect_ratio;
}

static void refused_init(void) {
    CL_ResolutionSettings settings;
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine != nullptr, "engine");
    Test_Check(!CL_ResolutionInit(nullptr, engine, apply, nullptr), "no settings refuses");
    Test_Check(!CL_ResolutionInit(&settings, nullptr, apply, nullptr), "no engine refuses");
    Test_Check(!CL_ResolutionInit(&settings, engine, nullptr, nullptr), "no window owner refuses");
    Test_Check(motech_cvar_find(motech_engine_cvars(engine), "r_windowWidth") == nullptr, "refusals register nothing");
    motech_engine_destroy(engine);
}

static void any_size(void) {
    static const CL_Resolution sizes[] = {
        {20000, 10984, CL_WIN_WINDOWED, 100, CL_ASPECT_AUTO},
        {1337, 777, CL_WIN_BORDERLESS, 37, CL_ASPECT_16_9},
        {419, 1999, CL_WIN_FULLSCREEN, 200, CL_ASPECT_21_9},
        {INT_MAX, 1, CL_WIN_WINDOWED, 1, CL_ASPECT_4_3},
    };
    Rig rig;
    open_rig(&rig);
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        char width[16], height[16], line[64];
        (void)snprintf(width, sizeof width, "%d", sizes[i].width);
        (void)snprintf(height, sizeof height, "%d", sizes[i].height);
        Test_Check(CL_ResolutionApply(&rig.settings, &sizes[i]), "apply a requested size");
        Test_Check(same(&rig.host.display, &sizes[i]) && same(&rig.settings.working, &sizes[i]), "the size is applied");
        Test_Check(strcmp(value(&rig, "r_windowWidth"), width) == 0 &&
                       strcmp(value(&rig, "r_windowHeight"), height) == 0,
                   "the size is archived");
        (void)snprintf(line, sizeof line, "r_windowWidth \"%s\"", width);
        Test_Check(strstr(rig.host.saved, line) != nullptr, "the size reaches config.cfg");
        CL_Resolution read;
        Test_Check(CL_ResolutionRead(&rig.settings, &read) && same(&read, &sizes[i]), "the cvars read back");
        Test_Check(CL_ResolutionApply(&rig.settings, nullptr) && same(&rig.host.display, &sizes[i]),
                   "applying the cvars is stable");
    }
    set(&rig, "r_windowWidth", "1337");
    set(&rig, "r_windowHeight", "777");
    (void)motech_console_exec(motech_engine_console(rig.engine), "vid_apply");
    Test_Check(rig.host.display.width == 1337 && rig.host.display.height == 777, "vid_apply applies the cvars");
    const unsigned applies = rig.host.applies;
    (void)motech_console_exec(motech_engine_console(rig.engine), "vid_apply now");
    Test_Check(rig.host.applies == applies && strstr(rig.host.last, "no arguments") != nullptr,
               "vid_apply takes no argument");
    close_rig(&rig);
}

static void invalid_input(void) {
    static const char *const bad[] = {"", "0", "-1", "+5", " 5", "5 ", "5x", "1.5", "2147483648", "99999999999999999999"};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        Test_Check(!CL_ResolutionValidate("r_windowWidth", bad[i]), "a bad width is refused");
    Test_Check(CL_ResolutionValidate("r_windowWidth", "2147483647"), "the largest int is a width");
    Test_Check(CL_ResolutionValidate("r_renderScale", "200") && !CL_ResolutionValidate("r_renderScale", "201"),
               "the render scale stops at 200");
    Test_Check(CL_ResolutionValidate("r_fullscreen", "2") && !CL_ResolutionValidate("r_fullscreen", "3"),
               "three window modes");
    Test_Check(CL_ResolutionValidate(CL_ASPECT_RATIO, "4") && !CL_ResolutionValidate(CL_ASPECT_RATIO, "5"),
               "five aspect ratios");
    Test_Check(!CL_ResolutionValidate(nullptr, "1") && !CL_ResolutionValidate("r_windowWidth", nullptr),
               "nothing is refused");
    Test_Check(CL_ResolutionValidate("r_other", "x"), "an unrelated cvar passes");

    Rig rig;
    open_rig(&rig);
    const CL_Resolution zero = {0, 480, CL_WIN_WINDOWED, 100, CL_ASPECT_AUTO};
    Test_Check(!CL_ResolutionApply(&rig.settings, &zero) && rig.host.applies == 0, "a zero width applies nothing");
    Test_Check(motech_cvar_set(motech_engine_cvars(rig.engine), "r_windowHeight", "0") != MOTECH_OK,
               "the cvar refuses a zero height");
    Test_Check(motech_cvar_set_validator(motech_engine_cvars(rig.engine), "r_windowHeight", nullptr, nullptr) ==
                   MOTECH_OK,
               "lift the validator");
    set(&rig, "r_windowHeight", "tall");
    Test_Check(!CL_ResolutionApply(&rig.settings, nullptr) && rig.host.applies == 0 &&
                   strcmp(value(&rig, "r_windowHeight"), "480") == 0,
               "a bad cvar past the validator applies nothing and is restored");
    Test_Check(!CL_ResolutionConfirm(&rig.settings, &zero) && !rig.settings.working_valid, "a bad startup display");
    Test_Check(!CL_ResolutionApply(&rig.settings, &start) && rig.host.applies == 0, "an unknown display blocks");
    close_rig(&rig);
}

static void failures(void) {
    const CL_Resolution wanted = {1337, 777, CL_WIN_WINDOWED, 100, CL_ASPECT_AUTO};
    Rig rig;

    open_rig(&rig);
    rig.host.fail_at = 1;
    Test_Check(!CL_ResolutionApply(&rig.settings, &wanted) && strcmp(rig.settings.error, "window refused") == 0 &&
                   same(&rig.settings.working, &start) && rig.host.writes == 0,
               "a refusal keeps the display");
    rig.host.fail_at = 2;
    rig.host.silent = true;
    Test_Check(!CL_ResolutionApply(&rig.settings, &wanted) && strstr(rig.settings.error, "without a reason") != nullptr,
               "a silent refusal still says why");
    close_rig(&rig);

    open_rig(&rig);
    rig.host.change_mode = true;
    Test_Check(!CL_ResolutionApply(&rig.settings, &wanted) && same(&rig.host.display, &start) && rig.host.writes == 0,
               "an unsupported window mode is rolled back");
    close_rig(&rig);

    open_rig(&rig);
    rig.host.fail_write = true;
    Test_Check(!CL_ResolutionApply(&rig.settings, &wanted) && same(&rig.host.display, &start) &&
                   strcmp(value(&rig, "r_windowWidth"), "640") == 0 && rig.settings.working_valid,
               "a failed save restores display and cvars");
    rig.host.fail_at = rig.host.applies + 2;
    Test_Check(!CL_ResolutionApply(&rig.settings, &wanted) && !rig.settings.working_valid &&
                   strcmp(value(&rig, "r_windowWidth"), "640") == 0,
               "a failed rollback keeps the confirmed preferences and blocks");
    close_rig(&rig);
}

int main(void) {
    refused_init();
    any_size();
    invalid_input();
    failures();
    return 0;
}
