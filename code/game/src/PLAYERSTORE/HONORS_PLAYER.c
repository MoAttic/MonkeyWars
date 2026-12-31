/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The player of the pages of HONORS. See PORT/HONORS_PLAYER.H.
 */
#include "PORT/HONORS_PLAYER.H"

#include <string.h>

#include "input/in_pakfmt.h"
#include "motech/status.h"
#include "ui/screens/pak_card.h"

/** The controller of Player 1. */
constexpr int FIRST_CONTROLLER = 0;

static_assert(sizeof(Profile) == IN_PAKFMT_PROFILE_BYTES, "a card holds the profile record of the game");

static Profile s_record;
static bool s_known;  /* there is a record */
static bool s_played; /* it is that of a player who finished a match, so the Controller Pak is not asked */

void HonorsPlayer_Clear(void) {
    s_known = false;
    s_played = false;
}

void HonorsPlayer_Set(const Profile *record) {
    s_record = *record;
    s_known = true;
    s_played = true;
}

void HonorsPlayer_Refresh(void) {
    static PakPlayers players;
    if (s_played) {
        return;
    }
    s_known = false;
    Pak_PlayersList(FIRST_CONTROLLER, &players);
    for (int place = 0; !s_known && players.condition == PAK_USABLE && place < PAK_PLAYERS; place++) {
        uint8_t record[IN_PAKFMT_PROFILE_BYTES];
        if (players.name[place][0] != '\0' && Pak_PlayerRead(FIRST_CONTROLLER, place, record) == MOTECH_OK) {
            memcpy(&s_record, record, sizeof s_record);
            s_known = true;
        }
    }
}

const Profile *HonorsPlayer_Record(void) {
    return s_known ? &s_record : nullptr;
}
