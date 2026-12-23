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

typedef struct {
    atomic_bool done;
    bool ok;
    char path[4096];
} PickState;

static void SDLCALL on_dialog_done(void *userdata, const char *const *filelist, int filter)
{
    (void)filter;
    PickState *st = (PickState *)userdata;
    if (filelist && filelist[0] && filelist[0][0]) {
        snprintf(st->path, sizeof st->path, "%s", filelist[0]);
        st->ok = true;
    } else {
        st->ok = false;
    }
    atomic_store(&st->done, true);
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
        fprintf(stderr, "dialog: the file picker is refused by %s\n", "com_noDialog");
        return false;
    }

    PickState st = {0};
    atomic_store(&st.done, false);
    SDL_ShowOpenFileDialog(on_dialog_done, &st, Sys_Window(), filters, filter_count, nullptr, false);

    while (!atomic_load(&st.done)) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_EVENT_QUIT) return false;
        }
        SDL_Delay(10);
    }
    if (!st.ok || !st.path[0]) return false;
    snprintf(out_path, out_cap, "%s", st.path);
    return true;
}

bool Sys_PickRomDialog(char *out_path, size_t out_cap)
{
    static const SDL_DialogFileFilter filters[] = {
        {"N64 ROMs", "z64;v64;n64;rom;bin;zip"},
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
        snprintf(folder, sizeof folder, "%s/roms", shown);
    }
    char notice[512] = "";
    if (initial_notice && initial_notice[0]) Sys_PrepackAscii(notice, sizeof notice, initial_notice);

    for (;;) {
        const SysPrepackScreen screen = {
            .title = "MonkeyWars needs your game data",
            .body = "No Turok Rage Wars pack is installed yet. Choose your N64 ROM file to extract it now, "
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
