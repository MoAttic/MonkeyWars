/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Verifies MonkeyWars links Shimmy's Linux X11 backend with runtime dlopen of libX11.so.6 and
 * keeps Wayland first in the default backend selection order. */
#include "packaging/native/inst_shimmy.h"
#include "qcommon/com_format.h"
#include "shimmy/linux_backend.h"

#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int g_failures;

static void check(bool cond, const char *msg) {
    if (!cond) {
        (void)fprintf(stderr, "FAIL: %s\n", msg);
        g_failures++;
    }
}

int main(void) {
    ShimmyLinuxBackendCandidate cands[SHIMMY_LINUX_MAX_CANDIDATES];
    const size_t n = shimmy_linux_default_candidates(cands, SHIMMY_LINUX_MAX_CANDIDATES);
    check(n == 2, "default Linux backend order has two candidates");
    check(n >= 1 && cands[0].name && strcmp(cands[0].name, "wayland") == 0,
          "Wayland is the first Linux display candidate");
    check(n >= 2 && cands[1].name && strcmp(cands[1].name, "x11") == 0,
          "X11 is the second Linux display candidate");

    char err[1024] = "";
    const ShimmyLinuxBackend *x11 = cands[1].acquire(cands[1].ctx, err, sizeof err);
    check(x11 != NULL, err[0] ? err : "X11 backend acquires libX11.so.6 via dlopen");
    if (x11) {
        check(x11->name && strcmp(x11->name, "x11") == 0, "acquired backend is named x11");
        check(x11->open && x11->wait_fd && x11->prepare_wait && x11->dispatch && x11->present &&
                  x11->parent_handle && x11->close && x11->set_clipboard,
              "X11 backend exports all dialog and wizard operations");
        cands[1].release(cands[1].ctx);
    }

    char runtime_dir[256];
    Com_Text(runtime_dir, sizeof runtime_dir, "/tmp/mw_x11_backend_%ld", (long)getpid());
    if (mkdir(runtime_dir, 0700) != 0 && errno != EEXIST) {
        (void)fprintf(stderr, "FAIL: mkdir %s: %s\n",runtime_dir, strerror(errno));
        return 1;
    }
    setenv("XDG_RUNTIME_DIR", runtime_dir, 1);
    setenv("WAYLAND_DISPLAY", "mw-absent-wayland-socket", 1);
    unsetenv("WAYLAND_SOCKET");
    unsetenv("DISPLAY");

    char chosen[64] = "";
    err[0] = '\0';
    const int rc =
        shimmy_linux_run_with(inst_shimmy_game(), cands, n, chosen, sizeof chosen, err, sizeof err);
    check(rc != 0, "missing Wayland and X11 displays fail cleanly");
    check(chosen[0] == '\0', "no backend is reported as chosen when none opened");
    check(strstr(err, "wayland:") != NULL, "error names the Wayland attempt first");
    check(strstr(err, "x11: cannot open X display (DISPLAY is unset)") != NULL,
          "X11 fallback resolved libX11.so.6 via dlopen and attempted XOpenDisplay");

    (void)rmdir(runtime_dir);
    if (g_failures == 0) {
        puts("test_x11_backend: ok");
        return 0;
    }
    (void)fprintf(stderr, "test_x11_backend: %d failures\n", g_failures);
    return 1;
}
