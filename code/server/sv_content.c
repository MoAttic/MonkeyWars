/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "server/sv_content.h"

#include "assets/pack_additive.h"
#include "assets/pack_arsenal.h"
#include "assets/pack_cast.h"
#include "assets/pack_cues.h"
#include "assets/pack_plugin.h"
#include "qcommon/com_matchspec.h"

/**
 * Mounts the game pack, the additive packs and the mod, and gives the match commands the names they
 * hold.
 *
 * @param vfs The empty file system.
 * @param user The user folder.
 * @param game_id The game whose packs to mount.
 * @param mod Folder name of the mod, empty for none.
 * @return MOTECH_OK, or the status of the refused mount.
 */
int Sv_ContentMount(MoTechVfs *vfs, const char *user, const char *game_id, const char *mod) {
    Pack_AdditiveSetCheck(Pack_EntriesCheck, nullptr);
    Com_MatchArenasSet(Pack_ArenaFind, Pack_ArenaName);
    Com_MatchCharactersSet(Pack_CastFind, Pack_CastName);
    Com_MatchWeaponsSet(Pack_ArsenalFind, Pack_ArsenalName);
    return Pack_MountGame(vfs, user, game_id, mod[0] ? mod : nullptr);
}
