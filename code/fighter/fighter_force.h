/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module How hard each weapon throws a fallen fighter. A speed is what a hit gives a fighter of
 * FIGHTER_NOMINAL_MASS, in metres in a second, and the ragdoll turns it into impulses.
 */
#ifndef FIGHTER_FORCE_H
#define FIGHTER_FORCE_H

#include <stddef.h>
#include <stdint.h>

typedef struct FighterForce {
    float speed; /* of one hit. A blast gives it at its middle */
    float lift;  /* the share of it that also goes up */
    float most;  /* of all hits in one built frame together */
    bool blast;  /* it throws away from its middle. Any other hit throws along its flight */
} FighterForce;

typedef struct FighterForceRow {
    uint32_t effect; /* the effect number of the projectile or of its blast */
    int32_t weapon;  /* index into g_weaponInfoByType, -1 for a blast that several weapons share */
    FighterForce force;
} FighterForceRow;

/* The weapons that hit with themselves and fire nothing. */
enum { FIGHTER_WEAPON_HAMMER = 0, FIGHTER_WEAPON_CLAW = 16, FIGHTER_WEAPON_BITE = 17 };

/* The row of an effect, or null for one that no weapon of a player fires. */
const FighterForceRow *FighterForce_OfEffect(uint32_t effect);
/* All rows, in rising order of the effect. */
const FighterForceRow *FighterForce_Rows(size_t *count);
/* A hit with a weapon that fires nothing. big is its second attack, the big swing of the hammer. False for a weapon that
 * fires. */
bool FighterForce_OfSwing(int32_t weapon, bool big, FighterForce *out);
/* Any other hit: a turret, a trap, a barrel or a boss. It throws as hard as it hurts, in points of health. */
FighterForce FighterForce_OfDamage(float health, bool blast);

#endif
