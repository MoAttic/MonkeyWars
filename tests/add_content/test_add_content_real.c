/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module A real cartridge added as a player adds it: marked, known by its digest, extracted by the real library and moved into the
 * packs. The environment variable RAGE_ADD_CONTENT_ROM names it, and without one the test skips. A cancel in the middle comes first and
 * leaves nothing. usage: test_add_content_real WORK_DIR
 */
#include <stdio.h>
#include <time.h>

#include "content_disk.h"
#include "packaging/native/inst_content.h"

enum { SKIPPED = 77 };

static double now(void) {
    struct timespec at = {0};
    (void)clock_gettime(CLOCK_MONOTONIC, &at);
    return (double)at.tv_sec + 1e-9 * (double)at.tv_nsec;
}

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

/** Installs and measures the longest step, which a frame of the game waits for. */
static void install(MoTechInstaller *installer) {
    double longest = 0.0;
    size_t steps = 0;
    const double began = now();
    press_first_button(installer);
    for (; motech_installer_busy(installer); ++steps) {
        const double start = now();
        Test_Check(motech_installer_step(installer) == MOTECH_OK, "a step");
        const double took = now() - start;
        longest = took > longest ? took : longest;
    }
    (void)printf("installed in %.1f s and %zu steps, the longest %.1f ms\n", now() - began, steps, 1e3 * longest);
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
    const double cancelled = now();
    motech_installer_destroy(installer);
    (void)printf("cancelled in %.2f s\n", now() - cancelled);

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
