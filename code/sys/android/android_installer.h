/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef ANDROID_INSTALLER_H
#define ANDROID_INSTALLER_H
/* Native ROM verification, multi-ROM pack staging and the Sprite 507 launcher icon for Shimmy's Android installer
 * (android_installer_jni.c). Pure C with no JNI dependency so host unit tests can exercise the same code paths. */
#include "packaging/native/inst.h"
#include "packaging/native/inst_layout.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    char id[64];
    char label[128];
    char sha256[65];
} AndroidInstallerRomInfo;

typedef struct {
    size_t dump_count;
    char ids_csv[512];
    char labels_csv[1024];
} AndroidInstallerResult;

/* Validates a single staged ROM file against the game's supported pack dumps. */
bool AndroidInstaller_InspectRom(const InstGame *game, const char *rom_path,
                                 AndroidInstallerRomInfo *out, char *err, size_t err_size);

/* Verifies one or more staged ROM files and stages their verified packs into <stage_dir>/packs/. */
bool AndroidInstaller_PrepareStage(const InstGame *game, const char *const *rom_paths,
                                   size_t rom_count, const char *stage_dir, AndroidInstallerResult *out,
                                   char *err, size_t err_size);

/* The Frag Tag monkey face (sprite 507) of the first ROM that holds it, as a malloc'd 256x256 PNG. */
bool AndroidInstaller_IconPng(const InstGame *game, const char *const *rom_paths, size_t rom_count,
                              unsigned char **png, size_t *png_size);

#endif /* ANDROID_INSTALLER_H */
