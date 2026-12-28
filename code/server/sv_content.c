/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "server/sv_content.h"

#include <stdint.h>
#include <stdlib.h>

#include "assets/pack_additive.h"
#include "assets/pack_cast.h"
#include "assets/pack_fighter.h"
#include "assets/pack_plugin.h"
#include "audio/s_cues.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "qcommon/com_matchspec.h"

/**
 * Tells the cue check whether a pack holds a sound.
 *
 * @param user The file system of the pack.
 * @param path Path of the sound.
 * @return True when it is there.
 */
static bool pack_holds(void *user, const char *path) {
    return motech_vfs_exists(user, path);
}

/**
 * Names the owners of cues in a pack: its characters, its arenas and then the hidden ones, whose
 * rows are read over.
 *
 * @param pack The pack.
 * @param count Receives the number of owners.
 * @return The owners, which point into the pack, to free after use, or null when memory is gone.
 */
static S_PackOwner *cue_owners(const Pack_Additive *pack, size_t *count) {
    S_PackOwner *owners =
        calloc(pack->character_count + pack->arena_count + pack->hidden_count + 1, sizeof *owners);
    if (!owners)
        return nullptr;
    size_t n = 0;
    for (size_t i = 0; i < pack->character_count; ++i)
        owners[n++] = (S_PackOwner){S_OWNER_CHARACTER, pack->characters[i].id, false};
    for (size_t i = 0; i < pack->arena_count; ++i)
        owners[n++] = (S_PackOwner){S_OWNER_LEVEL, pack->arenas[i].id, false};
    for (size_t i = 0; i < pack->hidden_count; ++i)
        if (pack->hidden[i].list != PACK_LIST_WEAPONS)
            owners[n++] = (S_PackOwner){
                pack->hidden[i].list == PACK_LIST_ARENAS ? S_OWNER_LEVEL : S_OWNER_CHARACTER,
                pack->hidden[i].id, true};
    *count = n;
    return owners;
}

/**
 * Hides each owner that the cue table of a pack does not answer for.
 *
 * @param packed The file system of the pack.
 * @param pack The pack.
 * @param why Receives the reason of a refusal.
 * @param capacity Size of why.
 * @return True when the table fits, false when it is wrong as a whole.
 */
static bool check_cues(const MoTechVfs *packed, const Pack_Additive *pack, char *why,
                       size_t capacity) {
    char path[PACK_ID_BYTES + 32];
    Com_Text(path, sizeof path, "data/%s/cue-table.json", pack->id);
    void *json = nullptr;
    size_t size = 0;
    if (motech_vfs_read(packed, path, &json, &size) != MOTECH_OK) {
        Com_Text(why, capacity, "%s: cannot be read", path);
        return false;
    }
    S_PackSource source = {.id = pack->id};
    S_PackOwner *owners = cue_owners(pack, &source.owner_count);
    source.owners = owners;
    bool good = false;
    if (!owners)
        Com_Text(why, capacity, "%s: no memory to check it", path);
    /* Every turn but the last hides one more owner. */
    for (int fault = 0; owners && !good && fault >= 0;) {
        good = S_PackCuesCheck(json, size, &source, pack_holds, (void *)(uintptr_t)packed, why,
                               capacity, &fault) == MOTECH_OK;
        if (!good && fault >= 0) {
            owners[fault].hidden = true;
            Pack_EntryHide(pack->id,
                           owners[fault].kind == S_OWNER_LEVEL ? PACK_LIST_ARENAS
                                                               : PACK_LIST_CHARACTERS,
                           owners[fault].id, why);
        }
    }
    free(owners);
    motech_vfs_free(json);
    return good;
}

/**
 * Looks at an additive pack before it is mounted, as the game does: an entry without its cues or
 * documents is hidden.
 *
 * @param user Unused.
 * @param packed The file system of the pack.
 * @param pack The pack.
 * @param why Receives the reason of a refusal.
 * @param capacity Size of why.
 * @return True when the pack may be mounted.
 */
static bool check_pack(void *user, const MoTechVfs *packed, const Pack_Additive *pack, char *why,
                       size_t capacity) {
    (void)user;
    if (!check_cues(packed, pack, why, capacity))
        return false;
    for (size_t i = 0; i < pack->character_count; ++i)
        if (!pack->characters[i].hidden &&
            !Pack_FighterThere(packed, &pack->characters[i], why, capacity))
            Pack_EntryHide(pack->id, PACK_LIST_CHARACTERS, pack->characters[i].id, why);
    return true;
}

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
    Pack_AdditiveSetCheck(check_pack, nullptr);
    Com_MatchArenasSet(Pack_ArenaFind, Pack_ArenaName);
    Com_MatchCharactersSet(Pack_CastFind, Pack_CastName);
    return Pack_MountGame(vfs, user, game_id, mod[0] ? mod : nullptr);
}
