/* SPDX-License-Identifier: GPL-3.0-or-later */
/* inst_setup.c, built with its main and Shimmy's wizard renamed (CMakeLists.txt): what Setup hands
 * the wizard, and the install of its embedded payload. usage: test_setup WORK_DIR */
#include "packaging/native/inst_shimmy.h"
#include "support.h"

#define GAME_TEXT "synthetic setup game"
#define DEFAULTS_TEXT "seta synthetic 1"

/* The two blobs the real build embeds. Their _end symbols are placed by the linker
 * (CMakeLists.txt), which holds the same lengths. */
const unsigned char rage_setup_game[] = GAME_TEXT;
const unsigned char rage_setup_defaults[] = DEFAULTS_TEXT;
_Static_assert(sizeof rage_setup_game == 20 + 1 && sizeof rage_setup_defaults == 16 + 1,
               "the linker's blob lengths");

int packaging_edges_setup_main(int argc, char **argv);
int packaging_edges_installer_main(const ShimmyGameDescriptor *desc, int argc, char **argv);

static int wizard_runs;

int packaging_edges_installer_main(const ShimmyGameDescriptor *desc, int argc, char **argv) {
    wizard_runs++;
    CHECK(argc == 1 && !strcmp(argv[0], "setup"));
    CHECK(desc->validate_media == inst_shimmy_validate_media);
    CHECK(desc->extract_media_set == inst_shimmy_extract_media_set);
    CHECK(desc->install_binary == inst_shimmy_install_binary && desc->userdata != NULL);
    const InstShimmyPayload *payload = desc->userdata;
    CHECK(payload->game_size == strlen(GAME_TEXT) &&
          payload->defaults_size == strlen(DEFAULTS_TEXT));
    CHECK(payload->software == NULL && payload->software_count == 0);

    char err[512] = "";
    const char *dir = folder(path_of("%s/install", work));
    CHECK(desc->install_binary(desc, dir, "us-rev1", err, sizeof err, desc->userdata));
    CHECK(holds(path_of("%s/%s", dir, desc->executable_name), GAME_TEXT, strlen(GAME_TEXT)));
    CHECK(holds(path_of("%s/default.cfg", dir), DEFAULTS_TEXT, strlen(DEFAULTS_TEXT)));
    CHECK(entries(dir) == 2);
    return 7;
}

int main(int argc, char **argv) {
    work_open(argc, argv, "setup");
    static char name[] = "setup";
    char *args[] = {name, NULL};
    CHECK(packaging_edges_setup_main(1, args) == 7); /* the wizard's exit code is Setup's */
    CHECK(wizard_runs == 1);
    work_close();
    return 0;
}
