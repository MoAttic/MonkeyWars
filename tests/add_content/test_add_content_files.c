/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The file table that the mounted packs lend the engine (pack_plugin.c): it moves a file on the disk, never one of a pack, and
 * says that the disk is full. usage: test_add_content_files FIXTURES WORK_DIR
 */
#include "assets/pack_plugin.h"
#include "content_disk.h"
#include "packaging/native/tests/pack_made.h"

static const MoTechFs *s_lent; /* the table that the mount gave the engine last */
static MoTechFs s_disk;        /* the real disk, which the test can fill up */
static bool s_full;

void real_set_fs(MoTechVfs *vfs, const MoTechFs *fs) __asm__("__real_motech_vfs_set_fs");
void stub_set_fs(MoTechVfs *vfs, const MoTechFs *fs) __asm__("__wrap_motech_vfs_set_fs");
const MoTechFs *real_host(void) __asm__("__real_motech_fs_host");
const MoTechFs *stub_host(void) __asm__("__wrap_motech_fs_host");

void stub_set_fs(MoTechVfs *vfs, const MoTechFs *fs) {
    if (fs)
        s_lent = fs;
    real_set_fs(vfs, fs);
}

static int full_write(void *self, const char *path, const void *data, size_t size) {
    return s_full ? MOTECH_ERR_FULL : real_host()->write(self, path, data, size);
}

const MoTechFs *stub_host(void) {
    s_disk = *real_host();
    s_disk.write = full_write;
    return &s_disk;
}

int main(int argc, char **argv) {
    Test_Check(argc == 3, "usage: test_add_content_files FIXTURES WORK_DIR");
    disk_start(argv[2]);
    pack_made(disk_user, "us-rev1", PACK_US_REV1, nullptr, nullptr, 0);
    MoTechVfs *vfs = motech_vfs_create();
    Test_Check(vfs && Pack_MountGame(vfs, disk_user, "ragewars", nullptr) == MOTECH_OK && s_lent, "the packs mount");
    const MoTechFs *fs = s_lent;
    Test_Check(fs->move && fs->write_private, "every call of the table is set");

    const char *from = under("cache/new.txt"), *to = under("cache/old.txt");
    Test_Check(fs->write(fs->self, to, "old", 3) == MOTECH_OK && fs->write(fs->self, from, "newer", 5) == MOTECH_OK, "two files");
    Test_Check(fs->move(fs->self, from, to) == MOTECH_OK && !there("cache/new.txt"), "a file moves over another one");
    void *data = nullptr;
    size_t size = 0;
    Test_Check(fs->read(fs->self, to, 64, &data, &size) == MOTECH_OK && size == 5 && !memcmp(data, "newer", 5), "with its bytes");
    free(data);
    Test_Check(fs->move(fs->self, from, to) == MOTECH_ERR_NOT_FOUND, "a file that is gone is told");
    Test_Check(fs->move(fs->self, "@vfs/pack.json", to) == MOTECH_ERR_INVALID && fs->move(fs->self, to, "@vfs/a.txt") == MOTECH_ERR_INVALID,
               "no file moves out of a pack or into one");
    Test_Check(there("cache/old.txt"), "a refused move changes nothing");

    s_full = true;
    Test_Check(fs->write(fs->self, to, "x", 1) == MOTECH_ERR_FULL, "a full disk is told as one");
    Pack_Unmount(vfs);
    motech_vfs_destroy(vfs);
    return 0;
}
