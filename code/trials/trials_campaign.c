/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The table of the Trials. See trials_campaign.h.
 */
#include "trials/trials_campaign.h"

/** The most players of a campaign, and how many campaigns there are. */
enum { CAMPAIGN_SEATS = 2, CAMPAIGNS = 4 };

static const TrialsCampaign k_campaigns[CAMPAIGNS] = {
    {.title = "THE ARENA", .roster = TRIALS_ROSTER_CARTRIDGE, .seats = CAMPAIGN_SEATS},
    /* The climb is not finished for 1.1. */
    {.title = "THE NETHERSCAPE", .graph = TRIALS_ENDLESS_KEY, .roster = TRIALS_ROSTER_ANY, .seats = CAMPAIGN_SEATS, .disabled = true},
    {.title = "TIME TRIAL", .roster = TRIALS_ROSTER_CARTRIDGE, .seats = 1, .play_mode = TRIALS_PLAY_TIME},
    {.title = "FRAG FEST", .roster = TRIALS_ROSTER_CARTRIDGE, .seats = 1, .play_mode = TRIALS_PLAY_FRAG_FEST},
};

/**
 * Counts the entries of the list.
 * @return How many.
 */
int TrialsCampaign_Count(void) {
    return CAMPAIGNS;
}

/**
 * Gives an entry of the list.
 * @param place The place, from 0.
 * @return The entry, or nullptr past the end.
 */
const TrialsCampaign *TrialsCampaign_At(int place) {
    return place >= 0 && place < CAMPAIGNS ? &k_campaigns[place] : nullptr;
}
