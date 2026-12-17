/* SPDX-License-Identifier: GPL-3.0-or-later */
/* libmwinstaller.so: the MonkeyWars N64 ROM callbacks of Shimmy's Android installer (shimmy/android_jni.h). The
 * installer packs the stage under assets/ of the generated MonkeyWars.apk, so the packs land at assets/packs/, where
 * android_game.c reads them. */
#include "android_installer.h"
#include <shimmy/android_jni.h>

static int validate(const char *media_path, ShimmyAndroidValidation *out) {
    AndroidInstallerRomInfo info;
    if (!AndroidInstaller_InspectRom(&inst_game, media_path, &info, out->error, sizeof out->error))
        return 0;
    shimmy_android_error(out->edition_key, sizeof out->edition_key, "%s", info.id);
    shimmy_android_error(out->edition_label, sizeof out->edition_label, "%s", info.label);
    return 1;
}

static int extract(ShimmyAndroidExtractJob *job) {
    if (!shimmy_android_progress(job->progress, 5, "Checking your ROMs"))
        return 0;
    AndroidInstallerResult result;
    if (!AndroidInstaller_PrepareStage(&inst_game, job->media_paths, job->media_count, job->stage_dir, &result,
                                       job->error, sizeof job->error))
        return 0;
    return shimmy_android_progress(job->progress, 100, "Game packs ready");
}

/* The game APK's launcher icon: the Frag Tag monkey face (sprite 507) of the first ROM. */
static int icon(ShimmyAndroidIcon *icon) {
    return AndroidInstaller_IconPng(&inst_game, icon->media_paths, icon->media_count, &icon->png, &icon->png_size);
}

SHIMMY_ANDROID_EXTRACTOR(validate, extract, icon)
