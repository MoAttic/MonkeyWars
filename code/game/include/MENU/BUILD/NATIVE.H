#pragma once
#include "TYPES.H"
#include <stdint.h>
/* One row of a menu definition's item table. */
typedef struct MenuBuildItem {
    s16 type;
    u16 reserved02;
    u32 flags;
    s16 x, y;
    u8 red, green, blue, alpha;
    intptr_t resource;
    void *draw, *update;
    void *initialize;
    u32 parameter;
} MenuBuildItem;
/* The definition a menu is built from: its item table and count, an optional setup callback and its
   screen position (unit view of struct Dialog). */
typedef struct MenuBuildDefinition {
    void *items;
    s16 count;
    u16 reserved06;
    void *initialize;
    void *callback1, *callback2, *callback3;
    s16 x, y, kind;
    u16 reserved1E;
    s32 value;
    s8 variant; /* the sound option variant a triggered motion reads past the definition */
} MenuBuildDefinition;
