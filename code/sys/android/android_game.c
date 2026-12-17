/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Android entry of the real game: the original C running on the shim (shim/boot/game_main.c, linked
 * into this library as rage_game_main).
 *   - MonkeyWars.apk, generated on the device by Shimmy's installer from the game template
 *     (packaging/android/apk.cmake), carries the extracted game packs under assets/packs/ (packs/ROMS and
 *     packs/<id> files); Android_RunGame syncs them atomically into app storage (preserving saves and
 *     settings) and boots directly into the game.
 *   - The game template alone, without bundled packs, falls back to RomPick (SAF document picker).
 *   - The renderer's shader archive travels in the APK as assets/shaders/fast3d-shaders.o2r and is copied
 *     next to the user tree; SDL_GetBasePath answers with that folder for the shim and Fast3D alike.
 *   - Shimmy's capture writes a native crash's record into the app's shimmy_crashes folder, the one
 *     ShimmyCrash uses for Java exceptions. Shimmy's SDL game Activity shows it in
 *     ShimmyCrashReportActivity on the next start. */
#include "android_game.h"
#include "rom_pick.h"
#include "sys/sys_crash.h"
#include "packaging/native/inst.h"
#include "packaging/native/inst_shimmy.h"
#include <SDL3/SDL.h>
#include <android/log.h>
#include <ctype.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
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

static bool file_matches_bytes(const char *path, const void *expected, size_t expected_size) {
    size_t got = 0;
    void *existing = SDL_LoadFile(path, &got);
    if (!existing)
        return false;
    const bool same = (got == expected_size) && (expected_size == 0 || memcmp(existing, expected, expected_size) == 0);
    SDL_free(existing);
    return same;
}

static bool is_safe_component(const char *name) {
    if (!name || !name[0] || strlen(name) >= 64)
        return false;
    for (const char *p = name; *p; ++p) {
        const unsigned char c = (unsigned char)*p;
        if (!(isalnum(c) || c == '-' || c == '_' || c == '.'))
            return false;
    }
    return strcmp(name, ".") != 0 && strcmp(name, "..") != 0;
}

/* Sync one bundled pack directory (assets/packs/<id> files) into <user>/packs/<id>/ if missing or changed. */
static bool sync_one_bundled_pack(const char *user, const char *dump_id) {
    char asset_manifest[INST_PATH], dst_dir[INST_PATH], dst_manifest[INST_PATH];
    if (snprintf(asset_manifest, sizeof asset_manifest, "packs/%s/MANIFEST", dump_id) >=
            (int)sizeof asset_manifest ||
        snprintf(dst_dir, sizeof dst_dir, "%s/packs/%s", user, dump_id) >= (int)sizeof dst_dir ||
        snprintf(dst_manifest, sizeof dst_manifest, "%s/MANIFEST", dst_dir) >=
            (int)sizeof dst_manifest)
        return false;

    size_t manifest_size = 0;
    char *manifest_bytes = SDL_LoadFile(asset_manifest, &manifest_size);
    if (!manifest_bytes || manifest_size == 0) {
        SDL_free(manifest_bytes);
        return false;
    }

    if (!SDL_CreateDirectory(dst_dir)) {
        SDL_free(manifest_bytes);
        return false;
    }

    InstManifest manifest;
    bool ok = inst_manifest_parse(manifest_bytes, &manifest) == 0 && manifest.file_count > 0 &&
              manifest.format == INST_FORMAT && strcmp(manifest.dump, dump_id) == 0 &&
              strcmp(manifest.game, inst_game.game) == 0;
    const bool manifest_same = file_matches_bytes(dst_manifest, manifest_bytes, manifest_size);
    for (size_t i = 0; ok && i < manifest.file_count; ++i) {
        const InstFile *file = &manifest.files[i];
        char asset_file[INST_PATH], dst_file[INST_PATH];
        if (!is_safe_component(file->path) ||
            snprintf(dst_file, sizeof dst_file, "%s/%s", dst_dir, file->path) >= (int)sizeof dst_file ||
            snprintf(asset_file, sizeof asset_file, "packs/%s/%s", dump_id, file->path) >= (int)sizeof asset_file) {
            ok = false;
            break;
        }
        SDL_PathInfo info;
        if (manifest_same && SDL_GetPathInfo(dst_file, &info) && info.type == SDL_PATHTYPE_FILE &&
            (uint64_t)info.size == file->size)
            continue;
        ok = copy_asset(asset_file, dst_file);
    }
    if (ok && !manifest_same)
        ok = write_bytes_atomic(dst_manifest, manifest_bytes, manifest_size);

    SDL_free(manifest_bytes);
    return ok;
}

/* When MonkeyWars.apk was generated by MonkeyWarsInstaller, it embeds extracted packs under
 * assets/packs/ (ROMS + <dump_id>/MANIFEST + slices). Sync them into <user>/packs/ while keeping
 * user saves, settings, and Controller Paks untouched. Returns true if bundled packs are ready. */
static bool sync_bundled_packs(const char *user, bool *present) {
    size_t roms_size = 0;
    char *roms_bytes = SDL_LoadFile("packs/ROMS", &roms_size);
    *present = roms_bytes != NULL;
    if (!roms_bytes || roms_size == 0) {
        SDL_free(roms_bytes);
        return false;
    }

    char packs_dir[INST_PATH], dst_roms[INST_PATH];
    if (snprintf(packs_dir, sizeof packs_dir, "%s/packs", user) >= (int)sizeof packs_dir ||
        snprintf(dst_roms, sizeof dst_roms, "%s/ROMS", packs_dir) >= (int)sizeof dst_roms ||
        !SDL_CreateDirectory(user) || !SDL_CreateDirectory(packs_dir)) {
        SDL_free(roms_bytes);
        return false;
    }

    size_t synced = 0;
    bool ok = true;
    const char *p = roms_bytes;
    const char *end = roms_bytes + roms_size;
    while (p < end) {
        const char *nl = memchr(p, '\n', (size_t)(end - p));
        size_t len = nl ? (size_t)(nl - p) : (size_t)(end - p);
        if (len > 0 && p[len - 1] == '\r')
            --len;
        if (len > 0) {
            if (len >= 64) {
                ok = false;
                break;
            }
            char dump_id[64];
            memcpy(dump_id, p, len);
            dump_id[len] = '\0';
            if (!is_safe_component(dump_id) || !sync_one_bundled_pack(user, dump_id)) {
                ok = false;
                break;
            }
            ++synced;
        }
        p = nl ? nl + 1 : end;
    }

    if (ok && synced > 0 && !file_matches_bytes(dst_roms, roms_bytes, roms_size))
        ok = write_bytes_atomic(dst_roms, roms_bytes, roms_size);

    SDL_free(roms_bytes);
    if (ok && synced > 0) {
        SDL_Log("game: synced %zu bundled pack(s) from APK", synced);
        return true;
    }
    return false;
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
    if (!sync_bundled_packs(user, &present)) {
        if (present) {
            SDL_Log("game: cannot load the bundled packs");
            return 1;
        }
        RomPick rom;
        if (!RomPick_Init(&rom, &inst_game, storage)) {
            SDL_Log("game: cannot prepare game data: %s", rom.message);
            return 1;
        }
        for (unsigned waited = 0; rom.state != ROM_PICK_READY; ++waited) {
            /* Direct debug APK fallback: ask through the document picker when no bundled packs exist. */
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
