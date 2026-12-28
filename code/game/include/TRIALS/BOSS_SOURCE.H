/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module Gives the fights of the pack bosses to the Trials, through trials/trials_boss.h. */
#ifndef TRIALS_BOSS_SOURCE_H
#define TRIALS_BOSS_SOURCE_H

/** Sets the pack bosses as the source of the Trials. Call it after BossCatalog_Open and before the Trials read their maps. */
void G_BossSourceBind(void);

#endif
