/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_TEST_PACK_H
#define UI_TEST_PACK_H

#include <stdio.h>
#include <stdlib.h>

#include "motech/fs.h"
#include "motech/pack.h"
#include "../steel_pack.h"

#ifndef UI_ASSET_DIR
#error "UI_ASSET_DIR names code/assets/ui"
#endif

/**
 * Loads the steel cap pack from the asset directory through a real VFS.
 * @behavior Mounts code/assets/ui as one layer and calls SteelPack_Load. Stops the test with a message on failure.
 * @invariant The VFS lives until the process ends.
 */
static inline void ui_test_pack_load(void)
{
    MoTechVfs *vfs = motech_vfs_create();
    motech_vfs_set_fs(vfs, motech_fs_posix());
    if (!vfs || motech_vfs_add_layer(vfs, "ui", UI_ASSET_DIR) != MOTECH_OK) {
        fprintf(stderr, "FAIL: the asset directory does not mount\n");
        exit(EXIT_FAILURE);
    }
    const int status = SteelPack_Load(vfs);
    if (status != MOTECH_OK) {
        fprintf(stderr, "FAIL: the steel cap pack did not load, status %d\n", status);
        exit(EXIT_FAILURE);
    }
}

#endif
