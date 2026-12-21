/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * The MonkeyWars Pack plugin: the base pack and the active mod mounted into one MoTech virtual file system.
 * The layers are <user_dir>/base and <user_dir>/mods/<fs_game>, the mod on top. A missing layer is an error
 * that the caller reports, never a quiet base-only mount.
 */
#include "pack_plugin.h"

#include <string.h>

/** The table that the engine reads: one per process, filled by Pack_Plugin. */
static MoTechPackApi pack_api;

int Pack_Mount(MoTechVfs *vfs, const char *user_dir, const char *fs_game)
{
    if (!vfs || !user_dir || !*user_dir) return MOTECH_ERR_INVALID;
    if (!fs_game || !*fs_game) return motech_vfs_mount(vfs, user_dir, nullptr, 0);
    if (!motech_pack_name_valid(fs_game)) return MOTECH_ERR_INVALID;
    const char *const mods[1] = {fs_game};
    return motech_vfs_mount(vfs, user_dir, mods, 1);
}

MoTechPluginInfo Pack_Plugin(MoTechVfs *vfs)
{
    if (vfs) {
        memset(&pack_api, 0, sizeof pack_api);
        motech_vfs_pack_api(vfs, &pack_api);
    }
    return (MoTechPluginInfo){
        .kind = MOTECH_PLUGIN_PACK,
        .abi_version = MOTECH_ABI_VERSION,
        .name = "monkeywars-pack",
        .api = vfs ? &pack_api : nullptr,
    };
}
