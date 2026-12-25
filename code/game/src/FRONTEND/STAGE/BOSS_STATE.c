/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "COMMON/BOSS_STATE.H"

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

bool Boss_BastilleHit(CGameStatus *counters, int team, s32 damage) {
    counters->m_nBastilleShield -= damage >> 8;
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

bool Boss_BastilleStunTick(CGameStatus *counters) {
    if (counters->m_nBastilleTimer <= 0) {
        return false;
    }
    counters->m_nBastilleTimer--;
    return true;
}

bool Boss_BastilleRestore(CGameStatus *counters, s32 health) {
    if (counters->m_nBastilleTimer != 0 || health <= 0) {
        return false;
    }
    counters->m_nBastilleShield = BOSS_SHIELD_FULL;
    counters->m_nBastilleTimer = -1;
    return true;
}

bool Boss_TalsetFall(CGameStatus *counters) {
    counters->m_nTalsetLives++;
    return counters->m_nTalsetLives < BOSS_TALSET_LIVES;
}
