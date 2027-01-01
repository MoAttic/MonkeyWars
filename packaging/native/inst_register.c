/* SPDX-License-Identifier: GPL-3.0-or-later */
#define _XOPEN_SOURCE 700
#include "packaging/native/inst_register.h"
#include "packaging/native/inst.h"
#ifndef _WIN32
#include "packaging/native/inst_upgrade.h"
#endif
#include "shimmy/desktop.h"
#include "shimmy/paths.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <sys/stat.h>
#endif

#define PUBLISHER "MoAttic"

#ifdef _WIN32
static bool write_value(const char *key, const char *name, DWORD type, const void *data, DWORD size) {
    HKEY handle;
    if (RegCreateKeyExA(HKEY_CURRENT_USER, key, 0, NULL, 0, KEY_SET_VALUE, NULL, &handle, NULL) != ERROR_SUCCESS)
        return false;
    const bool ok = RegSetValueExA(handle, name, 0, type, data, size) == ERROR_SUCCESS;
    return RegCloseKey(handle) == ERROR_SUCCESS && ok;
}

static bool system_write_text(void *context, const char *key, const char *name, const char *value) {
    (void)context;
    /* Every value is a name, a version, a path or a command of paths, so Windows separators fit them all. */
    char native[INST_PATH * 2];
    return shimmy_desktop_windows_backslashes(value, native, sizeof native) &&
           write_value(key, name, REG_SZ, native, (DWORD)strlen(native) + 1);
}

static bool system_write_number(void *context, const char *key, const char *name, uint32_t value) {
    (void)context;
    const DWORD number = value;
    return write_value(key, name, REG_DWORD, &number, sizeof number);
}

static bool system_read_text(void *context, const char *key, const char *name, char *out, size_t capacity) {
    (void)context;
    DWORD size = (DWORD)capacity;
    return RegGetValueA(HKEY_CURRENT_USER, key, name, RRF_RT_REG_SZ, NULL, out, &size) == ERROR_SUCCESS;
}

static bool system_remove_key(void *context, const char *key) {
    (void)context;
    const LSTATUS status = RegDeleteKeyA(HKEY_CURRENT_USER, key);
    return status == ERROR_SUCCESS || status == ERROR_FILE_NOT_FOUND;
}

static const InstRegistry system_store = {
    .write_text = system_write_text,
    .write_number = system_write_number,
    .read_text = system_read_text,
    .remove_key = system_remove_key,
};
#endif

static const InstRegistry *chosen;
static char last_install[INST_PATH];

const InstRegistry *inst_register_store(void) {
    if (chosen)
        return chosen;
#ifdef _WIN32
    return &system_store;
#else
    return NULL;
#endif
}

void inst_register_use(const InstRegistry *store) {
    chosen = store;
    last_install[0] = '\0';
}

static bool key_of(const ShimmyGameDescriptor *desc, char *key, size_t capacity) {
    const int n = snprintf(key, capacity, INST_REGISTER_KEY_PREFIX "%s", desc->id);
    return n > 0 && (size_t)n < capacity;
}

/* Copies a program file to path by way of the temporary file tmp. */
#ifdef _WIN32
static bool copy_program(const char *self, const char *tmp, const char *path) {
    return CopyFileA(self, tmp, FALSE) && MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING);
}
#else
static bool copy_program(const char *self, const char *tmp, const char *path) {
    return inst_upgrade_copy_file(self, tmp) && !chmod(tmp, 0755) && !rename(tmp, path);
}
#endif

/* Copies the running program to path. */
static bool copy_self(const char *path, char *err, size_t cap) {
    char self[INST_PATH], tmp[INST_PATH];
    const int n = snprintf(tmp, sizeof tmp, "%s.tmp", path);
    if (!shimmy_paths_binary_path(self, sizeof self) || n <= 0 || n >= (int)sizeof tmp) {
        snprintf(err, cap, "Cannot name the uninstaller %.400s", path);
        return false;
    }
    if (copy_program(self, tmp, path))
        return true;
    snprintf(err, cap, "Cannot write the uninstaller %.400s: %.100s", path, strerror(errno));
    if (remove(tmp) && errno != ENOENT)
        (void)fprintf(stderr, "installer: cannot delete %s: %s\n", tmp, strerror(errno));
    return false;
}

static bool write_entry(const InstRegistry *store, const ShimmyGameDescriptor *desc, const char *folder,
                        const char *uninstaller, char *err, size_t cap) {
    char key[256], binary[INST_PATH], command[INST_PATH * 2], quiet[INST_PATH * 2];
    const int a = snprintf(command, sizeof command, "\"%s\" --uninstall --install-dir \"%s\"", uninstaller, folder);
    const int b = snprintf(quiet, sizeof quiet, "%s --silent --keep-user-data", command);
    const bool commanded = a > 0 && a < (int)sizeof command;
    const bool quieted = b > 0 && b < (int)sizeof quiet;
    const bool named = key_of(desc, key, sizeof key) &&
                       shimmy_desktop_clean_binary_path(desc, folder, binary, sizeof binary);
    if (!commanded || !quieted || !named) {
        snprintf(err, cap, "Install folder path too long: %.400s", folder);
        return false;
    }
    const struct {
        const char *name, *value;
    } texts[] = {
        {"DisplayName", desc->title},      {"DisplayVersion", desc->version}, {"Publisher", PUBLISHER},
        {"InstallLocation", folder},       {"DisplayIcon", binary},           {"UninstallString", command},
        {"QuietUninstallString", quiet},
    };
    bool ok = true;
    for (size_t i = 0; ok && i < sizeof texts / sizeof texts[0]; ++i)
        ok = store->write_text(store->context, key, texts[i].name, texts[i].value);
    ok = ok && store->write_number(store->context, key, "NoModify", 1) &&
         store->write_number(store->context, key, "NoRepair", 1);
    if (!ok)
        snprintf(err, cap, "Cannot write the uninstall entry of %.200s", desc->title);
    return ok;
}

bool inst_register_install(const ShimmyGameDescriptor *desc, const char *install_dir, char *err, size_t err_cap) {
    const InstRegistry *store = inst_register_store();
    if (!store)
        return true;
    char folder[INST_PATH], uninstaller[INST_PATH];
    const int n = snprintf(folder, sizeof folder, "%s", install_dir);
    size_t length = n > 0 && n < (int)sizeof folder ? (size_t)n : 0;
    /* A trailing backslash would escape the closing quote of the uninstall command. */
    while (length > 1 && strchr("/\\", folder[length - 1]))
        folder[--length] = '\0';
    const int m = snprintf(uninstaller, sizeof uninstaller, "%s/" INST_REGISTER_UNINSTALLER, folder);
    if (!length || m <= 0 || m >= (int)sizeof uninstaller) {
        snprintf(err, err_cap, "Install folder path too long: %.400s", install_dir);
        return false;
    }
    if (!copy_self(uninstaller, err, err_cap) || !write_entry(store, desc, folder, uninstaller, err, err_cap))
        return false;
    snprintf(last_install, sizeof last_install, "%s", folder);
    return true;
}

bool inst_register_location(const ShimmyGameDescriptor *desc, char *out, size_t capacity) {
    const InstRegistry *store = inst_register_store();
    char key[256];
    if (!store || !key_of(desc, key, sizeof key))
        return false;
    return store->read_text(store->context, key, "InstallLocation", out, capacity) && out[0];
}

bool inst_register_remove(const ShimmyGameDescriptor *desc) {
    const InstRegistry *store = inst_register_store();
    char key[256];
    if (!store)
        return true;
    return key_of(desc, key, sizeof key) && store->remove_key(store->context, key);
}

bool inst_register_settle(const ShimmyGameDescriptor *desc) {
    if (!last_install[0] || shimmy_paths_detect_mode(last_install) != SHIMMY_INSTALL_PORTABLE)
        return true;
    return inst_register_remove(desc);
}
