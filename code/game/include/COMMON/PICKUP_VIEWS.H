/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COMMON_PICKUP_VIEWS_H
#define COMMON_PICKUP_VIEWS_H
#include "COMMON/MENU_MATCH_GLOBALS.H"

typedef struct SpecialPickupActorDefinitionView SpecialPickupActorDefinitionView;
struct SpecialPickupActorDefinitionView {
    char pad0[0xC];
    s16 levelProgressId; /* +0xC: src/Pickup_ApplySpecialPickup.c */
};
_Static_assert(sizeof(struct SpecialPickupActorDefinitionView) == 14, "pack record");
#endif

