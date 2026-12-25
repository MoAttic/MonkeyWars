#include "include_asm.h"

#include "COMMON/MENURECAT20V1.H"
#include "MULTI/SETUP_SETUPNAMESPINNER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "MENU/MENU_BUILD_STATE.H"
#include "stddef.h"
#include "TYPES.H"
#include "MULTI/SETUP_COMPAREBYTESEQUENCE.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/RUNTIME_GLOBALS.H"

/* Append one selected character to an eight-character entry buffer. */
#if defined(VERSION_DE) || defined(VERSION_US) || defined(VERSION_US_REV1)
#elif defined(VERSION_EU) || defined(VERSION_EU_X)
#endif


extern s32 Player_GetPlayerIndex(void *,void *);

s32 Setup_AppendNameCharacter(MenuBuildEntry *textEntry, MenuRules *menuRules) {
 s32 value; s32 count; s32 index;
 if(textEntry == nullptr || textEntry->resource == 0 || menuRules == nullptr) return 0;
 index=Player_GetPlayerIndex(&g_gameSession.menu[0],menuRules->player);
 if(index < 0 || index >= (s32)(sizeof g_multiplayerNameEntryStates / sizeof g_multiplayerNameEntryStates[0])) return 0;
 g_multiplayerNameEntryStates[index].timer=0;
 if(g_multiplayerNameEntryStates[index].count < 0 || g_multiplayerNameEntryStates[index].count >= 8 ||
    g_multiplayerNameEntryStates[index].value < 0 || g_multiplayerNameEntryStates[index].value >= 8) return 0;
 {
 g_multiplayerNameEntryStates[index].text[g_multiplayerNameEntryStates[index].value]=
#if defined(VERSION_DE) || defined(VERSION_US) || defined(VERSION_US_REV1)
     *((u8 *)(*((void **)(textEntry->resource))));
#line 29
#elif defined(VERSION_EU) || defined(VERSION_EU_X)
     *((u8 **)(textEntry->resource))[g_gameSettings.language];
#endif
 value=g_multiplayerNameEntryStates[index].value+1;
 /* A character typed over another one leaves the name as long as it was. */
 count=g_multiplayerNameEntryStates[index].count;
 if(value > count) count=value;
 g_multiplayerNameEntryStates[index].value=value;
 g_multiplayerNameEntryStates[index].count=count;
 g_multiplayerNameEntryStates[index].text[count]=0;
 }
 return 0;
}

/* Compares two strings byte by byte and returns whether the last pair compared is equal. It stops
   at the first difference or terminator, and keeps going only while the count, decremented once
   per byte, is exactly zero, so a count of one compares a single byte. */
s32 Setup_CompareByteSequence(u8 *a, u8 *b, s32 count) {
    u8 c;
    u8 d;

    do {
        c = *a++;
        d = *b++;
        count--;
    } while (c == d && c != 0 && count == 0);
    return c == d;
}
