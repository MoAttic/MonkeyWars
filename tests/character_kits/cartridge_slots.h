/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The weapon slots of every fighter of the cartridge, by roster row, as its actor definitions hold them. All five editions have
 * the same, which assets_test_fighter_bodies_rom reads again from the cartridges. The number 1219 and the 21 after it are weapons, any
 * other is an empty slot. The Raptor and the Mantid Mites list the war hammer alone.
 */
#ifndef TESTS_CHARACTER_KITS_CARTRIDGE_SLOTS_H
#define TESTS_CHARACTER_KITS_CARTRIDGE_SLOTS_H

enum { CARTRIDGE_ROSTER = 17, CARTRIDGE_SLOT_COUNT = 8 };

static const int CARTRIDGE_SLOTS[CARTRIDGE_ROSTER][CARTRIDGE_SLOT_COUNT] = {
    {1219, 1223, 1222, -1, 1230, 1221, 1228, 100},  /* Turok */
    {1219, 1222, 1224, 100, 1231, 1226, 1220, 100}, /* Mantid Drone */
    {1219, 1225, 1222, 100, 1231, 1232, 1221, 100}, /* Campaigner */
    {1219, 1225, 1224, 100, 1229, 1233, 1228, 100}, /* Fireborn */
    {1219, 1225, 1223, 100, 1229, 1233, 1228, 100}, /* Mantid Soldier */
    {1219, 1222, 1224, 0, 1231, 1226, 1220, 100},   /* Adon */
    {1219, 1224, 1223, 100, 1229, 1220, 1232, 100}, /* Lord of the Dead */
    {1219, 1223, 1224, 100, 1230, 1226, 1228, 100}, /* Elite Guard */
    {1219, 1222, 1225, 100, 1230, 1221, 1227, 100}, /* Guardian */
    {1219, 1223, 1225, 100, 1229, 1227, 1233, 100}, /* Juggernaut */
    {1219, 1223, 1222, -1, 1230, 1232, 1228, 100},  /* Oblivion Spawn */
    {1219, 1225, 1222, 0, 1230, 1233, 1226, 100},   /* Bastille */
    {1219, 1222, 1223, 100, 1231, 1221, 1226, 100}, /* Syra */
    {1219, 1223, 1224, 100, 1229, 1233, 1226, 100}, /* Symbiont */
    {0, 1223, 100, 100, -1, 100, 100, 100},         /* Tal Set */
    {1219, 0, 0, 0, 0, 0, 0, 0},                    /* Raptor */
    {1219, 0, 0, 0, 0, 0, 0, 0},                    /* Mantid Mites */
};

#endif
