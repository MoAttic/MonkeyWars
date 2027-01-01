/* SPDX-License-Identifier: GPL-3.0-or-later */
#define _XOPEN_SOURCE 700
#include "packaging/native/inst_upgrade.h"
#include "packaging/native/inst.h"
#include "qcommon/com_seat.h"
#include "shimmy/desktop.h"
#include <dirent.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>
#ifdef _WIN32
#include <windows.h>
#endif

enum { SPARE_NAMES = 1000, CHUNK = 4096 };

static bool fail(char *err, size_t cap, const char *what, const char *path) {
    snprintf(err, cap, "%s %.400s: %.100s", what, path, strerror(errno));
    return false;
}

static bool join(char out[INST_PATH], const char *folder, const char *name) {
    const int n = snprintf(out, INST_PATH, "%s/%s", folder, name);
    if (n > 0 && n < INST_PATH)
        return true;
    errno = ENAMETOOLONG;
    return false;
}

static bool is_file(const char *path) {
    struct stat st;
    return !stat(path, &st) && S_ISREG(st.st_mode);
}

/* A folder that is no link or junction. */
static bool is_own_folder(const char *path) {
#ifdef _WIN32
    const DWORD attributes = GetFileAttributesA(path);
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) &&
           !(attributes & FILE_ATTRIBUTE_REPARSE_POINT);
#else
    struct stat st;
    return !lstat(path, &st) && S_ISDIR(st.st_mode);
#endif
}

static bool same_bytes(const char *a, const char *b) {
    FILE *left = fopen(a, "rb");
    FILE *right = left ? fopen(b, "rb") : NULL;
    bool same = left && right;
    while (same) {
        uint8_t x[CHUNK], y[CHUNK];
        const size_t got = fread(x, 1, sizeof x, left);
        same = fread(y, 1, sizeof y, right) == got && !memcmp(x, y, got);
        if (got < sizeof x)
            break;
    }
    same = same && !ferror(left) && !ferror(right);
    if (left && fclose(left))
        same = false;
    if (right && fclose(right))
        same = false;
    return same;
}

bool inst_upgrade_copy_file(const char *from, const char *to) {
    FILE *in = fopen(from, "rb");
    FILE *out = in ? fopen(to, "wb") : NULL;
    bool ok = in && out;
    while (ok) {
        uint8_t bytes[CHUNK];
        const size_t got = fread(bytes, 1, sizeof bytes, in);
        ok = fwrite(bytes, 1, got, out) == got && !ferror(in);
        if (got < sizeof bytes)
            break;
    }
    if (out && fclose(out))
        ok = false;
    if (in && fclose(in))
        ok = false;
    return ok;
}

/* Copies through a temporary file, reads the copy back and only then deletes the source. Works across drives. */
static bool move_file(const char *from, const char *to, char *err, size_t cap) {
    char tmp[INST_PATH];
    const int n = snprintf(tmp, sizeof tmp, "%s.tmp", to);
    if (n <= 0 || n >= (int)sizeof tmp) {
        errno = ENAMETOOLONG;
        return fail(err, cap, "Cannot move", from);
    }
    const bool moved = inst_upgrade_copy_file(from, tmp) && same_bytes(from, tmp) && !rename(tmp, to);
    if (!moved) {
        const bool refused = fail(err, cap, "Cannot move", from);
        if (remove(tmp) && errno != ENOENT)
            (void)fprintf(stderr, "installer: cannot delete %s: %s\n", tmp, strerror(errno));
        return refused;
    }
    return !remove(from) || fail(err, cap, "Cannot delete", from);
}

/* Moves a file into folder under its own name, or under the next free "<stem>-<n><ending>". A file there with the same
 * bytes makes the source a duplicate, which is deleted. */
static bool shelve(const char *from, const char *folder, const char *stem, const char *ending, char *err, size_t cap) {
    for (int n = 1; n <= SPARE_NAMES; ++n) {
        char name[INST_PATH], to[INST_PATH];
        const int wrote = n == 1 ? snprintf(name, sizeof name, "%s%s", stem, ending)
                                 : snprintf(name, sizeof name, "%s-%d%s", stem, n, ending);
        if (wrote <= 0 || wrote >= (int)sizeof name || !join(to, folder, name))
            return fail(err, cap, "Cannot move", from);
        if (access(to, F_OK))
            return move_file(from, to, err, cap);
        if (same_bytes(from, to))
            return !remove(from) || fail(err, cap, "Cannot delete", from);
    }
    errno = EEXIST;
    return fail(err, cap, "No free name for", from);
}

static bool migrate_pak(const char *from, const char *saves, char *err, size_t cap) {
    char canonical[INST_PATH];
    if (!join(canonical, saves, COM_PAK_FIRST))
        return fail(err, cap, "Cannot move", from);
    if (!shimmy_desktop_mkdir_p(saves, err, cap))
        return false;
    if (access(canonical, F_OK))
        return move_file(from, canonical, err, cap);
    if (same_bytes(from, canonical))
        return !remove(from) || fail(err, cap, "Cannot delete", from);
    return shelve(from, saves, "controller-pak", ".mpk", err, cap);
}

bool inst_upgrade_carry(const char *install_dir, const char *user_dir, char *err, size_t err_cap) {
    char saves[INST_PATH];
    if (!join(saves, user_dir, "saves"))
        return fail(err, err_cap, "Cannot use", user_dir);
    const char *const roots[] = {install_dir, user_dir};
    for (size_t i = 0; i < sizeof roots / sizeof roots[0]; ++i) {
        char pak[INST_PATH];
        if (!join(pak, roots[i], INST_UPGRADE_ROOT_PAK))
            return fail(err, err_cap, "Cannot use", roots[i]);
        if (is_file(pak) && !migrate_pak(pak, saves, err, err_cap))
            return false;
    }
    char shaders[INST_PATH];
    if (!join(shaders, install_dir, INST_UPGRADE_STALE_SHADERS))
        return fail(err, err_cap, "Cannot use", install_dir);
    return !remove(shaders) || errno == ENOENT || fail(err, err_cap, "Cannot delete", shaders);
}

static bool is_cartridge_dump(const char *name) {
    static const char *const endings[] = {".z64", INST_ROM_EXT_LE, ".v64", ".rom"};
    const char *dot = strrchr(name, '.');
    for (size_t i = 0; dot && i < sizeof endings / sizeof endings[0]; ++i)
        if (!strcasecmp(dot, endings[i]))
            return true;
    return false;
}

static bool keep_dump(const char *path, const char *name, const char *roms, char *err, size_t cap) {
    char stem[INST_PATH];
    const char *dot = strrchr(name, '.');
    snprintf(stem, sizeof stem, "%.*s", (int)(dot - name), name);
    return shimmy_desktop_mkdir_p(roms, err, cap) && shelve(path, roms, stem, dot, err, cap);
}

static bool remove_tree(const char *path, const char *roms, char *err, size_t cap) {
    DIR *dir = opendir(path);
    if (!dir)
        return fail(err, cap, "Cannot list", path);
    bool ok = true;
    for (const struct dirent *entry; ok && (entry = readdir(dir));) {
        const char *name = entry->d_name;
        if (!strcmp(name, ".") || !strcmp(name, ".."))
            continue;
        char child[INST_PATH];
        if (!join(child, path, name))
            ok = fail(err, cap, "Cannot remove", path);
        else if (is_own_folder(child))
            ok = remove_tree(child, roms, err, cap);
        else if (is_file(child) && is_cartridge_dump(name))
            ok = keep_dump(child, name, roms, err, cap);
        else if (remove(child) && rmdir(child)) /* a junction is a folder on Windows */
            ok = fail(err, cap, "Cannot delete", child);
    }
    (void)closedir(dir);
    if (ok && rmdir(path))
        return fail(err, cap, "Cannot delete", path);
    return ok;
}

bool inst_upgrade_remove_base(const char *install_dir, const char *user_dir, char *err, size_t err_cap) {
    char base[INST_PATH], roms[INST_PATH], version[128];
    if (!join(base, install_dir, "base") || !join(roms, user_dir, "roms"))
        return fail(err, err_cap, "Cannot use", install_dir);
    if (!shimmy_read_version_file(install_dir, version, sizeof version) || !is_own_folder(base))
        return true;
    return remove_tree(base, roms, err, err_cap);
}
