/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Pack plugin contract binding MonkeyWars base and mod packs to MoTech VFS.
 */
#ifndef PACK_PLUGIN_H
#define PACK_PLUGIN_H

#include "motech/pack.h"
#include "motech/plugin.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Mounts the base pack and optional mod pack into the given virtual file system.
 * @param vfs Virtual file system receiving mounted packs.
 * @param user_dir Writable user directory containing base and mod pack folders.
 * @param fs_game Optional active mod pack name, or nullptr for base only.
 * @return MOTECH_OK on success or a negative MoTechStatus error code.
 */
int Pack_Mount(MoTechVfs *vfs, const char *user_dir, const char *fs_game);

/**
 * Builds the MoTech Pack plugin descriptor backed by the given VFS.
 * @param vfs Mounted virtual file system backing pack queries.
 * @return Plugin descriptor ready for motech_engine_register_plugin.
 */
MoTechPluginInfo Pack_Plugin(MoTechVfs *vfs);

#ifdef __cplusplus
}
#endif

#endif
