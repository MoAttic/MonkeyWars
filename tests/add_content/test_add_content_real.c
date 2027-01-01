/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module A real cartridge added as a player adds it: marked, known by its digest, extracted by the real library and moved into the
 * packs. The environment variable RAGE_ADD_CONTENT_ROM names it, and without one the test skips. A cancel in the middle comes first and
 * leaves nothing. usage: test_add_content_real WORK_DIR
 */
#include <stdio.h>

#include "content_disk.h"
#include "packaging/native/inst_content.h"

enum { SKIPPED = 77 };

/** Marks the ROM and has it read. */
static MoTechInstaller *read_rom(const InstContent *content, const char *rom) {
    MoTechInstaller *installer = nullptr;
    Test_Check(motech_installer_create(inst_content_config(content), &installer) == MOTECH_OK, "the installer opens");
    Test_Check(motech_installer_mark(installer, rom) == MOTECH_OK, "the ROM is marked");
    press_first_button(installer);
    finish(installer);
    return installer;
}

static MoTechRomState state_of(const MoTechInstaller *installer) {
    MoTechInstallerRom at = {0};
    Test_Check(motech_installer_rom(installer, 0, &at) == MOTECH_OK, "the ROM");
    (void)printf("%s: state %d %s\n", at.edition ? at.edition->title : at.path, (int)at.state, at.reason);
    return at.state;
}

/** Installs one step at a time, as the frames of the game do. */
static void install(MoTechInstaller *installer) {
    size_t steps = 0;
    press_first_button(installer);
    for (; motech_installer_busy(installer); ++steps)
        Test_Check(motech_installer_step(installer) == MOTECH_OK, "a step");
    (void)printf("installed in %zu steps\n", steps);
}

int main(int argc, char **argv) {
    enum { STEPS_BEFORE_CANCEL = 50 };
    const char *rom = getenv("RAGE_ADD_CONTENT_ROM");
    Test_Check(argc == 2, "usage: test_add_content_real WORK_DIR");
    if (!rom || !rom[0])
        return SKIPPED;
    disk_start(argv[1]);
    const MoTechDigest before = digest_of(rom);
    const InstContentSetup setup = {.game = &inst_game, .user = disk_user};
    InstContent *content = inst_content_open(&setup);
    Test_Check(content != nullptr, "the editions");

    MoTechInstaller *installer = read_rom(content, rom);
    Test_Check(state_of(installer) == MOTECH_ROM_NEW, "the ROM is known and new");
    press_first_button(installer);
    for (int i = 0; i < STEPS_BEFORE_CANCEL && motech_installer_busy(installer); ++i)
        Test_Check(motech_installer_step(installer) == MOTECH_OK, "a step");
    motech_installer_destroy(installer);

    installer = read_rom(content, rom);
    Test_Check(state_of(installer) == MOTECH_ROM_NEW, "a cancel leaves it new");
    install(installer);
    Test_Check(state_of(installer) == MOTECH_ROM_ADDED, "the ROM is added");
    motech_installer_destroy(installer);
    installer = read_rom(content, rom);
    Test_Check(state_of(installer) == MOTECH_ROM_INSTALLED, "and installed from then on");
    motech_installer_destroy(installer);
    inst_content_close(content);
    const MoTechDigest after = digest_of(rom);
    Test_Check(motech_pack_digest_equal(&before, &after), "the ROM was not changed");
    return 0;
}
