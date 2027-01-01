/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A user folder on the disk for the tests of ADD CONTENT, and an installer that is driven with keys alone. */
#ifndef CONTENT_DISK_H
#define CONTENT_DISK_H

#include <stdlib.h>
#include <string.h>

#include "motech/fs.h"
#include "motech/installer.h"
#include "motech/pack.h"
#include "motech/status.h"
#include "packaging/native/inst.h"
#include "test_check.h"
#include "test_text.h"

enum { DISK_PATHS = 8, DISK_READ_MOST = 64 << 20 };

static char disk_user[INST_PATH];

/** A path below the user folder. It lives for the next DISK_PATHS calls. */
static inline const char *under(const char *rel) {
    static char path[DISK_PATHS][INST_PATH];
    static unsigned next;
    char *out = path[next++ % DISK_PATHS];
    Test_Text(out, INST_PATH, "%s/%s", disk_user, rel);
    return out;
}

/** Empties the user folder and makes the tree of the game in it. */
static inline void disk_start(const char *folder) {
    const MoTechFs *fs = motech_fs_host();
    Test_Text(disk_user, sizeof disk_user, "%s", folder);
    Test_Check(fs->remove_all(fs->self, folder) == MOTECH_OK, "the work folder is emptied");
    Test_Check(!inst_user_prepare_game(folder, inst_game_id(&inst_game)), "the user folder is made");
}

static inline bool there(const char *rel) {
    const MoTechFs *fs = motech_fs_host();
    return fs->kind(fs->self, under(rel)) != MOTECH_FS_MISSING;
}

/** Hashes a file piece by piece, since a disc is larger than the memory. */
static inline MoTechDigest digest_of(const char *path) {
    static uint8_t piece[1 << 20];
    MoTechDigestStream stream;
    MoTechDigest digest = {0};
    FILE *file = fopen(path, "rb");
    Test_Check(file != nullptr, path);
    motech_pack_digest_start(&stream);
    for (size_t held; (held = fread(piece, 1, sizeof piece, file)) > 0;)
        motech_pack_digest_add(&stream, piece, held);
    Test_Check(!ferror(file), path);
    Test_Close(file);
    motech_pack_digest_end(&stream, &digest);
    return digest;
}

static inline void put(const char *path, const void *data, size_t size) {
    const MoTechFs *fs = motech_fs_host();
    Test_Check(fs->write(fs->self, path, data, size) == MOTECH_OK, path);
}

/** Copies a file. */
static inline void copy(const char *from, const char *to) {
    const MoTechFs *fs = motech_fs_host();
    void *data = nullptr;
    size_t size = 0;
    Test_Check(fs->read(fs->self, from, DISK_READ_MOST, &data, &size) == MOTECH_OK, from);
    put(to, data, size);
    free(data);
}

static inline void key(MoTechInstaller *installer, MoTechInsetInput input) {
    Test_Check(motech_installer_input(installer, input) == MOTECH_OK, "a key is taken");
}

/** Presses the first button under the list, which checks the marked files and installs the chosen ones. */
static inline void press_first_button(MoTechInstaller *installer) {
    enum { PAST_THE_END = 40 };
    for (int i = 0; i < PAST_THE_END; ++i)
        key(installer, MOTECH_INSET_DOWN);
    for (int i = 0; i < MOTECH_INSET_MAX_BUTTONS; ++i)
        key(installer, MOTECH_INSET_LEFT);
    key(installer, MOTECH_INSET_ACCEPT);
}

/** Runs the work to its end. */
static inline void finish(MoTechInstaller *installer) {
    while (motech_installer_busy(installer))
        Test_Check(motech_installer_step(installer) == MOTECH_OK, "a step");
}

#endif
