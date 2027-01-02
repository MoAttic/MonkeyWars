/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Android entry of the real game: the MoTech engine program (Sys_Main in sys_game_entry.c).
 *   - MonkeyWars.apk carries no game data (packaging/android/apk.cmake). With no packs in <storage>/user the game
 *     shows its first run screen, takes a ROM from the system file picker and unpacks it there.
 *   - The mesh shaders are text embedded in the library (shaders.cmake, prologue_es3.glsl), so no shader file travels
 *     in the APK. SDL_GetBasePath answers with the program folder under the app storage.
 *   - Shimmy's capture writes a native crash's record into the app's shimmy_crashes folder, the one
 *     ShimmyCrash uses for Java exceptions. Shimmy's SDL game Activity shows it in
 *     ShimmyCrashReportActivity on the next start. */
#include "android_game.h"
#include "sys/sys_crash.h"
#include "sys/sys_engine.h"
#include "packaging/native/inst.h"
#include "packaging/native/inst_shimmy.h"
#include "qcommon/com_format.h"
#include <SDL3/SDL.h>
#include <android/log.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static char program_dir[INST_PATH];

/* Android sends a native process's stderr nowhere. The game reports its warnings and errors on stderr, so a pipe carries
 * each line to logcat under the tag MonkeyWars. */
static void *stderr_to_logcat(void *arg) {
    const int fd = (int)(intptr_t)arg;
    char line[1024];
    size_t used = 0;
    for (;;) {
        const ssize_t got = read(fd, line + used, sizeof(line) - 1 - used);
        if (got <= 0)
            break;
        used += (size_t)got;
        char *start = line;
        char *end;
        while ((end = memchr(start, '\n', (size_t)(line + used - start))) != NULL) {
            *end = '\0';
            __android_log_write(ANDROID_LOG_INFO, "MonkeyWars", start);
            start = end + 1;
        }
        used = (size_t)(line + used - start);
        memmove(line, start, used);
        if (used == sizeof(line) - 1) { /* a line longer than the buffer goes out in pieces */
            line[used] = '\0';
            __android_log_write(ANDROID_LOG_INFO, "MonkeyWars", line);
            used = 0;
        }
    }
    close(fd);
    return NULL;
}

static void route_stderr_to_logcat(void) {
    int fds[2];
    if (pipe(fds) != 0) {
        SDL_Log("game: no stderr pipe for logcat");
        return;
    }
    /* The reader starts before stderr moves: a pipe nobody drains would block the game once it filled. */
    pthread_t reader;
    if (pthread_create(&reader, NULL, stderr_to_logcat, (void *)(intptr_t)fds[0]) != 0) {
        close(fds[0]);
        close(fds[1]);
        SDL_Log("game: no logcat reader for stderr");
        return;
    }
    (void)pthread_detach(reader);
    if (dup2(fds[1], STDERR_FILENO) < 0) {
        close(fds[1]); /* the reader sees the end of the pipe and closes its side */
        SDL_Log("game: stderr cannot reach logcat");
        return;
    }
    close(fds[1]);
    if (setvbuf(stderr, NULL, _IOLBF, 0) != 0)
        SDL_Log("game: stderr is not line buffered");
}

static int run_game(int argc, char **argv) {
    const int result = Sys_Main(argc, argv);
    SDL_Log("game: exit %d", result);
    return result;
}


/* The renderer finds its shader archive by SDL_GetBasePath; the library's own definition wins over SDL's
 * (bionic resolves a library's references in the library itself before its dependencies). */
const char *SDL_GetBasePath(void) {
    return program_dir[0] ? program_dir : NULL;
}

/* Names the first launch word a start may not carry. The intent is any app's to write, so every word is checked. */
static bool launch_words_fit(int argc, char **argv) {
    if (argc < 1 || !argv) {
        SDL_Log("game: launch refused, no command line");
        return false;
    }
    if (argc - 1 > ANDROID_LAUNCH_WORDS) {
        SDL_Log("game: launch refused, %d words and at most %d", argc - 1, ANDROID_LAUNCH_WORDS);
        return false;
    }
    for (int i = 1; i < argc; ++i) {
        if (!argv[i] || !memchr(argv[i], '\0', ANDROID_WORD_SIZE)) {
            SDL_Log("game: launch refused, word %d is missing or longer than %d bytes", i, ANDROID_WORD_SIZE - 1);
            return false;
        }
        if (strncmp(argv[i], "--", 2) == 0 || strcmp(argv[i], "-h") == 0) {
            SDL_Log("game: launch refused, the option %s is not a launch word", argv[i]);
            return false;
        }
    }
    return true;
}

int Android_RunGame(const char *storage, int argc, char **argv) {
    if (!launch_words_fit(argc, argv))
        return 2;
    route_stderr_to_logcat();
    /* Let the event watch pause GL, audio, input, and guest simulation synchronously without
     * blocking SDL_PollEvent indefinitely (Android_PumpEvents still sleeps up to 100 ms while paused). */
    SDL_SetHint(SDL_HINT_ANDROID_BLOCK_ON_PAUSE, "0");
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
    char user[INST_PATH];
    if (snprintf(program_dir, sizeof(program_dir), "%s/program/", storage) >= (int)sizeof(program_dir) ||
        snprintf(user, sizeof(user), "%s/user", storage) >= (int)sizeof(user)) {
        SDL_Log("game: storage path too long");
        return 1;
    }
    (void)SDL_CreateDirectory(program_dir);
    /* Android has no console: the renderer's logger (spdlog) writes to stdout, so it goes to a file beside the game log. */
    char logs[INST_PATH + 64], logs_dir[INST_PATH + 32], session_log[INST_PATH + 64];
    Com_Text(logs_dir, sizeof(logs_dir), "%s/logs", user);
    Com_Text(session_log, sizeof(session_log), "%s/%s.log", logs_dir,
             inst_game.game ? inst_game.game : "monkeywars");
    (void)SDL_CreateDirectory(user);
    (void)SDL_CreateDirectory(logs_dir);
    {
        /* ShimmyCrash.crashDir: native signals and Java exceptions share one folder and one report Activity. */
        char crash_dir[INST_PATH + 32];
        Com_Text(crash_dir, sizeof(crash_dir), "%s/shimmy_crashes", storage);
        const Sys_CrashConfig crash_cfg = {
            .game = inst_shimmy_game(),
            .build_commit = inst_game.version,
            .crash_dir = crash_dir,
            .log_path = session_log,
            .headless = false,
            .show_pending = false,
            .helper = false,
        };
        (void)Sys_CrashInstall(&crash_cfg);
        Sys_CrashSetActivity("starting up (Android)");
        Sys_CrashRecordStep("Started MonkeyWars on Android");
    }
    Com_Text(logs, sizeof(logs), "%s/stdout.log", logs_dir);
    if (freopen(logs, "w", stdout) && setvbuf(stdout, NULL, _IONBF, 0) != 0)
        SDL_Log("game: stdout stays buffered");
    /* All four: every screen lays itself out for the size it has. Named rather than unset, so SDL never picks one from
     * the shape of the first window. */
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight Portrait PortraitUpsideDown");
    char program[] = "ragewars";
    char option[] = "--user-dir";
    char *words[3 + ANDROID_LAUNCH_WORDS + 1] = {program, option, user};
    for (int i = 1; i < argc; ++i)
        words[2 + i] = argv[i];
    const int rc = run_game(2 + argc, words);
    Sys_CrashUninstall();
    return rc;
}
