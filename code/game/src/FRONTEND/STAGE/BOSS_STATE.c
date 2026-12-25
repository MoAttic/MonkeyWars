/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "COMMON/BOSS_STATE.H"

/**
 * Finds the boss of a level.
 *
 * @param level Arena id.
 * @return The opponent kind, or 0 for a level with no boss.
 */
int Boss_KindOfLevel(s32 level) {
    switch (level) {
    case 4:
        return BOSS_KIND_BASTILLE;
    case 9:
        return BOSS_KIND_MANTID;
    case 22:
        return BOSS_KIND_SYMBIONT;
    case 35:
        return BOSS_KIND_TALSET;
    default:
        return 0;
    }
}

/**
 * Takes a hit on the Bastille shield.
 *
 * @param counters Round counters.
 * @param team Team byte of the boss's record, which sets the stun length.
 * @param damage Damage in 256ths.
 * @return True when this hit broke the shield.
 */
bool Boss_BastilleHit(CGameStatus *counters, int team, s32 damage) {
    /* Whole points, rounded down also below zero. */
    counters->m_nBastilleShield -= (damage < 0 ? damage - 255 : damage) / 256;
    if (counters->m_nBastilleShield > 0) {
        return false;
    }
    counters->m_nBastilleShield = 0;
    switch (team) {
    case 0:
        counters->m_nBastilleTimer = 75;
        break;
    case 1:
    case 2:
        counters->m_nBastilleTimer = 60;
        break;
    default:
        break;
    }
    return true;
}

/**
 * Steps the Bastille stun by one tick.
 *
 * @param counters Round counters.
 * @return True while the tick is stunned.
 */
bool Boss_BastilleStunTick(CGameStatus *counters) {
    if (counters->m_nBastilleTimer <= 0) {
        return false;
    }
    counters->m_nBastilleTimer--;
    return true;
}

/**
 * Raises the Bastille shield once the stun ran out.
 *
 * @param counters Round counters.
 * @param health Health of the boss.
 * @return True when the shield came back now.
 */
bool Boss_BastilleRestore(CGameStatus *counters, s32 health) {
    if (counters->m_nBastilleTimer != 0 || health <= 0) {
        return false;
    }
    counters->m_nBastilleShield = BOSS_SHIELD_FULL;
    counters->m_nBastilleTimer = -1;
    return true;
}

/**
 * Counts a fall of Tal Set.
 *
 * @param counters Round counters.
 * @return True while Tal Set rises again.
 */
bool Boss_TalsetFall(CGameStatus *counters) {
    counters->m_nTalsetLives++;
    return counters->m_nTalsetLives < BOSS_TALSET_LIVES;
}
