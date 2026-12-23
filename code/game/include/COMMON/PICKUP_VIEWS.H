/* SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include "COMMON/MENU_MATCH_GLOBALS.H"

typedef struct SpecialPickupDefinition SpecialPickupDefinition;
struct SpecialPickupDefinition {
    void *text; /* +0x0: src/Pickup_ApplySpecialPickup.c */
    s16 id; /* +0x4: src/Pickup_ApplySpecialPickup.c */
    s16 sound; /* +0x6: src/Pickup_ApplySpecialPickup.c */
    s16 event; /* +0x8: src/Pickup_ApplySpecialPickup.c */
    char padA[0x2];
};

typedef struct SpecialPickupActorDefinitionView SpecialPickupActorDefinitionView;
struct SpecialPickupActorDefinitionView {
    char pad0[0xC];
    s16 levelProgressId; /* +0xC: src/Pickup_ApplySpecialPickup.c */
};
_Static_assert(sizeof(struct SpecialPickupActorDefinitionView) == 14, "pack record");

typedef struct SpecialPickupPlayerOptions SpecialPickupPlayerOptions;
struct SpecialPickupPlayerOptions {
    char pad0[0x8F];
    u8 carryingFlag; /* +0x8F: src/Pickup_ApplySpecialPickup.c */
    u8 flagReturned; /* +0x90: src/Pickup_ApplySpecialPickup.c */
    char pad91[0x1];
    u8 team; /* +0x92: src/Pickup_ApplySpecialPickup.c */
};


typedef struct SpecialPickupLinkedPlayerOptions SpecialPickupLinkedPlayerOptions;
struct SpecialPickupLinkedPlayerOptions {
    char pad0[0x92];
    u8 team; /* +0x92: src/Pickup_ApplySpecialPickup.c */
};
