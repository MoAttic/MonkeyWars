/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Builds the list of the Trials from the table of the games and from the maps of the installed packs.
 */
#include "trials/trials_campaign.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"
#include "qcommon/com_format.h"
#include "qcommon/com_game.h"

/** The most players of a campaign, and the entries every list has: one for each game and The Catacombs. */
enum { CAMPAIGN_SEATS = 2, FIXED = COM_GAMES + 1 };

static TrialsCampaign *s_list;
static int s_count, s_room;

/**
 * Adds an entry to the end of the list.
 * @param campaign The entry.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int add(const TrialsCampaign *campaign) {
    if (s_count == s_room) {
        const int room = s_room > 0 ? 2 * s_room : 2 * FIXED;
        TrialsCampaign *grown = realloc(s_list, (size_t)room * sizeof *grown);
        if (grown == nullptr) {
            return MOTECH_ERR_NOMEM;
        }
        s_list = grown;
        s_room = room;
    }
    s_list[s_count++] = *campaign;
    return MOTECH_OK;
}

/**
 * Tells whether a pack has a character that loaded and that is no body for bosses alone.
 * @param pack The pack.
 * @return True for at least one.
 */
static bool has_fighter(const Pack_Additive *pack) {
    for (size_t i = 0; i < pack->character_count; i++) {
        if (Pack_CharacterOffered(&pack->characters[i])) {
            return true;
        }
    }
    return false;
}

/**
 * Finds an installed pack.
 * @param id Its id.
 * @return The pack, or nullptr when it is not installed.
 */
static const Pack_Additive *find_pack(const char *id) {
    for (size_t i = 0; i < Pack_AdditiveCount(); i++) {
        const Pack_Additive *pack = Pack_AdditiveAt(i);
        if (strcmp(pack->id, id) == 0) {
            return pack;
        }
    }
    return nullptr;
}

/**
 * Names the map of an entry.
 * @param campaign Receives the key.
 * @param map The map.
 */
static void set_map(TrialsCampaign *campaign, const TrialsProvider *map) {
    Com_Text(campaign->graph, sizeof campaign->graph, "%s", map->key);
    campaign->map = true;
}

/**
 * Tells whether a map belongs to a pack.
 * @param map The map, whose key is "<pack>:<graph>".
 * @param id The id of the pack.
 * @return True when it does.
 */
static bool is_of(const TrialsProvider *map, const char *id) {
    const size_t length = strlen(id);
    return strncmp(map->key, id, length) == 0 && map->key[length] == ':';
}

/**
 * Adds the maps of every pack that has no entry in the table, each under its own title in capitals.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int add_maps(void) {
    const TrialsProvider *map;
    for (size_t i = 0; (map = Trials_AuthoredAt(i)) != nullptr; i++) {
        const char *colon = strchr(map->key, ':');
        TrialsCampaign campaign = {.seats = CAMPAIGN_SEATS, .installed = true};
        Com_Text(campaign.pack, sizeof campaign.pack, "%.*s", (int)(colon - map->key), map->key);
        if (Com_GameFind(campaign.pack) != nullptr) {
            continue; /* the campaign of the game has this map */
        }
        const Pack_Additive *pack = find_pack(campaign.pack);
        /* A pack that brings no fighter lends its map to those of the cartridge. */
        campaign.roster = pack != nullptr && has_fighter(pack) ? TRIALS_ROSTER_PACK : TRIALS_ROSTER_CARTRIDGE;
        Com_Text(campaign.title, sizeof campaign.title, "%s", map->title);
        for (char *at = campaign.title; *at != '\0'; at++) {
            *at = (char)toupper((unsigned char)*at);
        }
        set_map(&campaign, map);
        const int status = add(&campaign);
        if (status != MOTECH_OK) {
            return status;
        }
    }
    return MOTECH_OK;
}

/**
 * Adds the campaign of a game. Turok: Rage Wars climbs the trials of its cartridge with its own fighters. Another game climbs the
 * first map of its pack with the fighters of that pack.
 * @param game The game.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int add_game(const Com_Game *game) {
    TrialsCampaign campaign = {.seats = CAMPAIGN_SEATS};
    Com_Text(campaign.title, sizeof campaign.title, "%s", game->campaign);
    if (strcmp(game->id, COM_GAME_RAGEWARS) == 0) {
        campaign.roster = TRIALS_ROSTER_CARTRIDGE;
        campaign.installed = campaign.map = true;
        return add(&campaign);
    }
    const Pack_Additive *pack = find_pack(game->id);
    const TrialsProvider *map;
    Com_Text(campaign.pack, sizeof campaign.pack, "%s", game->id);
    campaign.roster = TRIALS_ROSTER_PACK;
    campaign.installed = pack != nullptr && has_fighter(pack);
    for (size_t i = 0; !campaign.map && (map = Trials_AuthoredAt(i)) != nullptr; i++) {
        if (is_of(map, campaign.pack)) {
            set_map(&campaign, map);
        }
    }
    return add(&campaign);
}

/**
 * Adds The Catacombs, which belong to no game: any fighter climbs them.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int add_catacombs(void) {
    TrialsCampaign campaign = {.title = "THE CATACOMBS", .roster = TRIALS_ROSTER_ANY, .seats = CAMPAIGN_SEATS, .installed = true};
    set_map(&campaign, Trials_Endless());
    return add(&campaign);
}

/**
 * Reads the list again from the installed packs and the maps that Trials_AuthoredOpen read.
 * @return MOTECH_OK, or MOTECH_ERR_NOMEM, which leaves the list empty.
 */
int TrialsCampaign_Read(void) {
    int status = MOTECH_OK;
    s_count = 0;
    for (int i = 0; i < COM_GAMES && status == MOTECH_OK; i++) {
        status = add_game(Com_GameAt(i));
    }
    if (status == MOTECH_OK) {
        status = add_maps();
    }
    if (status == MOTECH_OK) {
        status = add_catacombs();
    }
    if (status != MOTECH_OK) {
        s_count = 0;
    }
    return status;
}

/**
 * Counts the entries of the list, 0 before the first read.
 * @return How many.
 */
int TrialsCampaign_Count(void) {
    return s_count;
}

/**
 * Gives an entry of the list.
 * @param place The place, from 0.
 * @return The entry, which stays until the next read, or nullptr past the end.
 */
const TrialsCampaign *TrialsCampaign_At(int place) {
    return place >= 0 && place < s_count ? &s_list[place] : nullptr;
}
