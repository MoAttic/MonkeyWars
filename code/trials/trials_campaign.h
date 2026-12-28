/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The list of the Trials: the campaign of the cartridge, the campaigns of the other games, each map that an installed
 * pack brings and The Catacombs. It says who may play a campaign and how many, and nothing of how one is played.
 */
#ifndef TRIALS_CAMPAIGN_H
#define TRIALS_CAMPAIGN_H

#include <stdbool.h>

#include "assets/pack_additive.h"
#include "trials/trials_graph.h"
#include "trials/trials_roster.h"

#ifdef __cplusplus
extern "C" {
#endif

/** One entry of the list. */
typedef struct TrialsCampaign {
    char title[TRIALS_TITLE_BYTES]; /* in capitals */
    char pack[PACK_ID_BYTES];       /* the pack it belongs to, empty for none */
    char graph[TRIALS_KEY_BYTES];   /* the key of the map a run climbs, empty for the campaign of the cartridge and for none */
    TrialsRoster roster;
    int seats;                      /* the most players */
    bool installed;                 /* its pack is there and has a fighter to play with */
    bool map;                       /* this build holds the map it is played on */
} TrialsCampaign;

/**
 * Reads the list again from the installed packs and the maps that Trials_AuthoredOpen read.
 * @return MOTECH_OK, or MOTECH_ERR_NOMEM, which leaves the list empty.
 */
int TrialsCampaign_Read(void);

/** Counts the entries of the list, 0 before the first read. */
int TrialsCampaign_Count(void);

/**
 * Gives an entry of the list.
 * @param place The place, from 0.
 * @return The entry, which stays until the next read, or nullptr past the end.
 */
const TrialsCampaign *TrialsCampaign_At(int place);

#ifdef __cplusplus
}
#endif

#endif
