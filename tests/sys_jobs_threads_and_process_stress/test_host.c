/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The process, command, cvar and live helpers on hostile input: past and endless deadlines, log
 * paths that cannot open, hooks with holes, taken command names, overlong words and values, odd
 * window sizes and refused applies. */
#include <dirent.h>
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <stdint.h>
#include <string.h>

#include "../test_text.h"
#include "motech/audio_options.h"
#include "motech/engine.h"
#include "motech/status.h"
#include "sys/sys_commands.h"
#include "sys/sys_cvars.h"
#include "sys/sys_live.h"
#include "sys/sys_live_apply.h"
#include "sys/sys_process.h"
#include "sys/sys_public.h"
#include "sys/sys_thread.h"
#include "test_check.h"

static int wake_later(void *context) {
    (void)context;
    Sys_Sleep(2);
    Sys_WakeRequest();
    return 0;
}

static void test_wake(void) {
    Sys_WakeReset();
    Sys_SleepUntil(0);
    Sys_SleepUntil(Sys_Nanoseconds() - 1);
    const uint64_t deadline = Sys_Nanoseconds() + 1000000;
    Sys_SleepUntil(deadline);
    Test_Check(Sys_Nanoseconds() >= deadline && !Sys_WakeRequested(), "a sleep reaches its end");
    Sys_WakeRequest();
    Sys_WakeRequest();
    Sys_SleepUntil(UINT64_MAX);
    Test_Check(Sys_WakeRequested() && Sys_WakeFd() == -1, "a request ends an endless sleep");
    Sys_WakeReset();
    Sys_WakeReset();
    Test_Check(!Sys_WakeRequested(), "reset clears the request");

    for (int cycle = 0; cycle < 3; ++cycle) {
        Test_Check(Sys_WakeInstall() == 0 && Sys_WakeInstall() == 0 && Sys_WakeFd() >= 0,
                   "install");
        Sys_Thread *thread = Sys_ThreadStart("wake", wake_later, NULL);
        Test_Check(thread != NULL, "thread");
        Sys_SleepUntil(UINT64_MAX);
        (void)Sys_ThreadJoin(thread);
        const int room = fcntl(Sys_WakeFd(), F_SETPIPE_SZ, 4096);
        Test_Check(room > 0, "a small pipe");
        for (int i = 0; i <= room; ++i)
            Sys_WakeRequest(); /* a full pipe must not block */
        Sys_WakeReset();
        Test_Check(Sys_WakeFd() == -1 && !Sys_WakeRequested(), "reset closes the pipe");
    }
    Test_Check(Sys_WakeInstall() == 0 && raise(SIGTERM) == 0 && Sys_WakeRequested(),
               "a signal asks for a quit");
    Sys_WakeReset();
}

static size_t open_descriptors(void) {
    DIR *dir = opendir("/proc/self/fd");
    Test_Check(dir != NULL, "descriptor list");
    size_t count = 0;
    while (readdir(dir))
        ++count;
    (void)closedir(dir);
    return count;
}

static void test_tee_refusals(void) {
    static char overlong[8192];
    memset(overlong, 'p', sizeof overlong - 1);
    overlong[0] = '/';
    const size_t before = open_descriptors();
    Sys_TeeStderr(NULL);
    Sys_TeeStderr("");
    for (int i = 0; i < 3; ++i) {
        Sys_TeeStderr("/nonexistent/folder/session.log");
        Sys_TeeStderr(overlong);
        Sys_TeeStderr("/");
    }
    Test_Check(open_descriptors() == before, "a refused log leaks no descriptor");
    (void)Sys_Traced();
}

static int no_cheat(int index) {
    (void)index;
    return 0;
}
static void set_cheat(int index, int on) {
    (void)index;
    (void)on;
}
static int no_total(void) {
    return 0;
}
static void unlock_nothing(void) {}
static bool no_profile(void *context, int profile) {
    (void)context;
    (void)profile;
    return false;
}
static bool no_award(void *context, int profile, Com_AwardBank bank, int index) {
    (void)context;
    (void)profile;
    (void)bank;
    (void)index;
    return false;
}
static void set_award(void *context, int profile, Com_AwardBank bank, int index, bool on) {
    (void)context;
    (void)profile;
    (void)bank;
    (void)index;
    (void)on;
}
static char printed[512];
static void capture(void *user, const char *text) {
    (void)user;
    Test_Text(printed, sizeof printed, "%s", text);
}
static void taken(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)console;
    (void)user;
    (void)argc;
    (void)argv;
}

static void test_commands(void) {
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine != nullptr, "engine");
    MoTechConsole *console = motech_engine_console(engine);
    motech_console_set_output(console, capture, nullptr);
    Test_Check(Sys_CommandCvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK,
               "the launch cvars register");
    const size_t builtin = motech_console_command_count(console);
    const SysCheatOps cheats = {1,        no_cheat, set_cheat,     no_cheat,
                                no_total, no_cheat, unlock_nothing};
    const Com_AwardStore awards = {no_profile, no_award, set_award};
    const SysCommandHooks hooks = {.awards = &awards, .cheats = &cheats};

    Test_Check(Sys_CommandsRegister(nullptr, &hooks) == MOTECH_ERR_CONTRACT &&
                   Sys_CommandsRegister(engine, nullptr) == MOTECH_ERR_CONTRACT,
               "NULL is refused");
    SysCheatOps holes[8];
    for (size_t i = 0; i < 8; ++i)
        holes[i] = cheats;
    holes[0].count = 0;
    holes[1].count = INT_MIN;
    holes[2].is_on = nullptr;
    holes[3].set = nullptr;
    holes[4].need = nullptr;
    holes[5].total = nullptr;
    holes[6].locked = nullptr;
    holes[7].unlock_all = nullptr;
    for (size_t i = 0; i < 8; ++i) {
        SysCommandHooks bad = hooks;
        bad.cheats = &holes[i];
        Test_Check(Sys_CommandsRegister(engine, &bad) == MOTECH_ERR_CONTRACT, "a hook with a hole");
    }
    const char *const names[] = {"quit", "cheat", "map", "endmatch", "badge", "unlock"};
    for (size_t i = 0; i < sizeof names / sizeof *names; ++i) {
        Test_Check(motech_console_register(console, names[i], taken, nullptr, "taken") == MOTECH_OK,
                   "take the name");
        Test_Check(Sys_CommandsRegister(engine, &hooks) == MOTECH_ERR_EXISTS, "a taken name");
        Test_Check(motech_console_command_count(console) == builtin + 1, "nothing is left behind");
        (void)motech_console_unregister(console, names[i]);
    }

    Sys_CommandsUnregister(nullptr);
    Sys_CommandsUnregister(engine);
    Test_Check(Sys_CommandsRegister(engine, &hooks) == MOTECH_OK, "register");
    const char *const lines[] = {"cheat on -1", "cheat on 1",       "cheat on 99999999999999999999",
                                 "cheat off",   "cheat toggle 0 0", "cheat on nan"};
    for (size_t i = 0; i < sizeof lines / sizeof *lines; ++i) {
        printed[0] = '\0';
        (void)motech_console_exec(console, lines[i]);
        Test_Check(strstr(printed, "usage: cheat") != nullptr, "a damaged number prints the usage");
    }
    static char overlong[4096];
    memset(overlong, 'x', sizeof overlong - 1);
    (void)motech_console_exec(console, "");
    (void)motech_console_exec(console, overlong);

    char error[64] = "";
    const char *word[] = {overlong, overlong, overlong, overlong, overlong};
    const char *missing[] = {nullptr};
    Test_Check(!Sys_CommandsDemo(0, nullptr, nullptr, sizeof error) &&
                   !Sys_CommandsDemo(0, nullptr, error, 0),
               "no room for a reason");
    const struct {
        int argc;
        const char *const *argv;
    } demos[] = {{-1, word}, {INT_MAX, word}, {1, nullptr}, {1, missing}, {1, word}};
    for (size_t i = 0; i < sizeof demos / sizeof *demos; ++i) {
        error[0] = '\0';
        Test_Check(!Sys_CommandsDemo(demos[i].argc, demos[i].argv, error, sizeof error) && error[0],
                   "damaged demo words give a reason");
        char one[1] = {'!'};
        Test_Check(!Sys_CommandsDemo(demos[i].argc, demos[i].argv, one, 1) && !one[0],
                   "a one byte reason stays inside");
    }
    Sys_CommandsUnregister(engine);
    Sys_CommandsUnregister(engine);
    Test_Check(motech_console_command_count(console) == builtin, "every command is gone");
    motech_engine_destroy(engine);
}

static bool set(MoTechCvarRegistry *cvars, const char *name, const char *value) {
    return motech_cvar_set(cvars, name, value) == MOTECH_OK;
}

/* A value of length letters is accepted up to the limit and refused one byte past it. */
static void check_limit(MoTechCvarRegistry *cvars, const char *name, size_t limit) {
    char value[300];
    memset(value, 'a', sizeof value);
    value[limit] = '\0';
    Test_Check(set(cvars, name, value), name);
    value[limit] = 'a';
    value[limit + 1] = '\0';
    Test_Check(!set(cvars, name, value), name);
}

static void test_cvar_values(void) {
    Test_Check(Sys_CvarsRegister(nullptr) == MOTECH_ERR_INVALID, "no registry");
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    Test_Check(cvars && Sys_CvarsRegister(cvars) == MOTECH_OK, "the table registers");
    check_limit(cvars, SYS_CVAR_ADAPTER, 127);
    check_limit(cvars, MOTECH_CVAR_S_DEVICE, 127);
    check_limit(cvars, SYS_CVAR_NET_NAME, SYS_NET_NAME_MAX);
    check_limit(cvars, SYS_CVAR_FS_GAME, 63);
    check_limit(cvars, "g_baseVersion", 15);
    const char *const widths[] = {"",    " 1",  "1 ",  "01",  "-1",     "+1",
                                  "1.0", "1e3", "nan", "inf", "100001", "99999999999999999999"};
    for (size_t i = 0; i < sizeof widths / sizeof *widths; ++i)
        Test_Check(!set(cvars, SYS_CVAR_WINDOW_WIDTH, widths[i]), "a damaged width is refused");
    Test_Check(!set(cvars, SYS_CVAR_NET_NAME, "a\"b") && !set(cvars, SYS_CVAR_NET_NAME, "a\nb") &&
                   !set(cvars, SYS_CVAR_FS_GAME, "..") && !set(cvars, SYS_CVAR_FS_GAME, "a/b") &&
                   !set(cvars, "g_language", "en-") && !set(cvars, "g_language", "\xff") &&
                   !set(cvars, "g_language", "AUTO"),
               "hostile text is refused");

    unsigned hz = 7;
    const char *const caps[] = {
        "", "1", "100001", "-60", "60 ", "nan", "inf", "59.9", "99999999999999999999999"};
    for (size_t i = 0; i < sizeof caps / sizeof *caps; ++i)
        Test_Check(!Sys_FpsCapParse(caps[i], &hz) && hz == 0, "a damaged cap is refused");
    Test_Check(!Sys_FpsCapParse(nullptr, &hz), "no cap text");
    const unsigned rates[] = {2, 37, 984, 100000};
    for (size_t i = 0; i < sizeof rates / sizeof *rates; ++i) {
        char text[16];
        Test_Text(text, sizeof text, "%u", rates[i]);
        Test_Check(Sys_FpsCapParse(text, &hz) && hz == rates[i], "an odd rate is a cap");
        SysPresentation want;
        Test_Check(set(cvars, SYS_CVAR_FPS_CAP, text) && SysLive_ReadPresentation(cvars, &want) &&
                       want.cap_policy == SYS_CAP_FIXED && want.cap_hz == rates[i],
                   "the cap is read back");
    }

    static const unsigned sizes[][2] = {{1, 1}, {1337, 777}, {419, 1999}, {16384, 10984}};
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; ++i) {
        char width[16], height[16];
        Test_Text(width, sizeof width, "%u", sizes[i][0]);
        Test_Text(height, sizeof height, "%u", sizes[i][1]);
        SysDisplay display;
        Test_Check(set(cvars, SYS_CVAR_WINDOW_WIDTH, width) &&
                       set(cvars, SYS_CVAR_WINDOW_HEIGHT, height) &&
                       SysLive_ReadDisplay(cvars, &display) && display.width == sizes[i][0] &&
                       display.height == sizes[i][1],
                   "an odd window size is read back");
    }
    int value;
    Test_Check(!Sys_CvarText(cvars, "no_such_cvar") &&
                   Sys_CvarInt(cvars, "no_such_cvar", &value) == MOTECH_ERR_NOT_FOUND,
               "a missing cvar is named");
    motech_cvar_registry_destroy(cvars);
}

typedef struct {
    bool refuse;
    unsigned calls;
} Apply;

static bool apply(void *user, SysLiveDomain domain, const MoTechCvarRegistry *cvars, char *error,
                  size_t capacity) {
    (void)domain;
    (void)cvars;
    (void)error;
    (void)capacity;
    Apply *state = user;
    ++state->calls;
    const bool refuse = state->refuse;
    state->refuse = false;
    return !refuse;
}

/* A domain the enum does not name, as a damaged caller would hand it over. */
static SysLiveDomain raw_domain(int value) {
    SysLiveDomain domain;
    static_assert(sizeof domain == sizeof value, "a domain is an int wide");
    memcpy(&domain, &value, sizeof domain);
    return domain;
}

static void test_live(void) {
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    MoTechCvarRegistry *bare = motech_cvar_registry_create();
    Test_Check(cvars && bare && Sys_CvarsRegister(cvars) == MOTECH_OK, "registries");
    SysLive live;
    Apply state = {0};
    Test_Check(!SysLive_Init(nullptr, cvars, apply, &state) &&
                   !SysLive_Init(&live, nullptr, apply, &state) &&
                   !SysLive_Init(&live, cvars, nullptr, &state) &&
                   !SysLive_Init(&live, bare, apply, &state),
               "a seam with a hole is refused");
    Test_Check(SysLive_Init(&live, cvars, apply, &state), "seam");

    const SysLiveDomain outside[] = {raw_domain(-1), SYS_LIVE_DOMAIN_COUNT, raw_domain(INT_MAX),
                                     raw_domain(99)};
    const char *names[SYS_LIVE_DOMAIN_CVARS];
    for (size_t i = 0; i < 4; ++i) {
        SysLive_MarkDirty(&live, outside[i]);
        Test_Check(!SysLive_IsDirty(&live, outside[i]) && !SysLive_DomainCvars(outside[i], names) &&
                       !strcmp(SysLive_DomainName(outside[i]), "Unknown"),
                   "a domain outside the list is nothing");
    }
    const size_t graphics = SysLive_DomainCvars(SYS_LIVE_GRAPHICS, names);
    Test_Check(graphics > 0 && graphics < SYS_LIVE_DOMAIN_CVARS,
               "every graphics cvar fits the rollback store");
    Test_Check(!SysLive_DomainCvars(SYS_LIVE_GRAPHICS, nullptr), "no list to fill");
    SysLiveDomain domain;
    Test_Check(!SysLive_DomainOf(nullptr, &domain) && !SysLive_DomainOf("r_fov", nullptr) &&
                   !SysLive_DomainOf("", &domain),
               "no owner");
    char text[SYS_LIVE_TEXT + 1];
    memset(text, 'a', sizeof text);
    text[SYS_LIVE_TEXT] = '\0';
    Test_Check(!SysLive_SetGood(&live, SYS_CVAR_ADAPTER, text) &&
                   !SysLive_SetGood(&live, SYS_CVAR_ADAPTER, nullptr) &&
                   !SysLive_SetGood(&live, nullptr, "a") && !SysLive_SetGood(&live, "g_fog", "a") &&
                   !SysLive_SetGood(nullptr, SYS_CVAR_ADAPTER, "a"),
               "a rollback value that cannot be kept is refused");
    Test_Check(!SysLive_Collect(nullptr) && SysLive_Reconcile(nullptr) == -1, "no seam");

    Test_Check(SysLive_Reconcile(&live) == 0 && state.calls == 0, "nothing is dirty");
    state.refuse = true;
    Test_Check(set(cvars, SYS_CVAR_WINDOW_WIDTH, "1337") && SysLive_Reconcile(&live) == 1,
               "a silent refusal");
    Test_Check(live.refusal_count == 1 && live.refusals[0].error[0] && !live.failed &&
                   !strcmp(Sys_CvarText(cvars, SYS_CVAR_WINDOW_WIDTH), "0"),
               "is given a reason and rolled back");

    char error[SYS_LIVE_ERROR] = "";
    Test_Check(!SysLive_Apply(nullptr, SYS_LIVE_DISPLAY, cvars, error, sizeof error) && error[0],
               "no platform");
    Test_Check(!SysLive_Apply(nullptr, SYS_LIVE_DISPLAY, cvars, nullptr, 0), "and no error buffer");
    SysLivePlatform platform = {0};
    for (size_t i = 0; i < 4; ++i) {
        Test_Check(!SysLive_Apply(&platform, outside[i], cvars, error, sizeof error) &&
                       strstr(error, "unknown"),
                   "an unknown domain is refused");
    }
    SysDisplay display;
    SysPresentation presentation;
    Test_Check(!SysLive_ReadDisplay(nullptr, &display) && !SysLive_ReadDisplay(cvars, nullptr) &&
                   !SysLive_ReadDisplay(bare, &display) &&
                   !SysLive_ReadPresentation(nullptr, &presentation) &&
                   !SysLive_ReadPresentation(bare, &presentation),
               "reads with a hole are refused");
    motech_cvar_registry_destroy(bare);
    motech_cvar_registry_destroy(cvars);
}

int main(void) {
    test_wake();
    test_tee_refusals();
    test_commands();
    test_cvar_values();
    test_live();
    return 0;
}
