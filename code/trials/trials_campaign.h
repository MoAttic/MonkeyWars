/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The list of the Trials: The Arena, which is the campaign of the cartridge, and The Netherscape. An installed pack adds
 * no entry. The list says who may play a campaign and how many, and nothing of how one is played.
 */
#ifndef TRIALS_CAMPAIGN_H
#define TRIALS_CAMPAIGN_H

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
    char graph[TRIALS_KEY_BYTES];   /* the key of the map a run climbs, empty for the campaign of the cartridge */
    TrialsRoster roster;
    int seats;                      /* the most players */
    bool disabled;                  /* the list shows it greyed and nobody can choose it there */
} TrialsCampaign;

/** Counts the entries of the list. */
int TrialsCampaign_Count(void);

/**
 * Gives an entry of the list.
 * @param place The place, from 0.
 * @return The entry, or nullptr past the end.
 */
const TrialsCampaign *TrialsCampaign_At(int place);

#ifdef __cplusplus
}
#endif

#endif
