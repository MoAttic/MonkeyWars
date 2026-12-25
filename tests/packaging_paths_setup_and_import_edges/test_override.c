/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The environment override of the user folder, which inst_shimmy.c hands to inst_paths.c.
 * usage: test_override WORK_DIR */
#include "packaging/native/inst_shimmy.h"
#include "support.h"

static void environment_override(void) {
    char out[INST_PATH], err[512];
    const char *launcher = path_of("%s/launcher/", work);
    const char *option = path_of("%s/option", work);
    CHECK(setenv("RECOMPLAUNCHER_DATA", launcher, 1) == 0);
    CHECK(inst_shimmy_user_dir(NULL, out, sizeof out, err, sizeof err) == 0);
    CHECK(!strcmp(out, path_of("%s/launcher", work)));
    CHECK(inst_shimmy_user_dir("", out, sizeof out, err, sizeof err) == 0);
    CHECK(!strcmp(out, path_of("%s/launcher", work)));
    CHECK(inst_shimmy_user_dir(option, out, sizeof out, err, sizeof err) == 0 &&
          !strcmp(out, option));
    CHECK(inst_shimmy_user_dir(long_path(INST_PATH), out, sizeof out, err, sizeof err) == -1);
    CHECK(strstr(err, "user folder refused") != NULL);

    static ShimmyPaths paths;
    CHECK(inst_shimmy_paths(NULL, &paths, err, sizeof err));
    CHECK(!strcmp(paths.user_dir, path_of("%s/launcher", work)));
    CHECK(!strncmp(paths.crash_dir, path_of("%s/launcher/", work), strlen(work) + 10));
    CHECK(inst_shimmy_paths(option, &paths, err, sizeof err) && !strcmp(paths.user_dir, option));
    err[0] = '\0';
    CHECK(!inst_shimmy_paths(long_path(INST_PATH), &paths, err, sizeof err));
    CHECK(strstr(err, "user folder refused") != NULL);
    CHECK(unsetenv("RECOMPLAUNCHER_DATA") == 0);
}

int main(int argc, char **argv) {
    work_open(argc, argv, "override");
    CHECK(setenv("HOME", work, 1) == 0 && setenv("XDG_DATA_HOME", work, 1) == 0);
    environment_override();
    work_close();
    return 0;
}
