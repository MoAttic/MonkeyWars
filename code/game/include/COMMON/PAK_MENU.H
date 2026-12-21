#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_PAK_MENU_H
#define COMMON_PAK_MENU_H
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
/* Controller Pak menu items are 0x28-byte records. */
struct PakNotesMenuItem {
    char pad0[8];
    u32 flags;
    char padC[0x1C];
};
/* Shared menu passed to note enumeration and note selection callbacks. */
typedef struct Shared_PakMenu {
    s16 state;
    char pad02[0xA];
    void *items;
#line 16
    char pad10[4];
    void *dialogData;
#line 18
    char pad18[4];
    void *player;
#line 20
    union {
        void *owner;
#line 22
        void *slot;
#line 23
    };
    void *dialogText;
#line 25
} Shared_PakMenu;
void Snapshot_MarkSaveNotes(Shared_PakMenu *menu);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
