/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "assets/pack_cues.h"

#include <stdint.h>
#include <stdlib.h>

#include "assets/pack_fighter.h"
#include "level/level_nav.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "qcommon/com_opaque.h"

/** The owner kind of the entries of each list of a pack, and back. Pickups are no list and are never hidden. */
static const S_CueOwner k_cue_owners[PACK_LIST_COUNT] = {S_OWNER_CHARACTER, S_OWNER_LEVEL, S_OWNER_WEAPON};
static const Pack_List k_owner_lists[] = {[S_OWNER_CHARACTER] = PACK_LIST_CHARACTERS,
                                          [S_OWNER_LEVEL] = PACK_LIST_ARENAS,
                                          [S_OWNER_WEAPON] = PACK_LIST_WEAPONS};

/** The text of a cue table. */
typedef struct CueText {
    const char *json;
    size_t size;
} CueText;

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
 * Names the owners of cues in a pack.
 *
 * @param pack The pack.
 * @param pickups Its pickups, nullptr for a pack that brings none.
 * @param out Receives the source, whose owners point into both.
 * @return The owner array to free after the source, or nullptr when memory is gone.
 */
S_PackOwner *Pack_CueOwners(const Pack_Additive *pack, const Pack_PickupSet *pickups, S_PackSource *out) {
    const size_t looks = pickups ? pickups->count * PACK_PICKUP_MODES : 0;
    const size_t listed = pack->character_count + pack->arena_count + pack->weapon_count + pack->hidden_count;
    S_PackOwner *owners = calloc(listed + looks + 1, sizeof *owners);
    if (!owners)
        return nullptr;
    size_t n = 0;
    for (size_t i = 0; i < pack->character_count; ++i)
        owners[n++] = (S_PackOwner){S_OWNER_CHARACTER, pack->characters[i].id, false};
    for (size_t i = 0; i < pack->arena_count; ++i)
        owners[n++] = (S_PackOwner){S_OWNER_LEVEL, pack->arenas[i].id, false};
    for (size_t i = 0; i < looks; ++i) {
        const Pack_PickupLook *look = &pickups->defs[i / PACK_PICKUP_MODES].looks[i % PACK_PICKUP_MODES];
        if (look->there)
            owners[n++] = (S_PackOwner){S_OWNER_PICKUP, look->voice, false};
    }
    for (size_t i = 0; i < pack->weapon_count; ++i)
        owners[n++] = (S_PackOwner){S_OWNER_WEAPON, pack->weapons[i].id, false};
    for (size_t i = 0; i < pack->hidden_count; ++i)
        owners[n++] = (S_PackOwner){k_cue_owners[pack->hidden[i].list], pack->hidden[i].id, true};
    *out = (S_PackSource){.id = pack->id, .owners = owners, .owner_count = n};
    return owners;
}

/**
 * Hides each owner that a cue table does not answer for.
 *
 * @param packed The file system of the pack.
 * @param source The pack, with its owners.
 * @param owners The same owners, which this marks as hidden.
 * @param table The text of the table and its length.
 * @param why Receives the reason of a refusal.
 * @param capacity Size of why.
 * @return True when the table fits, false when it is wrong as a whole or leaves out a pickup, which are taken whole.
 */
static bool settle_owners(const MoTechVfs *packed, const S_PackSource *source, S_PackOwner *owners, const CueText *table,
                          char *why, size_t capacity) {
    /* Every turn but the last hides one more owner. */
    for (int fault = 0;;) {
        if (S_PackCuesCheck(table->json, table->size, source, pack_holds, (void *)(uintptr_t)packed, why, capacity, &fault) ==
            MOTECH_OK)
            return true;
        if (fault < 0 || owners[fault].kind == S_OWNER_PICKUP)
            return false;
        owners[fault].hidden = true;
        Pack_EntryHide(source->id, k_owner_lists[owners[fault].kind], owners[fault].id, why);
    }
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
static bool check_cues(const MoTechVfs *packed, const Pack_Additive *pack, char *why, size_t capacity) {
    char path[PACK_DIR_BYTES];
    Com_Text(path, sizeof path, "data/%s/cues.json", pack->id);
    void *json = nullptr;
    size_t size = 0;
    if (motech_vfs_read(packed, path, &json, &size) != MOTECH_OK) {
        Com_Text(why, capacity, "%s: cannot be read", path);
        return false;
    }
    Pack_PickupSet pickups;
    if (Pack_PickupsRead(packed, pack->id, &pickups, why, capacity) != MOTECH_OK) {
        motech_vfs_free(json);
        return false;
    }
    S_PackSource source;
    S_PackOwner *owners = Pack_CueOwners(pack, &pickups, &source);
    if (!owners)
        Com_Text(why, capacity, "%s: no memory to check it", path);
    const bool good = owners && settle_owners(packed, &source, owners, &(CueText){json, size}, why, capacity);
    free(owners);
    Pack_PickupsFree(&pickups);
    motech_vfs_free(json);
    return good;
}

/**
 * Looks at an additive pack before it is mounted: an entry without its cues or documents is hidden, and so is an arena
 * with a place off its navmesh.
 *
 * @param user Unused.
 * @param packed The file system of the pack.
 * @param pack The pack.
 * @param why Receives the reason of a refusal.
 * @param capacity Size of why.
 * @return True when the pack may be mounted.
 */
bool Pack_EntriesCheck(void *user, const MoTechVfs *packed, const Pack_Additive *pack, char *why, size_t capacity) {
    (void)user;
    if (!check_cues(packed, pack, why, capacity))
        return false;
    for (size_t i = 0; i < pack->character_count; ++i)
        if (!pack->characters[i].hidden && !Pack_FighterThere(packed, &pack->characters[i], why, capacity))
            Pack_EntryHide(pack->id, PACK_LIST_CHARACTERS, pack->characters[i].id, why);
    /* The readers of an arena take a plain file system and write nothing to it. */
    return LevelNav_HideUnplaced(Com_Opaque(packed), pack, why, capacity);
}
