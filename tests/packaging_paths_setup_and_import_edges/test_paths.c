/* SPDX-License-Identifier: GPL-3.0-or-later */
/* inst_paths.c: refusals of the user tree and log rotation. usage: test_paths WORK_DIR */
#include "support.h"

#include <errno.h>

static void user_dir_forms(void) {
    char out[INST_PATH];
    CHECK(inst_user_dir(out, sizeof out, "/a//b///", "/unused") == 0 && !strcmp(out, "/a/b"));
    CHECK(inst_user_dir(out, sizeof out, "", "/r/") == 0 && !strcmp(out, "/r"));
    CHECK(inst_user_dir(out, sizeof out, "/", NULL) == 0 && !strcmp(out, "/"));
    CHECK(inst_user_dir(out, sizeof out, "C:\\", NULL) == 0 && !strcmp(out, "C:\\"));
    CHECK(inst_user_dir(out, sizeof out, "\\\\srv\\share\\", NULL) == 0 &&
          !strcmp(out, "\\\\srv\\share"));
    CHECK(inst_user_dir(out, sizeof out, "/tmp/x/\"\"", NULL) == 0 && !strcmp(out, "/tmp/x"));
    CHECK(inst_user_dir(out, sizeof out, "\"/q\"", NULL) == 0 && !strcmp(out, "\"/q\""));
    CHECK(inst_user_dir(out, sizeof out, NULL, NULL) == -1);
    CHECK(inst_user_dir(out, sizeof out, "", "") == -1);
    CHECK(inst_user_dir(out, 4, "/abc", NULL) == -1);
    CHECK(inst_user_dir(out, 5, "/abc", NULL) == 0 && !strcmp(out, "/abc"));
    CHECK(inst_user_dir(out, sizeof out, long_path(INST_PATH), NULL) == -1);
    CHECK(inst_user_dir(out, sizeof out, NULL, long_path(INST_PATH)) == -1);
}

static void program_base(void) {
    char out[INST_PATH];
    errno = 0;
    CHECK(inst_program_base(out, sizeof out, NULL, false) == -1 && errno == ENAMETOOLONG);
    CHECK(inst_program_base(out, sizeof out, "", true) == -1);
    CHECK(inst_program_base(out, sizeof out, long_path(INST_PATH), true) == -1);
    CHECK(inst_program_base(out, 6, "/program", false) == -1);

    const char *program = path_of("%s/absent/parents/program", work);
    CHECK(inst_program_base(out, sizeof out, program, false) == 0 &&
          !strcmp(out, path_of("%s/base", program)));
    CHECK(!exists(out));
    CHECK(inst_program_base(out, sizeof out, program, true) == 0 && exists(out));
    CHECK(inst_program_base(out, sizeof out, program, true) == 0);

    const char *file = path_of("%s/program_is_a_file", work);
    spill_text(file, "x");
    errno = 0;
    CHECK(inst_program_base(out, sizeof out, file, true) == -1 && errno == ENOTDIR);
}

static void user_tree(void) {
    static const char *const children[] = {"roms",      "games",  "overrides", "mods",  "packs",
                                           "downloads", "config", "saves",     "cache", "logs",
                                           "crashes"};
    const char *user = path_of("%s/missing/parents/user", work);
    CHECK(inst_user_prepare(user) == 0);
    CHECK(entries(user) == sizeof children / sizeof children[0]);
    for (size_t i = 0; i < sizeof children / sizeof children[0]; ++i)
        CHECK(exists(path_of("%s/%s", user, children[i])));
    CHECK(inst_user_prepare(user) == 0); /* a second run changes nothing */

    CHECK(inst_user_prepare_game(user, NULL) == 0 && inst_user_prepare_game(user, "") == 0);
    CHECK(entries(path_of("%s/games", user)) == 0);
    CHECK(inst_user_prepare_game(user, "ragewars") == 0);
    CHECK(exists(path_of("%s/games/ragewars", user)) &&
          exists(path_of("%s/overrides/ragewars", user)) &&
          exists(path_of("%s/saves/ragewars", user)));

    spill_text(path_of("%s/saves/blocked", user), "x");
    errno = 0;
    CHECK(inst_user_prepare_game(user, "blocked") == -1 && errno == ENOTDIR);
    errno = 0;
    CHECK(inst_user_prepare_game(user, long_path(300) + 1) == -1 && errno == ENAMETOOLONG);

    const char *file = path_of("%s/user_is_a_file", work);
    spill_text(file, "x");
    errno = 0;
    CHECK(inst_user_prepare(file) == -1 && errno == ENOTDIR);
    CHECK(inst_user_prepare(path_of("%s/below", file)) == -1);
    CHECK(inst_user_prepare_game(file, "ragewars") == -1);
    CHECK(holds(file, "x", 1));

    const char *half = folder(path_of("%s/half", work));
    spill_text(path_of("%s/config", half), "x");
    CHECK(inst_user_prepare(half) == -1);

    errno = 0;
    CHECK(inst_user_prepare(long_path(INST_PATH)) == -1 && errno == ENAMETOOLONG);

    if (geteuid() != 0) { /* root writes through any mode */
        const char *locked = folder(path_of("%s/locked", work));
        CHECK(chmod(locked, 0500) == 0);
        errno = 0;
        CHECK(inst_user_prepare(path_of("%s/user", locked)) == -1 && errno == EACCES);
        errno = 0;
        CHECK(inst_user_prepare(locked) == -1 && errno == EACCES);
        CHECK(chmod(locked, 0700) == 0);
        CHECK(entries(locked) == 0);
    }
}

static void log_rotation(void) {
    const char *logs = folder(path_of("%s/logs", work));
    inst_log_rotate(logs, "game", 3); /* nothing to rotate */
    CHECK(entries(logs) == 0);

    static const char *const runs[] = {"run1", "run2", "run3", "run4", "run5"};
    for (size_t i = 0; i < sizeof runs / sizeof runs[0]; ++i) {
        inst_log_rotate(logs, "game", 3);
        spill_text(path_of("%s/game.log", logs), runs[i]);
    }
    CHECK(entries(logs) == 4);
    CHECK(holds(path_of("%s/game.log", logs), "run5", 4));
    CHECK(holds(path_of("%s/game.1.log", logs), "run4", 4));
    CHECK(holds(path_of("%s/game.2.log", logs), "run3", 4));
    CHECK(holds(path_of("%s/game.3.log", logs), "run2", 4));

    inst_log_rotate(logs, "game", 0);
    inst_log_rotate(logs, "game", -4);
    inst_log_rotate(long_path(INST_PATH), "game", 3);
    CHECK(holds(path_of("%s/game.log", logs), "run5", 4) && entries(logs) == 4);

    inst_log_rotate(logs, "game", 1);
    CHECK(!exists(path_of("%s/game.log", logs)));
    CHECK(holds(path_of("%s/game.1.log", logs), "run5", 4));
    CHECK(holds(path_of("%s/game.3.log", logs), "run2", 4));
}

int main(int argc, char **argv) {
    work_open(argc, argv, "paths");
    user_dir_forms();
    program_base();
    user_tree();
    log_rotation();
    work_close();
    return 0;
}
