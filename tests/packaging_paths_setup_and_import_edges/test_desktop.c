/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The setup callback of inst_shimmy.c: binary placement, upgrades over an older release and
 * refusals. usage: test_desktop WORK_DIR */
#include "packaging/native/inst_shimmy.h"
#include "support.h"

static const uint8_t program[] = "synthetic program bytes";
static const uint8_t settings[] = "seta synthetic 1\n";

static bool install(const InstShimmyPayload *payload, const char *dir, char *err) {
    static const ShimmyGameDescriptor desc = {.id = "monkeywars", .executable_name = "monkeywars"};
    err[0] = '\0';
    return inst_shimmy_install_binary(&desc, dir, err, 1024, (void *)payload);
}

static void binary_placement(void) {
    char err[1024];
    InstShimmyPayload payload = {.game = program,
                                 .game_size = sizeof program,
                                 .defaults = settings,
                                 .defaults_size = sizeof settings};
    const char *dir = folder(path_of("%s/install", work));
    CHECK(!install(NULL, dir, err) && strstr(err, "carries no game program") != NULL);
    InstShimmyPayload empty = payload;
    empty.game_size = 0;
    CHECK(!install(&empty, dir, err));
    CHECK(entries(dir) == 0);

    CHECK(install(&payload, dir, err));
    CHECK(holds(path_of("%s/monkeywars", dir), program, sizeof program));
    CHECK(holds(path_of("%s/default.cfg", dir), settings, sizeof settings));
    struct stat st;
    CHECK(stat(path_of("%s/monkeywars", dir), &st) == 0 && ((unsigned)st.st_mode & 0777U) == 0755U);
    CHECK(stat(path_of("%s/default.cfg", dir), &st) == 0 && ((unsigned)st.st_mode & 0111U) == 0U);
    folder(path_of("%s/software", dir));
    spill_text(path_of("%s/software/opengl32.dll", dir), "older library");
    spill_text(path_of("%s/opengl32.dll", dir), "older library");
    CHECK(install(&payload, dir, err)); /* an upgrade over a release with software OpenGL */
    CHECK(entries(dir) == 2);

    CHECK(!install(&payload, path_of("%s/no_such_folder", work), err) &&
          strstr(err, "Cannot write") != NULL);
    CHECK(!exists(path_of("%s/no_such_folder", work)));

    static char component[301];
    memset(component, 'd', sizeof component - 1);
    CHECK(!install(&payload, path_of("%s/%s", work, component), err) &&
          strstr(err, "Cannot write") != NULL);
    CHECK(!install(&payload, "", err) && err[0] != '\0');

    const char *blocked = folder(path_of("%s/blocked", work));
    spill_text(path_of("%s/software", blocked), "x");
    CHECK(!install(&payload, blocked, err) && err[0] != '\0');
    CHECK(holds(path_of("%s/software", blocked), "x", 1));

    payload.defaults = NULL;
    const char *bare = folder(path_of("%s/bare", work));
    CHECK(install(&payload, bare, err) && entries(bare) == 1);

    static const uint8_t server[] = "synthetic server bytes";
    payload.server = server;
    CHECK(!install(&payload, bare, err) && strstr(err, "empty server program") != NULL);
    CHECK(entries(bare) == 1);
    payload.server_size = sizeof server;
    CHECK(install(&payload, bare, err) && entries(bare) == 2);
    CHECK(holds(path_of("%s/monkeywars_server", bare), server, sizeof server));
    CHECK(stat(path_of("%s/monkeywars_server", bare), &st) == 0 &&
          ((unsigned)st.st_mode & 0777U) == 0755U);
    const char *taken = folder(path_of("%s/taken", work));
    folder(path_of("%s/monkeywars_server", taken));
    CHECK(!install(&payload, taken, err) && strstr(err, "Cannot write") != NULL);
}

int main(int argc, char **argv) {
    work_open(argc, argv, "desktop");
    binary_placement();
    work_close();
    return 0;
}
