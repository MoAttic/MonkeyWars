/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Where the progress of a player goes. See PORT/PLAYER_STORE.H.
 */
#include "PORT/PLAYER_STORE.H"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/FIGHTER_SEAT.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "TYPES.H"
#include "assets/pack_arsenal.h"
#include "assets/pack_cast.h"
#include "assets/pack_manifest.h"
#include "input/in_pak_shelf.h"
#include "input/in_pakfmt.h"
#include "modes/modes.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "qcommon/com_game.h"
#include "ui/screens/pak_card.h"

/** The bytes of a path, the levels of the cartridge and the play mode of a match. */
enum { PATH_BYTES = 1024, CARTRIDGE_LEVELS = 36, MODE_MATCH = 0 };

/** The weapons of packs a player carries. */
enum { PACK_PLACES = sizeof((Shared_PlayerSettingsRecord *)0)->packWeapons / sizeof((Shared_PlayerSettingsRecord *)0)->packWeapons[0] };

static_assert(sizeof(Profile) == IN_PAKFMT_PROFILE_BYTES, "a card holds the profile record of the game");
static_assert(offsetof(Profile, identityHigh) == PAK_IDENTITY_HIGH && offsetof(Profile, identityLow) == PAK_IDENTITY_LOW,
              "the game and the pak agree where the identity of a profile stands");

/** The save file a profile has open. */
typedef struct OpenSave {
    PlayerSave *save;
    char path[PATH_BYTES]; /* empty for a player with no store */
} OpenSave;

static OpenSave s_saves[IN_PLAYERS];
static const MoTechFs *s_fs;
static char s_folder[PATH_BYTES];
static char s_mod[PACK_ID_BYTES]; /* the mod the seated records belong to, empty for Turok: Rage Wars */

/**
 * Tells whether a number names a profile.
 * @param seat The number.
 * @return True for a profile.
 */
static bool is_profile(int seat) {
    return seat >= 0 && seat < IN_PLAYERS;
}

/**
 * Finds the mod whose record a player plays with now.
 * @return The id of the active mod when it changes the rules, else an empty text for Turok: Rage Wars.
 */
static const char *mod_played(void) {
    const char *mod = Pack_GameplayMod();
    return mod != nullptr ? mod : "";
}

/**
 * Finds the store of the record a player plays with.
 * @param mod What mod_played gave.
 * @return The store of the game, or the save file for a mod.
 */
static Com_GameStore store_of(const char *mod) {
    return mod[0] != '\0' ? COM_GAME_STORE_NATIVE : Com_GameStoreOf(COM_GAME_RAGEWARS);
}

/**
 * Says where the save files are. The boot calls it once.
 * @param folder The folder of the saves, which is copied.
 * @param fs The file seam, which outlives the game.
 */
void PlayerStore_Open(const char *folder, const MoTechFs *fs) {
    s_fs = fs;
    Com_Text(s_folder, sizeof s_folder, "%s", folder);
}

/**
 * Lets go of every save file. What was not written is lost.
 */
void PlayerStore_Close(void) {
    for (int i = 0; i < IN_PLAYERS; i++) {
        PlayerSave_Close(s_saves[i].save);
        s_saves[i] = (OpenSave){0};
    }
}

/* ---- the save file ----------------------------------------------------------------------------------------------------- */

/**
 * Names the save file of a profile: its pak and its identity, which a new profile in the same place does not share.
 * @param seat The profile.
 * @param out Receives the path, empty for a player with no store.
 */
static void save_path(int seat, char out[PATH_BYTES]) {
    const Profile *profile = &g_localPlayerProfiles[seat];
    const char *pak = PlayerStore_Has(seat) ? IN_PakShelfPath(profile->player) : "";

    out[0] = '\0';
    if (pak[0] == '\0') {
        return;
    }
    const char *slash = strrchr(pak, '/');
    if (!Com_Format(out, PATH_BYTES, "%s/%s.%02x%02x%02x%02x.save.json", s_folder, slash != nullptr ? slash + 1 : pak,
                    profile->identityHigh[0], profile->identityHigh[1], profile->identityLow[0], profile->identityLow[1])) {
        out[0] = '\0';
    }
}

/**
 * Finds the save file of a player, which opens when its path is another one than before.
 * @param seat The profile, 0 to 3.
 * @return The save, in memory alone for a player with no store, or nullptr for another number or a save that cannot be opened.
 */
PlayerSave *PlayerStore_Save(int seat) {
    char path[PATH_BYTES];

    if (!is_profile(seat)) {
        return nullptr;
    }
    OpenSave *open = &s_saves[seat];
    save_path(seat, path);
    if (open->save != nullptr && strcmp(open->path, path) == 0) {
        return open->save;
    }
    PlayerSave_Close(open->save);
    open->save = nullptr;
    Com_Text(open->path, sizeof open->path, "%s", path);
    (void)PlayerSave_Open(s_fs, path[0] != '\0' ? path : nullptr, &open->save); /* a refusal is named there */
    return open->save;
}

/* ---- the record -------------------------------------------------------------------------------------------------------- */

/**
 * Tells whether a profile holds a player of a Controller Pak.
 * @param seat The profile, 0 to 3.
 * @return True for a player with a store, false for a player made for the visit, a guest and another number.
 */
bool PlayerStore_Has(int seat) {
    return is_profile(seat) && g_localPlayerProfiles[seat].player >= 0 && g_localPlayerProfiles[seat].fresh == 0;
}

/**
 * Tells whether a player of a match carries a weapon of a pack.
 * @param record The settings record of the player.
 * @return True for one or more.
 */
static bool carries_pack_weapon(const Shared_PlayerSettingsRecord *record) {
    for (int place = 0; place < PACK_PLACES; place++) {
        if (record->packWeapons[place] >= PACK_WEAPON_FIRST) {
            return true;
        }
    }
    return false;
}

/**
 * Tells whether the match counts for the record of a player.
 * @param seat The settings record of the player, 0 to 3.
 * @return False for another number, an arena past those of the cartridge, a Trials run, a pack fighter, and in a match of the
 *         menus a pack weapon or a mode of the menus.
 */
bool PlayerStore_KeepsRecord(int seat) {
    if (!is_profile(seat) || g_selectedLevelId >= CARTRIDGE_LEVELS || g_gameSettings.controllerMode == PLAY_MODE_TRIALS_GRAPH) {
        return false;
    }
    const Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[seat];
    if (Fighter_Number(record) >= PACK_CHARACTER_FIRST) {
        return false;
    }
    /* A trial of the cartridge sets its own match type and weapons. */
    if (g_gameSettings.controllerMode != MODE_MATCH) {
        return true;
    }
    return g_currentResultMode.kind < MODES_KIND_FIRST && !carries_pack_weapon(record);
}

/**
 * Puts the record that a mod keeps for a player over the one from the pak. A mod with no record of this player starts from the
 * one on the pak. The save file is that of one profile, so the record is its own whatever name the profile has now.
 * @param player The profile, which holds the record from the pak.
 * @param mod The mod.
 * @return MOTECH_OK or the refusal of the save file.
 */
static int load_mod_record(int player, const char *mod) {
    Profile *profile = &g_localPlayerProfiles[player];
    const PlayerSave *save = PlayerStore_Save(player);
    uint8_t bytes[IN_PAKFMT_PROFILE_BYTES];
    Profile kept;

    if (save == nullptr) {
        return MOTECH_ERR_FORMAT;
    }
    const int status = PlayerSave_GetRecord(save, mod, bytes, sizeof bytes);
    if (status != MOTECH_OK) {
        return status == MOTECH_ERR_NOT_FOUND ? MOTECH_OK : status;
    }
    memcpy(&kept, bytes, sizeof kept);
    memcpy(kept.name, profile->name, sizeof kept.name); /* the pak says who the player is */
    kept.time = profile->time;
    memcpy(kept.identityHigh, profile->identityHigh, sizeof kept.identityHigh);
    memcpy(kept.identityLow, profile->identityLow, sizeof kept.identityLow);
    kept.owner = profile->owner;
    kept.player = profile->player;
    kept.fresh = profile->fresh;
    *profile = kept;
    return MOTECH_OK;
}

/**
 * Seats a player of a Controller Pak in a profile, with the record of the game or mod that is played.
 * @param player The profile, 0 to 3.
 * @param slot The controller whose pak it is.
 * @param place The place of the player on the pak.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for another profile, or the error of the pak or of the save file. An error of the save
 *         file leaves the profile with no player.
 */
int PlayerStore_Load(int player, int slot, int place) {
    uint8_t record[IN_PAKFMT_PROFILE_BYTES];

    if (!is_profile(player)) {
        return MOTECH_ERR_INVALID;
    }
    const int read = Pak_PlayerIdentify(slot, place, record);
    if (read != MOTECH_OK) {
        return read;
    }
    Profile *profile = &g_localPlayerProfiles[player];
    memcpy(profile, record, sizeof *profile);
    profile->owner = (s8)place;
    profile->player = (s8)slot;
    const char *mod = mod_played();
    const int status = store_of(mod) == COM_GAME_STORE_CONTROLLER_PAK ? MOTECH_OK : load_mod_record(player, mod);
    if (status != MOTECH_OK) {
        profile->player = -1;
    }
    Com_Text(s_mod, sizeof s_mod, "%s", mod);
    return status;
}

/**
 * Takes the players of paks out of their profiles when the mod that is played is another one than that of their records.
 */
void PlayerStore_GameChanged(void) {
    const char *mod = mod_played();
    if (strcmp(s_mod, mod) == 0) {
        return;
    }
    for (int seat = 0; seat < IN_PLAYERS; seat++) {
        if (PlayerStore_Has(seat)) {
            g_localPlayerProfiles[seat].player = -1;
        }
    }
    Com_Text(s_mod, sizeof s_mod, "%s", mod);
}

/**
 * Writes the progress of a player to its store: to the pak for a match that counts on a Controller Pak, else to the save file.
 * @param seat The profile, 0 to 3, which holds a player with a store.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a player with no store, MOTECH_ERR_FORMAT for a save that cannot be opened, or
 *         the refusal of the pak or of the file.
 */
int PlayerStore_Write(int seat) {
    uint8_t record[IN_PAKFMT_PROFILE_BYTES];

    if (!PlayerStore_Has(seat)) {
        return MOTECH_ERR_NOT_FOUND;
    }
    const Profile *profile = &g_localPlayerProfiles[seat];
    const char *mod = mod_played();
    const bool keeps = PlayerStore_KeepsRecord(seat);
    memcpy(record, profile, sizeof record);
    if (keeps && store_of(mod) == COM_GAME_STORE_CONTROLLER_PAK) {
        return Pak_PlayerSave(profile->player, profile->owner, record);
    }
    PlayerSave *save = PlayerStore_Save(seat);
    if (save == nullptr) {
        return MOTECH_ERR_FORMAT;
    }
    const int put = keeps ? PlayerSave_PutRecord(save, mod, record, sizeof record) : MOTECH_OK;
    return put != MOTECH_OK ? put : PlayerSave_Write(save);
}

/* ---- the counts -------------------------------------------------------------------------------------------------------- */

/**
 * Finds an installed pack.
 * @param id Its id.
 * @return The pack, or nullptr.
 */
static const Pack_Additive *find_pack(const char *id) {
    for (size_t i = 0; i < Pack_AdditiveCount(); i++) {
        if (strcmp(Pack_AdditiveAt(i)->id, id) == 0) {
            return Pack_AdditiveAt(i);
        }
    }
    return nullptr;
}

/** The packs of a match: that of the arena, that of the fighter and that of each weapon, each once. */
typedef struct MatchPacks {
    const Pack_Additive *pack[2 + PACK_PLACES];
    int count;
} MatchPacks;

/**
 * Adds a pack to those of a match.
 * @param packs The packs.
 * @param id The id of the pack.
 */
static void add_pack(MatchPacks *packs, const char *id) {
    const Pack_Additive *pack = find_pack(id);
    for (int i = 0; i < packs->count; i++) {
        if (packs->pack[i] == pack) {
            return;
        }
    }
    if (pack != nullptr) {
        packs->pack[packs->count++] = pack;
    }
}

/**
 * Counts a finished match for each pack that gave a player the arena, the fighter or a weapon.
 * @param save The save of the player, which is not written here.
 * @param record The settings record of the player.
 * @param level The level number of the arena.
 * @param won The player won.
 * @return The first refusal, or MOTECH_OK.
 */
int PlayerStore_CountPacks(PlayerSave *save, const Shared_PlayerSettingsRecord *record, int32_t level, bool won) {
    const Pack_Arena *arena = level >= PACK_LEVEL_FIRST ? Pack_ArenaByLevel((uint32_t)level) : nullptr;
    const Pack_Character *fighter = Pack_CastByNumber(Fighter_Number(record));
    MatchPacks packs = {0};
    int status = MOTECH_OK;

    if (arena != nullptr) {
        add_pack(&packs, arena->pack);
    }
    if (fighter != nullptr) {
        add_pack(&packs, fighter->pack);
    }
    for (int place = 0; place < PACK_PLACES; place++) {
        const Pack_Weapon *weapon = Pack_ArsenalByNumber(record->packWeapons[place]);
        if (weapon != nullptr) {
            add_pack(&packs, weapon->pack);
        }
    }
    for (int i = 0; i < packs.count && status == MOTECH_OK; i++) {
        status = PlayerSave_CountMatch(save, packs.pack[i], record->score, won);
    }
    return status;
}

/**
 * Counts the finished match in the save file of each human with a store whose record it does not count for, and writes that
 * file. A refusal is reported on stderr.
 * @param winner The settings record of the winner, or -1 for none.
 */
void PlayerStore_CountMatch(int winner) {
    const MoTechGameModeDef *mode = Modes_OfKind(g_currentResultMode.kind);

    for (int seat = 0; seat < IN_PLAYERS; seat++) {
        const Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[seat];
        const bool human = record->enabled == 1 && record->locked == 0;
        if (!human || !PlayerStore_Has(seat) || PlayerStore_KeepsRecord(seat)) {
            continue;
        }
        PlayerSave *save = PlayerStore_Save(seat);
        if (save == nullptr) {
            continue; /* the open named the reason */
        }
        int status = PlayerStore_CountPacks(save, record, g_selectedLevelId, seat == winner);
        if (status == MOTECH_OK && mode != nullptr) {
            status = PlayerSave_CountMode(save, mode->id, record->score, seat == winner);
        }
        if (status == MOTECH_OK) {
            status = PlayerSave_Write(save);
        }
        if (status != MOTECH_OK) {
            (void)fprintf(stderr, "results: the match of player %d is not kept: %s\n", seat + 1, motech_status_name(status));
        }
    }
}
