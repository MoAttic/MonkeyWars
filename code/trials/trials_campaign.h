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

#ifdef __cplusplus
extern "C" {
#endif

/** Whose fighters a campaign is played with. */
typedef enum TrialsRoster {
    TRIALS_ROSTER_CARTRIDGE, /* the fighters of the cartridge */
    TRIALS_ROSTER_PACK,      /* the fighters of the pack of the campaign */
    TRIALS_ROSTER_ANY        /* every fighter */
} TrialsRoster;

/** One entry of the list. */
typedef struct TrialsCampaign {
    char title[TRIALS_TITLE_BYTES]; /* in capitals */
    char pack[PACK_ID_BYTES];       /* the pack it belongs to, empty for none */
    TrialsRoster roster;
    int seats;                      /* the most players */
    bool installed;                 /* its pack is there and has a fighter to play with */
    bool map;                       /* this build holds the map it is played on */
} TrialsCampaign;

/**
 * Reads the list again from the installed packs. A map of a pack that is no Trials graph is left out with its reason on stderr.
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
