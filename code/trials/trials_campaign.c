/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Builds the list of the Trials from the table below and from the maps of the installed packs.
 */
#include "trials/trials_campaign.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets/pack_pk3.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "qcommon/com_json.h"

/** The most players of a map that a pack brings. */
enum { PACK_SEATS = 2 };

/** The entries every list has. The maps of the packs stand before the last one. */
static const TrialsCampaign k_fixed[] = {
    {.title = "THE ARENA", .roster = TRIALS_ROSTER_CARTRIDGE, .seats = 2, .installed = true, .map = true},
    {.title = "LOST LAND", .pack = "turok1", .roster = TRIALS_ROSTER_PACK, .seats = 2},
    {.title = "SEEDS OF EVIL", .pack = "turok2", .roster = TRIALS_ROSTER_PACK, .seats = 2},
    {.title = "OBLIVION", .pack = "turok3", .roster = TRIALS_ROSTER_PACK, .seats = 2},
    {.title = "THE CATACOMBS", .roster = TRIALS_ROSTER_ANY, .seats = 2, .installed = true},
};
enum { FIXED = sizeof k_fixed / sizeof k_fixed[0] };

static TrialsCampaign *s_list;
static int s_count, s_room;

/** The pack whose maps are read. */
typedef struct Reader {
    const Pack_Additive *pack;
    const Pack_Pk3 *archive;
} Reader;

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
 * Tells whether a pack has a character that loaded.
 * @param pack The pack.
 * @return True for at least one.
 */
static bool has_fighter(const Pack_Additive *pack) {
    for (size_t i = 0; i < pack->character_count; i++) {
        if (!pack->characters[i].hidden) {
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
 * Tells whether the table has an entry for a pack, which then lists none of its maps by themselves.
 * @param id The id of the pack.
 * @return True for a pack of the table.
 */
static bool in_table(const char *id) {
    for (int i = 0; i < FIXED; i++) {
        if (strcmp(k_fixed[i].pack, id) == 0) {
            return true;
        }
    }
    return false;
}

/**
 * Copies the title of a map in capitals.
 * @param graph The document.
 * @param title Receives it.
 * @return False for a document that is no Trials graph or a title the list cannot show.
 */
static bool read_title(const Com_Json *graph, char title[TRIALS_TITLE_BYTES]) {
    size_t length = 0;
    const char *schema = Com_JsonGetString(Com_JsonMember(graph, "schema"), nullptr);
    if (schema == nullptr || strcmp(schema, TRIALS_GRAPH_SCHEMA) != 0) {
        return false;
    }
    const char *text = Com_JsonGetString(Com_JsonMember(graph, "title"), &length);
    if (text == nullptr || length == 0 || length >= TRIALS_TITLE_BYTES) {
        return false;
    }
    for (size_t i = 0; i < length; i++) {
        const char letter = text[i];
        if (letter < ' ' || letter > '~') {
            return false;
        }
        title[i] = letter;
        if (letter >= 'a' && letter <= 'z') {
            title[i] = (char)(letter - 'a' + 'A');
        }
    }
    title[length] = '\0';
    return true;
}

/**
 * Adds one map of a pack to the list.
 * @param user The Reader.
 * @param name The file name of the map.
 * @return MOTECH_OK, also for a file that is left out, or MOTECH_ERR_NOMEM.
 */
static int read_map(void *user, const char *name) {
    const Reader *reader = user;
    const size_t length = strlen(name);
    char path[256];
    void *bytes = nullptr;
    size_t size = 0;
    if (length < 6 || strcmp(name + length - 5, ".json") != 0) {
        return MOTECH_OK;
    }
    TrialsCampaign campaign = {.seats = PACK_SEATS, .installed = true};
    /* A pack that brings no fighter lends its map to those of the cartridge. */
    campaign.roster = has_fighter(reader->pack) ? TRIALS_ROSTER_PACK : TRIALS_ROSTER_CARTRIDGE;
    Com_Text(campaign.pack, sizeof campaign.pack, "%s", reader->pack->id);
    bool good = false;
    if (Com_Format(path, sizeof path, "data/%s/trials/%s", reader->pack->id, name) &&
        Pack_Pk3Read(reader->archive, path, COM_JSON_MAX_DOCUMENT_BYTES, &bytes, &size) == MOTECH_OK) {
        Com_Json *graph = Com_JsonParse(bytes, size);
        good = read_title(graph, campaign.title);
        Com_JsonFree(graph);
        free(bytes);
    }
    if (!good) {
        (void)fprintf(stderr, "trials: %s of the pack %s is no Trials map with a title and is left out\n", name,
                      reader->pack->id);
        return MOTECH_OK;
    }
    return add(&campaign);
}

/**
 * Adds the maps of every pack that has no entry in the table.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int read_packs(void) {
    for (size_t i = 0; i < Pack_AdditiveCount(); i++) {
        const Reader reader = {.pack = Pack_AdditiveAt(i), .archive = Pack_AdditiveArchive(i)};
        char directory[PACK_DIR_BYTES];
        if (in_table(reader.pack->id) || !Com_Format(directory, sizeof directory, "data/%s/trials", reader.pack->id)) {
            continue;
        }
        const int status = Pack_Pk3ListDir(reader.archive, directory, read_map, (void *)&reader);
        if (status != MOTECH_OK) {
            return status;
        }
    }
    return MOTECH_OK;
}

int TrialsCampaign_Read(void) {
    int status = MOTECH_OK;
    s_count = 0;
    for (int i = 0; i < FIXED && status == MOTECH_OK; i++) {
        TrialsCampaign campaign = k_fixed[i];
        if (i == FIXED - 1) {
            status = read_packs();
        }
        if (campaign.roster == TRIALS_ROSTER_PACK) {
            const Pack_Additive *pack = find_pack(campaign.pack);
            campaign.installed = pack != nullptr && has_fighter(pack);
        }
        if (status == MOTECH_OK) {
            status = add(&campaign);
        }
    }
    if (status != MOTECH_OK) {
        s_count = 0;
    }
    return status;
}

int TrialsCampaign_Count(void) {
    return s_count;
}

const TrialsCampaign *TrialsCampaign_At(int place) {
    return place >= 0 && place < s_count ? &s_list[place] : nullptr;
}
