/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The gauges of a boss fight at the end of a round. A gauge walks toward its value a few
 * percent on each authored frame, and the results open in the frame a round ends, so a boss that
 * fell to one burst would be left with a part of its bar.
 */
#ifndef PORT_BOSS_GAUGES_H
#define PORT_BOSS_GAUGES_H

#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"

/**
 * Shows every boss gauge at the value its boss has now, with no walk toward it. Outside a boss
 * fight it does nothing.
 * @param pool The players of the match.
 */
void Nav_SettleBossGauges(const CPlayerPool *pool);

/**
 * Puts both gauges of the head-up panel on their targets.
 * @param hud The panel.
 */
void OnScreen_SettleStatusBars(void *hud);

#endif
