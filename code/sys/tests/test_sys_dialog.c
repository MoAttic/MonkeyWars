/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The native file pickers: while com_noDialog refuses them they return false at once and never reach the OS dialog, and
 * once allowed again they open it. The SDL dialog call is wrapped, so no desktop portal is needed. */
#include <SDL3/SDL.h>
#include <SDL3/SDL_dialog.h>
#include <stdio.h>
#include <string.h>

#include "sys/sys_first_run.h"
#include "sys/sys_prepack.h"
#include "sys/sys_public.h"

static int failures;
static int dialog_calls;
static const char *answer;

static void check(bool ok, const char *what) {
    if (!ok) {
        fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

/* The wrapped SDL call: counts the dialogs and answers like a user who picked answer, or cancelled when it is null. */
void __wrap_SDL_ShowOpenFileDialog(SDL_DialogFileCallback callback, void *userdata, SDL_Window *window,
                                   const SDL_DialogFileFilter *filters, int nfilters, const char *default_location,
                                   bool allow_many) {
    (void)window;
    (void)filters;
    (void)nfilters;
    (void)default_location;
    (void)allow_many;
    ++dialog_calls;
    const char *const picked[] = {answer, nullptr};
    const char *const none[] = {nullptr};
    callback(userdata, answer ? picked : none, -1);
}

/* The window and the prepack screen the picker file links against, which these checks never reach. */
SDL_Window *Sys_Window(void) { return nullptr; }
void Sys_PrepackAscii(char *out, size_t capacity, const char *text) {
    snprintf(out, capacity, "%s", text);
}
SysPrepackAction Sys_PrepackShow(const SysPrepackScreen *screen) {
    (void)screen;
    return SYS_PREPACK_SECONDARY;
}

int main(void) {
    char path[256] = "stale";
    answer = "/tmp/pick.z64";

    Sys_DialogsRefuse(true);
    check(!Sys_PickRomDialog(path, sizeof path) && !path[0] && dialog_calls == 0, "a refused ROM picker opens no dialog");
    strcpy(path, "stale");
    check(!Sys_PickControllerPakDialog(path, sizeof path) && !path[0] && dialog_calls == 0,
          "a refused pak picker opens no dialog");

    Sys_DialogsRefuse(false);
    check(Sys_PickRomDialog(path, sizeof path) && !strcmp(path, "/tmp/pick.z64") && dialog_calls == 1,
          "an allowed ROM picker opens the dialog and returns the pick");
    answer = nullptr;
    check(!Sys_PickControllerPakDialog(path, sizeof path) && dialog_calls == 2, "a cancelled pick is false");

    Sys_DialogsRefuse(true);
    check(!Sys_PickRomDialog(path, sizeof path) && dialog_calls == 2, "refusing again stops the dialog again");

    if (failures)
        fprintf(stderr, "%d checks failed\n", failures);
    else
        puts("sys dialog: all checks passed");
    return failures ? 1 : 0;
}
