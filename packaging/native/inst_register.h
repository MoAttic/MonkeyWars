/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_REGISTER_H
#define INST_REGISTER_H
/* The uninstaller of an install and its per user entry in the Windows list of installed apps. */
#include "shimmy/shimmy.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* The copy of Setup in the install folder. Started under this name it only uninstalls. */
#define INST_REGISTER_UNINSTALLER "uninstall.exe"
#define INST_REGISTER_KEY_PREFIX "Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\"

/* The per user key store, HKEY_CURRENT_USER on Windows. Every call answers false when it fails. */
typedef struct {
    void *context;
    bool (*write_text)(void *context, const char *key, const char *name, const char *value);
    bool (*write_number)(void *context, const char *key, const char *name, uint32_t value);
    bool (*read_text)(void *context, const char *key, const char *name, char *out, size_t capacity);
    bool (*remove_key)(void *context, const char *key); /* a key that is absent counts as removed */
} InstRegistry;

/* The store in use: the one given to inst_register_use, else that of the system. NULL on a system without one, where
 * nothing is registered. */
const InstRegistry *inst_register_store(void);

/* Replaces the system store. NULL restores it. */
void inst_register_use(const InstRegistry *store);

/* Copies the running Setup to <install_dir>/uninstall.exe and writes the uninstall entry. */
bool inst_register_install(const ShimmyGameDescriptor *desc, const char *install_dir, char *err, size_t err_cap);

/* The install folder the entry names. False when there is no entry. */
bool inst_register_location(const ShimmyGameDescriptor *desc, char *out, size_t capacity);

/* Removes the entry. */
bool inst_register_remove(const ShimmyGameDescriptor *desc);

/* Removes the entry of the last install of this run when it is a Portable one, which writes nothing outside its folder.
 * Runs once the wizard has settled the mode. */
bool inst_register_settle(const ShimmyGameDescriptor *desc);

#endif
