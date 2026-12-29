/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Seats a player straight from the pak, for the tests of the pages that pick one. test_player_store.c runs the real store. */
#include <string.h>

#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "PORT/PLAYER_STORE.H"
#include "motech/status.h"
#include "ui/screens/pak_card.h"

int PlayerStore_Load(int player, int slot, int place) {
    uint8_t record[IN_PAKFMT_PROFILE_BYTES];
    const int read = Pak_PlayerRead(slot, place, record);
    if (read != MOTECH_OK) {
        return read;
    }
    Profile *profile = &g_localPlayerProfiles[player];
    memcpy(profile, record, sizeof *profile);
    profile->owner = (s8)place;
    profile->player = (s8)slot;
    return MOTECH_OK;
}
