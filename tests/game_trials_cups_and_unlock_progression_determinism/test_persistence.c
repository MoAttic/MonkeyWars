/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A profile loaded from a Controller Pak keeps its progress through the card, and a new profile
 * starts clean. */
#include <string.h>

#include "progression_fixture.h"

static void load_card_player(int profile_index, Profile *out) {
    uint8_t record[IN_PAKFMT_PROFILE_BYTES];
    static_assert(sizeof *out == sizeof record, "a card holds the profile record of the game");
    Test_Check(Pak_PlayerRead(0, profile_index, record) == MOTECH_OK, "the card holds the player");
    memcpy(out, record, sizeof record);
}

/** Seats card player ALPHA of port one on seat zero. */
static void seat_card_player(void) {
    Fixture_Seat(0, 0);
    Test_Check(IN_PakCheck(0) == IN_PAK_READY, "the card loads");
    load_card_player(0, &g_localPlayerProfiles[0]);
    g_localPlayerProfiles[0].player = 0;
    g_localPlayerProfiles[0].owner = 0;
    g_localPlayerProfiles[0].fresh = 0;
}

static void check_round_trip(void) {
    Fixture_Boot(0);
    Fixture_InsertCard();
    seat_card_player();
    Profile bravo;
    load_card_player(1, &bravo);

    for (int trial = 0; trial < TRIALS; trial++) {
        Test_Check(Fixture_PlayTrial(MODE_ONE_PLAYER, trial, true) == MOTECH_OK &&
                       strcmp(Achieve_SaveText(), "PLAYER SAVED") == 0,
                   "a won trial saves the player");
        const Profile saved = g_localPlayerProfiles[0];
        /* Reading the card again gives the saved bytes, after the slot forgot everything it held.
         */
        Test_Check(IN_PakShutdown() == MOTECH_OK && IN_PakCheck(0) == IN_PAK_READY, "the card reloads");
        Profile loaded;
        memset(&loaded, 0xA5, sizeof loaded);
        load_card_player(0, &loaded);
        Test_Check(Fixture_SameBytes(&loaded, &saved, sizeof saved),
                   "the progress comes back bit exact");
        g_localPlayerProfiles[0] = loaded;
    }
    Profile again;
    load_card_player(1, &again);
    Test_Check(Fixture_SameBytes(&again, &bravo, sizeof again),
               "the other player of the card is as before");
    Test_Check(Fixture_CountBits(g_localPlayerProfiles[0].achievementFlags, ACHIEVEMENTS) == 4,
               "the four boss badges came through the card");

    /* A card that now holds another player refuses the save and keeps its bytes. */
    Profile stranger = g_localPlayerProfiles[0];
    memcpy(g_localPlayerProfiles[0].name, "OTHER\0\0\0", sizeof stranger.name);
    Test_Check(Achieve_SavePlayers() == MOTECH_ERR_CONTRACT &&
                   strcmp(Achieve_SaveText(), "THE PLAYER COULD NOT BE SAVED") == 0,
               "another player is refused");
    Profile held;
    load_card_player(0, &held);
    Test_Check(Fixture_SameBytes(&held, &stranger, sizeof held), "the refused save writes nothing");
}

static uint64_t profile_digest(const Profile *profile) {
    return Fixture_HashProfile(FIXTURE_HASH_START, profile);
}

static void check_reset_isolation(void) {
    Fixture_Boot(0);
    uint64_t fresh[PROFILES];
    for (int i = 0; i < PROFILES; i++) {
        fresh[i] = profile_digest(&g_localPlayerProfiles[i]);
        Test_Check(fresh[i] == fresh[0], "the four new profiles are alike");
    }

    Fixture_Seat(0, 0);
    for (int trial = 0; trial < TRIALS; trial++) {
        (void)Fixture_PlayTrial(MODE_ONE_PLAYER, trial, true);
    }
    Test_Check(profile_digest(&g_localPlayerProfiles[0]) != fresh[0],
               "the ladder changes seat one");
    for (int i = 1; i < PROFILES; i++) {
        Test_Check(profile_digest(&g_localPlayerProfiles[i]) == fresh[i],
                   "no other seat is touched");
    }

    Player_InitializeProfiles();
    for (int i = 0; i < PROFILES; i++) {
        Test_Check(profile_digest(&g_localPlayerProfiles[i]) == fresh[i], "a reset forgets all");
    }

    uint8_t card[IN_PAKFMT_PROFILE_BYTES];
    in_pakfmt_profile_blank(card);
    Profile blank;
    memcpy(&blank, card, sizeof blank);
    const Profile *booted = &g_localPlayerProfiles[0];
    Test_Check(memcmp(booted->levelFlags, blank.levelFlags, sizeof blank.levelFlags) == 0 &&
                   memcmp(booted->achievementFlags, blank.achievementFlags,
                          sizeof blank.achievementFlags) == 0 &&
                   memcmp(booted->unlockFlags, blank.unlockFlags, sizeof blank.unlockFlags) == 0 &&
                   memcmp(booted->slotLevels, blank.slotLevels, sizeof blank.slotLevels) == 0,
               "a booted profile and a new card profile have the same progress");
}

void Test_Persistence(void) {
    check_round_trip();
    check_reset_isolation();
}
