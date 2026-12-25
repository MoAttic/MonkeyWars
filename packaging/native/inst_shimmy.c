/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "packaging/native/inst_shimmy.h"
#include "packaging/native/inst_icon.h"
#include "packaging/native/inst_layout.h"
#include "packaging/native/inst_version.h"
#include "shimmy/desktop.h"
#include "shimmy/render.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

extern const uint8_t inst_m_png_data[];
extern const size_t inst_m_png_size;

static struct {
    bool styled;
    uint8_t *rgba;
    uint8_t *png;
    size_t png_size;
} glow_icon;

static void style_icon(void) {
    if (glow_icon.styled)
        return;
    glow_icon.styled = true;
    uint8_t *m = NULL;
    int w = 0, h = 0;
    if (!shimmy_png_decode(inst_m_png_data, inst_m_png_size, &m, &w, &h))
        return;
    glow_icon.rgba = inst_icon_glow_rgba(m, w, h, INST_SHIMMY_ICON_SIZE);
    free(m);
    if (glow_icon.rgba)
        glow_icon.png =
            inst_icon_encode_png(glow_icon.rgba, INST_SHIMMY_ICON_SIZE, INST_SHIMMY_ICON_SIZE,
                                 INST_SHIMMY_ICON_SIZE * 4, &glow_icon.png_size);
}

const uint8_t *inst_shimmy_icon_rgba(int *size) {
    style_icon();
    if (size)
        *size = glow_icon.rgba ? INST_SHIMMY_ICON_SIZE : 0;
    return glow_icon.rgba;
}

const uint8_t *inst_shimmy_icon_png(size_t *size) {
    style_icon();
    if (size)
        *size = glow_icon.png ? glow_icon.png_size : 0;
    return glow_icon.png;
}

const char *const inst_shimmy_preserved[] = {
    "roms", "games", "overrides", "mods", "config", "saves", "logs",
};
const size_t inst_shimmy_preserved_count =
    sizeof inst_shimmy_preserved / sizeof inst_shimmy_preserved[0];

void inst_shimmy_describe(const InstGame *game, const char *version, ShimmyGameDescriptor *desc) {
    memset(desc, 0, sizeof *desc);
    desc->id = game->package;
    desc->title = game->product;
    desc->version = version;
    desc->executable_name = game->game;
    desc->accent_rgb = INST_SHIMMY_ACCENT;
    desc->media_label = "Game ROMs";
    desc->media_filter = "*.z64;*.n64;*.v64;*.rom;*.bin;*.zip";
    desc->preserved_user_paths = inst_shimmy_preserved;
    desc->preserved_user_path_count = inst_shimmy_preserved_count;
    desc->issue_url = INST_SHIMMY_ISSUE_URL;
    desc->support_url = INST_SHIMMY_SUPPORT_URL;
    desc->installer_icon_png = inst_shimmy_icon_png(&desc->installer_icon_png_size);
    desc->game_icon_png = desc->installer_icon_png;
    desc->game_icon_png_size = desc->installer_icon_png_size;
    desc->multi_media = true;
    desc->roms_inbox = true;
}

void inst_shimmy_setup(ShimmyGameDescriptor *desc, const InstShimmyPayload *payload) {
    desc->multi_media = true;
    desc->validate_media = inst_shimmy_validate_media;
    desc->extract_media_set = inst_shimmy_extract_media_set;
    desc->install_binary = payload ? inst_shimmy_install_binary : NULL;
    desc->userdata = (void *)payload;
}

static const char *leaf(const char *path) {
    const char *name = path;
    for (const char *p = path; *p; p++)
        if (*p == '/' || *p == '\\')
            name = p + 1;
    return name;
}

/* Loads a ROM the setup lays as a pack. False with the cause in err otherwise. */
static bool load_pack_rom(InstRom *rom, const char *path, char *err, size_t err_cap) {
    const InstRomClass kind = inst_rom_load(rom, &inst_game, path);
    if ((kind == INST_ROM_SUPPORTED || kind == INST_ROM_UNSUPPORTED) && inst_ragewars_pack_supported(rom->dump))
        return true;
    snprintf(err, err_cap, "%.200s is not a supported ROM. %.700s", leaf(path),
             kind == INST_ROM_SUPPORTED || kind == INST_ROM_UNSUPPORTED ? "Select a different version."
                                                                       : rom->message);
    inst_rom_free(rom);
    return false;
}

bool inst_shimmy_validate_media(const char *path, char *edition_key, size_t edition_key_cap, char *edition_label,
                                size_t edition_label_cap, char *err, size_t err_cap, void *userdata) {
    (void)userdata;
    InstRom rom;
    if (!load_pack_rom(&rom, path, err, err_cap))
        return false;
    snprintf(edition_key, edition_key_cap, "%s", rom.dump->id);
    snprintf(edition_label, edition_label_cap, "%s", rom.dump->label);
    inst_rom_free(&rom);
    return true;
}

static bool write_file(const char *path, const uint8_t *bytes, size_t size, bool executable, char *err,
                       size_t err_cap);

/* Thin installer staging: validates each selected ROM (magic/SHA-256) and copies it directly into
 * <USER_DIR>/roms/ (or <stage_dir>/roms/ when staging into an explicit target), doing ZERO heavy asset
 * extraction in the installer. MoTech unpacks the ROM into games/ragewars/<edition>.pk3 on first launch. */
bool inst_shimmy_extract_media_set(const char *const *paths, size_t path_count, const char *stage_dir,
                                   ShimmyProgressFn progress_cb, void *progress_userdata, char *err, size_t err_cap,
                                   void *userdata) {
    (void)userdata;
    if (!path_count || path_count > INST_LAYOUT_LIMIT || inst_game.dump_count > INST_LAYOUT_LIMIT) {
        snprintf(err, err_cap, "Choose between 1 and %d ROM files.", INST_LAYOUT_LIMIT);
        return false;
    }
    char roms_dir[INST_PATH];
    if (snprintf(roms_dir, sizeof roms_dir, "%s/roms", stage_dir) >= (int)sizeof roms_dir ||
        !shimmy_desktop_mkdir_p(roms_dir, err, err_cap)) {
        if (!err[0])
            snprintf(err, err_cap, "Cannot prepare the ROM inbox folder in %.400s.", stage_dir);
        return false;
    }
    const InstDump *seen[INST_LAYOUT_LIMIT];
    size_t seen_count = 0;
    for (size_t i = 0; i < path_count; ++i) {
        InstRom rom;
        if (!load_pack_rom(&rom, paths[i], err, err_cap))
            return false;
        bool dup = false;
        for (size_t k = 0; k < seen_count; ++k)
            if (seen[k] == rom.dump)
                dup = true;
        if (dup) {
            inst_rom_free(&rom);
            continue;
        }
        seen[seen_count++] = rom.dump;
        if (progress_cb) {
            char stage[160];
            snprintf(stage, sizeof stage, "Copying %s to ROM inbox...", rom.dump->label);
            progress_cb((int)((i * 100u) / path_count), stage, progress_userdata);
        }
        char dst[INST_PATH];
        if (snprintf(dst, sizeof dst, "%s/%s.z64", roms_dir, rom.dump->id) >= (int)sizeof dst) {
            inst_rom_free(&rom);
            snprintf(err, err_cap, "ROM destination path too long.");
            return false;
        }
        bool ok = write_file(dst, rom.bytes, rom.size, false, err, err_cap);
        inst_rom_free(&rom);
        if (!ok)
            return false;
    }
    if (progress_cb)
        progress_cb(100, "ROMs queued for first launch.", progress_userdata);
    return true;
}

/* Writes bytes to path through path.tmp renamed into place. */
static bool write_file(const char *path, const uint8_t *bytes, size_t size, bool executable, char *err,
                       size_t err_cap) {
    char tmp[INST_PATH];
    if (snprintf(tmp, sizeof tmp, "%s.tmp", path) >= (int)sizeof tmp) {
        snprintf(err, err_cap, "Path too long: %.400s", path);
        return false;
    }
    FILE *f = fopen(tmp, "wb");
    bool ok = f && fwrite(bytes, 1, size, f) == size;
    if (f && fclose(f))
        ok = false;
#ifndef _WIN32
    if (ok && executable && chmod(tmp, 0755))
        ok = false;
#else
    (void)executable;
    if (ok)
        (void)remove(path); /* rename does not replace an existing file on Windows */
#endif
    if (ok && rename(tmp, path))
        ok = false;
    if (!ok) {
        (void)remove(tmp);
        snprintf(err, err_cap, "Cannot write %.400s: %.100s", path, strerror(errno));
    }
    return ok;
}

const char *const inst_shimmy_superseded[] = {
    "dxil.dll",
    "libdlclose-skip.dll",
    "libgallium_wgl.dll",
    "libspirv_to_dxil.dll",
    "opengl32.dll",
    "opengl32sw.dll",
    INST_SHIMMY_SUPERSEDED_DIR "/libgallium_wgl.dll",
    INST_SHIMMY_SUPERSEDED_DIR "/opengl32.dll",
};
const size_t inst_shimmy_superseded_count = sizeof inst_shimmy_superseded / sizeof inst_shimmy_superseded[0];

/* Deletes the superseded files of install_dir, then their folder when it is empty. A folder that holds something else is
 * the player's and stays. */
static bool remove_superseded(const char *install_dir, char *err, size_t err_cap) {
    char path[INST_PATH];
    for (size_t i = 0; i < inst_shimmy_superseded_count; i++) {
        if (snprintf(path, sizeof path, "%s/%s", install_dir, inst_shimmy_superseded[i]) >= (int)sizeof path) {
            snprintf(err, err_cap, "Install folder path too long: %.400s", install_dir);
            return false;
        }
        if (remove(path) && errno != ENOENT) {
            snprintf(err, err_cap, "Cannot delete the old file %.400s: %.100s", path, strerror(errno));
            return false;
        }
    }
    if (snprintf(path, sizeof path, "%s/%s", install_dir, INST_SHIMMY_SUPERSEDED_DIR) >= (int)sizeof path) {
        snprintf(err, err_cap, "Install folder path too long: %.400s", install_dir);
        return false;
    }
    if (rmdir(path) && errno != ENOENT && errno != ENOTEMPTY && errno != EEXIST) {
        snprintf(err, err_cap, "Cannot delete the old folder %.400s: %.100s", path, strerror(errno));
        return false;
    }
    return true;
}

bool inst_shimmy_install_binary(const ShimmyGameDescriptor *desc, const char *install_dir, const char *edition_key,
                                char *err, size_t err_cap, void *userdata) {
    (void)edition_key;
    const InstShimmyPayload *payload = userdata;
    char path[INST_PATH];
    if (!payload || !payload->game || !payload->game_size) {
        snprintf(err, err_cap, "This setup carries no game program.");
        return false;
    }
    if (!shimmy_desktop_clean_binary_path(desc, install_dir, path, sizeof path)) {
        snprintf(err, err_cap, "Install folder path too long: %.400s", install_dir);
        return false;
    }
    if (!write_file(path, payload->game, payload->game_size, true, err, err_cap))
        return false;
    const struct {
        const char *name;
        const uint8_t *bytes;
        size_t size;
    } files[] = {{"default.cfg", payload->defaults, payload->defaults_size}};
    for (size_t i = 0; i < sizeof files / sizeof files[0]; i++) {
        if (!files[i].bytes)
            continue;
        if (snprintf(path, sizeof path, "%s/%s", install_dir, files[i].name) >= (int)sizeof path) {
            snprintf(err, err_cap, "Install folder path too long: %.400s", install_dir);
            return false;
        }
        if (!write_file(path, files[i].bytes, files[i].size, false, err, err_cap))
            return false;
    }
    return remove_superseded(install_dir, err, err_cap);
}

/* package_version.cmake writes a prerelease as 1.0.0~beta.1 for Debian ordering. Shimmy reads
 * SemVer "-". */
static void semver(const char *in, char *out, size_t cap) {
    snprintf(out, cap, "%s", in ? in : "");
    char *tilde = strchr(out, '~');
    if (tilde)
        *tilde = '-';
}

const ShimmyGameDescriptor *inst_shimmy_game(void) {
    static char version[128];
    static ShimmyGameDescriptor desc;
    if (!desc.id) {
        semver(inst_build_version, version, sizeof version);
        inst_shimmy_describe(&inst_game, version, &desc);
    }
    return &desc;
}

static const char *effective_user_override(const char *option) {
    if (option && option[0])
        return option;
    const char *launcher_data = getenv("RECOMPLAUNCHER_DATA");
    return (launcher_data && launcher_data[0]) ? launcher_data : NULL;
}

int inst_shimmy_user_dir(const char *option, char *out, size_t capacity, char *err, size_t err_size) {
    const char *effective = effective_user_override(option);
    if (effective) {
        if (!inst_user_dir(out, capacity, effective, NULL))
            return 0;
        snprintf(err, err_size, "user folder refused: %s: give a shorter folder", effective);
        return -1;
    }
    ShimmyPaths paths;
    if (!shimmy_paths_resolve(inst_shimmy_game(), &paths, err, err_size))
        return -1;
    if (!inst_user_dir(out, capacity, NULL, paths.user_dir))
        return 0;
    snprintf(err, err_size, "user folder refused: %s: install to a shorter folder", paths.user_dir);
    return -1;
}

bool inst_shimmy_paths(const char *option, ShimmyPaths *paths, char *err, size_t err_size) {
    const char *effective = effective_user_override(option);
    if (!shimmy_paths_resolve(inst_shimmy_game(), paths, err, err_size)) {
        if (!effective)
            return false;
        memset(paths, 0, sizeof *paths);
    }
    if (!effective)
        return true;
    char user[INST_PATH];
    if (inst_user_dir(user, sizeof user, effective, NULL) ||
        snprintf(paths->user_dir, sizeof paths->user_dir, "%s", user) >= (int)sizeof paths->user_dir ||
        snprintf(paths->crash_dir, sizeof paths->crash_dir, "%s/" SHIMMY_CRASH_DIR_NAME, user) >=
            (int)sizeof paths->crash_dir) {
        snprintf(err, err_size, "user folder refused: %s: give a shorter folder", effective);
        return false;
    }
    return true;
}

ShimmyVersionSummary inst_shimmy_compare(const char *installed, const char *target) {
    char a[128], b[128];
    semver(installed, a, sizeof a);
    semver(target, b, sizeof b);
    return shimmy_compare_versions(a, b);
}

bool inst_shimmy_clean_shortcut(const char *binary_path, char *err, size_t err_size) {
    char cause[160] = "";
    if (shimmy_desktop_validate_clean_exec(binary_path, cause, sizeof cause))
        return true;
    if (err && err_size)
        snprintf(err, err_size,
                 "shortcut refused: %s: choose an install folder without quotes or shell symbols",
                 cause);
    return false;
}
