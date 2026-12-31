/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The players of the pages of HONORS. See PORT/HONORS_ROSTER.H.
 */
#include "PORT/HONORS_ROSTER.H"

#include <string.h>

#include "input/in_pak_shelf.h"
#include "input/in_pakfmt.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "qcommon/com_seat.h"
#include "ui/screens/pak_card.h"
#include "ui/screens/trials_screens.h"

/** Each controller has a pak of its own at most. */
enum { ROSTER_MOST = COM_SEAT_LOCAL_MAX * PAK_PLAYERS };

/** One saved player. */
typedef struct Entry {
    char pak[PAK_NAME_SHOWN + 1];
    Profile record;
} Entry;

static Entry s_entries[ROSTER_MOST];
static int s_count, s_shown;
/** What the pages say when the list is empty. */
static char s_none[sizeof "DAMAGED CONTROLLER PAK"] = "NO CONTROLLER PAK";

static_assert(sizeof(Profile) == IN_PAKFMT_PROFILE_BYTES, "a card holds the profile record of the game");
static_assert(sizeof s_none > PAK_NAME_SHOWN, "a pak name fits where the reason for none stands");

void HonorsRoster_Clear(void) {
    s_count = 0;
    s_shown = 0;
    Com_Text(s_none, sizeof s_none, "%s", "NO CONTROLLER PAK");
}

int HonorsRoster_Add(const char *pak, const uint8_t *record) {
    if (pak == nullptr || record == nullptr) {
        return MOTECH_ERR_INVALID;
    }
    if (s_count == ROSTER_MOST) {
        return MOTECH_ERR_FULL;
    }
    Entry *entry = &s_entries[s_count++];
    Com_Text(entry->pak, sizeof entry->pak, "%s", pak);
    memcpy(&entry->record, record, sizeof entry->record);
    return MOTECH_OK;
}

/**
 * Tells whether a controller before this one has the same pak.
 * @param slot The controller.
 * @param path The path of its pak.
 * @return True for a pak listed already.
 */
static bool listed(int slot, const char *path) {
    for (int before = 0; before < slot; before++) {
        if (strcmp(IN_PakShelfPath(before), path) == 0) {
            return true;
        }
    }
    return false;
}

/**
 * Adds the saved players of the pak of a controller.
 * @param slot The controller.
 * @param pak The name of the pak.
 * @return False for a pak that cannot be read.
 */
static bool add_pak(int slot, const char *pak) {
    static PakPlayers players;
    Pak_PlayersList(slot, &players);
    for (int place = 0; players.condition == PAK_USABLE && place < PAK_PLAYERS; place++) {
        uint8_t record[IN_PAKFMT_PROFILE_BYTES];
        if (players.name[place][0] != '\0' && Pak_PlayerRead(slot, place, record) == MOTECH_OK) {
            (void)HonorsRoster_Add(pak, record); /* the paks of all controllers never hold more than the list */
        }
    }
    return players.condition != PAK_DAMAGED;
}

void HonorsRoster_Refresh(void) {
    const int shown = s_shown;
    bool named = false;
    HonorsRoster_Clear();
    for (int slot = 0; slot < COM_SEAT_LOCAL_MAX; slot++) {
        const char *path = IN_PakShelfPath(slot);
        if (path[0] == '\0' || listed(slot, path)) {
            continue;
        }
        char pak[PAK_NAME_SHOWN + 1];
        Pak_ShownName(path, pak);
        const bool readable = add_pak(slot, pak);
        if (!named) {
            Com_Text(s_none, sizeof s_none, "%s", readable ? pak : "DAMAGED CONTROLLER PAK");
            named = true;
        }
    }
    s_shown = shown < s_count ? shown : 0;
}

int HonorsRoster_Count(void) {
    return s_count;
}

const Profile *G_HonorsRecord(int player) {
    return player >= 0 && player < s_count ? &s_entries[player].record : nullptr;
}

const char *HonorsRoster_PakName(int player) {
    return player >= 0 && player < s_count ? s_entries[player].pak : s_none;
}

/**
 * Reads the player the pages of HONORS show.
 * @param player Receives the place in the list, 0 for an empty one.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a missing destination.
 */
int G_BadgesChoices(int *player) {
    if (!player) {
        return MOTECH_ERR_INVALID;
    }
    *player = s_shown;
    return MOTECH_OK;
}

void G_BadgesNext(void) {
    s_shown = s_count > 0 ? (s_shown + 1) % s_count : 0;
}
