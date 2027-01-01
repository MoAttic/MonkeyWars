/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "packaging/native/inst_shimmy.h"
#include "packaging/native/inst_icon.h"
#include "packaging/native/inst_portable.h"
#include "packaging/native/inst_register.h"
#include "packaging/native/inst_upgrade.h"
#include "packaging/native/inst_version.h"
#include "qcommon/com_opaque.h"
#include "shimmy/desktop.h"
#include "shimmy/render.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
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

/* The folder of portable play is kept in a standard install too: a setup that leaves portable mode moves nothing out of it. */
const char *const inst_shimmy_preserved[] = {
    "roms",   "games", "overrides", "mods",    "packs",           "downloads",
    "config", "saves", "logs",      "crashes", INST_PORTABLE_USER,
};
const size_t inst_shimmy_preserved_count =
    sizeof inst_shimmy_preserved / sizeof inst_shimmy_preserved[0];

/* Whether an ending is one of a list, in any case. */
static bool is_listed(const char *ending, const char *const *list, size_t count) {
    for (size_t i = 0; i < count; i++)
        if (!strcasecmp(ending, list[i]))
            return true;
    return false;
}

/* ShimmyPlayerImageFn: a cartridge dump or disc image by its ending, in any case. A raw disc track ends in .bin as game
 * data may, and an archive may hold a ROM or anything else, so those endings count only under a roms folder. */
static bool is_player_image(const char *rel_path, void *userdata) {
    (void)userdata;
    static const char *const anywhere[] = {".z64", INST_ROM_EXT_LE, ".v64", ".rom", ".iso", ".cue", ".chd", ".gdi", ".img"};
    static const char *const in_roms[] = {".bin", ".zip", ".7z", ".rar"};
    const char *dot = strrchr(rel_path, '.');
    if (!dot)
        return false;
    if (is_listed(dot, anywhere, sizeof anywhere / sizeof anywhere[0]))
        return true;
    const bool under_roms = !strncmp(rel_path, "roms/", 5) || strstr(rel_path, "/roms/");
    return under_roms && is_listed(dot, in_roms, sizeof in_roms / sizeof in_roms[0]);
}

void inst_shimmy_describe(const InstGame *game, const char *version, ShimmyGameDescriptor *desc) {
    memset(desc, 0, sizeof *desc);
    desc->id = game->package;
    desc->title = game->product;
    desc->version = version;
    desc->executable_name = game->game;
    desc->accent_rgb = INST_SHIMMY_ACCENT;
    desc->preserved_user_paths = inst_shimmy_preserved;
    desc->preserved_user_path_count = inst_shimmy_preserved_count;
    desc->is_player_image = is_player_image;
    desc->issue_url = INST_SHIMMY_ISSUE_URL;
    desc->support_url = INST_SHIMMY_SUPPORT_URL;
    desc->installer_icon_png = inst_shimmy_icon_png(&desc->installer_icon_png_size);
    desc->game_icon_png = desc->installer_icon_png;
    desc->game_icon_png_size = desc->installer_icon_png_size;
}

void inst_shimmy_setup(ShimmyGameDescriptor *desc, const InstShimmyPayload *payload) {
    desc->install_binary = payload ? inst_shimmy_install_binary : NULL;
    desc->userdata = Com_Opaque(payload);
}

/* Writes a new file of exactly these bytes. errno tells why it could not. */
static bool put_bytes(const char *path, const uint8_t *bytes, size_t size) {
    FILE *f = fopen(path, "wb");
    bool ok = f && fwrite(bytes, 1, size, f) == size;
    if (f && fclose(f))
        ok = false;
    return ok;
}

/* Writes bytes to path through path.tmp renamed into place. */
static bool write_file(const char *path, const uint8_t *bytes, size_t size, bool executable, char *err,
                       size_t err_cap) {
    char tmp[INST_PATH];
    if (snprintf(tmp, sizeof tmp, "%s.tmp", path) >= (int)sizeof tmp) {
        snprintf(err, err_cap, "Path too long: %.400s", path);
        return false;
    }
    bool ok = put_bytes(tmp, bytes, size);
#ifndef _WIN32
    if (ok && executable && chmod(tmp, 0755))
        ok = false;
#else
    (void)executable;
    if (ok && remove(path) && errno != ENOENT) /* rename does not replace an existing file on Windows */
        ok = false;
#endif
    if (ok && rename(tmp, path))
        ok = false;
    if (!ok) {
        snprintf(err, err_cap, "Cannot write %.400s: %.100s", path, strerror(errno));
        if (remove(tmp) && errno != ENOENT)
            fprintf(stderr, "installer: cannot delete %s: %s\n", tmp, strerror(errno));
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
    if (rmdir(path)) {
        const bool kept = errno == ENOTEMPTY || errno == EEXIST; /* it holds a file of the player */
        if (!kept && errno != ENOENT) {
            snprintf(err, err_cap, "Cannot delete the old folder %.400s: %.100s", path, strerror(errno));
            return false;
        }
    }
    return true;
}

/* Clears what an earlier release left in the install and user folders. */
static bool upgrade_earlier(const ShimmyGameDescriptor *desc, const char *install_dir, char *err, size_t err_cap) {
    static ShimmyPaths paths;
    ShimmyPathEnv env;
    shimmy_paths_env_current(&env);
    return shimmy_paths_resolve_with(desc, install_dir, &env, &paths, err, err_cap) &&
           inst_upgrade_carry(install_dir, paths.user_dir, err, err_cap) &&
           inst_upgrade_remove_base(install_dir, paths.user_dir, err, err_cap);
}

/* What follows the program files: the leftovers of earlier releases go and the uninstaller is written. */
static bool finish_install(const ShimmyGameDescriptor *desc, const char *install_dir, char *err, size_t err_cap) {
    if (!remove_superseded(install_dir, err, err_cap) || !upgrade_earlier(desc, install_dir, err, err_cap))
        return false;
    return inst_register_install(desc, install_dir, err, err_cap);
}

bool inst_shimmy_install_binary(const ShimmyGameDescriptor *desc, const char *install_dir, char *err, size_t err_cap, void *userdata) {
    const InstShimmyPayload *payload = userdata;
    char path[INST_PATH];
    if (!payload || !payload->game || !payload->game_size) {
        snprintf(err, err_cap, "This setup carries no game program.");
        return false;
    }
    if (payload->server && !payload->server_size) {
        snprintf(err, err_cap, "This setup carries an empty server program.");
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
    if (payload->server) {
        if (snprintf(path, sizeof path, "%s/%s_server", install_dir, desc->executable_name) >= (int)sizeof path) {
            snprintf(err, err_cap, "Install folder path too long: %.400s", install_dir);
            return false;
        }
        if (!write_file(path, payload->server, payload->server_size, true, err, err_cap))
            return false;
    }
    return finish_install(desc, install_dir, err, err_cap);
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
