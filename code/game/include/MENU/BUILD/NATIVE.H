#ifndef MENU_BUILD_NATIVE_H
#define MENU_BUILD_NATIVE_H
#include "COMMON/CALLBACK_TYPES.H"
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
    MenuEntryDrawCallback *draw;
    MenuEntryUpdateCallback *update;
    MenuEntryConfirmCallback *confirm; /* an item flagged 0x4000000 also runs it when the menu is built */
    u32 parameter;
} MenuBuildItem;
/* The definition a menu is built from: its item table and count, its optional callbacks and its
   screen position. */
typedef struct MenuBuildDefinition {
    MenuBuildItem *items;
    s16 count;
    u16 reserved06;
    MenuListCallback *initialize, *close, *draw;
    MenuHoldCallback *hold;
    s16 x, y, kind;
    u16 reserved1E;
    s32 value;
    s8 variant; /* the sound option variant a triggered motion reads past the definition */
} MenuBuildDefinition;
#endif
