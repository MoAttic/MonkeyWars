/* SPDX-License-Identifier: GPL-3.0-or-later */
/* First-run missing-pack prepack screen (native resolution SDF text, see sys_prepack.c) + SDL3 file dialog. */
#include "sys/sys_first_run.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_dialog.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

static bool pick_file_dialog(const SDL_DialogFileFilter *filters, int filter_count, char *out_path, size_t out_cap)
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
    return pick_file_dialog(filters, 2, out_path, out_cap);
}

bool Sys_PickControllerPakDialog(char *out_path, size_t out_cap)
{
    static const SDL_DialogFileFilter filters[] = {
        {"N64 Controller Pak", "mpk;pak;n64;dex"},
        {"All files", "*"},
    };
    return pick_file_dialog(filters, 2, out_path, out_cap);
}

bool Sys_FirstRunPromptRom(const char *user_dir, const char *initial_notice, Sys_FirstRunImportFn import_fn, void *ctx)
{
    if (!import_fn) return false;

    char folder[1024] = "";
    if (user_dir && user_dir[0]) {
        char shown[900];
        Sys_PrepackAscii(shown, sizeof shown, user_dir);
        (void)snprintf(folder, sizeof folder, "%s/roms", shown);
    }
    char notice[512] = "";
    if (initial_notice && initial_notice[0]) Sys_PrepackAscii(notice, sizeof notice, initial_notice);

    for (;;) {
        const SysPrepackScreen screen = {
            .title = "MonkeyWars needs your game data",
            .body = "No Turok Rage Wars pack is installed yet. Choose your ROM file to extract it now, "
                    "or drop your ROM files into your roms folder:",
            .detail = folder[0] ? folder : nullptr,
            .notice = notice[0] ? notice : nullptr,
            .primary = "Select ROM",
            .secondary = "Quit",
            .hint = "Enter, click or A to select    Esc or B to quit",
        };
        const SysPrepackAction act = Sys_PrepackShow(&screen);
        if (act != SYS_PREPACK_PRIMARY) return false;

        char picked[4096] = "";
        if (!Sys_PickRomDialog(picked, sizeof picked)) continue;
        char err[512] = "";
        if (import_fn(picked, err, sizeof err, ctx)) return true;
        Sys_PrepackAscii(notice, sizeof notice, err[0] ? err : "Unrecognized or unsupported ROM");
    }
}
