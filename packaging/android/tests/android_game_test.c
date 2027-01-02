/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys/android/android_game.h"
#include "sys/sys_crash.h"
#include "sys/sys_engine.h"
#include "sys/sys_options.h"
#include "packaging/native/inst.h"
#include "packaging/native/inst_shimmy.h"
#include <SDL3/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

const InstGame inst_game = {.game = "monkeywars", .version = "monkeywars test"};
static const char *storage;
static int engine_runs;

static const ShimmyGameDescriptor test_game = {.id = "monkeywars", .title = "MonkeyWars"};
static int crash_installs;

const ShimmyGameDescriptor *inst_shimmy_game(void) {
    return &test_game;
}

/* Native crashes land in ShimmyCrash.crashDir (<files>/shimmy_crashes), and the Activity shows them, not native code. */
bool Sys_CrashInstall(const Sys_CrashConfig *config) {
    char expected[INST_PATH];
    snprintf(expected, sizeof expected, "%s/shimmy_crashes", storage);
    assert(config && config->game == &test_game && !config->show_pending && !config->helper && !config->headless);
    assert(config->build_commit && strcmp(config->build_commit, inst_game.version) == 0);
    assert(config->crash_dir && strcmp(config->crash_dir, expected) == 0);
    assert(config->log_path && strstr(config->log_path, "/logs/monkeywars.log"));
    ++crash_installs;
    return true;
}

void Sys_CrashUninstall(void) {
}

void Sys_CrashSetActivity(const char *activity) {
    (void)activity;
}

void Sys_CrashRecordStep(const char *step) {
    (void)step;
}

/* The launch words the running case gave the launcher, argv[0] included. */
static int given_argc;
static char **given_argv;

/* The engine program the launcher boots: it checks the arguments the launcher built. */
int Sys_Main(int argc, char **argv) {
    assert(argv[argc] == NULL);
    ++engine_runs;
    /* The folder comes first, then every launch word as the intent had it. */
    assert(argc == given_argc + 2 && strcmp(argv[1], "--user-dir") == 0);
    for (int i = 1; i < given_argc; ++i)
        assert(argv[i + 2] == given_argv[i]);
    /* The engine's own parser reads the line. */
    static SysOptions options;
    char error[512];
    assert(Sys_OptionsParse(argc, argv, &options, error, sizeof error));
    assert(!options.rom && !options.portable);
    if (given_argc > 1) {
        assert(options.quit && options.item_count == 2 && options.demo && options.demo_count == 3);
        assert(strcmp(options.items[0].name, "com_perfLog") == 0 && strcmp(options.items[0].value, "1") == 0);
        assert(strcmp(options.items[1].value, "-5") == 0);
        assert(strcmp(options.demo_args[0], "4") == 0 && strcmp(options.demo_args[2], "") == 0);
    }
    const char *user = options.user_dir;
    char expected[INST_PATH], resolved[INST_PATH];
    snprintf(expected, sizeof expected, "%s/user", storage);
    assert(user && inst_user_dir(resolved, sizeof resolved, user, "/fallback") == 0);
    assert(strcmp(resolved, expected) == 0);
    {
        /* Non-blocking pause lets the lifecycle watch detach GL, pause audio/input/guest, and handle quit cleanly. */
        const char *block_on_pause = SDL_GetHint(SDL_HINT_ANDROID_BLOCK_ON_PAUSE);
        const char *trap_back = SDL_GetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON);
        assert(block_on_pause && strcmp(block_on_pause, "0") == 0);
        assert(trap_back && strcmp(trap_back, "1") == 0);
    }
    {
        /* Every rotation is allowed. SDL takes "Portrait" only as a whole word, apart from "PortraitUpsideDown". */
        const char *orientations = SDL_GetHint(SDL_HINT_ORIENTATIONS);
        assert(orientations);
        assert(strstr(orientations, "LandscapeLeft") && strstr(orientations, "LandscapeRight"));
        assert(strstr(orientations, "PortraitUpsideDown"));
        const size_t length = strlen(orientations);
        assert(strstr(orientations, "Portrait ") ||
               (length >= 8 && strcmp(orientations + length - 8, "Portrait") == 0));
    }
    {
        /* Pressing Android Back inside the running game must not enqueue SDL_EVENT_QUIT. */
        SDL_Event down = {.key = {.type = SDL_EVENT_KEY_DOWN,
                                  .scancode = SDL_SCANCODE_AC_BACK,
                                  .key = SDLK_AC_BACK}};
        SDL_Event up = {.key = {.type = SDL_EVENT_KEY_UP,
                                .scancode = SDL_SCANCODE_AC_BACK,
                                .key = SDLK_AC_BACK}};
        assert(SDL_PushEvent(&down));
        assert(SDL_PushEvent(&up));
        SDL_Event ev;
        int saw_down = 0, saw_up = 0;
        while (SDL_PollEvent(&ev)) {
            assert(ev.type != SDL_EVENT_QUIT);
            if (ev.type == SDL_EVENT_KEY_DOWN && ev.key.key == SDLK_AC_BACK) ++saw_down;
            if (ev.type == SDL_EVENT_KEY_UP && ev.key.key == SDLK_AC_BACK) ++saw_up;
        }
        assert(saw_down == 1 && saw_up == 1);
    }
    (void)fprintf(stderr, "PASS private user folder %s\n", resolved);
    return 0;
}

static int start(int argc, char **argv) {
    given_argc = argc;
    given_argv = argv;
    return Android_RunGame(storage, argc, argv);
}

/* A refused start runs nothing: no engine and no crash reporter. */
static void assert_refused(int argc, char **argv) {
    const int runs = engine_runs, installs = crash_installs;
    assert(start(argc, argv) == 2);
    assert(engine_runs == runs && crash_installs == installs);
}

static void test_refusals(void) {
    static char program[] = "app_process";
    static const char *const options[] = {"--user-dir", "--user-dir=/sdcard", "--rom", "--portable", "--help", "-h"};
    for (size_t i = 0; i < sizeof options / sizeof options[0]; ++i) {
        char option[32];
        snprintf(option, sizeof option, "%s", options[i]);
        char *words[] = {program, option, NULL};
        assert_refused(2, words);
    }
    char *missing[] = {program, NULL, NULL};
    assert_refused(2, missing);
    assert_refused(0, missing);
    assert_refused(1, NULL);
    char longest[ANDROID_WORD_SIZE + 1];
    memset(longest, 'a', sizeof longest - 1);
    longest[sizeof longest - 1] = '\0';
    char *too_long[] = {program, longest, NULL};
    assert_refused(2, too_long);
    char quit[] = "+quit";
    char *too_many[ANDROID_LAUNCH_WORDS + 3] = {program};
    for (int i = 1; i <= ANDROID_LAUNCH_WORDS + 1; ++i)
        too_many[i] = quit;
    assert_refused(ANDROID_LAUNCH_WORDS + 2, too_many);
}

int main(int argc, char **argv) {
    assert(argc == 2);
    storage = argv[1];
    assert(SDL_Init(SDL_INIT_EVENTS));
    static char program[] = "app_process";
    /* No packs: the engine runs all the same, since the game asks for the ROM itself. */
    char *plain[] = {program, NULL};
    assert(start(1, plain) == 0 && engine_runs == 1 && crash_installs == 1);
    test_refusals();
    static char words[][16] = {"+set", "com_perfLog", "1", "+set", "x", "-5", "+demo", "4", "1", "", "+quit"};
    char *full[sizeof words / sizeof words[0] + 2] = {program};
    int count = 1;
    for (size_t i = 0; i < sizeof words / sizeof words[0]; ++i)
        full[count++] = words[i];
    assert(start(count, full) == 0 && engine_runs == 2 && crash_installs == 2);
    SDL_Quit();
    return 0;
}
