/* SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include "COMMON/MENU_MATCH_GLOBALS.H"
typedef struct SpecialPickupRecipientView SpecialPickupRecipientView;
struct SpecialPickupRecipientView {
    char pad0[0x8];
    CVector3 position; /* +0x8: passed by value to SoundElement_PlaySoundAtPosition */
    char pad14[0x4];
    void *definition; /* +0x18: src/Pickup_ApplySpecialPickup.c */
    char pad1C[0x5B8];
    s32 playerIndex; void *options; void *messageCamera; /* +0x5DC: src/Pickup_ApplySpecialPickup.c */
    char pad5E0[0x4];
    s32 health; /* +0x5E4: src/Pickup_ApplySpecialPickup.c */
    char pad5E8[0xC];
    u16 firstBonusCount; /* +0x5F4: src/Pickup_ApplySpecialPickup.c */
    u16 secondBonusCount; /* +0x5F6: src/Pickup_ApplySpecialPickup.c */
    u16 ammoBonusCount; /* +0x5F8: src/Pickup_ApplySpecialPickup.c */
    char pad5FA[0xBEA];
    f32 pickupDelay; /* +0x11E4: src/Pickup_ApplySpecialPickup.c */
    char pad11E8[0x44];
    s32 reactionFlags; /* +0x122C: src/Pickup_ApplySpecialPickup.c */
    f32 reactionDuration; /* +0x1230: src/Pickup_ApplySpecialPickup.c */
    char pad1234[0x4];
    s32 reactionTarget; /* +0x1238: src/Pickup_ApplySpecialPickup.c */
    u8 tintRed; /* +0x123C: src/Pickup_ApplySpecialPickup.c */
    u8 tintGreen; /* +0x123D: src/Pickup_ApplySpecialPickup.c */
    u8 tintBlue; /* +0x123E: src/Pickup_ApplySpecialPickup.c */
    char pad123F[0x1];
    f32 tintAlpha; /* +0x1240: src/Pickup_ApplySpecialPickup.c */
    f32 rightAxisValue; /* +0x1244: src/Pickup_ApplySpecialPickup.c */
    char pad1248[0x198];
    s32 pickupExpiryKind; /* +0x13E0: src/Pickup_ApplySpecialPickup.c */
};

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

typedef struct SpecialPickupMatchModeView SpecialPickupMatchModeView;
struct SpecialPickupMatchModeView {
    char pad0[0x24];
    s32 teamMode; /* +0x24: src/Pickup_ApplySpecialPickup.c */
    char pad28[0x2C];
    s32 flagPickupEnabled; /* +0x54: src/Pickup_ApplySpecialPickup.c */
    char pad58[0x1C];
    s32 flagReturnState; /* +0x74: src/Pickup_ApplySpecialPickup.c */
    char pad78[0x8];
    s32 flagCarried; /* +0x80: src/Pickup_ApplySpecialPickup.c */
    s32 flagDropped; /* +0x84: src/Pickup_ApplySpecialPickup.c */
};

typedef struct SpecialPickupPlayerOptions SpecialPickupPlayerOptions;
struct SpecialPickupPlayerOptions {
    char pad0[0x8F];
    u8 carryingFlag; /* +0x8F: src/Pickup_ApplySpecialPickup.c */
    u8 flagReturned; /* +0x90: src/Pickup_ApplySpecialPickup.c */
    char pad91[0x1];
    u8 team; /* +0x92: src/Pickup_ApplySpecialPickup.c */
};

typedef struct SpecialPickupLinkedPlayerView SpecialPickupLinkedPlayerView;
struct SpecialPickupLinkedPlayerView {
    char pad0[__builtin_offsetof(SpecialPickupRecipientView, options)];
    void *options; void *messageCamera; /* +0x5DC: src/Pickup_ApplySpecialPickup.c */
    char pad5E0[0xBFC];
    f32 bonusDuration; /* +0x11DC: src/Pickup_ApplySpecialPickup.c */
    char pad11E0[0x4C];
    s32 reactionFlags; /* +0x122C: src/Pickup_ApplySpecialPickup.c */
    char pad1230[0x4B0];
    void *nextPlayer; /* +0x16E0: src/Pickup_ApplySpecialPickup.c */
    char pad16E4[0x4];
};

typedef struct SpecialPickupLinkedPlayerOptions SpecialPickupLinkedPlayerOptions;
struct SpecialPickupLinkedPlayerOptions {
    char pad0[0x92];
    u8 team; /* +0x92: src/Pickup_ApplySpecialPickup.c */
};

/* g_gamePlayerAndMenuState is the game root: the player records, the list of active players, then the match globals
   g_frontendScreenStatus at +0x44, whose modes block g_matchRoundCounters (+0x185C) the pickup commands write. */
typedef struct Shared_FullPlayerMenuGlobals Shared_FullPlayerMenuGlobals;
struct Shared_FullPlayerMenuGlobals {
    struct SpecialPickupLinkedPlayerView * entries; /* +0x0: player records, native pointer */
    s32 count; /* +0x4 */
    u8 pad8[0x14];
    struct SpecialPickupLinkedPlayerView * players; /* +0x1C: active players, native pointer */
    u8 pad20[0x24];
    union {
        MenuMatchGlobals match; /* +0x44: g_frontendScreenStatus */
        struct {
            u8 pad0[0x1818];
            SpecialPickupMatchModeView modes; /* +0x185C: g_matchRoundCounters */
        } view;
    } game;
};
