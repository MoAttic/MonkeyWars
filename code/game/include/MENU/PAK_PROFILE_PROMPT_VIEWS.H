#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef MENU_PAK_PROFILE_PROMPT_VIEWS_H
#define MENU_PAK_PROFILE_PROMPT_VIEWS_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
struct PakPromptContext {
    char pad0[0x1C];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr player;
#else
#line 8
    struct PlayerMessageMenuView *player;
#endif
#line 9
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr slot;
#else
#line 9
    PakMenuSlot *slot;
#endif
#line 10
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr prompt;
#else
#line 10
    char *prompt;
#endif
#line 11
};
struct PakNoteBrowserContext {
    char pad0[0x1C];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr player;
#else
#line 14
    SharedPlayer *player;
#endif
#line 15
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr slot;
#else
#line 15
    PakMenuSlot *slot;
#endif
#line 16
};
struct PlayerPakTimerView {
    unsigned char padding_0[1548];
    s32 trailerValue;
};
struct PakNoteTextEntry {
    s32 id;
    char pad4[0x10];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr text;
#else
#line 24
    u8 **text;
#endif
#line 25
};
struct MenuPakBeginProfileLoad {
    s16 state;
    char pad2[0xA];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr owner;
#else
#line 29
    struct OwnerPakBeginProfileLoad *owner;
#endif
#line 30
    char pad10[4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr dialogData;
#else
#line 31
    char *dialogData; /* 0x14 */
#endif
#line 32
    char pad18[4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr player;
#else
#line 33
    ActorOwnerView *player;
#endif
#line 34
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr slot;
#else
#line 34
    PakMenuSlot *slot;
#endif
#line 35
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr prompt;
#else
#line 35
    struct Dialog *prompt; /* 0x24: dialog resource */
#endif
#line 36
};
struct MenuPakConfirmProfileOrDeleteNote {
    char pad0[0x1C];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr player;
#else
#line 39
    SharedPlayer *player;
#endif
#line 40
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr slot;
#else
#line 40
    PakMenuSlot *slot;
#endif
#line 41
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr prompt;
#else
#line 41
    char *prompt;
#endif
#line 42
};
struct Digits {
    char c[4];
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_MENU_PAK_PROFILE_PROMPT_VIEWS_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_MENU_PAK_PROFILE_PROMPT_VIEWS_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
