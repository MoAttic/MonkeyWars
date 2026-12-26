#include "COMMON/GAME_SESSION.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "SYSTEM/DEFS.H"
#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "COMMON/ACTORRECAT260.H"
#include "COMMON/TEXTLAYERMETRICS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "TYPES.H"
#include "COMMON/MENURECAT20V1.H"

#if defined(VERSION_EU) || defined(VERSION_EU_X)
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "SYSTEM/DEFS.H"
#include "COMMON/GAME_SESSION.H"
extern s16 g_playerResultScoreFields[];

s32 Player_FormatPlayerResultScore(LayeredText *field, struct MenuRules *holder) {
    CPlayerPool *players = &g_gameSession.menu[0];
    s32 player = Player_GetPlayerIndex(players, holder->player);
    s32 value = g_playerResultScoreFields[player * 75];
    char *text = (char *)field->text[g_gameSettings.language];
    Defs_FormatIntegerValue(text + (Menu_CountLineChars(field) - 4), g_playerMenuValueFormat, value);
    return 0;
}
#endif

#if !(defined(VERSION_EU) || defined(VERSION_EU_X))
#if defined(VERSION_EU) || defined(VERSION_EU_X)

#else
#endif
/* Formats the halfword g_playerResultScoreFieldsDe holds for the player Player_GetPlayerIndexDe identifies from the owner at offset
   0x1C of the second argument, player records being 150 bytes apart, into a field's text with the
   format g_fmtDec4PadDe four bytes before the length Menu_CountLineChars reports. Returns zero. */

#if defined(VERSION_EU) || defined(VERSION_EU_X)
#else
#endif

extern char g_fmtDec4Pad[];
extern s32 Player_GetPlayerIndex(void *, void *);
extern s32 Menu_CountLineChars(LayeredText *);

#if defined(VERSION_DE) || defined(VERSION_US) || defined(VERSION_US_REV1)
s32 Player_FormatPlayerResultScore(LayeredText *field, struct MenuRules *holder) {

#if defined(VERSION_EU) || defined(VERSION_EU_X)
    CPlayerPool *players = &g_gameSession.menu[0];
    s32 player = Player_GetPlayerIndex(players, holder->player);
#else
    s32 player = Player_GetPlayerIndex(&g_gameSession.menu[0], holder->player);
#endif

    const s32 players_count = (s32)(sizeof g_gameSettings.playerSettings / sizeof g_gameSettings.playerSettings[0]);
    if (holder->player == 0 || player < 0 || player >= players_count) {
        return 0;
    }

    s32 value = g_gameSettings.playerSettings[player].resultScore;
    char *text =

#if defined(VERSION_EU) || defined(VERSION_EU_X)
        (char *)field->text[g_gameSettings.language];
#else
        ((char *)(*((void **)(field->text))));
#line 64
#endif

    /* The score has the last four characters of the line: a wider one would run past the line's end. */
    const s32 length = Menu_CountLineChars(field);
    if (length < 4) {
        return 0;
    }
    if (value > 9999)
        value = 9999;
    else if (value < -999)
        value = -999;

#if defined(VERSION_EU) || defined(VERSION_EU_X)
    Defs_FormatIntegerValue(text + (length - 4), g_playerMenuValueFormat, value);
#else
    Defs_FormatIntegerValue(text + (length - 4), g_fmtDec4Pad, value);
#endif
    return 0;
}

#endif
#endif
