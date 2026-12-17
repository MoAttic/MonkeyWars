#include "PORT/GUEST_LAYOUT.H"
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr items;
#else
#line 15
    struct PakNotesMenuItem *items;
#endif
#line 16
    char pad10[4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr dialogData;
#else
#line 17
    char *dialogData;
#endif
#line 18
    char pad18[4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr player;
#else
#line 19
    ActorOwnerView *player;
#endif
#line 20
    union {
#if __SIZEOF_POINTER__ > 4
        N64cGuestPtr owner;
#else
#line 21
        PakMenuSlot *owner;
#endif
#line 22
#if __SIZEOF_POINTER__ > 4
        N64cGuestPtr slot;
#else
#line 22
        PakMenuSlot *slot;
#endif
#line 23
    };
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr dialogText;
#else
#line 24
    void *dialogText;
#endif
#line 25
} Shared_PakMenu;
void Snapshot_MarkSaveNotes(Shared_PakMenu *menu);
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_PAK_MENU_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_PAK_MENU_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
