/* SPDX-License-Identifier: GPL-3.0-or-later */
/* For a program that runs the menu models without the units that keep the fighters of the bays, the tick count and the pack
 * arenas. */
#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "TYPES.H"
#include "assets/pack_additive.h"

u32 g_gameLoopFrameCount;

const Pack_Arena *Pack_ArenaByLevel(uint32_t level) {
    (void)level;
    return nullptr;
}

void Menu_ShowPackFighter(BayFighter fighter) {
    (void)fighter;
}
