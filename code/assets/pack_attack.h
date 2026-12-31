/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module How the body of a fighter uses what it holds. A weapon declares the class of each of its modes, and a fighter brings one
 * move for each class, so no code asks which weapon it is.
 */
#ifndef PACK_ATTACK_H
#define PACK_ATTACK_H

/** The classes of an attack. A weapon that is aimed and fired is a shot. */
typedef enum Pack_Attack {
    PACK_ATTACK_SHOT, PACK_ATTACK_SWING, PACK_ATTACK_STAB, PACK_ATTACK_THROW, PACK_ATTACK_COUNT
} Pack_Attack;

#endif
