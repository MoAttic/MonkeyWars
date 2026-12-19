/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys/android/android_game.h"
#include "sys/android/rom_pick.h"
#include "sys/sys_crash.h"
#include "packaging/native/inst_shimmy.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

const InstGame inst_game = {.game = "monkeywars", .version = "monkeywars test"};
static const char *storage;
static bool profile, expansion_off, bundled;
static int rom_pick_calls;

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

bool RomPick_Init(RomPick *pick, const InstGame *game, const char *path) {
    assert(!profile && !bundled);
    assert(game == &inst_game && strcmp(path, storage) == 0);
    ++rom_pick_calls;
    *pick = (RomPick){.state = ROM_PICK_READY, .message = "ROM fixture ready"};
    return true;
}

bool RomPick_Open(RomPick *pick, SDL_Window *window) {
    (void)pick;
    (void)window;
    assert(false);
    return false;
}

void RomPick_Poll(RomPick *pick, const InstGame *game) {
    (void)pick;
    (void)game;
    assert(false);
}

int rage_game_main(int argc, char **argv) {
    const char *user = NULL, *rom = NULL, *expansion = NULL;
    assert(argv[argc] == NULL);
    for (int i = 1; i < argc; ++i) {
        assert(profile || strcmp(argv[i], "--no-dialog") != 0);
        assert(strcmp(argv[i], "--cpak") != 0);
        if (strcmp(argv[i], "--user-dir") == 0) {
            assert(i + 1 < argc);
            user = argv[++i];
        } else if (strcmp(argv[i], "--rom") == 0) {
            assert(i + 1 < argc);
            rom = argv[++i];
        } else if (strcmp(argv[i], "--pak") == 0) {
            assert(i + 1 < argc);
            expansion = argv[++i];
        }
    }
    char expected[INST_PATH], resolved[INST_PATH];
    snprintf(expected, sizeof expected, "%s/%s", storage, profile ? "profile/user" : "user");
    assert(user && inst_user_dir(resolved, sizeof resolved, user, "/fallback") == 0);
    assert(strcmp(resolved, expected) == 0);
    if (profile) {
        snprintf(expected, sizeof expected, "%s/profile/rom.z64", storage);
        assert(rom && strcmp(rom, expected) == 0);
    } else {
        assert(!rom);
    }
    if (bundled) {
        char check_path[INST_PATH + 64];
        SDL_PathInfo info;
        assert(rom_pick_calls == 0);
        snprintf(check_path, sizeof check_path, "%s/packs/ROMS", resolved);
        assert(SDL_GetPathInfo(check_path, &info) && info.size > 0);
        snprintf(check_path, sizeof check_path, "%s/packs/us-rev1/pack.json", resolved);
        assert(SDL_GetPathInfo(check_path, &info) && info.size > 0);
        snprintf(check_path, sizeof check_path, "%s/packs/us-rev1/boot", resolved);
        assert(SDL_GetPathInfo(check_path, &info) && info.size == 11);
        snprintf(check_path, sizeof check_path, "%s/saves/slot.sav", resolved);
        assert(SDL_GetPathInfo(check_path, &info) && info.size == 4);
    }
    assert(expansion_off ? expansion && strcmp(expansion, "off") == 0 : !expansion);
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
    fprintf(stderr, "PASS private user folder %s with default Controller Pak\n", resolved);
    return 0;
}

int main(int argc, char **argv) {
    assert(argc == 3);
    storage = argv[1];
    bundled = strcmp(argv[2], "bundled") == 0;
    profile = !bundled && strcmp(argv[2], "normal") != 0;
    expansion_off = strcmp(argv[2], "profile-expansion-off") == 0;
    assert(SDL_Init(SDL_INIT_EVENTS));
    const int result = Android_RunGame(storage);
    assert(profile || crash_installs == 1);
    SDL_Quit();
    return result;
}
