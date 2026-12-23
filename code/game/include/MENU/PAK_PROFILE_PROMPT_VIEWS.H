#include "PORT/PTR_OPS.H"
#line 1
#ifndef MENU_PAK_PROFILE_PROMPT_VIEWS_H
#define MENU_PAK_PROFILE_PROMPT_VIEWS_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
struct PakPromptContext {
    char pad0[0x1C];
    void *player;
#line 9
    void *slot;
#line 10
    void *prompt;
#line 11
};
struct PakNoteBrowserContext {
    char pad0[0x1C];
    void *player;
#line 15
    void *slot;
#line 16
};
struct PlayerPakTimerView {
    unsigned char padding_0[1548];
    s32 trailerValue;
};
struct PakNoteTextEntry {
    s32 id;
    char pad4[0x10];
    void *text;
#line 25
};
struct MenuPakBeginProfileLoad {
    s16 state;
    char pad2[0xA];
    void *owner;
#line 30
    char pad10[4];
    void *dialogData;
#line 32
    char pad18[4];
    void *player;
#line 34
    void *slot;
#line 35
    void *prompt;
#line 36
};
struct MenuPakConfirmProfileOrDeleteNote {
    char pad0[0x1C];
    void *player;
#line 40
    void *slot;
#line 41
    void *prompt;
#line 42
};
struct Digits {
    char c[4];
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
