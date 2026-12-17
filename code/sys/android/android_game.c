/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Android entry of the real game: the original C running on the shim (shim/boot/game_main.c, linked
 * into this library as rage_game_main).
 *   - MonkeyWars.apk ships with Shimmy's first-run setup (packaging/android/apk.cmake). Setup extracts
 *     verified game packs into <storage>/game/packs/ (DATA_DIR=game, DATA_MARKER_FILE=packs/ROMS);
 *     Android_RunGame links <user>/packs to it (preserving saves and settings in <user>/) and boots
 *     directly into the game.
 *   - Launching the game Activity directly without setup data falls back to RomPick (SAF document picker).
 *   - The renderer's shader archive travels in the APK as assets/shaders/fast3d-shaders.o2r and is copied
 *     next to the user tree; SDL_GetBasePath answers with that folder for the shim and Fast3D alike.
 *   - Shimmy's capture writes a native crash's record into the app's shimmy_crashes folder, the one
 *     ShimmyCrash uses for Java exceptions. Shimmy's SDL game Activity shows it in
 *     ShimmyCrashReportActivity on the next start. */
#define _XOPEN_SOURCE 700
#include "android_game.h"
#include "rom_pick.h"
#include "sys/sys_crash.h"
#include "packaging/native/inst.h"
#include "packaging/native/inst_shimmy.h"
#include <SDL3/SDL.h>
#include <android/log.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

int rage_game_main(int argc, char **argv);

static char program_dir[INST_PATH];

/* Android sends a native process's stderr nowhere. The game reports its renderer backend and adapter, the render scale
 * and world target size, the settings it loaded and the gamepads it opened on stderr, so a pipe carries each line to
 * logcat under the tag MonkeyWars. */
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
    if (dup2(fds[1], STDERR_FILENO) < 0) {
        close(fds[0]);
        close(fds[1]);
        SDL_Log("game: stderr cannot reach logcat");
        return;
    }
    close(fds[1]);
    setvbuf(stderr, NULL, _IOLBF, 0);
    pthread_t reader;
    if (pthread_create(&reader, NULL, stderr_to_logcat, (void *)(intptr_t)fds[0]) != 0) {
        SDL_Log("game: no logcat reader for stderr");
        return;
    }
    pthread_detach(reader);
}

static int run_game(int argc, char **argv) {
#if RAGE_NATIVE_SETTINGS
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
#endif
    const int result = rage_game_main(argc, argv);
    SDL_Log("game: exit %d", result);
    return result;
}


#ifdef N64C_PROFILE
/* One-shot, app-private capture request. The adb adapter supplies a ROM, movie and
 * environment; the normal installer/game entry still verifies and extracts the ROM.
 * No profile request or cartridge is packaged in the APK. */
static int run_profile(const char *storage, bool *requested) {
    char path[INST_PATH + 32], line[4096];
    (void)snprintf(path, sizeof(path), "%s/profile/env", storage);
    FILE *f = fopen(path, "r");
    *requested = f != NULL;
    if (!f)
        return 0;
    (void)remove(path);
    bool valid = true;
    while (fgets(line, sizeof(line), f)) {
        char *end = strchr(line, '\n');
        char *value = strchr(line, '=');
        if (!end || !value || value == line || value > end) {
            valid = false;
            break;
        }
        *end = '\0';
        *value++ = '\0';
        if (SDL_setenv_unsafe(line, value, 1) != 0) {
            valid = false;
            break;
        }
    }
    valid = valid && !ferror(f);
    fclose(f);
    if (!valid) {
        SDL_Log("profile: invalid environment request");
        return 2;
    }
    char user[INST_PATH + 32], rom[INST_PATH + 32];
    (void)snprintf(user, sizeof(user), "%s/profile/user", storage);
    (void)snprintf(rom, sizeof(rom), "%s/profile/rom.z64", storage);
    (void)snprintf(path, sizeof(path), "%s/profile/run.log", storage);
    if (!freopen(path, "w", stdout) || !freopen(path, "a", stderr))
        return 2;
    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);
    /* Use the shim's default Controller Pak in this run's private user folder. */
    char *args[9] = {"ragewars", "--user-dir", user, "--rom", rom, "--no-dialog"};
    int argc = 6;
    const char *pak = getenv("RAGE_PROFILE_PAK");
    if (pak && strcmp(pak, "off") == 0) {
        args[argc++] = "--pak";
        args[argc++] = "off";
    }
    return run_game(argc, args);
}
#endif

/* The shim and Fast3D find fast3d-shaders.o2r by SDL_GetBasePath; the library's own definition wins over SDL's
 * (bionic resolves a library's references in the library itself before its dependencies). */
const char *SDL_GetBasePath(void) {
    return program_dir[0] ? program_dir : NULL;
}

static bool write_bytes_atomic(const char *destination, const void *data, size_t size) {
    char temporary[INST_PATH + 16];
    if (snprintf(temporary, sizeof(temporary), "%s.tmp", destination) >= (int)sizeof(temporary))
        return false;
    SDL_IOStream *out = SDL_IOFromFile(temporary, "wb");
    bool ok = out && (size == 0 || SDL_WriteIO(out, data, size) == size);
    ok = (out ? SDL_CloseIO(out) : false) && ok;
    ok = ok && SDL_RenamePath(temporary, destination);
    if (!ok)
        (void)SDL_RemovePath(temporary);
    return ok;
}

static bool copy_asset(const char *name, const char *destination) {
    size_t size = 0;
    void *data = SDL_LoadFile(name, &size);
    if (!data)
        return false;
    const bool ok = write_bytes_atomic(destination, data, size);
    SDL_free(data);
    return ok;
}

/* When Shimmy's first-run setup extracted packs into <storage>/game/packs/ (ROMS + <dump_id>/),
 * link <user>/packs to it while keeping player saves, settings, and Controller Paks untouched.
 * Returns true if first-run setup packs are ready. */
static bool link_setup_packs(const char *storage, const char *user, bool *present) {
    char src_packs[INST_PATH], src_roms[INST_PATH], dst_packs[INST_PATH];
    if (snprintf(src_packs, sizeof src_packs, "%s/game/packs", storage) >= (int)sizeof src_packs ||
        snprintf(src_roms, sizeof src_roms, "%s/ROMS", src_packs) >= (int)sizeof src_roms ||
        snprintf(dst_packs, sizeof dst_packs, "%s/packs", user) >= (int)sizeof dst_packs) {
        *present = false;
        return false;
    }

    SDL_PathInfo roms_info;
    if (!SDL_GetPathInfo(src_roms, &roms_info) || roms_info.type != SDL_PATHTYPE_FILE) {
        *present = false;
        return false;
    }
    *present = true;
    if (roms_info.size == 0 || !SDL_CreateDirectory(user))
        return false;

    struct stat st;
    if (lstat(dst_packs, &st) == 0) {
        if (S_ISLNK(st.st_mode)) {
            char target[INST_PATH];
            const ssize_t n = readlink(dst_packs, target, sizeof target - 1);
            if (n > 0 && (size_t)n < sizeof target) {
                target[n] = '\0';
                if (strcmp(target, src_packs) == 0)
                    return true;
            }
            if (unlink(dst_packs) != 0)
                return false;
        } else if (!SDL_RemovePath(dst_packs)) {
            return false;
        }
    }

    if (symlink(src_packs, dst_packs) != 0)
        return false;
    SDL_Log("game: linked first-run setup packs from %s", src_packs);
    return true;
}

int Android_RunGame(const char *storage) {
    route_stderr_to_logcat();
    /* Let the event watch pause GL, audio, input, and guest simulation synchronously without
     * blocking SDL_PollEvent indefinitely (Android_PumpEvents still sleeps up to 100 ms while paused). */
    SDL_SetHint(SDL_HINT_ANDROID_BLOCK_ON_PAUSE, "0");
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
    char user[INST_PATH], shaders[INST_PATH + 32];
    if (snprintf(program_dir, sizeof(program_dir), "%s/program/", storage) >= (int)sizeof(program_dir) ||
        snprintf(user, sizeof(user), "%s/user", storage) >= (int)sizeof(user)) {
        SDL_Log("game: storage path too long");
        return 1;
    }
    (void)SDL_CreateDirectory(program_dir);
    (void)snprintf(shaders, sizeof(shaders), "%sfast3d-shaders.o2r", program_dir);
    if (!copy_asset("shaders/fast3d-shaders.o2r", shaders)) {
        SDL_Log("game: the renderer's shader archive is missing from the APK");
        return 1;
    }
#ifdef N64C_PROFILE
    bool requested;
    const int profile_rc = run_profile(storage, &requested);
    if (requested)
        return profile_rc;
#endif
    bool present;
    if (!link_setup_packs(storage, user, &present)) {
        if (present) {
            SDL_Log("game: cannot link the first-run setup packs");
            return 1;
        }
        RomPick rom;
        if (!RomPick_Init(&rom, &inst_game, storage)) {
            SDL_Log("game: cannot prepare game data: %s", rom.message);
            return 1;
        }
        for (unsigned waited = 0; rom.state != ROM_PICK_READY; ++waited) {
            /* Direct Activity launch fallback: ask through the document picker when no setup packs exist. */
            if (rom.state == ROM_PICK_NONE || rom.state == ROM_PICK_REJECTED)
                (void)RomPick_Open(&rom, NULL);
            RomPick_Poll(&rom, &inst_game);
            SDL_Delay(100);
            if (waited % 100 == 99)
                SDL_Log("game: waiting for the ROM (%s)", rom.message);
        }
        SDL_Log("game: %s", rom.message);
    }
    /* Android has no console: the renderer's logger (spdlog) writes to stdout, so it goes to a file beside the game log. */
    char logs[INST_PATH + 64], logs_dir[INST_PATH + 32], session_log[INST_PATH + 64];
    (void)snprintf(logs_dir, sizeof(logs_dir), "%s/logs", user);
    (void)snprintf(session_log, sizeof(session_log), "%s/%s.log", logs_dir,
                   inst_game.game ? inst_game.game : "monkeywars");
    (void)SDL_CreateDirectory(user);
    (void)SDL_CreateDirectory(logs_dir);
    {
        /* ShimmyCrash.crashDir: native signals and Java exceptions share one folder and one report Activity. */
        char crash_dir[INST_PATH + 32];
        (void)snprintf(crash_dir, sizeof(crash_dir), "%s/shimmy_crashes", storage);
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
    (void)snprintf(logs, sizeof(logs), "%s/stdout.log", logs_dir);
    if (freopen(logs, "w", stdout))
        setvbuf(stdout, NULL, _IONBF, 0);
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight"); /* the game's picture is landscape */
    char *argv[] = {"ragewars", "--user-dir", user, NULL};
    const int rc = run_game(3, argv);
    Sys_CrashUninstall();
    return rc;
}
