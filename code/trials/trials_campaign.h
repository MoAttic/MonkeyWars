/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The list of the Trials: The Arena, which is the campaign of the cartridge, The Netherscape, and the Time Trial and Frag
 * Fest of the cartridge. An installed pack adds no entry. The list says who may play a campaign and how many, and nothing of how
 * one is played.
 */
#ifndef TRIALS_CAMPAIGN_H
#define TRIALS_CAMPAIGN_H

#include "assets/pack_additive.h"
#include "trials/trials_graph.h"
#include "trials/trials_roster.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The play modes of the cartridge an entry enters at once, with no question about who plays. */
enum { TRIALS_PLAY_TIME = 3, TRIALS_PLAY_FRAG_FEST = 4 };

/** The entries with such a play mode. They end the list, Time Trial before Frag Fest, and show once they are unlocked. */
enum { TRIALS_LOCKED_ENTRIES = 2 };

/** One entry of the list. */
typedef struct TrialsCampaign {
    char title[TRIALS_TITLE_BYTES]; /* in capitals */
    char pack[PACK_ID_BYTES];       /* the pack it belongs to, empty for none */
    char graph[TRIALS_KEY_BYTES];   /* the key of the map a run climbs, empty for the campaign of the cartridge */
    TrialsRoster roster;
    int seats;                      /* the most players */
    int play_mode;                  /* TRIALS_PLAY_TIME or TRIALS_PLAY_FRAG_FEST, 0 for an entry that asks who plays */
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
