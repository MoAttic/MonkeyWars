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
struct PakNoteTextEntry {
    s32 id;
    char pad4[0x10];
    void *text;
#line 25
};
struct Digits {
    char c[4];
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
