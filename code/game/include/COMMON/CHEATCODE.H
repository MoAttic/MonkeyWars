#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_CHEATCODE_H
#define COMMON_CHEATCODE_H
#include "TYPES.H"
struct CheatCode;
struct CheatCode {
    void *code;
#line 7
    s32 reservedWord;
    s32 flags;
    s32 sound;
};

struct MenuPointerEntry;
struct MenuPointerEntry {
    void *ptr;
#line 15
    s32 pad[3];
};

typedef signed int ( *MenuChoiceEventHandler)(void *, signed int, signed int, signed int, signed int);


struct Shared_Entry;
typedef struct Shared_Entry Shared_Entry;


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

#if defined(__has_include)
#endif
#endif
