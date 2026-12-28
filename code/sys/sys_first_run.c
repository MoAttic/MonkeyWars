/* SPDX-License-Identifier: GPL-3.0-or-later */
/* First-run install screen (native resolution SDF text, see sys_prepack.c) + SDL3 file dialog. */
#include "sys/sys_first_run.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_dialog.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "packaging/native/inst.h"
#include "sys/sys_prepack.h"
#include "sys/sys_public.h"

/* ---- Native OS file picker (SDL_ShowOpenFileDialog) ---- */

/* Held by the picking call and by the dialog callback. SDL may answer after the call gave up on a quit, so the state
 * lives on the heap and the last of the two frees it. */
typedef struct {
    atomic_bool done;
    atomic_int owners;
    bool ok;
    char path[4096];
} PickState;

static void pick_release(PickState *st)
{
    if (atomic_fetch_sub(&st->owners, 1) == 1) SDL_free(st);
}

static void SDLCALL on_dialog_done(void *userdata, const char *const *filelist, int filter)
{
    (void)filter;
    PickState *st = (PickState *)userdata;
    if (filelist && filelist[0] && filelist[0][0]) {
        /* A cut path names another file, so it is refused. */
        const int length = snprintf(st->path, sizeof st->path, "%s", filelist[0]);
        st->ok = length >= 0 && (size_t)length < sizeof st->path;
        if (!st->ok) (void)fprintf(stderr, "dialog: the picked path is too long\n");
    } else if (!filelist) {
        (void)fprintf(stderr, "dialog: the file picker failed: %s\n", SDL_GetError());
    }
    atomic_store(&st->done, true);
    pick_release(st);
}

static atomic_bool dialogs_refused;

void Sys_DialogsRefuse(bool refuse)
{
    atomic_store(&dialogs_refused, refuse);
}

#ifdef SDL_PLATFORM_ANDROID
/* Copies the document behind a content URI to the app cache and puts that path in path. */
static bool copy_content_uri(char *path, size_t cap, const char *extension)
{
    if (strncmp(path, "content://", 10) != 0) return true;
    size_t size = 0;
    void *data = SDL_LoadFile(path, &size);
    const char *cache = data ? SDL_GetAndroidCachePath() : nullptr;
    bool ok = false;
    if (cache) {
        if (size >= 4 && memcmp(data, "PK\3\4", 4) == 0) extension = "zip";
        const int length = snprintf(path, cap, "%s/picked-%" SDL_PRIu64 ".%s", cache, SDL_GetTicksNS(), extension);
        ok = length >= 0 && (size_t)length < cap && SDL_SaveFile(path, data, size);
    }
    if (!ok) (void)fprintf(stderr, "dialog: cannot copy the picked file: %s\n", SDL_GetError());
    SDL_free(data);
    return ok;
}
#endif

static bool pick_file_dialog(const SDL_DialogFileFilter *filters, int filter_count, const char *extension, bool save,
                             char *out_path, size_t out_cap)
{
    if (!out_path || !out_cap) return false;
    out_path[0] = '\0';
    if (atomic_load(&dialogs_refused)) {
        (void)fprintf(stderr, "dialog: the file picker is refused by %s\n", "com_noDialog");
        return false;
    }

    PickState *st = SDL_calloc(1, sizeof *st);
    if (!st) return false;
    atomic_init(&st->done, false);
    atomic_init(&st->owners, 2);
    if (save)
        SDL_ShowSaveFileDialog(on_dialog_done, st, Sys_Window(), filters, filter_count, nullptr);
    else
        SDL_ShowOpenFileDialog(on_dialog_done, st, Sys_Window(), filters, filter_count, nullptr, false);

    while (!atomic_load(&st->done)) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_EVENT_QUIT) {
                /* The quit goes back on the queue: the caller's own event loop ends the run. */
                if (!SDL_PushEvent(&ev)) (void)fprintf(stderr, "dialog: the quit was lost: %s\n", SDL_GetError());
                pick_release(st);
                return false;
            }
        }
        SDL_Delay(10);
    }
#ifdef SDL_PLATFORM_ANDROID
    /* A chosen save target is written through its own URI. There is nothing to copy from it. */
    if (st->ok && !save) st->ok = copy_content_uri(st->path, sizeof st->path, extension);
#else
    (void)extension;
#endif
    const size_t length = strlen(st->path);
    const bool picked = st->ok && length < out_cap;
    if (picked) memcpy(out_path, st->path, length + 1);
    else if (st->ok) (void)fprintf(stderr, "dialog: the picked path does not fit %zu bytes\n", out_cap);
    pick_release(st);
    return picked;
}

bool Sys_PickRomDialog(char *out_path, size_t out_cap)
{
    static const SDL_DialogFileFilter filters[] = {
        {"Game ROMs", "z64;v64;n64;rom;bin;zip"},
        {"All files", "*"},
    };
    return pick_file_dialog(filters, 2, "rom", false, out_path, out_cap);
}

bool Sys_PickControllerPakDialog(char *out_path, size_t out_cap)
{
    static const SDL_DialogFileFilter filters[] = {
        {"N64 Controller Pak", "mpk;pak;n64;dex"},
        {"All files", "*"},
    };
    return pick_file_dialog(filters, 2, "mpk", false, out_path, out_cap);
}

bool Sys_SaveControllerPakDialog(char *out_path, size_t out_cap)
{
    static const SDL_DialogFileFilter filters[] = {
        {"N64 Controller Pak", "mpk"},
    };
    return pick_file_dialog(filters, 1, "mpk", true, out_path, out_cap);
}

void Sys_RomSerial(const InstDump *dump, char *out, size_t cap)
{
    const char code = dump->cart && strlen(dump->cart) == 4 ? dump->cart[3] : '\0';
    const char *region = "UNK";
    if (code == 'E') region = "USA";
    else if (code == 'P' || code == 'X') region = "EUR";
    else if (code == 'D') region = "NOE";
    (void)snprintf(out, cap, "NUS-%s-%s", dump->cart ? dump->cart : "", region);
}

/* The supported versions as two columns whose lines pair up: the catalog name and which version it is. The name already
 * says USA, so its label drops the word. */
typedef struct {
    char names[512];
    char labels[512];
} VersionList;

static bool version_list(const InstDump *dumps, size_t count, VersionList *out)
{
    size_t names = 0, labels = 0;
    *out = (VersionList){0};
    for (size_t i = 0; i < count; ++i) {
        if (!dumps[i].supported) continue;
        char serial[SYS_ROM_SERIAL_MAX];
        Sys_RomSerial(&dumps[i], serial, sizeof serial);
        const char *label = strncmp(dumps[i].label, "USA ", 4) == 0 ? dumps[i].label + 4 : dumps[i].label;
        const int n = snprintf(out->names + names, sizeof out->names - names, "%s%s", names ? "\n" : "", serial);
        const int l = snprintf(out->labels + labels, sizeof out->labels - labels, "%s%s", labels ? "\n" : "", label);
        if (n < 0 || l < 0 || (size_t)n >= sizeof out->names - names || (size_t)l >= sizeof out->labels - labels)
            return false;
        names += (size_t)n;
        labels += (size_t)l;
    }
    return names > 0;
}

#ifndef SDL_PLATFORM_ANDROID
/* Takes the window out of fullscreen before the picker can open. left says it was fullscreen. */
static bool leave_fullscreen(bool *left)
{
    Sys_DisplayInfo info;
    *left = Sys_GetDisplayInfo(&info) && info.fullscreen;
    if (!*left) return true;
    if (!Sys_SetFullscreen(false)) {
        (void)fprintf(stderr, "install: the window cannot leave fullscreen: %s\n", SDL_GetError());
        return false;
    }
    (void)SDL_SyncWindow(Sys_Window());
    return true;
}
#endif

/* Shows the screen until a ROM imports or the player leaves. */
static Sys_FirstRunResult prompt_until_imported(const VersionList *versions, char *notice, size_t notice_cap,
                                                Sys_FirstRunImportFn import_fn, void *ctx)
{
    for (;;) {
        const SysPrepackScreen screen = {
            .install = true,
            .title = "Turok: Rage Wars",
            .body = "Select your ROM file to install and play.",
            .list_title = "Supported versions",
            .detail = versions->names,
            .aside = versions->labels,
            .notice = notice[0] ? notice : nullptr,
            .primary = "Click to install Rage Wars",
        };
        const SysPrepackAction action = Sys_PrepackShow(&screen);
        if (action == SYS_PREPACK_NONE) return SYS_FIRST_RUN_FAILED;
        if (action != SYS_PREPACK_PRIMARY) return SYS_FIRST_RUN_LEFT;

        char picked[4096] = "";
        if (!Sys_PickRomDialog(picked, sizeof picked)) continue;
        char err[512] = "";
        if (import_fn(picked, err, sizeof err, ctx)) return SYS_FIRST_RUN_IMPORTED;
        Sys_PrepackAscii(notice, notice_cap, err[0] ? err : "Unrecognized or unsupported ROM");
    }
}

Sys_FirstRunResult Sys_FirstRunPromptRom(const InstDump *dumps, size_t dump_count, const char *initial_notice,
                                         Sys_FirstRunImportFn import_fn, void *ctx)
{
    if (!dumps || !import_fn) return SYS_FIRST_RUN_FAILED;

    VersionList versions;
    if (!version_list(dumps, dump_count, &versions)) {
        (void)fprintf(stderr, "install: the supported versions do not fit the screen's text\n");
        return SYS_FIRST_RUN_FAILED;
    }
    char notice[512] = "";
    if (initial_notice && initial_notice[0]) Sys_PrepackAscii(notice, sizeof notice, initial_notice);

#ifndef SDL_PLATFORM_ANDROID
    bool was_fullscreen = false;
    if (!leave_fullscreen(&was_fullscreen)) return SYS_FIRST_RUN_FAILED;
#endif
    const Sys_FirstRunResult result = prompt_until_imported(&versions, notice, sizeof notice, import_fn, ctx);
#ifndef SDL_PLATFORM_ANDROID
    if (result == SYS_FIRST_RUN_IMPORTED && was_fullscreen && !Sys_SetFullscreen(true))
        (void)fprintf(stderr, "install: the window cannot return to fullscreen: %s\n", SDL_GetError());
#endif
    return result;
}
