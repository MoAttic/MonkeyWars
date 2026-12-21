/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys/android/android_game.h"
#include "sys/sys_crash.h"
#include "sys/sys_engine.h"
#include "packaging/native/inst.h"
#include "packaging/native/inst_shimmy.h"
#include <SDL3/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

const InstGame inst_game = {.game = "monkeywars", .version = "monkeywars test"};
static const char *storage;
static bool bundled;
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

/* The engine program the launcher boots: it checks the arguments the launcher built and the packs it linked. */
int Sys_Main(int argc, char **argv) {
    const char *user = NULL;
    assert(argv[argc] == NULL);
    ++engine_runs;
    assert(bundled);
    for (int i = 1; i < argc; ++i) {
        assert(strcmp(argv[i], "--rom") != 0);
        assert(strcmp(argv[i], "--no-dialog") != 0);
        assert(strcmp(argv[i], "--cpak") != 0);
        if (strcmp(argv[i], "--user-dir") == 0) {
            assert(i + 1 < argc);
            user = argv[++i];
        }
    }
    char expected[INST_PATH], resolved[INST_PATH];
    snprintf(expected, sizeof expected, "%s/user", storage);
    assert(user && inst_user_dir(resolved, sizeof resolved, user, "/fallback") == 0);
    assert(strcmp(resolved, expected) == 0);
    {
        char check_path[INST_PATH + 64];
        SDL_PathInfo info;
        snprintf(check_path, sizeof check_path, "%s/packs/ROMS", resolved);
        assert(SDL_GetPathInfo(check_path, &info) && info.size > 0);
        snprintf(check_path, sizeof check_path, "%s/packs/us-rev1/pack.json", resolved);
        assert(SDL_GetPathInfo(check_path, &info) && info.size > 0);
        snprintf(check_path, sizeof check_path, "%s/packs/us-rev1/boot", resolved);
        assert(SDL_GetPathInfo(check_path, &info) && info.size == 11);
        snprintf(check_path, sizeof check_path, "%s/saves/slot.sav", resolved);
        assert(SDL_GetPathInfo(check_path, &info) && info.size == 4);
    }
    {
        /* Non-blocking pause lets the lifecycle watch detach GL, pause audio/input/guest, and handle quit cleanly. */
        const char *block_on_pause = SDL_GetHint(SDL_HINT_ANDROID_BLOCK_ON_PAUSE);
        const char *trap_back = SDL_GetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON);
        assert(block_on_pause && strcmp(block_on_pause, "0") == 0);
        assert(trap_back && strcmp(trap_back, "1") == 0);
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
    fprintf(stderr, "PASS private user folder %s with the linked packs\n", resolved);
    return 0;
}

int main(int argc, char **argv) {
    assert(argc == 3);
    storage = argv[1];
    bundled = strcmp(argv[2], "bundled") == 0;
    assert(bundled || strcmp(argv[2], "missing") == 0);
    assert(SDL_Init(SDL_INIT_EVENTS));
    const int result = Android_RunGame(storage);
    if (bundled) {
        /* The setup packs are linked and the engine ran once. */
        assert(result == 0 && engine_runs == 1 && crash_installs == 1);
    } else {
        /* No packs: the launcher refuses before the engine, the crash reporter and any ROM picker. */
        assert(result == 1 && engine_runs == 0 && crash_installs == 0);
    }
    SDL_Quit();
    return 0;
}
