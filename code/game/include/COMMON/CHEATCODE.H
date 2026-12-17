#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_CHEATCODE_H
#define COMMON_CHEATCODE_H
#include "TYPES.H"
struct CheatCode;
struct CheatCode {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr code;
#else
#line 6
    u8 *code;
#endif
#line 7
    s32 reservedWord;
    s32 flags;
    s32 sound;
};

struct MenuPointerEntry;
struct MenuPointerEntry {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr ptr;
#else
#line 14
    void *ptr;
#endif
#line 15
    s32 pad[3];
};

typedef signed int ( *MenuChoiceEventHandler)(void *, signed int, signed int, signed int, signed int);


struct Shared_Entry;
typedef struct Shared_Entry Shared_Entry;

struct CheatMenuInputView;
struct CheatMenuInputView {
    s16 state;
    char pad2[0x1E];
    s32 input;
};

extern int g_persistedOptionUnlockFlags;


struct Shared_Entry;
struct Shared_Entry {
    s32 value;
    f32 timer; /* blink period timer of the spinner, cleared by the digit editors */
    s32 count;
    u8 text[24];
};

struct MenuPointerEntry;
typedef struct MenuPointerEntry MenuPointerEntry;



struct CheatCode;
typedef struct CheatCode CheatCode;

extern void Preview_DrawMenuModelItem_Setupresults(char *);

struct CheatMenuInputView;
typedef struct CheatMenuInputView CheatMenuInputView;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_CHEATCODE_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_CHEATCODE_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
