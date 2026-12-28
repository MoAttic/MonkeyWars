/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module MoTech layered VFS plugin binding uncompressed .pk3 archives, loose overrides, and mods.
 *
 * Strict Quake 3 override priority (highest wins):
 *   1. Loose files in <USER_DIR>/mods/<active_mod>/
 *   2. .pk3 archives in <USER_DIR>/mods/<active_mod>/ (alphabetical ascending; higher overrides lower)
 *   3. Loose files in <USER_DIR>/overrides/<game_id>/
 *   4. Additive packs <USER_DIR>/packs/<pack>/<pack>.rompack or .modpak (assets/pack_additive.h), read at the first
 *      mount. A reload keeps those and reads the ones added since. No two layers of this tier or the next hold one path.
 *   5. Additive edition .pk3 packs in <USER_DIR>/games/<game_id>/ in deterministic catalog order
 *      (us-rev1 > us > eu > eu-x > de, plus any extra .pk3 deterministically sorted).
 *
 * <USER_DIR>/downloads/ is reserved for packs that a server sends. Nothing here reads it, so a download is never mounted
 * by itself.
 */
#ifndef PACK_PLUGIN_H
#define PACK_PLUGIN_H

#include <stddef.h>

#include "assets/pack_pk3.h"
#include "motech/pack.h"
#include "motech/plugin.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Default game pack id for Rage Wars under <USER_DIR>/games/<game_id>/. */
#define PACK_DEFAULT_GAME_ID "ragewars"

/** What a mounted layer is, from the lowest to the highest. */
typedef enum Pack_Role {
    PACK_ROLE_GAME,      /* an edition of games/<game_id>/ */
    PACK_ROLE_ADDITIVE,  /* a pack of packs/ */
    PACK_ROLE_OVERRIDES, /* overrides/<game_id>/ */
    PACK_ROLE_MOD        /* the active mod: its archives, then its loose files */
} Pack_Role;

/** One mounted layer. It holds an archive or a folder, valid until the next reload or unmount. */
typedef struct Pack_MountedLayer {
    Pack_Role role;
    const char *id;      /* the game id, the pack id or the mod name */
    const char *dir;     /* the folder of loose files, nullptr for an archive */
    const Pack_Pk3 *pk3; /* the archive, nullptr for a folder */
} Pack_MountedLayer;

/**
 * Gives one layer of the mount that is live. Call it on the thread that mounts and reloads the packs.
 * @param index The layer, 0 for the lowest.
 * @param out Receives the layer.
 * @return false past the highest layer and when nothing is mounted.
 */
bool Pack_MountedLayerAt(size_t index, Pack_MountedLayer *out);

/**
 * Mounts the Rage Wars layered VFS stack (games/ragewars/ packs, overrides/ragewars/, optional mods/<fs_game>).
 * @param vfs Virtual file system receiving the layered mount.
 * @param user_dir Writable user root directory.
 * @param fs_game Optional active mod name, or nullptr/empty for vanilla.
 * @return MOTECH_OK on success or a negative MoTechStatus error code.
 */
int Pack_Mount(MoTechVfs *vfs, const char *user_dir, const char *fs_game);

/**
 * Mounts any MoTech game's layered VFS stack under <user_dir>/games/<game_id>/.
 * @param vfs Virtual file system receiving the layered mount.
 * @param user_dir Writable user root directory.
 * @param game_id Game pack directory name (e.g. "ragewars").
 * @param fs_game Optional active mod name, or nullptr/empty for vanilla.
 * @return MOTECH_OK on success or a negative MoTechStatus error code.
 */
int Pack_MountGame(MoTechVfs *vfs, const char *user_dir, const char *game_id, const char *fs_game);

/**
 * Atomically hot-reloads the mounted VFS layers in place without changing the MoTechVfs pointer.
 * Safe to call live when adding a new edition .pk3, refreshing loose overrides, or switching mods.
 * If the new mount fails, the previous live stack remains active and untouched.
 * @param vfs Mounted virtual file system.
 * @param user_dir Writable user root directory.
 * @param game_id Game pack directory name (e.g. "ragewars").
 * @param fs_game Optional active mod name, or nullptr/empty for vanilla.
 * @return MOTECH_OK on success or a negative MoTechStatus error code.
 */
int Pack_Reload(MoTechVfs *vfs, const char *user_dir, const char *game_id, const char *fs_game);

/**
 * Unmounts and releases all .pk3 handles and layered context attached to vfs.
 * Call before motech_vfs_destroy(vfs). Safe on nullptr or an unmounted vfs.
 * @param vfs Virtual file system.
 */
void Pack_Unmount(MoTechVfs *vfs);

/**
 * Copies the edition ids (stem names without ".pk3") of mounted game packs into out.
 * @param vfs Mounted virtual file system.
 * @param out Receives up to cap edition names.
 * @param cap Capacity of out array.
 * @return Total number of mounted game edition packs.
 */
size_t Pack_MountedEditions(const MoTechVfs *vfs, char out[][64], size_t cap);

/**
 * Counts loose override files under <user_dir>/overrides/<game_id>/.
 * @param user_dir Writable user root directory.
 * @param game_id Game pack directory name.
 * @return Number of regular files under overrides/<game_id>/ (0 if absent).
 */
size_t Pack_OverrideFileCount(const char *user_dir, const char *game_id);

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
